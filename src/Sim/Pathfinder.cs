using System;
using System.Collections.Generic;
using System.Numerics;

namespace Ashgate;

/// <summary>Plain A* over the tile grid. Guards use it; the player does not.</summary>
public static class Pathfinder
{
    private const int MaxExpanded = 6000;

    private static readonly int[] DX = { 1, -1, 0, 0, 1, 1, -1, -1 };
    private static readonly int[] DY = { 0, 0, 1, -1, 1, -1, 1, -1 };

    public static List<Vector2> Find(Level lvl, Vector2 from, Vector2 to)
    {
        int sx = (int)MathF.Floor(from.X), sy = (int)MathF.Floor(from.Y);
        int gx = (int)MathF.Floor(to.X), gy = (int)MathF.Floor(to.Y);
        if (!lvl.In(sx, sy) || !lvl.In(gx, gy)) return null;

        if (!lvl.WalkableForGuard(gx, gy))
        {
            if (!FindNearestWalkable(lvl, ref gx, ref gy)) return null;
        }

        int n = lvl.W * lvl.H;
        var came = new int[n];
        var cost = new float[n];
        var closed = new bool[n];
        for (int i = 0; i < n; i++) { came[i] = -1; cost[i] = float.MaxValue; }

        int start = lvl.Idx(sx, sy);
        int goal = lvl.Idx(gx, gy);
        cost[start] = 0f;

        var open = new PriorityQueue<int, float>();
        open.Enqueue(start, Heuristic(sx, sy, gx, gy));

        int expanded = 0;
        while (open.Count > 0 && expanded < MaxExpanded)
        {
            int cur = open.Dequeue();
            if (closed[cur]) continue;
            closed[cur] = true;
            expanded++;

            if (cur == goal) return Rebuild(lvl, came, cur);

            int cx = cur % lvl.W, cy = cur / lvl.W;
            for (int d = 0; d < 8; d++)
            {
                int nx = cx + DX[d], ny = cy + DY[d];
                if (!lvl.In(nx, ny) || !lvl.WalkableForGuard(nx, ny)) continue;

                // No slipping diagonally between two blocked corners.
                if (DX[d] != 0 && DY[d] != 0)
                {
                    if (!lvl.WalkableForGuard(cx + DX[d], cy)) continue;
                    if (!lvl.WalkableForGuard(cx, cy + DY[d])) continue;
                }

                int ni = lvl.Idx(nx, ny);
                if (closed[ni]) continue;

                float step = (DX[d] != 0 && DY[d] != 0) ? 1.414f : 1f;
                float g = cost[cur] + step * lvl.GuardStepCost(nx, ny);
                if (g >= cost[ni]) continue;

                cost[ni] = g;
                came[ni] = cur;
                open.Enqueue(ni, g + Heuristic(nx, ny, gx, gy));
            }
        }

        return null;
    }

    private static bool FindNearestWalkable(Level lvl, ref int gx, ref int gy)
    {
        for (int r = 1; r <= 6; r++)
        {
            for (int y = gy - r; y <= gy + r; y++)
            {
                for (int x = gx - r; x <= gx + r; x++)
                {
                    if (!lvl.In(x, y) || !lvl.WalkableForGuard(x, y)) continue;
                    gx = x; gy = y;
                    return true;
                }
            }
        }
        return false;
    }

    private static float Heuristic(int x0, int y0, int x1, int y1)
    {
        float dx = MathF.Abs(x1 - x0), dy = MathF.Abs(y1 - y0);
        return (dx + dy) + (1.414f - 2f) * MathF.Min(dx, dy);
    }

    private static List<Vector2> Rebuild(Level lvl, int[] came, int node)
    {
        var path = new List<Vector2>();
        int guard = 0;
        while (node >= 0 && guard++ < 8192)
        {
            path.Add(Level.Center(node % lvl.W, node / lvl.W));
            node = came[node];
        }
        path.Reverse();
        if (path.Count > 0) path.RemoveAt(0); // we are already standing there
        return path;
    }
}
