using System;
using System.Collections.Generic;
using System.Numerics;

namespace Ashgate;

/// <summary>
/// Fire is the loudest tool in the box: it lights rooms you wanted dark, eats
/// the floor you were standing on, and turns disciplined patrols into panic.
/// </summary>
public sealed class FireSystem
{
    private float _spreadTimer;
    public int TilesBurnt;

    public bool Ignite(Level lvl, int x, int y, NoiseSystem noise)
    {
        if (!lvl.In(x, y)) return false;
        int i = lvl.Idx(x, y);
        if (lvl.Burning[i]) return false;
        TileInfo info = TileDb.Info(lvl.Tiles[i]);
        if (!info.Flammable || lvl.Fuel[i] <= 0f) return false;
        if (lvl.Live[i]) return false;

        lvl.Burning[i] = true;
        lvl.Heat[i] = 1f;
        if (noise != null) noise.Emit(Level.Center(x, y), 5.5f, false);
        return true;
    }

    public bool IgniteAt(Level lvl, Vector2 pos, NoiseSystem noise)
        => Ignite(lvl, (int)MathF.Floor(pos.X), (int)MathF.Floor(pos.Y), noise);

    public void Update(Level lvl, float dt, NoiseSystem noise)
    {
        bool doSpread = false;
        _spreadTimer -= dt;
        if (_spreadTimer <= 0f) { _spreadTimer = 0.35f; doSpread = true; }

        int w = lvl.W, h = lvl.H;
        for (int y = 0; y < h; y++)
        {
            for (int x = 0; x < w; x++)
            {
                int i = lvl.Idx(x, y);
                if (!lvl.Burning[i])
                {
                    if (lvl.Heat[i] > 0f) lvl.Heat[i] = MathF.Max(0f, lvl.Heat[i] - dt * 0.25f);
                    continue;
                }

                lvl.Fuel[i] -= dt;
                if (lvl.Fuel[i] <= 0f)
                {
                    lvl.Burning[i] = false;
                    lvl.Heat[i] = 0f;
                    lvl.Set(x, y, TileType.Ash);
                    TilesBurnt++;
                    continue;
                }

                if (!doSpread) continue;

                TrySpread(lvl, x + 1, y);
                TrySpread(lvl, x - 1, y);
                TrySpread(lvl, x, y + 1);
                TrySpread(lvl, x, y - 1);

                if (Util.Chance(0.12f)) noise.Emit(Level.Center(x, y), 3.5f, false);
            }
        }

        // Ignition pass: heat that crossed the threshold catches.
        for (int y = 0; y < h; y++)
        {
            for (int x = 0; x < w; x++)
            {
                int i = lvl.Idx(x, y);
                if (lvl.Burning[i] || lvl.Heat[i] < 1f) continue;
                Ignite(lvl, x, y, noise);
            }
        }
    }

    private void TrySpread(Level lvl, int x, int y)
    {
        if (!lvl.In(x, y)) return;
        int i = lvl.Idx(x, y);
        if (lvl.Burning[i]) return;
        TileType t = lvl.Tiles[i];
        TileInfo info = TileDb.Info(t);
        if (!info.Flammable) return;
        if (WaterAdjacent(lvl, x, y)) { lvl.Heat[i] = 0f; return; }

        float rate = t == TileType.Oil ? 1.6f : (t == TileType.Curtain ? 0.55f : 0.3f);
        lvl.Heat[i] += rate;
    }

    private static bool WaterAdjacent(Level lvl, int x, int y)
        => lvl.At(x + 1, y) == TileType.Water || lvl.At(x - 1, y) == TileType.Water
        || lvl.At(x, y + 1) == TileType.Water || lvl.At(x, y - 1) == TileType.Water
        || lvl.At(x, y) == TileType.Water;

    /// <summary>Splashes an oil slick around a point (thrown flask).</summary>
    public static void SpillOil(Level lvl, Vector2 pos)
    {
        int cx = (int)MathF.Floor(pos.X), cy = (int)MathF.Floor(pos.Y);
        for (int y = cy - 1; y <= cy + 1; y++)
        {
            for (int x = cx - 1; x <= cx + 1; x++)
            {
                if (!lvl.In(x, y)) continue;
                TileType t = lvl.At(x, y);
                if (t == TileType.Floor || t == TileType.Wood || t == TileType.Carpet
                    || t == TileType.Grass || t == TileType.Gravel || t == TileType.Ash)
                {
                    if (x == cx && y == cy) lvl.Set(x, y, TileType.Oil);
                    else if (Util.Chance(0.6f)) lvl.Set(x, y, TileType.Oil);
                }
            }
        }
    }

    public bool AnyFireNear(Level lvl, Vector2 pos, float radius)
    {
        int cx = (int)MathF.Floor(pos.X), cy = (int)MathF.Floor(pos.Y);
        int r = (int)MathF.Ceiling(radius);
        for (int y = cy - r; y <= cy + r; y++)
            for (int x = cx - r; x <= cx + r; x++)
                if (lvl.In(x, y) && lvl.Burning[lvl.Idx(x, y)]
                    && Vector2.Distance(Level.Center(x, y), pos) <= radius)
                    return true;
        return false;
    }
}
