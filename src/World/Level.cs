using System;
using System.Collections.Generic;
using System.Numerics;

namespace Ashgate;

public sealed class GuardSpawn
{
    public string Name = "Guard";
    public Vector2 Pos;
    public List<Vector2> Route = new List<Vector2>();
}

/// <summary>
/// The district block: a tile grid plus everything living on top of it.
/// Every simulation system reads and writes through here.
/// </summary>
public sealed class Level
{
    public string Name = "Unnamed";
    public string Brief = "";
    public int W, H;

    public TileType[] Tiles;
    public float[] Fuel;        // remaining burn seconds
    public bool[] Burning;
    public float[] Heat;        // 0..1, builds before ignition
    public float[] Light;       // 0..1 illumination
    public bool[] Seen;         // player memory (fog of war)
    public bool[] Live;         // electrified water

    public readonly List<Prop> Props = new List<Prop>();
    public readonly List<GuardSpawn> GuardSpawns = new List<GuardSpawn>();
    public readonly List<Vector2> Exits = new List<Vector2>();
    public Vector2 PlayerStart = new Vector2(2.5f, 2.5f);

    public Level(int w, int h)
    {
        W = w; H = h;
        int n = w * h;
        Tiles = new TileType[n];
        Fuel = new float[n];
        Burning = new bool[n];
        Heat = new float[n];
        Light = new float[n];
        Seen = new bool[n];
        Live = new bool[n];
        for (int i = 0; i < n; i++) Tiles[i] = TileType.Void;
    }

    public int Idx(int x, int y) => y * W + x;
    public bool In(int x, int y) => x >= 0 && y >= 0 && x < W && y < H;

    public TileType At(int x, int y) => In(x, y) ? Tiles[Idx(x, y)] : TileType.Void;
    public TileType AtPos(Vector2 p) => At((int)MathF.Floor(p.X), (int)MathF.Floor(p.Y));
    public TileInfo InfoAt(int x, int y) => TileDb.Info(At(x, y));

    public void Set(int x, int y, TileType t)
    {
        if (!In(x, y)) return;
        int i = Idx(x, y);
        TileInfo info = TileDb.Info(t);
        Tiles[i] = t;
        Fuel[i] = info.Fuel;
        if (!info.Flammable) { Burning[i] = false; Heat[i] = 0f; }
    }

    public static Vector2 Center(int x, int y) => new Vector2(x + 0.5f, y + 0.5f);

    public float LightAt(Vector2 p)
    {
        int x = (int)MathF.Floor(p.X), y = (int)MathF.Floor(p.Y);
        return In(x, y) ? Light[Idx(x, y)] : 0f;
    }

    public bool BlocksSight(int x, int y)
    {
        if (!In(x, y)) return true;
        return TileDb.Info(Tiles[Idx(x, y)]).BlocksSight;
    }

    /// <summary>Grid line of sight (Bresenham). Endpoints themselves never block.</summary>
    public bool HasLos(int x0, int y0, int x1, int y1)
    {
        int dx = Math.Abs(x1 - x0), dy = Math.Abs(y1 - y0);
        int sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1;
        int err = dx - dy;
        int x = x0, y = y0;
        int guard = 0;
        while (guard++ < 4096)
        {
            if (x == x1 && y == y1) return true;
            int e2 = 2 * err;
            if (e2 > -dy) { err -= dy; x += sx; }
            if (e2 < dx) { err += dx; y += sy; }
            if (x == x1 && y == y1) return true;
            if (BlocksSight(x, y)) return false;
        }
        return false;
    }

    public bool HasLos(Vector2 a, Vector2 b)
        => HasLos((int)MathF.Floor(a.X), (int)MathF.Floor(a.Y), (int)MathF.Floor(b.X), (int)MathF.Floor(b.Y));

    /// <summary>True if a body of the given radius standing at p would clip solid geometry.</summary>
    public bool Blocked(Vector2 p, float radius, bool crouching, bool isGuard)
    {
        int minX = (int)MathF.Floor(p.X - radius), maxX = (int)MathF.Floor(p.X + radius);
        int minY = (int)MathF.Floor(p.Y - radius), maxY = (int)MathF.Floor(p.Y + radius);
        for (int y = minY; y <= maxY; y++)
        {
            for (int x = minX; x <= maxX; x++)
            {
                if (!In(x, y)) return true;
                TileInfo info = TileDb.Info(Tiles[Idx(x, y)]);
                bool solid = info.Solid;
                if (!solid && info.CrawlOnly && !crouching) solid = true;
                if (!solid && isGuard && info.GuardBlocked) solid = true;
                if (!solid) continue;

                float cx = Util.Clamp(p.X, x, x + 1f);
                float cy = Util.Clamp(p.Y, y, y + 1f);
                float ddx = p.X - cx, ddy = p.Y - cy;
                if (ddx * ddx + ddy * ddy < radius * radius) return true;
            }
        }
        return false;
    }

    public bool WalkableForGuard(int x, int y)
    {
        if (!In(x, y)) return false;
        TileInfo info = TileDb.Info(Tiles[Idx(x, y)]);
        if (info.Solid && !TileDb.IsDoor(Tiles[Idx(x, y)])) return false;
        if (Tiles[Idx(x, y)] == TileType.DoorLocked) return false;
        if (info.GuardBlocked && !TileDb.IsDoor(Tiles[Idx(x, y)])) return false;
        if (Burning[Idx(x, y)]) return false;
        return true;
    }

    public float GuardStepCost(int x, int y)
    {
        TileType t = At(x, y);
        if (t == TileType.Water) return 2.2f;
        if (t == TileType.DoorClosed) return 1.8f;
        if (Live[Idx(x, y)]) return 12f;
        return 1f;
    }

    public Prop FindProp(Vector2 pos, float radius, Func<Prop, bool> filter)
    {
        Prop best = null;
        float bestD = radius * radius;
        for (int i = 0; i < Props.Count; i++)
        {
            Prop p = Props[i];
            if (p.Taken || p.Carried) continue;
            if (filter != null && !filter(p)) continue;
            float d = Vector2.DistanceSquared(p.Pos, pos);
            if (d <= bestD) { bestD = d; best = p; }
        }
        return best;
    }

    public int CountWallsBetween(Vector2 a, Vector2 b)
    {
        int x0 = (int)MathF.Floor(a.X), y0 = (int)MathF.Floor(a.Y);
        int x1 = (int)MathF.Floor(b.X), y1 = (int)MathF.Floor(b.Y);
        int dx = Math.Abs(x1 - x0), dy = Math.Abs(y1 - y0);
        int sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1;
        int err = dx - dy;
        int x = x0, y = y0, walls = 0, guard = 0;
        while (guard++ < 4096)
        {
            if (x == x1 && y == y1) break;
            int e2 = 2 * err;
            if (e2 > -dy) { err -= dy; x += sx; }
            if (e2 < dx) { err += dx; y += sy; }
            if (x == x1 && y == y1) break;
            if (BlocksSight(x, y)) walls++;
        }
        return walls;
    }
}
