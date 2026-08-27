using System;
using System.Collections.Generic;
using System.Numerics;

namespace Ashgate;

/// <summary>
/// Water conducts. A live mains panel electrifies every pool connected to it,
/// which is either the cleanest takedown in the game or the way you die.
/// </summary>
public static class PowerSystem
{
    private static readonly Queue<int> Frontier = new Queue<int>();

    public static void Update(Level lvl)
    {
        Array.Clear(lvl.Live, 0, lvl.Live.Length);

        for (int p = 0; p < lvl.Props.Count; p++)
        {
            Prop prop = lvl.Props[p];
            if (prop.Kind != PropKind.Panel || !prop.On || prop.Broken) continue;

            int px = (int)MathF.Floor(prop.Pos.X), py = (int)MathF.Floor(prop.Pos.Y);
            for (int y = py - 1; y <= py + 1; y++)
                for (int x = px - 1; x <= px + 1; x++)
                    if (lvl.At(x, y) == TileType.Water) Flood(lvl, x, y);
        }
    }

    private static void Flood(Level lvl, int sx, int sy)
    {
        int start = lvl.Idx(sx, sy);
        if (lvl.Live[start]) return;

        Frontier.Clear();
        Frontier.Enqueue(start);
        lvl.Live[start] = true;

        while (Frontier.Count > 0)
        {
            int i = Frontier.Dequeue();
            int x = i % lvl.W, y = i / lvl.W;
            Step(lvl, x + 1, y);
            Step(lvl, x - 1, y);
            Step(lvl, x, y + 1);
            Step(lvl, x, y - 1);
        }
    }

    private static void Step(Level lvl, int x, int y)
    {
        if (!lvl.In(x, y)) return;
        int i = lvl.Idx(x, y);
        if (lvl.Live[i]) return;
        if (lvl.Tiles[i] != TileType.Water) return;
        lvl.Live[i] = true;
        Frontier.Enqueue(i);
    }

    public static bool LiveAt(Level lvl, Vector2 pos)
    {
        int x = (int)MathF.Floor(pos.X), y = (int)MathF.Floor(pos.Y);
        return lvl.In(x, y) && lvl.Live[lvl.Idx(x, y)];
    }
}
