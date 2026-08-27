using System;
using System.Collections.Generic;
using System.Numerics;
using Raylib_cs;

namespace Ashgate;

public enum Stance { Crouch, Walk, Run }

public sealed class Player
{
    public Vector2 Pos;
    public Vector2 Vel;
    public float Facing;
    public float Radius = 0.30f;
    public Stance Posture = Stance.Walk;

    public float Hp = 100f;
    public float Stun;
    public bool HasLedger;

    public readonly List<Prop> Inventory = new List<Prop>();
    public int Slot;

    public Guard Dragging;
    public float PickProgress;
    public int PickX = -1, PickY = -1;

    public float StepDistance;
    public float LastNoise;      // for the HUD noise meter
    public float NoiseDecay;

    public bool Alive => Hp > 0f;

    public float SpeedFor(Stance s)
    {
        switch (s)
        {
            case Stance.Crouch: return 1.95f;
            case Stance.Run: return 5.3f;
            default: return 3.15f;
        }
    }

    public float StepLoudness(Stance s)
    {
        switch (s)
        {
            case Stance.Crouch: return 1.5f;
            case Stance.Run: return 9.0f;
            default: return 4.6f;
        }
    }

    /// <summary>How hard it is to notice you at all, before light and range.</summary>
    public float StanceVisibility(Stance s)
    {
        switch (s)
        {
            case Stance.Crouch: return 0.55f;
            case Stance.Run: return 1.55f;
            default: return 1f;
        }
    }

    public Prop Held => (Slot >= 0 && Slot < Inventory.Count) ? Inventory[Slot] : null;

    public void Update(Level lvl, NoiseSystem noise, float dt, Vector2 aimWorld)
    {
        NoiseDecay = MathF.Max(0f, NoiseDecay - dt * 2.2f);
        LastNoise = MathF.Max(LastNoise * 0.94f, NoiseDecay);

        if (Stun > 0f) { Stun -= dt; Vel = Vector2.Zero; return; }

        bool crouch = Raylib.IsKeyDown(KeyboardKey.LeftControl) || Raylib.IsKeyDown(KeyboardKey.C);
        bool run = Raylib.IsKeyDown(KeyboardKey.LeftShift);
        Posture = crouch ? Stance.Crouch : (run ? Stance.Run : Stance.Walk);
        if (Dragging != null && Posture == Stance.Run) Posture = Stance.Walk;

        Vector2 dir = Vector2.Zero;
        if (Raylib.IsKeyDown(KeyboardKey.W) || Raylib.IsKeyDown(KeyboardKey.Up)) dir.Y -= 1f;
        if (Raylib.IsKeyDown(KeyboardKey.S) || Raylib.IsKeyDown(KeyboardKey.Down)) dir.Y += 1f;
        if (Raylib.IsKeyDown(KeyboardKey.A) || Raylib.IsKeyDown(KeyboardKey.Left)) dir.X -= 1f;
        if (Raylib.IsKeyDown(KeyboardKey.D) || Raylib.IsKeyDown(KeyboardKey.Right)) dir.X += 1f;
        dir = Util.Normalize(dir);

        Vector2 aimDir = aimWorld - Pos;
        if (aimDir.LengthSquared() > 0.01f) Facing = Util.AngleOf(aimDir);

        TileType under = lvl.AtPos(Pos);
        TileInfo info = TileDb.Info(under);
        float speed = SpeedFor(Posture) * info.SpeedMul;
        if (Dragging != null) speed *= 0.5f;
        if (PickProgress > 0f) speed = 0f;

        Vel = dir * speed;
        MoveWithSlide(lvl, Vel * dt);

        if (dir.LengthSquared() > 0.01f)
        {
            StepDistance += speed * dt;
            float stride = Posture == Stance.Crouch ? 1.15f : 0.85f;
            if (StepDistance >= stride)
            {
                StepDistance = 0f;
                float loud = StepLoudness(Posture) * info.NoiseMul;
                if (Dragging != null) loud *= 1.35f;
                if (loud > 0.2f)
                {
                    noise.Emit(Pos, loud, true);
                    NoiseDecay = MathF.Max(NoiseDecay, loud / 9f);
                    LastNoise = MathF.Max(LastNoise, loud / 9f);
                }
            }
        }
        else
        {
            StepDistance = MathF.Min(StepDistance, 0.5f);
        }
    }

    private void MoveWithSlide(Level lvl, Vector2 delta)
    {
        bool crouch = Posture == Stance.Crouch;

        Vector2 tryX = new Vector2(Pos.X + delta.X, Pos.Y);
        if (!lvl.Blocked(tryX, Radius, crouch, false)) Pos = tryX;

        Vector2 tryY = new Vector2(Pos.X, Pos.Y + delta.Y);
        if (!lvl.Blocked(tryY, Radius, crouch, false)) Pos = tryY;
    }

    public void Hurt(float amount)
    {
        Hp = MathF.Max(0f, Hp - amount);
    }

    public bool InVent(Level lvl) => lvl.AtPos(Pos) == TileType.Vent;

    /// <summary>Crouching next to furniture means a guard's eyes slide right over you.</summary>
    public bool BehindCover(Level lvl)
    {
        if (Posture != Stance.Crouch) return false;
        int px = (int)MathF.Floor(Pos.X), py = (int)MathF.Floor(Pos.Y);
        for (int y = py - 1; y <= py + 1; y++)
            for (int x = px - 1; x <= px + 1; x++)
                if (lvl.At(x, y) == TileType.Desk) return true;
        return false;
    }
}
