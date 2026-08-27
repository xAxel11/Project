using System;
using System.Numerics;

namespace Ashgate;

/// <summary>
/// Rebuilds the illumination grid every frame. Darkness is a resource here:
/// a guard's eyes are worth a third as much in an unlit room, so breaking a
/// lamp or flipping a switch is a real tactical move.
/// </summary>
public static class LightSystem
{
    public static void Update(Level lvl, float time)
    {
        for (int y = 0; y < lvl.H; y++)
        {
            for (int x = 0; x < lvl.W; x++)
            {
                TileType t = lvl.At(x, y);
                bool outdoors = t == TileType.Grass || t == TileType.Gravel;
                lvl.Light[lvl.Idx(x, y)] = outdoors ? 0.24f : 0.05f;
            }
        }

        for (int i = 0; i < lvl.Props.Count; i++)
        {
            Prop p = lvl.Props[i];
            if (!p.IsLit) continue;
            float flicker = p.Kind == PropKind.Candle
                ? 0.85f + 0.15f * MathF.Sin(time * 9f + p.Wobble)
                : 1f;
            AddLight(lvl, p.Pos, p.LightRadius * flicker, 1f);
        }

        for (int y = 0; y < lvl.H; y++)
        {
            for (int x = 0; x < lvl.W; x++)
            {
                if (!lvl.Burning[lvl.Idx(x, y)]) continue;
                if (Enclosed(lvl, x, y)) continue;   // only the fire front needs to cast light
                float flicker = 0.75f + 0.35f * MathF.Sin(time * 13f + x * 1.7f + y * 2.3f);
                AddLight(lvl, Level.Center(x, y), 4.5f * flicker, 1.15f);
            }
        }
    }

    /// <summary>True when every neighbour is already alight, so this tile adds nothing.</summary>
    private static bool Enclosed(Level lvl, int x, int y)
    {
        return Burning(lvl, x + 1, y) && Burning(lvl, x - 1, y)
            && Burning(lvl, x, y + 1) && Burning(lvl, x, y - 1);
    }

    private static bool Burning(Level lvl, int x, int y)
        => !lvl.In(x, y) || lvl.Burning[lvl.Idx(x, y)];

    private static void AddLight(Level lvl, Vector2 pos, float radius, float strength)
    {
        int cx = (int)MathF.Floor(pos.X), cy = (int)MathF.Floor(pos.Y);
        int r = (int)MathF.Ceiling(radius);
        for (int y = cy - r; y <= cy + r; y++)
        {
            for (int x = cx - r; x <= cx + r; x++)
            {
                if (!lvl.In(x, y)) continue;
                float d = Vector2.Distance(Level.Center(x, y), pos);
                if (d > radius) continue;
                if (!lvl.HasLos(cx, cy, x, y)) continue;
                float add = (1f - d / radius) * strength;
                int idx = lvl.Idx(x, y);
                float v = lvl.Light[idx] + add;
                lvl.Light[idx] = v > 1f ? 1f : v;
            }
        }
    }
}
