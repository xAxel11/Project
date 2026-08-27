using System;
using Raylib_cs;

namespace Ashgate;

public enum TileType : byte
{
    Void = 0,
    Wall,
    Floor,        // stone / tile: ordinary footstep noise
    Carpet,       // silent
    Wood,         // creaks, and burns
    Grass,        // quiet outdoors
    Gravel,       // loud outdoors
    Water,        // slows you, splashes, conducts current
    Oil,          // slippery-quiet, extremely flammable
    Curtain,      // blocks sight, walk-through, burns
    Desk,         // blocks movement, gives crouching cover
    Window,       // blocks movement, see-through, breakable
    BrokenWindow, // walk-through, noisy underfoot
    DoorClosed,
    DoorOpen,
    DoorLocked,
    Vent,         // crawl-only: guards never fit
    Ash,          // what wood and curtains leave behind
    Exit,         // extraction point
}

public readonly struct TileInfo
{
    public readonly bool Solid;        // blocks walking (for everyone)
    public readonly bool BlocksSight;
    public readonly bool Flammable;
    public readonly float Fuel;        // seconds of burn time
    public readonly float NoiseMul;    // footstep loudness multiplier
    public readonly float SpeedMul;
    public readonly bool CrawlOnly;    // player must crouch; guards can't follow
    public readonly bool GuardBlocked; // impassable for guards specifically
    public readonly Color Colour;

    public TileInfo(bool solid, bool blocksSight, bool flammable, float fuel,
                    float noiseMul, float speedMul, bool crawlOnly, bool guardBlocked, Color colour)
    {
        Solid = solid; BlocksSight = blocksSight; Flammable = flammable; Fuel = fuel;
        NoiseMul = noiseMul; SpeedMul = speedMul; CrawlOnly = crawlOnly;
        GuardBlocked = guardBlocked; Colour = colour;
    }
}

public static class TileDb
{
    private static readonly TileInfo[] Table;

    static Tiles()
    {
        Table = new TileInfo[32];
        for (int i = 0; i < Table.Length; i++)
            Table[i] = new TileInfo(true, true, false, 0f, 1f, 1f, false, true, Pal.Wall);

        //                             solid  sight  flam  fuel noise speed crawl gBlock colour
        Set(TileType.Void,   new TileInfo(true,  true,  false, 0f,  1f,  1f,  false, true,  Pal.Night));
        Set(TileType.Wall,   new TileInfo(true,  true,  false, 0f,  1f,  1f,  false, true,  Pal.Wall));
        Set(TileType.Floor,  new TileInfo(false, false, false, 0f,  1f,  1f,  false, false, Pal.Stone));
        Set(TileType.Carpet, new TileInfo(false, false, true,  9f,  0.15f, 1f, false, false, Pal.Carpet));
        Set(TileType.Wood,   new TileInfo(false, false, true,  11f, 1.5f, 1f,  false, false, Pal.Wood));
        // Wet night lawn: deliberately not flammable, so a garden fire cannot
        // cascade across the whole map (and drag the light pass down with it).
        Set(TileType.Grass,  new TileInfo(false, false, false, 0f,  0.5f, 1f,  false, false, Pal.Grass));
        Set(TileType.Gravel, new TileInfo(false, false, false, 0f,  2.0f, 1f,  false, false, Pal.Gravel));
        Set(TileType.Water,  new TileInfo(false, false, false, 0f,  2.4f, 0.62f, false, false, Pal.Water));
        Set(TileType.Oil,    new TileInfo(false, false, true,  5f,  0.6f, 0.9f, false, false, Pal.Oil));
        Set(TileType.Curtain,new TileInfo(false, true,  true,  7f,  0.5f, 0.75f, false, false, Pal.Curtain));
        Set(TileType.Desk,   new TileInfo(true,  false, true,  10f, 1f,  1f,   false, true,  Pal.Desk));
        Set(TileType.Window, new TileInfo(true,  false, false, 0f,  1f,  1f,   false, true,  Pal.Glass));
        Set(TileType.BrokenWindow, new TileInfo(false, false, false, 0f, 2.6f, 0.8f, false, false, Pal.Glass));
        Set(TileType.DoorClosed, new TileInfo(true, true, true, 8f, 1f, 1f, false, false, Pal.Door));
        Set(TileType.DoorOpen,   new TileInfo(false, false, true, 8f, 1f, 1f, false, false, Pal.Door));
        Set(TileType.DoorLocked, new TileInfo(true, true, true, 8f, 1f, 1f, false, true,  Pal.DoorLocked));
        Set(TileType.Vent,   new TileInfo(false, false, false, 0f, 0.35f, 0.55f, true, true, Pal.Vent));
        Set(TileType.Ash,    new TileInfo(false, false, false, 0f, 1.2f, 1f,  false, false, Pal.Ash));
        Set(TileType.Exit,   new TileInfo(false, false, false, 0f, 1f,  1f,   false, true,  Pal.Exit));
    }

    private static void Set(TileType t, TileInfo info) => Table[(int)t] = info;

    public static TileInfo Info(TileType t) => Table[(int)t];

    public static bool IsDoor(TileType t)
        => t == TileType.DoorClosed || t == TileType.DoorOpen || t == TileType.DoorLocked;

    public static char ToChar(TileType t)
    {
        switch (t)
        {
            case TileType.Wall: return '#';
            case TileType.Floor: return '.';
            case TileType.Carpet: return ',';
            case TileType.Wood: return '~';
            case TileType.Grass: return '"';
            case TileType.Gravel: return ':';
            case TileType.Water: return 'w';
            case TileType.Oil: return 'o';
            case TileType.Curtain: return 'C';
            case TileType.Desk: return 'T';
            case TileType.Window: return '=';
            case TileType.BrokenWindow: return '_';
            case TileType.DoorClosed: return '+';
            case TileType.DoorOpen: return '/';
            case TileType.DoorLocked: return '%';
            case TileType.Vent: return 'v';
            case TileType.Ash: return 'a';
            case TileType.Exit: return 'X';
            default: return ' ';
        }
    }
}
