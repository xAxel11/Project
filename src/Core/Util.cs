using System;
using System.Numerics;
using Raylib_cs;

namespace Ashgate;

/// <summary>Small math / colour helpers shared by every system.</summary>
public static class Util
{
    public static readonly Random Rng = new Random();

    public const float Tau = MathF.PI * 2f;

    public static float Clamp(float v, float lo, float hi) => v < lo ? lo : (v > hi ? hi : v);
    public static int ClampI(int v, int lo, int hi) => v < lo ? lo : (v > hi ? hi : v);
    public static float Lerp(float a, float b, float t) => a + (b - a) * t;
    public static float Rand01() => (float)Rng.NextDouble();
    public static float RandRange(float a, float b) => a + (b - a) * Rand01();
    public static bool Chance(float p) => Rand01() < p;

    public static Vector2 FromAngle(float rad) => new Vector2(MathF.Cos(rad), MathF.Sin(rad));
    public static float AngleOf(Vector2 v) => MathF.Atan2(v.Y, v.X);

    /// <summary>Shortest signed difference a - b, wrapped to [-pi, pi].</summary>
    public static float AngleDiff(float a, float b)
    {
        float d = (a - b) % Tau;
        if (d > MathF.PI) d -= Tau;
        if (d < -MathF.PI) d += Tau;
        return d;
    }

    public static float TurnToward(float current, float target, float maxStep)
    {
        float d = AngleDiff(target, current);
        if (MathF.Abs(d) <= maxStep) return target;
        return current + MathF.Sign(d) * maxStep;
    }

    public static Vector2 Normalize(Vector2 v)
    {
        float len = v.Length();
        return len > 0.00001f ? v / len : Vector2.Zero;
    }

    public static Color Rgb(int r, int g, int b) => new Color(r, g, b, 255);
    public static Color Rgba(int r, int g, int b, int a) => new Color(r, g, b, a);

    /// <summary>Multiplies the RGB channels, keeping alpha. Used for light / fog shading.</summary>
    public static Color Shade(Color c, float f)
    {
        f = Clamp(f, 0f, 4f);
        int r = ClampI((int)(c.R * f), 0, 255);
        int g = ClampI((int)(c.G * f), 0, 255);
        int b = ClampI((int)(c.B * f), 0, 255);
        return new Color(r, g, b, (int)c.A);
    }

    public static Color WithAlpha(Color c, float a)
        => new Color((int)c.R, (int)c.G, (int)c.B, ClampI((int)(a * 255f), 0, 255));

    public static Color Mix(Color a, Color b, float t)
    {
        t = Clamp(t, 0f, 1f);
        return new Color(
            (int)Lerp(a.R, b.R, t),
            (int)Lerp(a.G, b.G, t),
            (int)Lerp(a.B, b.B, t),
            (int)Lerp(a.A, b.A, t));
    }
}

/// <summary>The whole game's colour vocabulary, in one place.</summary>
public static class Pal
{
    public static readonly Color Night      = Util.Rgb(8, 9, 14);
    public static readonly Color Stone      = Util.Rgb(74, 76, 86);
    public static readonly Color StoneDark  = Util.Rgb(52, 54, 63);
    public static readonly Color Wall       = Util.Rgb(38, 39, 48);
    public static readonly Color WallEdge   = Util.Rgb(58, 60, 72);
    public static readonly Color Wood       = Util.Rgb(112, 78, 46);
    public static readonly Color Carpet     = Util.Rgb(96, 40, 48);
    public static readonly Color Grass      = Util.Rgb(38, 62, 42);
    public static readonly Color Gravel     = Util.Rgb(66, 64, 58);
    public static readonly Color Water      = Util.Rgb(34, 68, 104);
    public static readonly Color Oil        = Util.Rgb(26, 24, 30);
    public static readonly Color Curtain    = Util.Rgb(88, 46, 96);
    public static readonly Color Desk       = Util.Rgb(94, 64, 40);
    public static readonly Color Glass      = Util.Rgb(120, 160, 180);
    public static readonly Color Door       = Util.Rgb(128, 92, 56);
    public static readonly Color DoorLocked = Util.Rgb(150, 116, 60);
    public static readonly Color Vent       = Util.Rgb(58, 62, 70);
    public static readonly Color Ash        = Util.Rgb(40, 38, 38);
    public static readonly Color Exit       = Util.Rgb(60, 150, 110);

    public static readonly Color Player     = Util.Rgb(196, 214, 226);
    public static readonly Color PlayerDark = Util.Rgb(120, 138, 152);
    public static readonly Color Guard      = Util.Rgb(198, 92, 72);
    public static readonly Color GuardDown  = Util.Rgb(96, 62, 60);
    public static readonly Color Fire       = Util.Rgb(240, 148, 44);
    public static readonly Color Spark      = Util.Rgb(120, 200, 255);
    public static readonly Color Loot       = Util.Rgb(226, 190, 84);
    public static readonly Color Lamp       = Util.Rgb(240, 216, 150);

    public static readonly Color Ink        = Util.Rgb(232, 236, 244);
    public static readonly Color InkDim     = Util.Rgb(146, 152, 166);
    public static readonly Color Warn       = Util.Rgb(232, 186, 72);
    public static readonly Color Danger     = Util.Rgb(226, 78, 62);
    public static readonly Color Good       = Util.Rgb(110, 196, 140);
    public static readonly Color Panel      = Util.Rgba(10, 11, 16, 215);
}
