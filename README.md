# THREE WAY SPLIT

A third-person open-city crime game in C. You and two crew — **Rook** on the
door, **Dice** behind the wheel — take Ashgate apart one job at a time. The
money splits three ways, everybody keeps count, and somebody stops agreeing
with the arithmetic.

Written in C99 against raylib and OpenGL 3.3, so it runs on any NVIDIA card
from roughly a GTX 600 onward (and on AMD and Intel too — nothing here is
vendor-specific).

![night city](docs/street.png)
![the crew](docs/character.png)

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
normal-mapped Blinn-Phong with up to 24 point lights chosen per frame out of
the couple of thousand in the city — every streetlight, neon sign, shop
window, traffic signal and moving headlight — plus exponential fog, an
emissive channel for lit glass and neon, and a filmic shoulder so nothing
clips to flat white.

**Wet streets.** The city is rendered a second time mirrored about the ground
plane into a half-resolution buffer, and the road shader samples it in screen
space with a Fresnel term and a puddle mask taken from the asphalt's own
specular channel. Neon and headlights smear down the tarmac where the water
is, and not where it isn't.

**A post chain.** Bright-pass, two separable Gaussian blurs and a composite
that adds bloom, shapes contrast, cools the shadows while warming the
highlights, and finishes with vignette, film grain and a touch of lens
fringing at the edges.

**No art files.** All twenty materials are generated procedurally in
`src/texgen.c` — the world at 384×384, clothing at 192×192 — asphalt with cracks and repair patches, brick in
running bond with soot, rain-streaked concrete, office glass with individual
lit windows, plate-glass shopfronts with stock in silhouette, illuminated sign
boards, striped awnings, corrugated rusting metal, grass, marble, neon in
three colours, plus skin, denim, leather, cotton and hair — each with a height
field differentiated into a tangent-space normal map and a specular mask. They are baked into the wad at build time,
not at startup.

**Streets, not car parks.** Buildings on a block's perimeter are pushed flush
to the pavement, so every road is walled on both sides. Each street-facing
wall is then dressed: a lit shopfront at ground level, an illuminated sign
band above it in one of eight colours, awnings on about half, projecting neon,
air-conditioning boxes up the brickwork, fire escapes zig-zagging the taller
blocks, and bin bags and crates against the frontage. Kerbstones, traffic
signals and streetlights finish the edge.

**Articulated, and no keyframes.** Every person is a procedural rig built from
tapered octagonal segments with real joints — shoulder, elbow, wrist, hip,
knee, ankle — posed from a single phase value: walk and run cycles with knees
that bend on the back swing, counter-swinging arms, a two-handed aim pose that
tracks where the gun points, recoil, a collapse when they go down, and a
seated pose in cars.

**Nobody looks the same.** Each person rolls a build at spawn — height, girth
and shoulder width, with roughly one in seven heavyset — and a wardrobe from
five outfits: leather jacket over a visible shirt, hooded top, sleeveless vest
and tank top with bare arms, or a long coat. On top of that: caps, beanies,
stubble and full beards, and per-person colours. Clothing is drawn with real
material textures — denim on the legs, leather or cotton on the torso, skin on
the hands and face — so a crowd reads as a crowd. Rook is the heavyset bearded
one in the vest; Dice is the wiry one in the hood.

Cars are built the same way: a stepped body over a lower sill, raked
windscreen and rear glass, pillars between inset side glass, bumpers, and
wheels that stand proud of the arches, steer and roll.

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

**Sound, also generated.** Every sound is synthesised in `src/audio.c` at
startup — no audio files ship either. Gunshots are a noise blast, a low body
thump and a crack, with two slapback taps so the street answers; each weapon
gets its own decay and colour. Rounds sound different hitting stone, metal and
people. There are footsteps, magazine clicks, folding sheet metal, a looping
engine bed pitched by how hard the car is working, a two-tone siren that fades
with distance, and a low bed of traffic somewhere else in the city. Everything
is positioned: volume falls with distance and pans to the side it happened on.

**Traffic that goes somewhere.** Two thirds of the cars have drivers, and they
navigate the road network junction to junction — mostly straight on, sometimes
a turn, never a U-turn, always keeping to one side of the road. They brake for
the car in front, for anyone crossing, and reverse out with opposite lock when
they get themselves wedged.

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
src/audio.c     every sound in the game, synthesised
src/ui.c        HUD, minimap, shop, dialogue, loading screen
tools/makewad.c builds gang.wad
```

## Notes

`--shots <dir>` runs a scripted sequence and writes screenshots; it is how the
renderer gets checked without a human at the keyboard. `--export-audio <dir>`
writes every generated sound out as a wav, so the synthesis can be inspected
without a playback device.

Bring your own compiler and about ninety seconds. Everything else builds
itself.
