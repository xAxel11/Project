using System;
using System.Numerics;
using Raylib_cs;

namespace Ashgate;

/// <summary>Screen-space overlay: objective, awareness, noise, kit, prompts.</summary>
public static class Hud
{
    public static void Draw(Game g)
    {
        int sw = Raylib.GetScreenWidth();
        int sh = Raylib.GetScreenHeight();

        if (g.LoadError.Length > 0)
        {
            Raylib.DrawRectangleRec(new Rectangle(0f, 0f, sw, sh), Util.Rgba(20, 8, 8, 240));
            Raylib.DrawText("LEVEL ERROR", 40, 40, 34, Pal.Danger);
            Raylib.DrawText(g.LoadError, 40, 90, 18, Pal.Ink);
            Raylib.DrawText("Fix the file and press F5 to reload.", 40, 130, 18, Pal.InkDim);
            return;
        }

        switch (g.Mode)
        {
            case GameMode.Title: DrawTitle(g, sw, sh); return;
            case GameMode.Paused: DrawPlayHud(g, sw, sh); DrawPaused(g, sw, sh); return;
            case GameMode.Won:
            case GameMode.Lost: DrawPlayHud(g, sw, sh); DrawReport(g, sw, sh); return;
            default: DrawPlayHud(g, sw, sh); return;
        }
    }

    // ------------------------------------------------------------- in-game

    private static void DrawPlayHud(Game g, int sw, int sh)
    {
        DrawAwareness(g, sw);
        DrawObjective(g);
        DrawVitals(g, sh);
        DrawKit(g, sw, sh);
        DrawPrompt(g, sw, sh);
        DrawMessages(g, sh);
        if (g.Debug) DrawDebug(g, sw);
        DrawDamageVignette(g, sw, sh);
    }

    private static void DrawObjective(Game g)
    {
        Raylib.DrawRectangleRec(new Rectangle(12f, 12f, 320f, 54f), Pal.Panel);
        Raylib.DrawText(g.Map.Name, 24, 20, 18, Pal.Ink);
        string obj = g.Hero.HasLedger ? "Ledger secured - reach any exit" : "Find and take the Kestrel Ledger";
        Raylib.DrawText(obj, 24, 42, 15, g.Hero.HasLedger ? Pal.Good : Pal.InkDim);
    }

    private static void DrawAwareness(Game g, int sw)
    {
        float w = 240f;
        float x = sw * 0.5f - w * 0.5f;
        Raylib.DrawRectangleRec(new Rectangle(x, 14f, w, 8f), Util.Rgba(0, 0, 0, 160));

        float fill = Util.Clamp(g.Danger, 0f, 1f);
        Color c = g.AnyAlert ? Pal.Danger : (fill > 0.5f ? Pal.Warn : Pal.InkDim);
        Raylib.DrawRectangleRec(new Rectangle(x, 14f, w * fill, 8f), c);

        if (g.AnyAlert)
        {
            string s = "SPOTTED";
            int tw = Raylib.MeasureText(s, 22);
            float pulse = 0.6f + 0.4f * MathF.Sin(g.Time * 9f);
            Raylib.DrawText(s, (int)(sw * 0.5f - tw * 0.5f), 30, 22, Util.WithAlpha(Pal.Danger, pulse));
        }
        else if (fill > 0.35f)
        {
            string s = "someone is looking";
            int tw = Raylib.MeasureText(s, 16);
            Raylib.DrawText(s, (int)(sw * 0.5f - tw * 0.5f), 30, 16, Pal.Warn);
        }
    }

    private static void DrawVitals(Game g, int sh)
    {
        float y = sh - 92f;
        Raylib.DrawRectangleRec(new Rectangle(12f, y, 220f, 80f), Pal.Panel);

        Raylib.DrawText("BODY", 24, (int)y + 10, 13, Pal.InkDim);
        Raylib.DrawRectangleRec(new Rectangle(70f, y + 10f, 150f, 10f), Util.Rgba(0, 0, 0, 160));
        Raylib.DrawRectangleRec(new Rectangle(70f, y + 10f, 150f * Util.Clamp(g.Hero.Hp / 100f, 0f, 1f), 10f),
            g.Hero.Hp > 40f ? Pal.Good : Pal.Danger);

        Raylib.DrawText("NOISE", 24, (int)y + 30, 13, Pal.InkDim);
        Raylib.DrawRectangleRec(new Rectangle(70f, y + 30f, 150f, 10f), Util.Rgba(0, 0, 0, 160));
        Raylib.DrawRectangleRec(new Rectangle(70f, y + 30f, 150f * Util.Clamp(g.Hero.LastNoise, 0f, 1f), 10f), Pal.Warn);

        string stance = g.Hero.Posture == Stance.Crouch ? "CROUCHED"
                      : g.Hero.Posture == Stance.Run ? "RUNNING" : "WALKING";
        Color sc = g.Hero.Posture == Stance.Run ? Pal.Danger
                 : g.Hero.Posture == Stance.Crouch ? Pal.Good : Pal.Ink;
        Raylib.DrawText(stance, 24, (int)y + 52, 16, sc);

        float light = g.Map.LightAt(g.Hero.Pos);
        string lightWord = light < 0.16f ? "in darkness" : (light < 0.45f ? "half-lit" : "lit");
        Raylib.DrawText(lightWord, 130, (int)y + 54, 14, light < 0.16f ? Pal.Good : Pal.InkDim);
    }

    private static void DrawKit(Game g, int sw, int sh)
    {
        int n = g.Hero.Inventory.Count;
        float slotW = 116f;
        float x = sw - 12f - slotW;
        float y = sh - 12f - 24f;

        if (g.Hero.HasLedger)
        {
            Raylib.DrawRectangleRec(new Rectangle(x, y - (n + 1) * 26f, slotW, 22f), Pal.Panel);
            Raylib.DrawText("* Ledger", (int)x + 8, (int)(y - (n + 1) * 26f) + 4, 14, Pal.Loot);
        }

        for (int i = 0; i < n; i++)
        {
            float sy = y - (n - 1 - i) * 26f;
            bool held = i == g.Hero.Slot;
            Raylib.DrawRectangleRec(new Rectangle(x, sy, slotW, 22f), Pal.Panel);
            if (held) Raylib.DrawRectangleLinesEx(new Rectangle(x, sy, slotW, 22f), 2f, Pal.Warn);
            Raylib.DrawText((i + 1) + " " + g.Hero.Inventory[i].Label, (int)x + 8, (int)sy + 4, 14,
                held ? Pal.Ink : Pal.InkDim);
        }

        if (n > 0)
            Raylib.DrawText("LMB throw   Q cycle", (int)x - 46, sh - 12 - 24 + 28, 12, Pal.InkDim);
    }

    private static void DrawPrompt(Game g, int sw, int sh)
    {
        string label = g.Action.Label;
        if (g.Hero.Dragging != null)
            label = "[F] drop the body" + (label != null && label.Length > 0 ? "    " + label : "");
        if (label == null || label.Length == 0) return;

        int tw = Raylib.MeasureText(label, 18);
        int x = (int)(sw * 0.5f - tw * 0.5f);
        int y = sh - 150;
        Raylib.DrawRectangleRec(new Rectangle(x - 12f, y - 6f, tw + 24f, 30f), Pal.Panel);
        Raylib.DrawText(label, x, y, 18, Pal.Ink);
    }

    private static void DrawMessages(Game g, int sh)
    {
        int y = sh - 120;
        for (int i = g.Messages.Count - 1; i >= 0; i--)
        {
            LogLine m = g.Messages[i];
            float a = Util.Clamp(1.4f - m.Age / 9f, 0f, 1f);
            if (a <= 0.02f) continue;
            Raylib.DrawText(m.Text, 16, y, 14, Util.WithAlpha(Pal.Ink, a * 0.9f));
            y -= 18;
        }
    }

    private static void DrawDamageVignette(Game g, int sw, int sh)
    {
        float hurt = 1f - Util.Clamp(g.Hero.Hp / 100f, 0f, 1f);
        if (hurt <= 0.01f) return;
        float a = 0.35f * hurt;
        Raylib.DrawRectangleRec(new Rectangle(0f, 0f, sw, 26f), Util.WithAlpha(Pal.Danger, a));
        Raylib.DrawRectangleRec(new Rectangle(0f, sh - 26f, sw, 26f), Util.WithAlpha(Pal.Danger, a));
        Raylib.DrawRectangleRec(new Rectangle(0f, 0f, 26f, sh), Util.WithAlpha(Pal.Danger, a));
        Raylib.DrawRectangleRec(new Rectangle(sw - 26f, 0f, 26f, sh), Util.WithAlpha(Pal.Danger, a));
    }

    private static void DrawDebug(Game g, int sw)
    {
        int y = 80;
        Raylib.DrawText("F3 debug", sw - 110, 16, 14, Pal.InkDim);
        Raylib.DrawText("fps " + Raylib.GetFPS(), sw - 110, 34, 14, Pal.InkDim);
        for (int i = 0; i < g.Guards.Count; i++)
        {
            Guard gd = g.Guards[i];
            string s = gd.Name + "  " + gd.State + "  det " + gd.Detect.ToString("0.00")
                     + "  alert " + gd.Alertness.ToString("0.0") + (gd.Down ? (gd.Dead ? "  DEAD" : "  OUT") : "");
            Raylib.DrawText(s, 12, y, 13, gd.Down ? Pal.InkDim : Pal.Warn);
            y += 16;
        }
    }

    // ------------------------------------------------------------- overlays

    private static void DrawTitle(Game g, int sw, int sh)
    {
        Raylib.DrawRectangleRec(new Rectangle(0f, 0f, sw, sh), Util.Rgba(6, 7, 11, 225));

        int cx = sw / 2;
        Center("ASHGATE", cx, (int)(sh * 0.22f), 72, Pal.Ink);
        Center("one block of a rotten city, simulated properly", cx, (int)(sh * 0.22f) + 82, 18, Pal.InkDim);
        Center("THE KESTREL JOB", cx, (int)(sh * 0.22f) + 120, 22, Pal.Loot);

        int y = (int)(sh * 0.48f);
        Center("WASD move    SHIFT run    CTRL crouch    mouse aim", cx, y, 17, Pal.InkDim); y += 26;
        Center("E interact / pick locks     F takedown, grab body", cx, y, 17, Pal.InkDim); y += 26;
        Center("LMB throw     Q cycle kit     1-5 select", cx, y, 17, Pal.InkDim); y += 26;
        Center("R restart    ESC pause    F3 debug    F5 reload level", cx, y, 17, Pal.InkDim); y += 44;

        Center("Take the Ledger. Leave by any exit. How is up to you.", cx, y, 19, Pal.Ink); y += 40;

        float pulse = 0.5f + 0.5f * MathF.Sin(g.Time * 4f);
        Center("press ENTER", cx, y, 22, Util.WithAlpha(Pal.Warn, 0.4f + 0.6f * pulse));
    }

    private static void DrawPaused(Game g, int sw, int sh)
    {
        Raylib.DrawRectangleRec(new Rectangle(0f, 0f, sw, sh), Util.Rgba(6, 7, 11, 170));
        Center("PAUSED", sw / 2, sh / 2 - 40, 48, Pal.Ink);
        Center("ESC resume     R restart the job", sw / 2, sh / 2 + 20, 18, Pal.InkDim);
    }

    private static void DrawReport(Game g, int sw, int sh)
    {
        bool won = g.Mode == GameMode.Won;
        Raylib.DrawRectangleRec(new Rectangle(0f, 0f, sw, sh), Util.Rgba(6, 7, 11, 205));

        int cx = sw / 2;
        int y = (int)(sh * 0.20f);
        Center(won ? "CLEAR OF ASHGATE" : "TAKEN IN THE KESTREL HOUSE", cx, y, 40, won ? Pal.Good : Pal.Danger);
        y += 60;
        Center(g.EndRank, cx, y, 56, won ? Pal.Loot : Pal.Danger);
        y += 66;
        Center(g.EndBlurb, cx, y, 18, Pal.InkDim);
        y += 50;

        RunStats r = g.Run;
        Center("time " + r.Time.ToString("0.0") + "s", cx, y, 18, Pal.Ink); y += 24;
        Center("seen " + r.Spotted + "     knocked out " + r.Knockouts + "     dead " + r.Kills, cx, y, 18, Pal.Ink); y += 24;
        Center("locks picked " + r.LocksPicked + "     windows broken " + r.WindowsBroken
             + "     lamps smashed " + r.LampsSmashed, cx, y, 18, Pal.Ink); y += 24;
        Center("floor burnt " + g.Fire.TilesBurnt + " tiles", cx, y, 18, Pal.Ink); y += 44;

        Center("R or ENTER to run it again", cx, y, 20, Pal.Warn);
    }

    private static void Center(string text, int cx, int y, int size, Color c)
    {
        int w = Raylib.MeasureText(text, size);
        Raylib.DrawText(text, cx - w / 2, y, size, c);
    }
}
