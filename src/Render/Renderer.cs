using System;
using System.Collections.Generic;
using System.Numerics;
using Raylib_cs;

namespace Ashgate;

/// <summary>
/// Everything the player sees of the world itself. Tiles are shaded by the
/// light grid and masked by line of sight, so the dark is genuinely dark and
/// a room you have already been in stays as a dim memory.
/// </summary>
public static class Renderer
{
    private const float TS = Game.TileSize;

    public static void DrawWorld(Game g)
    {
        Raylib.BeginMode2D(g.Cam);

        Level map = g.Map;
        Vector2 topLeft = (g.Cam.Target - g.Cam.Offset) / TS;
        int x0 = Util.ClampI((int)MathF.Floor(topLeft.X) - 1, 0, map.W - 1);
        int y0 = Util.ClampI((int)MathF.Floor(topLeft.Y) - 1, 0, map.H - 1);
        int x1 = Util.ClampI(x0 + (int)(Raylib.GetScreenWidth() / TS) + 3, 0, map.W - 1);
        int y1 = Util.ClampI(y0 + (int)(Raylib.GetScreenHeight() / TS) + 3, 0, map.H - 1);

        for (int y = y0; y <= y1; y++)
            for (int x = x0; x <= x1; x++)
                DrawTile(g, x, y);

        DrawProps(g, x0, y0, x1, y1);
        DrawNoise(g);
        DrawGuards(g);
        DrawProjectiles(g);
        DrawPlayer(g);
        DrawActionHint(g);

        Raylib.EndMode2D();
    }

    // ----------------------------------------------------------------- tiles

    private static void DrawTile(Game g, int x, int y)
    {
        Level map = g.Map;
        int i = map.Idx(x, y);
        if (!map.Seen[i]) return;

        TileType t = map.Tiles[i];
        if (t == TileType.Void) return;

        bool vis = g.Visible[i];
        float light = map.Light[i];
        float shade = vis ? (0.28f + 1.05f * light) : 0.30f;

        Color c = Util.Shade(TileDb.Info(t).Colour, shade);
        if (!vis) c = Util.Mix(c, Util.Rgb(14, 16, 26), 0.55f);

        float px = x * TS, py = y * TS;
        var full = new Rectangle(px, py, TS, TS);

        switch (t)
        {
            case TileType.Wall:
                Raylib.DrawRectangleRec(full, c);
                Raylib.DrawRectangleRec(new Rectangle(px, py, TS, 5f),
                    Util.Shade(Pal.WallEdge, shade * (vis ? 1f : 0.6f)));
                break;

            case TileType.DoorClosed:
            case TileType.DoorLocked:
            {
                Raylib.DrawRectangleRec(full, Util.Shade(Pal.Stone, shade * 0.7f));
                bool horiz = IsHorizontalOpening(map, x, y);
                Color dc = Util.Shade(t == TileType.DoorLocked ? Pal.DoorLocked : Pal.Door, shade);
                if (horiz) Raylib.DrawRectangleRec(new Rectangle(px, py + TS * 0.28f, TS, TS * 0.44f), dc);
                else Raylib.DrawRectangleRec(new Rectangle(px + TS * 0.28f, py, TS * 0.44f, TS), dc);
                break;
            }

            case TileType.DoorOpen:
            {
                Raylib.DrawRectangleRec(full, Util.Shade(Pal.Stone, shade * 0.7f));
                bool horiz = IsHorizontalOpening(map, x, y);
                Color dc = Util.Shade(Pal.Door, shade);
                if (horiz) Raylib.DrawRectangleRec(new Rectangle(px, py, TS * 0.2f, TS), dc);
                else Raylib.DrawRectangleRec(new Rectangle(px, py, TS, TS * 0.2f), dc);
                break;
            }

            case TileType.Window:
            {
                Raylib.DrawRectangleRec(full, Util.Shade(Pal.Wall, shade));
                bool horiz = IsHorizontalOpening(map, x, y);
                Color gc = Util.Shade(Pal.Glass, shade * 1.2f);
                if (horiz) Raylib.DrawRectangleRec(new Rectangle(px, py + TS * 0.38f, TS, TS * 0.24f), gc);
                else Raylib.DrawRectangleRec(new Rectangle(px + TS * 0.38f, py, TS * 0.24f, TS), gc);
                break;
            }

            case TileType.BrokenWindow:
                Raylib.DrawRectangleRec(full, Util.Shade(Pal.Wall, shade * 0.8f));
                for (int s = 0; s < 4; s++)
                {
                    float fx = px + 4f + s * 7f;
                    Raylib.DrawRectangleRec(new Rectangle(fx, py + 6f + (s % 2) * 12f, 4f, 6f),
                        Util.Shade(Pal.Glass, shade));
                }
                break;

            case TileType.Vent:
                Raylib.DrawRectangleRec(full, c);
                for (int s = 1; s <= 3; s++)
                    Raylib.DrawRectangleRec(new Rectangle(px + 3f, py + s * TS / 4f, TS - 6f, 2f),
                        Util.Shade(Pal.Night, shade + 0.4f));
                break;

            case TileType.Desk:
                Raylib.DrawRectangleRec(new Rectangle(px + 1f, py + 1f, TS - 2f, TS - 2f), c);
                Raylib.DrawRectangleLinesEx(new Rectangle(px + 1f, py + 1f, TS - 2f, TS - 2f), 2f,
                    Util.Shade(c, 0.55f));
                break;

            case TileType.Curtain:
                Raylib.DrawRectangleRec(full, c);
                for (int s = 0; s < 4; s++)
                    Raylib.DrawRectangleRec(new Rectangle(px + s * TS / 4f, py, 2f, TS), Util.Shade(c, 0.6f));
                break;

            case TileType.Exit:
                Raylib.DrawRectangleRec(full, c);
                Raylib.DrawRectangleLinesEx(full, 2f, Util.Shade(Pal.Good, vis ? 1.4f : 0.7f));
                break;

            default:
                Raylib.DrawRectangleRec(full, c);
                break;
        }

        if (map.Live[i] && vis)
        {
            float pulse = 0.45f + 0.35f * MathF.Sin(g.Time * 14f + x + y);
            Raylib.DrawRectangleRec(full, Util.WithAlpha(Pal.Spark, 0.35f * pulse));
        }

        if (map.Burning[i])
        {
            float pulse = 0.6f + 0.4f * MathF.Sin(g.Time * 11f + x * 2.1f + y * 1.3f);
            Raylib.DrawRectangleRec(full, Util.WithAlpha(Pal.Fire, 0.55f * pulse));
            Raylib.DrawCircleV(new Vector2(px + TS * 0.5f, py + TS * 0.5f), TS * 0.22f * pulse,
                Util.WithAlpha(Util.Rgb(255, 232, 180), 0.75f));
        }
        else if (map.Heat[i] > 0.35f && vis)
        {
            Raylib.DrawRectangleRec(full, Util.WithAlpha(Pal.Fire, 0.12f * map.Heat[i]));
        }
    }

    private static bool IsHorizontalOpening(Level map, int x, int y)
        => TileDb.Info(map.At(x - 1, y)).Solid && TileDb.Info(map.At(x + 1, y)).Solid;

    // ----------------------------------------------------------------- props

    private static void DrawProps(Game g, int x0, int y0, int x1, int y1)
    {
        for (int i = 0; i < g.Map.Props.Count; i++)
        {
            Prop p = g.Map.Props[i];
            if (p.Taken || p.Carried) continue;

            int px = (int)MathF.Floor(p.Pos.X), py = (int)MathF.Floor(p.Pos.Y);
            if (px < x0 || px > x1 || py < y0 || py > y1) continue;
            int idx = g.Map.Idx(px, py);
            if (!g.Map.Seen[idx]) continue;

            bool vis = g.Visible[idx];
            float shade = vis ? 1f : 0.45f;
            Vector2 s = p.Pos * TS;

            switch (p.Kind)
            {
                case PropKind.Lamp:
                    Raylib.DrawCircleV(s, TS * 0.20f, Util.Shade(p.Broken ? Pal.StoneDark : Pal.Lamp,
                        (p.On && !p.Broken ? 1.2f : 0.5f) * shade));
                    if (p.IsLit && vis)
                        Raylib.DrawCircleV(s, TS * 0.42f, Util.WithAlpha(Pal.Lamp, 0.22f));
                    break;

                case PropKind.Candle:
                    Raylib.DrawCircleV(s, TS * 0.11f, Util.Shade(Pal.Lamp, 1.1f * shade));
                    if (p.IsLit && vis)
                        Raylib.DrawCircleV(s, TS * 0.26f, Util.WithAlpha(Pal.Fire, 0.3f));
                    break;

                case PropKind.Switch:
                    Raylib.DrawRectangleV(s - new Vector2(4f, 6f), new Vector2(8f, 12f),
                        Util.Shade(p.On ? Pal.Warn : Pal.StoneDark, shade));
                    break;

                case PropKind.Panel:
                    Raylib.DrawRectangleV(s - new Vector2(8f, 8f), new Vector2(16f, 16f),
                        Util.Shade(p.On ? Pal.Spark : Pal.StoneDark, shade));
                    Raylib.DrawRectangleLinesEx(new Rectangle(s.X - 8f, s.Y - 8f, 16f, 16f), 2f,
                        Util.Shade(Pal.Ink, 0.6f * shade));
                    break;

                case PropKind.Ledger:
                    Raylib.DrawRectangleV(s - new Vector2(7f, 5f), new Vector2(14f, 10f),
                        Util.Shade(Pal.Loot, shade));
                    if (vis)
                        Raylib.DrawCircleLines((int)s.X, (int)s.Y,
                            TS * (0.5f + 0.12f * MathF.Sin(g.Time * 3f)), Util.WithAlpha(Pal.Loot, 0.5f));
                    break;

                case PropKind.Bottle:
                    Raylib.DrawCircleV(s, TS * 0.13f, Util.Shade(Util.Rgb(120, 170, 130), shade));
                    break;

                case PropKind.OilFlask:
                    Raylib.DrawCircleV(s, TS * 0.15f, Util.Shade(Util.Rgb(150, 110, 60), shade));
                    break;

                case PropKind.Lockpick:
                    Raylib.DrawRectangleV(s - new Vector2(6f, 2f), new Vector2(12f, 4f),
                        Util.Shade(Util.Rgb(190, 190, 200), shade));
                    break;
            }
        }
    }

    // ---------------------------------------------------------------- guards

    private static void DrawGuards(Game g)
    {
        for (int i = 0; i < g.Guards.Count; i++)
        {
            Guard gd = g.Guards[i];
            bool vis = g.IsVisible(gd.Pos);

            if (!gd.Down && (vis || gd.State == GuardState.Alert)) DrawVisionCone(g, gd);
            if (!vis) continue;

            Vector2 s = gd.Pos * TS;
            if (gd.Down)
            {
                Raylib.DrawCircleV(s, TS * 0.34f, Pal.GuardDown);
                Raylib.DrawLineEx(s - new Vector2(9f, 9f), s + new Vector2(9f, 9f), 3f,
                    Util.Shade(Pal.GuardDown, 0.6f));
                continue;
            }

            Color body = gd.State == GuardState.Alert ? Util.Shade(Pal.Guard, 1.25f)
                       : gd.State == GuardState.Panic ? Pal.Fire
                       : Pal.Guard;

            Raylib.DrawCircleV(s, TS * 0.34f, body);
            Vector2 nose = s + Util.FromAngle(gd.Facing) * TS * 0.42f;
            Raylib.DrawLineEx(s, nose, 4f, Util.Shade(body, 0.55f));

            if (gd.State == GuardState.Alert)
                Raylib.DrawText("!", (int)s.X - 3, (int)s.Y - (int)TS - 4, 22, Pal.Danger);
            else if (gd.State == GuardState.Investigate || gd.State == GuardState.Search || gd.Detect > 0.35f)
                Raylib.DrawText("?", (int)s.X - 4, (int)s.Y - (int)TS - 4, 22, Pal.Warn);

            if (gd.Detect > 0.05f && gd.State != GuardState.Alert)
            {
                float w = TS * 0.7f;
                Raylib.DrawRectangleRec(new Rectangle(s.X - w * 0.5f, s.Y + TS * 0.45f, w, 3f),
                    Util.WithAlpha(Pal.Night, 0.7f));
                Raylib.DrawRectangleRec(new Rectangle(s.X - w * 0.5f, s.Y + TS * 0.45f, w * Util.Clamp(gd.Detect, 0f, 1f), 3f),
                    Pal.Warn);
            }
        }
    }

    private static void DrawVisionCone(Game g, Guard gd)
    {
        const int Rays = 58;
        float fov = gd.FieldOfView;
        float range = Guard.BaseRange * (1f + 0.22f * gd.Alertness);

        Color tint = gd.State == GuardState.Alert ? Pal.Danger
                   : (gd.State == GuardState.Investigate || gd.State == GuardState.Search) ? Pal.Warn
                   : Pal.Lamp;

        Vector2 origin = gd.Pos * TS;

        for (int i = 0; i < Rays; i++)
        {
            float t = Rays == 1 ? 0.5f : (float)i / (Rays - 1);
            float ang = gd.Facing - fov + 2f * fov * t;
            Vector2 dir = Util.FromAngle(ang);

            float dist = 0f;
            const float step = 0.22f;
            while (dist < range)
            {
                Vector2 probe = gd.Pos + dir * (dist + step);
                if (g.Map.BlocksSight((int)MathF.Floor(probe.X), (int)MathF.Floor(probe.Y))) break;
                dist += step;
            }

            float mid = g.Map.LightAt(gd.Pos + dir * (dist * 0.5f));
            float alpha = 0.05f + 0.10f * (0.30f + 0.70f * mid);
            if (gd.State == GuardState.Alert) alpha += 0.05f;

            Raylib.DrawLineEx(origin, (gd.Pos + dir * dist) * TS, TS * 0.32f, Util.WithAlpha(tint, alpha));
        }
    }

    // ----------------------------------------------------------------- misc

    private static void DrawNoise(Game g)
    {
        for (int i = 0; i < g.Noise.Recent.Count; i++)
        {
            NoiseEvent n = g.Noise.Recent[i];
            float t = Util.Clamp(n.Age / 0.75f, 0f, 1f);
            float radius = n.Loudness * TS * (0.25f + 0.75f * t);
            float alpha = (1f - t) * (n.IsShout ? 0.55f : 0.30f);
            Color c = n.IsShout ? Pal.Danger : (n.FromPlayer ? Pal.Spark : Pal.Warn);
            Raylib.DrawCircleLines((int)(n.Pos.X * TS), (int)(n.Pos.Y * TS), radius, Util.WithAlpha(c, alpha));
        }
    }

    private static void DrawProjectiles(Game g)
    {
        for (int i = 0; i < g.Shots.Count; i++)
        {
            Projectile s = g.Shots[i];
            Vector2 ground = s.Pos * TS;
            Raylib.DrawCircleV(ground, 4f, Util.WithAlpha(Pal.Night, 0.5f));
            Raylib.DrawCircleV(ground - new Vector2(0f, s.Height * TS), 5f, Pal.Ink);
        }
    }

    private static void DrawPlayer(Game g)
    {
        Player h = g.Hero;
        Vector2 s = h.Pos * TS;

        if (h.Dragging != null)
        {
            Vector2 b = h.Dragging.Pos * TS;
            Raylib.DrawLineEx(s, b, 3f, Util.WithAlpha(Pal.PlayerDark, 0.7f));
            Raylib.DrawCircleV(b, TS * 0.32f, Pal.GuardDown);
        }

        float radius = h.Posture == Stance.Crouch ? TS * 0.24f : TS * 0.31f;
        Color body = h.Alive ? Pal.Player : Pal.GuardDown;
        if (h.Posture == Stance.Crouch) body = Util.Shade(body, 0.8f);

        Raylib.DrawCircleV(s, radius, body);
        Raylib.DrawLineEx(s, s + Util.FromAngle(h.Facing) * TS * 0.5f, 3f, Pal.PlayerDark);

        if (h.HasLedger)
            Raylib.DrawRectangleV(s - new Vector2(4f, 4f), new Vector2(8f, 8f), Pal.Loot);

        if (h.PickProgress > 0f)
        {
            var bar = new Rectangle(s.X - 20f, s.Y - TS * 0.9f, 40f, 5f);
            Raylib.DrawRectangleRec(bar, Util.WithAlpha(Pal.Night, 0.8f));
            Raylib.DrawRectangleRec(new Rectangle(bar.X, bar.Y, 40f * h.PickProgress, 5f), Pal.Warn);
        }
    }

    private static void DrawActionHint(Game g)
    {
        ActTarget a = g.Action;
        if (a.Kind == ActKind.None) return;

        if (a.Prop != null)
        {
            Raylib.DrawCircleLines((int)(a.Prop.Pos.X * TS), (int)(a.Prop.Pos.Y * TS), TS * 0.45f,
                Util.WithAlpha(Pal.Ink, 0.55f));
        }
        else
        {
            Raylib.DrawRectangleLinesEx(new Rectangle(a.X * TS, a.Y * TS, TS, TS), 2f,
                Util.WithAlpha(Pal.Ink, 0.5f));
        }
    }
}
