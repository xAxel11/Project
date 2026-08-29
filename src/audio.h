// Every sound in the game is synthesised at startup - gunshots, engines,
// sirens, footsteps, the lot. No audio files ship, for the same reason no
// image files do.
#ifndef AUDIO_H
#define AUDIO_H

#include "raylib.h"

typedef enum {
    SFX_PISTOL = 0,
    SFX_SMG,
    SFX_SHOTGUN,
    SFX_RIFLE,
    SFX_IMPACT,        // round into masonry
    SFX_RICOCHET,      // round off metal
    SFX_FLESH,         // round into a person
    SFX_FOOTSTEP,
    SFX_RELOAD,
    SFX_CRASH,
    SFX_UI_MOVE,
    SFX_UI_BUY,
    SFX_MISSION,
    SFX_ALERT,
    SFX_ENGINE,        // looped
    SFX_SIREN,         // looped
    SFX_AMBIENT,       // looped
    SFX_COUNT
} SfxId;

void snd_init(void);
void snd_shutdown(void);
int  snd_ready(void);
int  snd_export(const char *dir);   // dev: write every sound to wav files

void snd_listener(Vector3 pos, float yaw);
void snd_play(SfxId id, float volume, float pitch);
void snd_play_at(SfxId id, Vector3 pos, float volume, float pitch);

void snd_engine(int active, float load);
void snd_siren(int active, float distance);
void snd_tick(void);       // keeps the looping beds alive

#endif // AUDIO_H
