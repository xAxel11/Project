# THREE WAY SPLIT

A third-person open-city crime game in C. You and two crew — **Rook** on the
door, **Dice** behind the wheel — take Ashgate apart one job at a time. The
money splits three ways, everybody keeps count, and somebody stops agreeing
with the arithmetic.

Written in C99 against raylib and OpenGL 3.3, so it runs on any NVIDIA card
from roughly a GTX 600 onward (and on AMD and Intel too — nothing here is
vendor-specific).

![night city](docs/street.png)

## Build

```bat
build.bat
```

That is the whole thing. It finds your compiler (MinGW-w64 `gcc` or MSVC
`cl`), downloads raylib once into `vendor\`, generates `gang.wad`, compiles the
game, and leaves you with:

```
build\ThreeWaySplit.exe
build\gang.wad
```

Run the exe from `build\` so it finds the wad beside it. On Linux or macOS,
`./build.sh` does the same.

If you have no compiler: [w64devkit](https://github.com/skeeto/w64devkit/releases)
is a 70 MB unzip-and-go MinGW, or `pacman -S mingw-w64-x86_64-gcc` under MSYS2.

## Controls

| | |
|---|---|
| `WASD` | move / drive |
| `SHIFT` | run |
| mouse | look and aim |
| `LMB` | fire, `RMB` aim, `R` reload |
| `F` | get in or out of the nearest car |
| `E` | take a job, loot, enter the gun shop |
| `1`–`5` | weapons, `H` field kit |
| `SPACE` | handbrake |
| `TAB` pause, `F3` debug overlay |

## What is in the box

**A city, not a backdrop.** 7×7 blocks of Ashgate: 182 buildings, roads with
lane markings, parks, parking lots, sidewalks, 300-odd pieces of street
furniture, and nine landmarks the story actually uses — the hideout, the gun
shop, the corner store, the garage, the docks, the Vashti stash house, the
Coleridge Bank and Mrs Calloway's office. Merged into one mesh per material,
so the whole city is about six draw calls.

**Lighting that carries the whole look.** One GLSL 3.30 forward pass doing
normal-mapped Blinn-Phong with up to 24 point lights chosen per frame from
every streetlight, neon sign, lit doorway and moving headlight in range,
plus exponential fog, an emissive channel for lit windows and neon, and a
filmic shoulder so nothing clips to flat white.

**No art files.** Every texture is generated procedurally in `src/texgen.c` —
asphalt with cracks and repair patches, brick in running bond with soot,
rain-streaked concrete, office glass with individual lit windows, corrugated
rusting metal, grass, marble, neon — each with a height field differentiated
into a tangent-space normal map and a specular mask. They are baked into the
wad at build time, not at startup.

**Nine boxes and no keyframes.** Every person in the city is a procedural rig
posed from one phase value: walk and run cycles, counter-swinging arms, an aim
pose that tracks where the gun actually points, recoil, a collapse when they
go down, and a seated pose in cars. Same for the vehicles, which are assembled
from parts with steering front wheels and rolling tyres.

**A crew with opinions.** Rook and Dice follow you, take cover angles, pick
their own targets and shout when they are hit. Both carry a loyalty value that
moves with what you do — jobs completed, whether you leave them bleeding,
whether you shoot them yourself, and what you say to Dice when he asks for
forty percent.

**Betrayal that is actually branching.** Mission five is a question. Mission
six is the answer: if Dice's loyalty is low when the vault opens, he takes the
money and turns his gun on you. If it is not, then it was never Dice — it was
Calloway, and the police know the route. Missions seven and eight play out
differently depending on which, and the ending text is different again.

**The rest of the GTA furniture.** Wanted level from one to five stars with
cops that escalate and lose interest when nobody has eyes on you, civilians
who scatter at gunfire, buyable weapons and armour at Ammu-Nation, drivable
traffic, a minimap, and money you can lose.

## The WAD

Everything the game loads is one id-style archive — 12-byte header, lump
directory at the tail — built by `tools/makewad.c`:

```
gang.wad   26 lumps, 5.6 MB
  T_ASPHLT N_ASPHLT  T_BRICK N_BRICK  T_FACADE N_FACADE  ... 11 materials
  CITYDAT            182 buildings, 308 props, 9 landmarks
  CITYBLK            block types
  STORY              the script below
  WEAPONS            the weapon table
```

`tools/storydata.c` holds the script as plain text — missions, objectives and
every line of dialogue — so the writing can be changed without touching the
engine:

```
MISSION m5
TITLE The Cut
BRIEF Dice wants a word about the arithmetic.
OBJ goto HIDEOUT Hear Dice out at the hideout
SAY dice Forty. I want forty percent. You two can argue over the rest.
SAY rook Or you could want a third, like a man who can count.
```

## Layout

```
src/main.c      window, loading screen, state machine
src/game.c      world state, input, camera, combat resolution, the heat
src/actor.c     the procedural rig, animation, and the AI that uses it
src/vehicle.c   driving, entering, cop cars
src/mission.c   story parsing, objectives, the betrayal branch
src/city.c      wad loading, geometry batching, collision grid
src/render.c    shaders, lights, mesh builder, the night sky
src/texgen.c    every texture in the game
src/ui.c        HUD, minimap, shop, dialogue, loading screen
tools/makewad.c builds gang.wad
```

## Notes

`--shots <dir>` runs a scripted sequence and writes screenshots; it is how the
renderer gets checked without a human at the keyboard.

Bring your own compiler and about ninety seconds. Everything else builds
itself.
