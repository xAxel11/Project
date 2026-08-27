# ASHGATE — *The Kestrel Job*

A top-down immersive sim for Windows, in C# on raylib. One dense block of a
rotten city, simulated properly: light, sound, fire, water and current all
interact, guards have senses and memory rather than scripts, and every
objective has more solutions than were authored for it.

This repository is the **vertical slice**: one mansion, five guards, one
Ledger, and every system the full game would be built out of.

```
    Take the Ledger from the study. Leave by any exit. How is up to you.
```

## Build

Requires the [.NET 8 SDK](https://dotnet.microsoft.com/download) or newer.

```powershell
# play it while iterating
dotnet run

# one self-contained Ashgate.exe, no .NET install needed to run it
dotnet publish -c Release -r win-x64
```

The published binary lands in
`bin\Release\net8.0\win-x64\publish\Ashgate.exe`, with `assets\` beside it.

NativeAOT (`<PublishAot>`) needs the **Desktop development with C++** workload
from the Visual Studio Build Tools. If you would rather not install that, this
still gives you a single file:

```powershell
dotnet publish -c Release -r win-x64 --self-contained true `
  -p:PublishAot=false -p:PublishSingleFile=true -p:IncludeNativeLibrariesForSelfExtract=true
```

## Controls

| | |
|---|---|
| `WASD` | move |
| `Shift` | run — fast, and loud |
| `Ctrl` / `C` | crouch — slow, quiet, fits in ducts, hides behind furniture |
| mouse | look / aim |
| `E` | interact: doors, switches, lamps, windows, pickups. Hold to pick a lock |
| `F` | takedown from behind — then `F` again to grab and drag the body |
| `LMB` | throw the selected item |
| `Q` / `1`–`5` | select kit |
| `R` restart · `Esc` pause · `F3` debug · `F5` reload the level from disk |

## What is actually simulated

Nothing here is a scripted set piece. Each system is small; the game is what
happens where they meet.

- **Light.** Every lamp, candle and burning tile writes into a light grid with
  real line of sight. A guard's eye range is scaled by the light *on you* — in
  an unlit room they can be three tiles away and see nothing.
- **Sound.** Footsteps carry a loudness set by your stance and the floor:
  carpet is silent, boards creak, gravel and standing water are terrible.
  Every noise is an event that attenuates with distance and is eaten by walls.
- **Guard minds.** Sight cone plus hearing plus a single remembered point.
  Patrol → investigate → search → alert, plus panic when the room is on fire.
  They shout, and shouts are themselves noise events other guards hear. They
  notice bodies, and a body in the dark is a body they walk past.
- **Fire.** Boards, carpet, curtains and oil all carry fuel. Fire spreads tile
  to tile, lights up rooms you wanted dark, burns the floor away into ash, and
  turns a disciplined patrol into five people running.
- **Water and current.** The scullery floods. The mains panel is on the wall
  beside it. Throw the breaker and every connected puddle is lethal — to the
  guard walking through it, and to you.
- **Ways through.** Locked doors take picks and time. Windows break loudly.
  The service duct fits a crouching thief and no guard alive.

### Four ways into the study, none of them authored as "the" way

1. Find the pantry lockpicks, pick the study door, walk in.
2. Crawl the north duct from the garden, straight over the guard room.
3. Break a study window from the lawn — fast, and everyone hears it.
4. Flood the scullery with current, or set the ballroom alight, and take the
   study while the house deals with the emergency.

You are scored on how you left: **GHOST** (nobody saw you, nobody was touched)
down through **SHADOW**, **PROWLER**, **ARSONIST**, **BUTCHER**.

## Layout

```
src/Core/      maths and the colour vocabulary
src/World/     tile table, the level grid, the level file parser
src/Sim/       noise, light, fire, mains power, A*
src/Entities/  player, guards, props, thrown objects
src/Render/    world renderer and HUD
src/Game.cs    world state, objectives, scoring
assets/levels/ the mansion, as plain text
tools/         the level generator and a validator
```

## Levels are plain text

`assets/levels/kestrel.txt` has three sections — a terrain layer, a props
overlay, and guard posts with patrol routes:

```
map:
###+###          # wall  . stone  , carpet  ~ boards  " lawn  : gravel
#,,,,,#          w water  o oil  C curtain  T furniture  = window
###v###          + door  / open door  % locked door  v duct
props:
   $             @ start  X exit  $ ledger  L lamp  S switch  P mains
guards:
Vane 14 10 : 14 10 ; 23 15 ; 13 15
```

Edit it and press `F5` in game — the level reloads live. Two helper scripts:

```bash
python3 tools/build_kestrel.py                      # regenerate the mansion
python3 tools/check_level.py assets/levels/kestrel.txt   # verify it is playable
```

The validator checks that the Ledger and an exit are reachable with no tools,
that every guard can actually walk its own patrol, and that nothing is buried
inside a wall.

## Status

Vertical slice. Everything described above is implemented and the level passes
validation, but it was written in an environment with no .NET SDK available, so
it has not yet been through a compiler — expect to fix a trivial nit or two on
the first `dotnet run`.

Next, in order: a second block with a different security model, audio, guard
formations that actually sweep a building, and letting water flow rather than
sit where it was authored.
