using System;
using System.Collections.Generic;
using System.Numerics;

namespace Ashgate;

public enum GuardState { Patrol, Investigate, Search, Alert, Panic, Down }

/// <summary>
/// A Kestrel house guard. Sight is a cone that shrinks in the dark, hearing is
/// a radius that walls eat into, and memory is a single point on the floor
/// where they last had a reason to be worried.
/// </summary>
public sealed class Guard
{
    public const float FovHalf = 0.85f;        // ~97 degree cone
    public const float FovHalfAlert = 1.15f;
    public const float BaseRange = 10.5f;

    public string Name = "Guard";
    public Vector2 Pos;
    public Vector2 Vel;
    public float Facing;
    public float Radius = 0.32f;

    public GuardState State = GuardState.Patrol;
    public float Hp = 100f;
    public bool Down;
    public bool Dead;

    public float Detect;        // 0..1 - fills while you are in view
    public float Alertness;     // slow-decaying jumpiness after any incident
    public float Stun;

    public Vector2 LastKnown;
    public Vector2 Target;
    public readonly List<Vector2> Route = new List<Vector2>();
    public int RouteIdx;

    public List<Vector2> Path;
    public int PathIdx;
    public float Repath;

    public float Wait;
    public float ScanBase, ScanTimer;
    public float AttackCd, ShoutCd, LostTimer, SearchTimer, PanicTimer, BodyCheck;
    public bool SeesPlayer;
    public float SeeQuality;

    public float ViewRange(Level lvl, float targetLight)
    {
        float lit = 0.30f + 0.70f * Util.Clamp(targetLight, 0f, 1f);
        return BaseRange * lit * (1f + 0.22f * Alertness);
    }

    public float FieldOfView => State == GuardState.Alert || State == GuardState.Search
        ? FovHalfAlert : FovHalf;

    public float Speed
    {
        get
        {
            switch (State)
            {
                case GuardState.Alert: return 4.5f;
                case GuardState.Panic: return 5.2f;
                case GuardState.Search: return 3.2f;
                case GuardState.Investigate: return 3.0f;
                default: return 2.15f;
            }
        }
    }

    // ---------------------------------------------------------------- update

    public void Update(Game g, float dt)
    {
        if (Down) return;

        AttackCd -= dt;
        ShoutCd -= dt;
        BodyCheck -= dt;
        Alertness = MathF.Max(0f, Alertness - dt * 0.04f);

        Hazards(g, dt);
        if (Down) return;

        if (Stun > 0f)
        {
            Stun -= dt;
            return;
        }

        Sense(g, dt);
        Think(g, dt);
        Move(g, dt);
    }

    // ---------------------------------------------------------------- senses

    private void Sense(Game g, float dt)
    {
        Player hero = g.Hero;
        SeesPlayer = false;
        SeeQuality = 0f;

        if (hero.Alive && CanSeePlayer(g, out SeeQuality))
        {
            SeesPlayer = true;
            LastKnown = hero.Pos;
            LostTimer = 0f;
            Detect += SeeQuality * 1.55f * dt;
        }
        else
        {
            LostTimer += dt;
            Detect -= 0.55f * dt;
        }
        Detect = Util.Clamp(Detect, 0f, 1.25f);

        if (BodyCheck <= 0f)
        {
            BodyCheck = 0.4f;
            for (int i = 0; i < g.Guards.Count; i++)
            {
                Guard other = g.Guards[i];
                if (other == this || !other.Down) continue;
                float d = Vector2.Distance(other.Pos, Pos);
                if (d > 7.5f) continue;
                if (!g.Map.HasLos(Pos, other.Pos)) continue;
                if (g.Map.LightAt(other.Pos) < 0.12f && d > 2.5f) continue;
                if (!InCone(other.Pos, d)) continue;

                Alertness = 1f;
                Detect = MathF.Max(Detect, 0.8f);
                LastKnown = other.Pos;
                Shout(g, other.Dead ? "found a body" : "found someone down");
                EnterSearch(g, other.Pos, 14f);
                break;
            }
        }

        if (State != GuardState.Panic && g.Fire.AnyFireNear(g.Map, Pos, 3.2f))
        {
            State = GuardState.Panic;
            PanicTimer = 5f;
            Alertness = 1f;
            Shout(g, "FIRE!");
        }
    }

    private bool InCone(Vector2 target, float dist)
    {
        Vector2 to = target - Pos;
        if (dist < 0.6f) return true;
        float ang = Util.AngleOf(to);
        return MathF.Abs(Util.AngleDiff(ang, Facing)) <= FieldOfView;
    }

    private bool CanSeePlayer(Game g, out float quality)
    {
        quality = 0f;
        Player hero = g.Hero;
        Level lvl = g.Map;

        if (hero.InVent(lvl)) return false;

        float dist = Vector2.Distance(hero.Pos, Pos);
        float light = lvl.LightAt(hero.Pos);
        float range = ViewRange(lvl, light);
        if (dist > range) return false;
        if (!InCone(hero.Pos, dist)) return false;
        if (!lvl.HasLos(Pos, hero.Pos)) return false;

        float q = 1f - (dist / range);
        q *= hero.StanceVisibility(hero.Posture);
        q *= 0.35f + 0.65f * light;
        if (hero.BehindCover(lvl) && dist > 1.6f) q *= 0.35f;
        if (hero.Dragging != null) q *= 1.3f;

        quality = Util.Clamp(q, 0f, 1.6f);
        return quality > 0.02f;
    }

    public void Hear(Game g, NoiseEvent n)
    {
        if (Down || ReferenceEquals(n.Source, this)) return;

        float strength = NoiseSystem.Heard(g.Map, n, Pos);
        if (strength <= 0.07f) return;

        if (n.IsShout)
        {
            Alertness = 1f;
            if (State == GuardState.Patrol || State == GuardState.Investigate)
                EnterSearch(g, n.Pos, 12f);
            else if (State == GuardState.Search)
                Retarget(g, n.Pos);
            return;
        }

        Alertness = MathF.Min(1f, Alertness + strength * 0.4f);

        if (State == GuardState.Patrol)
        {
            State = GuardState.Investigate;
            Wait = 2.6f;
            LastKnown = n.Pos;
            Retarget(g, n.Pos);
        }
        else if (State == GuardState.Investigate || State == GuardState.Search)
        {
            LastKnown = n.Pos;
            Retarget(g, n.Pos);
        }
    }

    // ----------------------------------------------------------------- brain

    private void Think(Game g, float dt)
    {
        switch (State)
        {
            case GuardState.Patrol:
                if (Detect >= 1f) { EnterAlert(g); break; }
                if (Detect > 0.4f)
                {
                    State = GuardState.Investigate;
                    Wait = 2.4f;
                    Retarget(g, LastKnown);
                    break;
                }
                PatrolTick(g, dt);
                break;

            case GuardState.Investigate:
                if (Detect >= 1f) { EnterAlert(g); break; }
                if (Arrived(1.0f))
                {
                    Wait -= dt;
                    ScanLook(dt, 1.5f);
                    if (Wait <= 0f) State = GuardState.Patrol;
                }
                break;

            case GuardState.Alert:
                if (SeesPlayer)
                {
                    LostTimer = 0f;
                    if (Vector2.Distance(Target, g.Hero.Pos) > 0.6f) Retarget(g, g.Hero.Pos);
                    TryAttack(g);
                }
                else if (LostTimer > 3.5f)
                {
                    EnterSearch(g, LastKnown, 13f);
                }
                else if (Arrived(0.9f) && Repath <= 0f)
                {
                    Retarget(g, LastKnown);
                }
                break;

            case GuardState.Search:
                SearchTimer -= dt;
                if (Detect >= 0.85f) { EnterAlert(g); break; }
                if (SearchTimer <= 0f)
                {
                    State = GuardState.Patrol;
                    ResumeNearestWaypoint(g);
                    break;
                }
                if (Arrived(0.9f))
                {
                    ScanLook(dt, 2.2f);
                    Wait -= dt;
                    if (Wait <= 0f)
                    {
                        Wait = 1.4f;
                        Vector2 spot = LastKnown + new Vector2(Util.RandRange(-5f, 5f), Util.RandRange(-5f, 5f));
                        Retarget(g, spot);
                    }
                }
                break;

            case GuardState.Panic:
                PanicTimer -= dt;
                if (PanicTimer <= 0f && !g.Fire.AnyFireNear(g.Map, Pos, 3.5f))
                {
                    EnterSearch(g, Pos, 8f);
                    break;
                }
                if ((Arrived(1.0f) || Path == null) && Repath <= 0f)
                {
                    Vector2 away = Pos + Util.FromAngle(Util.RandRange(0f, Util.Tau)) * 7f;
                    Retarget(g, away);
                    if (ShoutCd <= 0f) Shout(g, "fire in the house!");
                }
                break;
        }
    }

    private void PatrolTick(Game g, float dt)
    {
        if (Route.Count == 0) { ScanLook(dt, 0.7f); return; }

        if (Path == null || PathIdx >= (Path != null ? Path.Count : 0))
        {
            if (Arrived(0.9f))
            {
                Wait -= dt;
                ScanLook(dt, 0.9f);
                if (Wait <= 0f)
                {
                    RouteIdx = (RouteIdx + 1) % Route.Count;
                    Wait = Util.RandRange(1.2f, 2.6f);
                    Retarget(g, Route[RouteIdx]);
                }
            }
            else if (Repath <= 0f)
            {
                Retarget(g, Route[RouteIdx]);
            }
        }
    }

    private void EnterAlert(Game g)
    {
        bool wasQuiet = State != GuardState.Alert;
        State = GuardState.Alert;
        Alertness = 1f;
        Detect = 1.2f;
        LastKnown = g.Hero.Pos;
        Retarget(g, g.Hero.Pos);
        if (wasQuiet)
        {
            g.OnSpotted(this);
            Shout(g, "intruder!");
        }
    }

    private void EnterSearch(Game g, Vector2 around, float duration)
    {
        State = GuardState.Search;
        SearchTimer = duration;
        LastKnown = around;
        Wait = 1.2f;
        Retarget(g, around);
    }

    private void ResumeNearestWaypoint(Game g)
    {
        if (Route.Count == 0) return;
        int best = 0;
        float bestD = float.MaxValue;
        for (int i = 0; i < Route.Count; i++)
        {
            float d = Vector2.DistanceSquared(Route[i], Pos);
            if (d < bestD) { bestD = d; best = i; }
        }
        RouteIdx = best;
        Retarget(g, Route[best]);
    }

    public void Shout(Game g, string what)
    {
        if (ShoutCd > 0f) return;
        ShoutCd = 3.5f;
        g.Noise.Emit(Pos, 19f, false, true, this);
        g.Log(Name + ": " + what);
    }

    private void TryAttack(Game g)
    {
        float d = Vector2.Distance(g.Hero.Pos, Pos);
        if (d > 1.15f || AttackCd > 0f) return;
        if (!g.Map.HasLos(Pos, g.Hero.Pos)) return;

        AttackCd = 1.15f;
        g.Hero.Hurt(34f);
        g.Noise.Emit(Pos, 7f, false, false, this);
        g.Log(Name + " lands a blow.");
    }

    // -------------------------------------------------------------- movement

    private bool Arrived(float tolerance) => Vector2.Distance(Pos, Target) <= tolerance;

    public void Retarget(Game g, Vector2 target)
    {
        Target = target;
        Repath = 0.7f;
        Path = Pathfinder.Find(g.Map, Pos, target);
        PathIdx = 0;
    }

    private void Move(Game g, float dt)
    {
        Repath -= dt;
        if (Repath <= 0f)
        {
            Repath = 0.7f;
            if (State == GuardState.Alert && SeesPlayer) Path = Pathfinder.Find(g.Map, Pos, g.Hero.Pos);
        }

        if (Path == null || PathIdx >= Path.Count)
        {
            Vel = Vector2.Zero;
            return;
        }

        Vector2 node = Path[PathIdx];
        Vector2 to = node - Pos;
        if (to.Length() < 0.28f)
        {
            PathIdx++;
            return;
        }

        Vector2 dir = Util.Normalize(to);
        OpenDoorsAhead(g, node);

        float speed = Speed * TileDb.Info(g.Map.AtPos(Pos)).SpeedMul;
        Vector2 delta = dir * speed * dt;

        Vector2 tryX = new Vector2(Pos.X + delta.X, Pos.Y);
        if (!g.Map.Blocked(tryX, Radius, false, true)) Pos = tryX;
        Vector2 tryY = new Vector2(Pos.X, Pos.Y + delta.Y);
        if (!g.Map.Blocked(tryY, Radius, false, true)) Pos = tryY;

        Vel = dir * speed;
        Facing = Util.TurnToward(Facing, Util.AngleOf(dir), dt * 7f);
        ScanBase = Facing;
        ScanTimer = 0f;

        StepNoise(g, speed, dt);
    }

    private float _stepDist;

    private void StepNoise(Game g, float speed, float dt)
    {
        _stepDist += speed * dt;
        if (_stepDist < 1.0f) return;
        _stepDist = 0f;
        float loud = (State == GuardState.Alert ? 6.5f : 3.5f)
                   * TileDb.Info(g.Map.AtPos(Pos)).NoiseMul;
        g.Noise.Emit(Pos, loud, false, false, this);
    }

    private void OpenDoorsAhead(Game g, Vector2 node)
    {
        int nx = (int)MathF.Floor(node.X), ny = (int)MathF.Floor(node.Y);
        if (g.Map.At(nx, ny) != TileType.DoorClosed) return;
        if (Vector2.Distance(Level.Center(nx, ny), Pos) > 1.3f) return;

        g.Map.Set(nx, ny, TileType.DoorOpen);
        g.Noise.Emit(Level.Center(nx, ny), 4.5f, false, false, this);
    }

    private void ScanLook(float dt, float sweep)
    {
        ScanTimer += dt;
        Facing = ScanBase + MathF.Sin(ScanTimer * 1.3f) * sweep;
    }

    // --------------------------------------------------------------- hazards

    private void Hazards(Game g, float dt)
    {
        int x = (int)MathF.Floor(Pos.X), y = (int)MathF.Floor(Pos.Y);
        if (!g.Map.In(x, y)) return;
        int i = g.Map.Idx(x, y);

        if (g.Map.Burning[i])
        {
            Hp -= 32f * dt;
            if (State != GuardState.Panic && Hp > 0f)
            {
                State = GuardState.Panic;
                PanicTimer = 5f;
            }
        }

        if (g.Map.Live[i])
        {
            Hp -= 75f * dt;
            Stun = MathF.Max(Stun, 0.35f);
        }

        if (Hp <= 0f && !Down)
        {
            Down = true;
            Dead = true;
            g.OnGuardKilled(this);
        }
    }

    public void KnockOut(Game g)
    {
        Down = true;
        Dead = false;
        Hp = 1f;
        Vel = Vector2.Zero;
        g.OnGuardKnockedOut(this);
    }
}
