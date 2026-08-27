using System;
using System.Collections.Generic;
using System.IO;
using System.Numerics;
using Raylib_cs;

namespace Ashgate;

public enum GameMode { Title, Playing, Paused, Won, Lost }

public enum ActKind { None, PickUp, Switch, Panel, Lamp, Door, LockedDoor, Window, Extract }

public struct ActTarget
{
    public ActKind Kind;
    public Prop Prop;
    public int X, Y;
    public string Label;
}

public sealed class RunStats
{
    public float Time;
    public int Spotted;
    public int Kills;
    public int Knockouts;
    public int FiresLit;
    public int LocksPicked;
    public int WindowsBroken;
    public int LampsSmashed;
}

public sealed class LogLine
{
    public string Text;
    public float Age;
    public LogLine(string t) { Text = t; }
}

/// <summary>
/// Owns the world and drives every system in the right order.
/// </summary>
public sealed class Game
{
    public const float TileSize = 32f;
    public const float Reach = 1.35f;

    public Level Map;
    public Player Hero = new Player();
    public readonly List<Guard> Guards = new List<Guard>();
    public readonly List<Projectile> Shots = new List<Projectile>();
    public readonly NoiseSystem Noise = new NoiseSystem();
    public readonly FireSystem Fire = new FireSystem();
    public readonly List<LogLine> Messages = new List<LogLine>();
    public RunStats Run = new RunStats();

    public GameMode Mode = GameMode.Title;
    public bool[] Visible;
    public Camera2D Cam;
    public float Time;
    public float Danger;          // highest guard detection, for the HUD
    public bool AnyAlert;
    public bool Debug;
    public string LevelPath;
    public string LoadError = "";
    public string EndRank = "";
    public string EndBlurb = "";
    public ActTarget Action;
    public Vector2 MouseWorld;

    public Game(string levelPath)
    {
        LevelPath = levelPath;
        Cam.Zoom = 1f;
        Cam.Rotation = 0f;
        LoadLevel();
    }

    // ------------------------------------------------------------ level load

    /// <summary>
    /// Reads the level fresh from disk and starts a run. Doubles as "restart":
    /// doors, fires, broken lamps and looted props all come back as authored.
    /// </summary>
    public bool LoadLevel()
    {
        Level lvl = LevelLoader.LoadFile(LevelPath);
        if (lvl == null)
        {
            LoadError = "Could not load '" + LevelPath + "': " + LevelLoader.LastError;
            return false;
        }
        LoadError = "";
        Map = lvl;
        Visible = new bool[Map.W * Map.H];
        ResetRun();
        return true;
    }

    public void Reset() => LoadLevel();

    private void ResetRun()
    {
        Guards.Clear();
        Shots.Clear();
        Noise.Clear();
        Messages.Clear();
        Run = new RunStats();
        Fire.TilesBurnt = 0;
        Time = 0f;
        EndRank = "";
        EndBlurb = "";

        Hero = new Player();
        Hero.Pos = Map.PlayerStart;

        for (int i = 0; i < Map.GuardSpawns.Count; i++)
        {
            GuardSpawn s = Map.GuardSpawns[i];
            var guard = new Guard();
            guard.Name = s.Name;
            guard.Pos = s.Pos;
            guard.Target = s.Pos;
            guard.LastKnown = s.Pos;
            for (int r = 0; r < s.Route.Count; r++) guard.Route.Add(s.Route[r]);
            Guards.Add(guard);
        }

        Array.Clear(Visible, 0, Visible.Length);
        Array.Clear(Map.Seen, 0, Map.Seen.Length);

        PowerSystem.Update(Map);
        LightSystem.Update(Map, 0f);
        UpdateVisibility();

        Log("Kestrel Mansion. Take the Ledger, leave by any exit.");
    }

    /// <summary>Re-reads the level file so you can edit the map with the game running.</summary>
    public void HotReload()
    {
        if (LoadLevel()) Log("level reloaded from disk");
        else Log("reload failed: " + LevelLoader.LastError);
    }

    public void Log(string message)
    {
        Messages.Add(new LogLine(message));
        while (Messages.Count > 7) Messages.RemoveAt(0);
    }

    // ---------------------------------------------------------------- update

    public void Update(float dt)
    {
        if (dt > 0.05f) dt = 0.05f;   // never let a hitch teleport anyone
        Time += dt;

        for (int i = 0; i < Messages.Count; i++) Messages[i].Age += dt;

        if (Raylib.IsKeyPressed(KeyboardKey.F3)) Debug = !Debug;
        if (Raylib.IsKeyPressed(KeyboardKey.F5))
        {
            if (Map == null) LoadLevel(); else HotReload();
        }
        if (Map == null) return;

        switch (Mode)
        {
            case GameMode.Title:
                if (Raylib.IsKeyPressed(KeyboardKey.Enter) || Raylib.IsKeyPressed(KeyboardKey.Space))
                    Mode = GameMode.Playing;
                UpdateCamera(dt, true);
                break;

            case GameMode.Playing:
                if (Raylib.IsKeyPressed(KeyboardKey.Escape)) { Mode = GameMode.Paused; break; }
                if (Raylib.IsKeyPressed(KeyboardKey.R)) { Reset(); break; }
                UpdatePlaying(dt);
                break;

            case GameMode.Paused:
                if (Raylib.IsKeyPressed(KeyboardKey.Escape)) Mode = GameMode.Playing;
                if (Raylib.IsKeyPressed(KeyboardKey.R)) { Reset(); Mode = GameMode.Playing; }
                break;

            case GameMode.Won:
            case GameMode.Lost:
                if (Raylib.IsKeyPressed(KeyboardKey.R) || Raylib.IsKeyPressed(KeyboardKey.Enter))
                {
                    Reset();
                    Mode = GameMode.Playing;
                }
                break;
        }
    }

    private void UpdatePlaying(float dt)
    {
        Run.Time += dt;

        Vector2 mouseScreen = Raylib.GetMousePosition();
        MouseWorld = Raylib.GetScreenToWorld2D(mouseScreen, Cam) / TileSize;

        Hero.Update(Map, Noise, dt, MouseWorld);

        Action = FindAction();
        HandlePlayerActions();
        UpdateDragging(dt);
        UpdateProjectiles(dt);

        Fire.Update(Map, dt, Noise);
        PowerSystem.Update(Map);
        LightSystem.Update(Map, Time);

        for (int i = 0; i < Guards.Count; i++) Guards[i].Update(this, dt);

        // Everything that made a sound this frame gets heard now.
        for (int n = 0; n < Noise.New.Count; n++)
        {
            NoiseEvent ev = Noise.New[n];
            for (int i = 0; i < Guards.Count; i++) Guards[i].Hear(this, ev);
        }
        Noise.EndFrame(dt);

        PlayerHazards(dt);
        UpdateVisibility();
        UpdateCamera(dt, false);

        Danger = 0f;
        AnyAlert = false;
        for (int i = 0; i < Guards.Count; i++)
        {
            if (Guards[i].Down) continue;
            if (Guards[i].Detect > Danger) Danger = Guards[i].Detect;
            if (Guards[i].State == GuardState.Alert) AnyAlert = true;
        }

        CheckObjectives();
    }

    private void UpdateCamera(float dt, bool snap)
    {
        Vector2 look = Hero.Pos;
        if (Mode == GameMode.Playing)
        {
            Vector2 lead = MouseWorld - Hero.Pos;
            float len = lead.Length();
            if (len > 0.001f) look += Util.Normalize(lead) * MathF.Min(len * 0.35f, 3.5f);
        }

        Vector2 want = look * TileSize;
        Cam.Offset = new Vector2(Raylib.GetScreenWidth() * 0.5f, Raylib.GetScreenHeight() * 0.5f);
        Cam.Zoom = 1f;
        Cam.Target = snap ? want : Vector2.Lerp(Cam.Target, want, Util.Clamp(dt * 7.5f, 0f, 1f));
    }

    // --------------------------------------------------------------- actions

    private ActTarget FindAction()
    {
        var result = new ActTarget();
        result.Kind = ActKind.None;
        if (!Hero.Alive) return result;

        // 1. Whatever the tile in front of you is.
        Vector2 ahead = Hero.Pos + Util.FromAngle(Hero.Facing) * 0.85f;
        int ax = (int)MathF.Floor(ahead.X), ay = (int)MathF.Floor(ahead.Y);
        TileType t = Map.At(ax, ay);

        // 2. The nearest prop you could touch.
        Prop prop = Map.FindProp(Hero.Pos, Reach, p => !(p.Kind == PropKind.Lamp && p.Broken));

        if (prop != null)
        {
            float dProp = Vector2.Distance(prop.Pos, Hero.Pos);
            bool tileIsInteresting = TileDb.IsDoor(t) || t == TileType.Window || t == TileType.Exit;
            if (!tileIsInteresting || dProp < 0.9f)
            {
                result.Prop = prop;
                switch (prop.Kind)
                {
                    case PropKind.Switch:
                        result.Kind = ActKind.Switch;
                        result.Label = prop.On ? "[E] kill the lights" : "[E] restore the lights";
                        break;
                    case PropKind.Panel:
                        result.Kind = ActKind.Panel;
                        result.Label = prop.On ? "[E] cut the mains" : "[E] throw the mains breaker";
                        break;
                    case PropKind.Lamp:
                        result.Kind = ActKind.Lamp;
                        result.Label = "[E] smash the lamp (loud)";
                        break;
                    default:
                        result.Kind = ActKind.PickUp;
                        result.Label = "[E] take the " + prop.Label;
                        break;
                }
                return result;
            }
        }

        result.X = ax; result.Y = ay;
        if (t == TileType.DoorClosed) { result.Kind = ActKind.Door; result.Label = "[E] open the door"; return result; }
        if (t == TileType.DoorOpen) { result.Kind = ActKind.Door; result.Label = "[E] close the door"; return result; }
        if (t == TileType.DoorLocked)
        {
            result.Kind = ActKind.LockedDoor;
            result.Label = HasItem(PropKind.Lockpick) ? "[hold E] pick the lock" : "locked - you need picks";
            return result;
        }
        if (t == TileType.Window) { result.Kind = ActKind.Window; result.Label = "[E] break the window (loud)"; return result; }
        if (t == TileType.Exit)
        {
            result.Kind = ActKind.Extract;
            result.Label = Hero.HasLedger ? "[E] slip away" : "exit - but not without the Ledger";
            return result;
        }

        return result;
    }

    private bool HasItem(PropKind kind)
    {
        for (int i = 0; i < Hero.Inventory.Count; i++)
            if (Hero.Inventory[i].Kind == kind) return true;
        return false;
    }

    private void HandlePlayerActions()
    {
        if (!Hero.Alive) return;

        for (int k = 0; k < 5; k++)
        {
            KeyboardKey key = KeyboardKey.One + k;
            if (Raylib.IsKeyPressed(key) && k < Hero.Inventory.Count) Hero.Slot = k;
        }

        if (Raylib.IsKeyPressed(KeyboardKey.Q) && Hero.Inventory.Count > 0)
            Hero.Slot = (Hero.Slot + 1) % Hero.Inventory.Count;

        if (Raylib.IsMouseButtonPressed(MouseButton.Left)) ThrowHeld();
        if (Raylib.IsKeyPressed(KeyboardKey.F)) TakedownOrGrab();

        bool holdE = Raylib.IsKeyDown(KeyboardKey.E);
        ActTarget act = Action;

        if (act.Kind == ActKind.LockedDoor && holdE && HasItem(PropKind.Lockpick))
        {
            Hero.PickX = act.X; Hero.PickY = act.Y;
            Hero.PickProgress += Raylib.GetFrameTime() / 2.6f;
            if (Util.Chance(0.06f)) Noise.Emit(Hero.Pos, 2.2f, true);
            if (Hero.PickProgress >= 1f)
            {
                Hero.PickProgress = 0f;
                Map.Set(act.X, act.Y, TileType.DoorClosed);
                Run.LocksPicked++;
                Log("Lock picked.");
            }
            return;
        }

        Hero.PickProgress = 0f;
        if (!Raylib.IsKeyPressed(KeyboardKey.E)) return;

        switch (act.Kind)
        {
            case ActKind.PickUp:
                TakeProp(act.Prop);
                break;

            case ActKind.Switch:
                act.Prop.On = !act.Prop.On;
                ToggleWingLights(act.Prop);
                Noise.Emit(Hero.Pos, 1.6f, true);
                Log(act.Prop.On ? "The wing's lamps hum back on." : "The wing goes dark.");
                break;

            case ActKind.Panel:
                act.Prop.On = !act.Prop.On;
                Noise.Emit(Hero.Pos, 3.2f, true);
                Log(act.Prop.On ? "Mains live. Every puddle is a trap now." : "Mains dead.");
                break;

            case ActKind.Lamp:
                act.Prop.Broken = true;
                act.Prop.On = false;
                Run.LampsSmashed++;
                Noise.Emit(Hero.Pos, 8.5f, true);
                Log("Glass. That was heard.");
                break;

            case ActKind.Door:
            {
                TileType t = Map.At(act.X, act.Y);
                Map.Set(act.X, act.Y, t == TileType.DoorOpen ? TileType.DoorClosed : TileType.DoorOpen);
                Noise.Emit(Level.Center(act.X, act.Y), 3.4f, true);
                break;
            }

            case ActKind.Window:
                Map.Set(act.X, act.Y, TileType.BrokenWindow);
                Run.WindowsBroken++;
                Noise.Emit(Level.Center(act.X, act.Y), 11f, true);
                Log("The window goes in with a crash.");
                break;

            case ActKind.Extract:
                if (Hero.HasLedger) Finish(true);
                else Log("Not without the Ledger.");
                break;
        }
    }

    private void TakeProp(Prop prop)
    {
        if (prop.Kind == PropKind.Ledger)
        {
            prop.Taken = true;
            Hero.HasLedger = true;
            Log("You pocket the Kestrel Ledger. Now get out.");
            return;
        }

        if (Hero.Inventory.Count >= 5) { Log("Your hands are full."); return; }
        prop.Carried = true;
        Hero.Inventory.Add(prop);
        Hero.Slot = Hero.Inventory.Count - 1;
        Log("Picked up " + prop.Label + ".");
    }

    private void ToggleWingLights(Prop sw)
    {
        for (int i = 0; i < Map.Props.Count; i++)
        {
            Prop p = Map.Props[i];
            if (p.Kind != PropKind.Lamp || p.Broken) continue;
            if (Vector2.Distance(p.Pos, sw.Pos) > 11f) continue;
            p.On = sw.On;
        }
    }

    private void ThrowHeld()
    {
        Prop held = Hero.Held;
        if (held == null) return;
        if (held.Kind == PropKind.Ledger) { Log("You are not throwing the Ledger."); return; }

        Hero.Inventory.RemoveAt(Hero.Slot);
        if (Hero.Slot >= Hero.Inventory.Count) Hero.Slot = Math.Max(0, Hero.Inventory.Count - 1);

        Vector2 target = MouseWorld;
        float maxRange = 9f;
        Vector2 delta = target - Hero.Pos;
        if (delta.Length() > maxRange) target = Hero.Pos + Util.Normalize(delta) * maxRange;

        // stays flagged as carried so the world renderer ignores it mid-flight
        Shots.Add(new Projectile(held, Hero.Pos, target));
    }

    private void UpdateProjectiles(float dt)
    {
        for (int i = Shots.Count - 1; i >= 0; i--)
        {
            Projectile s = Shots[i];
            s.Update(dt);
            if (!s.Landed) continue;

            Vector2 at = s.To;
            switch (s.Payload.Kind)
            {
                case PropKind.Bottle:
                    Noise.Emit(at, 13f, true);
                    Log("The bottle bursts somewhere across the room.");
                    s.Payload.Taken = true;
                    break;

                case PropKind.OilFlask:
                    FireSystem.SpillOil(Map, at);
                    Noise.Emit(at, 4f, true);
                    Log("Oil spreads across the floor.");
                    s.Payload.Taken = true;
                    break;

                case PropKind.Candle:
                    s.Payload.Pos = at;
                    s.Payload.On = true;
                    s.Payload.Carried = false;
                    Noise.Emit(at, 2.5f, true);
                    if (Fire.IgniteAt(Map, at, Noise))
                    {
                        Run.FiresLit++;
                        Log("The candle catches. Fire.");
                    }
                    break;

                default:
                    s.Payload.Pos = at;
                    s.Payload.Carried = false;
                    break;
            }
            Shots.RemoveAt(i);
        }
    }

    private void TakedownOrGrab()
    {
        if (Hero.Dragging != null)
        {
            Log("You set the body down.");
            Hero.Dragging = null;
            return;
        }

        Guard best = null;
        float bestD = 1.35f;
        for (int i = 0; i < Guards.Count; i++)
        {
            float d = Vector2.Distance(Guards[i].Pos, Hero.Pos);
            if (d < bestD) { bestD = d; best = Guards[i]; }
        }
        if (best == null) return;

        if (best.Down)
        {
            Hero.Dragging = best;
            Log("You take hold of " + best.Name + ".");
            return;
        }

        Vector2 toPlayer = Hero.Pos - best.Pos;
        float behind = MathF.Abs(Util.AngleDiff(Util.AngleOf(toPlayer), best.Facing));
        bool fromBehind = behind > 1.5f;
        bool helpless = best.Stun > 0f;

        if (!fromBehind && !helpless)
        {
            Log("They are facing you - get behind them.");
            return;
        }

        best.KnockOut(this);
        Noise.Emit(Hero.Pos, 3.5f, true);
    }

    private void UpdateDragging(float dt)
    {
        Guard body = Hero.Dragging;
        if (body == null) return;
        if (!body.Down) { Hero.Dragging = null; return; }

        Vector2 want = Hero.Pos - Util.FromAngle(Hero.Facing) * 0.75f;
        body.Pos = Vector2.Lerp(body.Pos, want, Util.Clamp(dt * 9f, 0f, 1f));
        if (Map.Blocked(body.Pos, 0.2f, true, false)) body.Pos = Hero.Pos;
    }

    private void PlayerHazards(float dt)
    {
        int x = (int)MathF.Floor(Hero.Pos.X), y = (int)MathF.Floor(Hero.Pos.Y);
        if (!Map.In(x, y)) return;
        int i = Map.Idx(x, y);

        if (Map.Burning[i])
        {
            Hero.Hurt(30f * dt);
            if (Util.Chance(2.5f * dt)) Log("You are burning!");
        }

        if (Map.Live[i])
        {
            // Deliberately no stun for the player: the current is lethal in
            // about a second, but getting out is always your own decision.
            Hero.Hurt(80f * dt);
            if (Util.Chance(3f * dt)) Log("The water is live - get out!");
        }

        if (!Hero.Alive && Mode == GameMode.Playing) Finish(false);
    }

    private void CheckObjectives()
    {
        if (!Hero.HasLedger) return;
        if (Map.AtPos(Hero.Pos) != TileType.Exit) return;
        Finish(true);
    }

    private void Finish(bool won)
    {
        Mode = won ? GameMode.Won : GameMode.Lost;
        EndRank = RankRun(won);
        EndBlurb = BlurbFor(EndRank, won);
    }

    private string RankRun(bool won)
    {
        if (!won) return "CAUGHT";
        if (Run.Spotted == 0 && Run.Kills == 0 && Run.Knockouts == 0) return "GHOST";
        if (Run.Kills >= 2) return "BUTCHER";
        if (Fire.TilesBurnt >= 10) return "ARSONIST";
        if (Run.Spotted == 0) return "SHADOW";
        if (Run.Kills == 0) return "PROWLER";
        return "OPPORTUNIST";
    }

    private string BlurbFor(string rank, bool won)
    {
        switch (rank)
        {
            case "GHOST": return "Nobody saw you. Nobody will ever be sure you were there.";
            case "SHADOW": return "Bodies in the dark, and not one raised voice.";
            case "PROWLER": return "They know someone came through. They just never caught you.";
            case "ARSONIST": return "The Kestrel house is still burning behind you.";
            case "BUTCHER": return "You left a mess. The Ledger is worth less than the noise.";
            case "OPPORTUNIST": return "Improvised, messy, effective.";
            default: return "The house closes over you.";
        }
    }

    // ------------------------------------------------------------ visibility

    public void UpdateVisibility()
    {
        Array.Clear(Visible, 0, Visible.Length);

        int px = (int)MathF.Floor(Hero.Pos.X), py = (int)MathF.Floor(Hero.Pos.Y);
        float range = Hero.InVent(Map) ? 6.5f : 19f;
        int r = (int)MathF.Ceiling(range);

        for (int y = py - r; y <= py + r; y++)
        {
            for (int x = px - r; x <= px + r; x++)
            {
                if (!Map.In(x, y)) continue;
                float d = Vector2.Distance(Level.Center(x, y), Hero.Pos);
                if (d > range) continue;
                if (!Map.HasLos(px, py, x, y)) continue;
                int i = Map.Idx(x, y);
                Visible[i] = true;
                Map.Seen[i] = true;
            }
        }
    }

    public bool IsVisible(Vector2 p)
    {
        int x = (int)MathF.Floor(p.X), y = (int)MathF.Floor(p.Y);
        return Map.In(x, y) && Visible[Map.Idx(x, y)];
    }

    // -------------------------------------------------------------- callbacks

    public void OnSpotted(Guard g)
    {
        Run.Spotted++;
        Log(g.Name + " has spotted you!");
    }

    public void OnGuardKilled(Guard g)
    {
        Run.Kills++;
        Log(g.Name + " is dead.");
    }

    public void OnGuardKnockedOut(Guard g)
    {
        Run.Knockouts++;
        Log(g.Name + " drops in a heap.");
    }
}
