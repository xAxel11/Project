using System;
using System.IO;
using Raylib_cs;

namespace Ashgate;

public static class Program
{
    private const string DefaultLevel = "assets/levels/kestrel.txt";

    public static void Main(string[] args)
    {
        try
        {
            Run(args);
        }
        catch (Exception e)
        {
            // WinExe has no console, so leave a breadcrumb next to the binary.
            try { File.WriteAllText("ashgate-error.log", e.ToString()); } catch { }
            throw;
        }
    }

    private static void Run(string[] args)
    {
        string levelPath = ResolveLevel(args.Length > 0 ? args[0] : DefaultLevel);

        Raylib.SetConfigFlags(ConfigFlags.VSyncHint | ConfigFlags.ResizableWindow | ConfigFlags.Msaa4xHint);
        Raylib.InitWindow(1280, 720, "Ashgate - The Kestrel Job");
        Raylib.SetWindowMinSize(960, 540);
        Raylib.SetTargetFPS(144);
        Raylib.SetExitKey(KeyboardKey.Null);   // Esc is the pause key, not the quit key

        var game = new Game(levelPath);

        while (!Raylib.WindowShouldClose())
        {
            game.Update(Raylib.GetFrameTime());

            Raylib.BeginDrawing();
            Raylib.ClearBackground(Pal.Night);
            if (game.Map != null) Renderer.DrawWorld(game);
            Hud.Draw(game);
            Raylib.EndDrawing();
        }

        Raylib.CloseWindow();
    }

    /// <summary>
    /// Looks for the level next to the executable first (that is where the
    /// published build puts assets), then walks up from the working directory
    /// so `dotnet run` from anywhere in the repo still finds it.
    /// </summary>
    private static string ResolveLevel(string wanted)
    {
        if (File.Exists(wanted)) return wanted;

        string baseDir = AppContext.BaseDirectory;
        string beside = Path.Combine(baseDir, wanted);
        if (File.Exists(beside)) return beside;

        string dir = Directory.GetCurrentDirectory();
        for (int up = 0; up < 6 && dir != null; up++)
        {
            string candidate = Path.Combine(dir, wanted);
            if (File.Exists(candidate)) return candidate;
            DirectoryInfo parent = Directory.GetParent(dir);
            if (parent == null) break;
            dir = parent.FullName;
        }

        return wanted;   // let the loader report the miss on screen
    }
}
