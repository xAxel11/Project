using System;
using System.Collections.Generic;
using System.Numerics;

namespace Ashgate;

public sealed class NoiseEvent
{
    public Vector2 Pos;
    public float Loudness;   // radius in tiles, before walls eat into it
    public float Age;
    public bool FromPlayer;
    public bool IsShout;
    public object Source;   // never startle yourself
}

/// <summary>
/// Sound is the other half of stealth: every footstep, door and smashed bottle
/// becomes an event that guards can hear through (but attenuated by) geometry.
/// </summary>
public sealed class NoiseSystem
{
    public readonly List<NoiseEvent> New = new List<NoiseEvent>();
    public readonly List<NoiseEvent> Recent = new List<NoiseEvent>();

    public void Emit(Vector2 pos, float loudness, bool fromPlayer, bool shout = false, object source = null)
    {
        if (loudness <= 0.05f) return;
        New.Add(new NoiseEvent
        {
            Pos = pos,
            Loudness = loudness,
            FromPlayer = fromPlayer,
            IsShout = shout,
            Source = source,
        });
    }

    /// <summary>Loudness as heard from <paramref name="ear"/>: 0 means inaudible.</summary>
    public static float Heard(Level lvl, NoiseEvent n, Vector2 ear)
    {
        float dist = Vector2.Distance(n.Pos, ear);
        float reach = n.Loudness;
        if (dist > reach) return 0f;
        int walls = lvl.CountWallsBetween(n.Pos, ear);
        reach -= walls * 3.2f;
        if (dist > reach) return 0f;
        return 1f - (dist / MathF.Max(reach, 0.01f));
    }

    public void EndFrame(float dt)
    {
        for (int i = 0; i < New.Count; i++) Recent.Add(New[i]);
        New.Clear();
        for (int i = Recent.Count - 1; i >= 0; i--)
        {
            Recent[i].Age += dt;
            if (Recent[i].Age > 0.75f) Recent.RemoveAt(i);
        }
    }

    public void Clear()
    {
        New.Clear();
        Recent.Clear();
    }
}
