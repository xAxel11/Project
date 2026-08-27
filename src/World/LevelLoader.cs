using System;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Numerics;

namespace Ashgate;

/// <summary>
/// Levels are plain text so they can be edited in Notepad and hot-reloaded with F5.
///
///   name:   The Kestrel Mansion
///   brief:  Take the Ledger. Leave by any exit.
///   map:      &lt;- terrain layer, one char per tile
///   ...
///   props:    &lt;- optional overlay of the same size: lamps, items, spawn, exits
///   ...
///   guards:   &lt;- Name x y : wp x y ; wp x y ; ...
///   Halloran 34 9 : 34 9 ; 44 9 ; 44 16
/// </summary>
public static class LevelLoader
{
    public static string LastError = "";

    public static Level LoadFile(string path)
    {
        try
        {
            return Parse(File.ReadAllLines(path));
        }
        catch (Exception e)
        {
            LastError = e.Message;
            return null;
        }
    }

    public static Level Parse(string[] lines)
    {
        string name = "Unnamed";
        string brief = "";
        var map = new List<string>();
        var props = new List<string>();
        var guardLines = new List<string>();

        int section = 0; // 0 header, 1 map, 2 props, 3 guards
        foreach (string raw in lines)
        {
            string line = raw.TrimEnd('\r', '\n');
            string trimmed = line.Trim();

            if (trimmed.StartsWith(";")) continue;

            string lower = trimmed.ToLowerInvariant();
            if (lower == "map:") { section = 1; continue; }
            if (lower == "props:") { section = 2; continue; }
            if (lower == "guards:") { section = 3; continue; }

            if (section == 0)
            {
                int c = line.IndexOf(':');
                if (c > 0)
                {
                    string key = line.Substring(0, c).Trim().ToLowerInvariant();
                    string val = line.Substring(c + 1).Trim();
                    if (key == "name") name = val;
                    else if (key == "brief") brief = val;
                }
                continue;
            }

            if (trimmed.Length == 0 && section != 1 && section != 2) continue;

            if (section == 1) map.Add(line);
            else if (section == 2) props.Add(line);
            else if (section == 3 && trimmed.Length > 0) guardLines.Add(trimmed);
        }

        // Trim trailing blank rows off the layers.
        while (map.Count > 0 && map[map.Count - 1].Trim().Length == 0) map.RemoveAt(map.Count - 1);
        while (props.Count > 0 && props[props.Count - 1].Trim().Length == 0) props.RemoveAt(props.Count - 1);

        if (map.Count == 0) throw new Exception("level has no 'map:' section");

        int w = 0;
        foreach (string l in map) if (l.Length > w) w = l.Length;
        foreach (string l in props) if (l.Length > w) w = l.Length;
        int h = map.Count;

        var lvl = new Level(w, h) { Name = name, Brief = brief };

        for (int y = 0; y < h; y++)
        {
            string row = map[y];
            for (int x = 0; x < w; x++)
            {
                char ch = x < row.Length ? row[x] : ' ';
                lvl.Set(x, y, TileFromChar(ch));
            }
        }

        for (int y = 0; y < props.Count && y < h; y++)
        {
            string row = props[y];
            for (int x = 0; x < w && x < row.Length; x++)
                ApplyProp(lvl, x, y, row[x]);
        }

        foreach (string g in guardLines) ParseGuard(lvl, g);

        if (lvl.Exits.Count == 0) throw new Exception("level has no exit ('X' in the props layer)");
        return lvl;
    }

    private static TileType TileFromChar(char ch)
    {
        switch (ch)
        {
            case '#': return TileType.Wall;
            case '.': return TileType.Floor;
            case ',': return TileType.Carpet;
            case '~': return TileType.Wood;
            case '"': return TileType.Grass;
            case ':': return TileType.Gravel;
            case 'w': return TileType.Water;
            case 'o': return TileType.Oil;
            case 'C': return TileType.Curtain;
            case 'T': return TileType.Desk;
            case '=': return TileType.Window;
            case '_': return TileType.BrokenWindow;
            case '+': return TileType.DoorClosed;
            case '/': return TileType.DoorOpen;
            case '%': return TileType.DoorLocked;
            case 'v': return TileType.Vent;
            case 'a': return TileType.Ash;
            case ' ': return TileType.Void;
            default: return TileType.Floor;
        }
    }

    private static void ApplyProp(Level lvl, int x, int y, char ch)
    {
        Vector2 c = Level.Center(x, y);
        switch (ch)
        {
            case '@': lvl.PlayerStart = c; break;
            case 'X': lvl.Set(x, y, TileType.Exit); lvl.Exits.Add(c); break;
            case '$': lvl.Props.Add(new Prop(PropKind.Ledger, c)); break;
            case 'L': lvl.Props.Add(new Prop(PropKind.Lamp, c)); break;
            case 'S': lvl.Props.Add(new Prop(PropKind.Switch, c)); break;
            case 'P': lvl.Props.Add(new Prop(PropKind.Panel, c)); break;
            case 'b': lvl.Props.Add(new Prop(PropKind.Bottle, c)); break;
            case 'f': lvl.Props.Add(new Prop(PropKind.OilFlask, c)); break;
            case 'k': lvl.Props.Add(new Prop(PropKind.Lockpick, c)); break;
            case 'c': lvl.Props.Add(new Prop(PropKind.Candle, c)); break;
            default: break;
        }
    }

    private static void ParseGuard(Level lvl, string line)
    {
        string head = line;
        string tail = "";
        int colon = line.IndexOf(':');
        if (colon >= 0)
        {
            head = line.Substring(0, colon);
            tail = line.Substring(colon + 1);
        }

        string[] hp = head.Split(new[] { ' ', '\t' }, StringSplitOptions.RemoveEmptyEntries);
        if (hp.Length < 3) return;

        var spawn = new GuardSpawn();
        spawn.Name = hp[0];
        float gx, gy;
        if (!float.TryParse(hp[hp.Length - 2], NumberStyles.Float, CultureInfo.InvariantCulture, out gx)) return;
        if (!float.TryParse(hp[hp.Length - 1], NumberStyles.Float, CultureInfo.InvariantCulture, out gy)) return;
        spawn.Pos = new Vector2(gx + 0.5f, gy + 0.5f);

        if (tail.Length > 0)
        {
            string[] hops = tail.Split(new[] { ';', '|' }, StringSplitOptions.RemoveEmptyEntries);
            foreach (string hop in hops)
            {
                string[] n = hop.Split(new[] { ' ', ',', '\t' }, StringSplitOptions.RemoveEmptyEntries);
                if (n.Length < 2) continue;
                float wx, wy;
                if (!float.TryParse(n[0], NumberStyles.Float, CultureInfo.InvariantCulture, out wx)) continue;
                if (!float.TryParse(n[1], NumberStyles.Float, CultureInfo.InvariantCulture, out wy)) continue;
                spawn.Route.Add(new Vector2(wx + 0.5f, wy + 0.5f));
            }
        }

        if (spawn.Route.Count == 0) spawn.Route.Add(spawn.Pos);
        lvl.GuardSpawns.Add(spawn);
    }
}
