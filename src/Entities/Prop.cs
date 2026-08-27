using System;
using System.Numerics;

namespace Ashgate;

public enum PropKind
{
    Lamp,      // fixture: lights a room, breakable, wired to a switch
    Candle,    // portable open flame - the cheapest way to start a fire
    Switch,    // kills every lamp in its wing
    Panel,     // mains power: energises any water it touches
    Bottle,    // throwable noise
    OilFlask,  // throwable: spreads an oil slick
    Lockpick,
    Ledger,    // the job
}

public sealed class Prop
{
    public PropKind Kind;
    public Vector2 Pos;
    public bool On = true;      // lamps/candles lit, switches closed, panels live
    public bool Broken;
    public bool Carried;
    public bool Taken;          // picked up and consumed / delivered
    public float Wobble;        // purely cosmetic flicker phase

    public Prop(PropKind kind, Vector2 pos)
    {
        Kind = kind;
        Pos = pos;
        Wobble = Util.RandRange(0f, Util.Tau);
        if (kind == PropKind.Candle) On = true;
        if (kind == PropKind.Panel) On = false; // mains start dead
    }

    public bool IsCarryable =>
        Kind == PropKind.Bottle || Kind == PropKind.OilFlask ||
        Kind == PropKind.Lockpick || Kind == PropKind.Ledger || Kind == PropKind.Candle;

    public bool IsFixture =>
        Kind == PropKind.Lamp || Kind == PropKind.Switch || Kind == PropKind.Panel;

    public bool IsLit => !Broken && On && !Carried &&
        (Kind == PropKind.Lamp || Kind == PropKind.Candle);

    public float LightRadius => Kind == PropKind.Lamp ? 7.5f : 2.6f;

    public string Label
    {
        get
        {
            switch (Kind)
            {
                case PropKind.Lamp: return Broken ? "broken lamp" : (On ? "lamp (lit)" : "lamp (dark)");
                case PropKind.Candle: return "candle";
                case PropKind.Switch: return On ? "light switch (on)" : "light switch (off)";
                case PropKind.Panel: return On ? "mains panel (LIVE)" : "mains panel (dead)";
                case PropKind.Bottle: return "bottle";
                case PropKind.OilFlask: return "oil flask";
                case PropKind.Lockpick: return "lockpicks";
                case PropKind.Ledger: return "the Kestrel Ledger";
                default: return "thing";
            }
        }
    }
}
