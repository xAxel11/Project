using System;
using System.Numerics;

namespace Ashgate;

/// <summary>A thrown object in flight. Lands, then does something interesting.</summary>
public sealed class Projectile
{
    public Prop Payload;
    public Vector2 From;
    public Vector2 To;
    public float T;        // 0..1 along the flight
    public float Duration;
    public bool Landed;

    public Vector2 Pos => Vector2.Lerp(From, To, Util.Clamp(T, 0f, 1f));

    /// <summary>Cosmetic arc height, in tiles, for the shadow-and-height fake.</summary>
    public float Height => MathF.Sin(Util.Clamp(T, 0f, 1f) * MathF.PI) * 0.55f;

    public Projectile(Prop payload, Vector2 from, Vector2 to)
    {
        Payload = payload;
        From = from;
        To = to;
        Duration = MathF.Max(0.18f, Vector2.Distance(from, to) / 16f);
    }

    public void Update(float dt)
    {
        T += dt / Duration;
        if (T >= 1f) { T = 1f; Landed = true; }
    }
}
