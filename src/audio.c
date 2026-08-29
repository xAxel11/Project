#include "audio.h"
#include "mathx.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <stdio.h>

#define RATE   22050
#define POLY   6

static Sound   g_sound[SFX_COUNT][POLY];
static Wave    g_wave[SFX_COUNT];
static int     g_next[SFX_COUNT];
static int     g_poly[SFX_COUNT];
static int     g_ready;
static Vector3 g_ear;
static float   g_ear_yaw;

// ------------------------------------------------------------------- synth

typedef struct { float *s; int n; } Buf;

static Buf buf_make(float seconds)
{
    Buf b;
    b.n = (int)(seconds * (float)RATE);
    b.s = (float *)calloc((size_t)b.n, sizeof(float));
    return b;
}

static float rnd_bipolar(void){ return frandrange(-1.0f, 1.0f); }

// one-pole low pass, run in place: cheap way to shape noise into a material
static void low_pass(Buf b, float cutoff)
{
    float a = fclampf(cutoff, 0.001f, 0.999f);
    float prev = 0.0f;
    for (int i = 0; i < b.n; i++) {
        prev += a * (b.s[i] - prev);
        b.s[i] = prev;
    }
}

static void high_pass(Buf b, float cutoff)
{
    float prev_in = 0.0f, prev_out = 0.0f;
    float a = fclampf(1.0f - cutoff, 0.001f, 0.999f);
    for (int i = 0; i < b.n; i++) {
        float in = b.s[i];
        prev_out = a * (prev_out + in - prev_in);
        prev_in = in;
        b.s[i] = prev_out;
    }
}

static void add_noise(Buf b, float start, float len, float amp, float decay)
{
    int i0 = (int)(start * RATE), i1 = iclamp((int)((start + len) * RATE), 0, b.n);
    for (int i = iclamp(i0, 0, b.n); i < i1; i++) {
        float t = (float)(i - i0) / (float)RATE;
        b.s[i] += rnd_bipolar() * amp * expf(-t * decay);
    }
}

static void add_tone(Buf b, float start, float len, float f0, float f1, float amp, float decay)
{
    int i0 = (int)(start * RATE), i1 = iclamp((int)((start + len) * RATE), 0, b.n);
    float phase = 0.0f;
    for (int i = iclamp(i0, 0, b.n); i < i1; i++) {
        float t = (float)(i - i0) / (float)RATE;
        float k = (len > 0.0001f) ? (t / len) : 0.0f;
        float f = flerpf(f0, f1, fclampf(k, 0.0f, 1.0f));
        phase += 2.0f * PI * f / (float)RATE;
        b.s[i] += sinf(phase) * amp * expf(-t * decay);
    }
}

// A saw with a few harmonics rolled off - the basis of the engine bed.
static void add_saw(Buf b, float f, float amp, int harmonics)
{
    for (int h = 1; h <= harmonics; h++) {
        float ha = amp / (float)h;
        for (int i = 0; i < b.n; i++) {
            float t = (float)i / (float)RATE;
            b.s[i] += sinf(2.0f * PI * f * (float)h * t) * ha;
        }
    }
}

// Crossfade the tail over the head so a looped bed has no seam.
static void make_seamless(Buf b, float fade_seconds)
{
    int f = iclamp((int)(fade_seconds * RATE), 1, b.n / 2);
    for (int i = 0; i < f; i++) {
        float k = (float)i / (float)f;
        float head = b.s[i];
        float tail = b.s[b.n - f + i];
        b.s[i] = head * k + tail * (1.0f - k);
    }
    b.n -= f;
}

static void normalise(Buf b, float peak)
{
    float m = 0.0f;
    for (int i = 0; i < b.n; i++) m = fmaxf2(m, fabsf(b.s[i]));
    if (m < 0.0001f) return;
    float g = peak / m;
    for (int i = 0; i < b.n; i++) b.s[i] *= g;
}

// City walls answer every gunshot; two cheap taps sell the street.
static void add_slapback(Buf b, float delay, float gain)
{
    int d = (int)(delay * RATE);
    for (int i = b.n - 1; i >= d; i--) b.s[i] += b.s[i - d] * gain;
}

static Wave wave_from(Buf b)
{
    Wave w = { 0 };
    w.frameCount = (unsigned int)b.n;
    w.sampleRate = RATE;
    w.sampleSize = 16;
    w.channels = 1;
    short *pcm = (short *)malloc(sizeof(short) * (size_t)b.n);
    for (int i = 0; i < b.n; i++)
        pcm[i] = (short)(fclampf(b.s[i], -1.0f, 1.0f) * 32000.0f);
    w.data = pcm;
    free(b.s);
    return w;
}

// --------------------------------------------------------------- the sounds

static Buf make_gunshot(float body_f, float decay, float crack, float length)
{
    Buf b = buf_make(length);
    add_noise(b, 0.0f, length * 0.6f, 0.9f, decay);            // the blast
    add_tone(b, 0.0f, 0.10f, body_f, body_f * 0.35f, 0.7f, decay * 0.5f);  // the thump
    add_noise(b, 0.0f, 0.012f, crack, 90.0f);                  // the crack
    high_pass(b, 0.86f);
    add_slapback(b, 0.085f, 0.30f);
    add_slapback(b, 0.170f, 0.16f);
    normalise(b, 0.92f);
    return b;
}

static void build_all(void)
{
    Buf b;

    b = make_gunshot(190.0f, 26.0f, 0.55f, 0.42f);   g_wave[SFX_PISTOL] = wave_from(b);
    b = make_gunshot(240.0f, 42.0f, 0.65f, 0.30f);   g_wave[SFX_SMG] = wave_from(b);
    b = make_gunshot(120.0f, 15.0f, 0.45f, 0.62f);   g_wave[SFX_SHOTGUN] = wave_from(b);
    b = make_gunshot(165.0f, 30.0f, 0.85f, 0.52f);   g_wave[SFX_RIFLE] = wave_from(b);

    // round into stone: a dry tick with dust behind it
    b = buf_make(0.16f);
    add_noise(b, 0.0f, 0.10f, 0.8f, 55.0f);
    add_tone(b, 0.0f, 0.05f, 320.0f, 90.0f, 0.4f, 40.0f);
    low_pass(b, 0.45f);
    normalise(b, 0.55f);
    g_wave[SFX_IMPACT] = wave_from(b);

    // off metal: a descending whine
    b = buf_make(0.34f);
    add_noise(b, 0.0f, 0.05f, 0.7f, 60.0f);
    add_tone(b, 0.01f, 0.30f, 2400.0f, 700.0f, 0.35f, 11.0f);
    add_tone(b, 0.01f, 0.24f, 3300.0f, 1100.0f, 0.20f, 13.0f);
    normalise(b, 0.5f);
    g_wave[SFX_RICOCHET] = wave_from(b);

    // into a person: wet, low, over quickly
    b = buf_make(0.18f);
    add_noise(b, 0.0f, 0.12f, 0.9f, 42.0f);
    add_tone(b, 0.0f, 0.09f, 150.0f, 60.0f, 0.8f, 30.0f);
    low_pass(b, 0.20f);
    normalise(b, 0.62f);
    g_wave[SFX_FLESH] = wave_from(b);

    b = buf_make(0.09f);
    add_noise(b, 0.0f, 0.07f, 0.6f, 70.0f);
    low_pass(b, 0.30f);
    normalise(b, 0.30f);
    g_wave[SFX_FOOTSTEP] = wave_from(b);

    // magazine out, magazine in
    b = buf_make(0.42f);
    add_noise(b, 0.02f, 0.03f, 0.7f, 160.0f);
    add_tone(b, 0.02f, 0.03f, 900.0f, 500.0f, 0.3f, 90.0f);
    add_noise(b, 0.24f, 0.04f, 0.9f, 130.0f);
    add_tone(b, 0.24f, 0.04f, 700.0f, 380.0f, 0.4f, 70.0f);
    high_pass(b, 0.75f);
    normalise(b, 0.45f);
    g_wave[SFX_RELOAD] = wave_from(b);

    // sheet metal folding
    b = buf_make(0.70f);
    add_noise(b, 0.0f, 0.35f, 1.0f, 14.0f);
    add_tone(b, 0.0f, 0.5f, 420.0f, 120.0f, 0.5f, 8.0f);
    add_tone(b, 0.01f, 0.45f, 1500.0f, 900.0f, 0.25f, 10.0f);
    normalise(b, 0.85f);
    g_wave[SFX_CRASH] = wave_from(b);

    b = buf_make(0.07f);
    add_tone(b, 0.0f, 0.06f, 880.0f, 880.0f, 0.6f, 30.0f);
    normalise(b, 0.35f);
    g_wave[SFX_UI_MOVE] = wave_from(b);

    b = buf_make(0.28f);
    add_tone(b, 0.0f, 0.10f, 620.0f, 620.0f, 0.5f, 12.0f);
    add_tone(b, 0.09f, 0.18f, 930.0f, 930.0f, 0.5f, 9.0f);
    normalise(b, 0.42f);
    g_wave[SFX_UI_BUY] = wave_from(b);

    // three notes up, for a job done
    b = buf_make(0.85f);
    add_tone(b, 0.00f, 0.30f, 392.0f, 392.0f, 0.45f, 7.0f);
    add_tone(b, 0.16f, 0.32f, 523.0f, 523.0f, 0.45f, 6.5f);
    add_tone(b, 0.34f, 0.45f, 659.0f, 659.0f, 0.50f, 5.0f);
    normalise(b, 0.5f);
    g_wave[SFX_MISSION] = wave_from(b);

    // someone has seen you
    b = buf_make(0.40f);
    add_tone(b, 0.0f, 0.18f, 520.0f, 300.0f, 0.5f, 9.0f);
    add_noise(b, 0.0f, 0.16f, 0.35f, 22.0f);
    low_pass(b, 0.5f);
    normalise(b, 0.55f);
    g_wave[SFX_ALERT] = wave_from(b);

    // ---- looping beds
    b = buf_make(0.60f);
    add_saw(b, 55.0f, 0.55f, 6);
    add_saw(b, 82.5f, 0.22f, 4);
    add_noise(b, 0.0f, 0.60f, 0.10f, 0.0f);
    low_pass(b, 0.22f);
    make_seamless(b, 0.06f);
    normalise(b, 0.55f);
    g_wave[SFX_ENGINE] = wave_from(b);

    b = buf_make(1.40f);
    for (int i = 0; i < 4; i++) {
        float t = (float)i * 0.35f;
        add_tone(b, t, 0.34f, (i & 1) ? 960.0f : 720.0f, (i & 1) ? 960.0f : 720.0f, 0.6f, 0.6f);
    }
    make_seamless(b, 0.02f);
    normalise(b, 0.6f);
    g_wave[SFX_SIREN] = wave_from(b);

    // the city itself: traffic somewhere else, a long way off
    b = buf_make(3.0f);
    add_noise(b, 0.0f, 3.0f, 0.5f, 0.0f);
    low_pass(b, 0.020f);
    low_pass(b, 0.020f);
    add_tone(b, 0.0f, 3.0f, 46.0f, 44.0f, 0.25f, 0.0f);
    make_seamless(b, 0.35f);
    normalise(b, 0.34f);
    g_wave[SFX_AMBIENT] = wave_from(b);
}

static const char *kSfxName[SFX_COUNT] = {
    "pistol", "smg", "shotgun", "rifle", "impact", "ricochet", "flesh",
    "footstep", "reload", "crash", "ui_move", "ui_buy", "mission", "alert",
    "engine", "siren", "ambient"
};

// Writes every generated sound to disk so the synthesis can be checked
// without a playback device present.
int snd_export(const char *dir)
{
    build_all();
    int ok = 0;
    for (int i = 0; i < SFX_COUNT; i++) {
        char path[512];
        snprintf(path, sizeof(path), "%s/%02d_%s.wav", dir, i, kSfxName[i]);
        if (ExportWave(g_wave[i], path)) ok++;
        UnloadWave(g_wave[i]);
    }
    return ok;
}

void snd_init(void)
{
    InitAudioDevice();
    if (!IsAudioDeviceReady()) return;

    build_all();
    for (int i = 0; i < SFX_COUNT; i++) {
        g_sound[i][0] = LoadSoundFromWave(g_wave[i]);
        UnloadWave(g_wave[i]);
    }

    // aliases give polyphony: six pistols can be in the air at once
    for (int i = 0; i < SFX_COUNT; i++) {
        int poly = (i >= SFX_ENGINE) ? 1 : POLY;
        g_poly[i] = poly;
        for (int k = 1; k < poly; k++) g_sound[i][k] = LoadSoundAlias(g_sound[i][0]);
    }

    SetMasterVolume(0.85f);
    g_ready = 1;

    SetSoundVolume(g_sound[SFX_AMBIENT][0], 0.5f);
    PlaySound(g_sound[SFX_AMBIENT][0]);
}

void snd_shutdown(void)
{
    if (!g_ready) { CloseAudioDevice(); return; }
    for (int i = 0; i < SFX_COUNT; i++) {
        for (int k = 1; k < g_poly[i]; k++) UnloadSoundAlias(g_sound[i][k]);
        UnloadSound(g_sound[i][0]);
    }
    g_ready = 0;
    CloseAudioDevice();
}

int snd_ready(void){ return g_ready; }

void snd_listener(Vector3 pos, float yaw)
{
    g_ear = pos;
    g_ear_yaw = yaw;
}

void snd_play(SfxId id, float volume, float pitch)
{
    if (!g_ready || id < 0 || id >= SFX_COUNT) return;
    int slot = g_next[id] % g_poly[id];
    g_next[id]++;
    Sound s = g_sound[id][slot];
    SetSoundVolume(s, fclampf(volume, 0.0f, 1.0f));
    SetSoundPitch(s, fclampf(pitch, 0.35f, 3.0f));
    SetSoundPan(s, 0.5f);
    PlaySound(s);
}

void snd_play_at(SfxId id, Vector3 pos, float volume, float pitch)
{
    if (!g_ready) return;

    float d = Vector3Distance(pos, g_ear);
    float range = 70.0f;
    if (d > range) return;

    float att = 1.0f - d / range;
    att *= att;

    // pan by which side of the camera it happened on
    Vector3 to = Vector3Subtract(pos, g_ear);
    Vector3 right = v3(cosf(g_ear_yaw), 0.0f, -sinf(g_ear_yaw));
    float side = fclampf(Vector3DotProduct(Vector3Normalize(to), right), -1.0f, 1.0f);

    int slot = g_next[id] % g_poly[id];
    g_next[id]++;
    Sound s = g_sound[id][slot];
    SetSoundVolume(s, fclampf(volume * att, 0.0f, 1.0f));
    SetSoundPitch(s, fclampf(pitch, 0.35f, 3.0f));
    SetSoundPan(s, fclampf(0.5f - side * 0.45f, 0.0f, 1.0f));   // raylib: 0 is right
    PlaySound(s);
}

void snd_engine(int active, float load)
{
    if (!g_ready) return;
    Sound s = g_sound[SFX_ENGINE][0];
    if (!active) {
        if (IsSoundPlaying(s)) StopSound(s);
        return;
    }
    SetSoundPitch(s, 0.72f + fclampf(load, 0.0f, 1.0f) * 1.35f);
    SetSoundVolume(s, 0.30f + fclampf(load, 0.0f, 1.0f) * 0.42f);
    if (!IsSoundPlaying(s)) PlaySound(s);
}

void snd_siren(int active, float distance)
{
    if (!g_ready) return;
    Sound s = g_sound[SFX_SIREN][0];
    if (!active) {
        if (IsSoundPlaying(s)) StopSound(s);
        return;
    }
    float att = fclampf(1.0f - distance / 90.0f, 0.0f, 1.0f);
    SetSoundVolume(s, 0.14f + att * 0.42f);
    if (!IsSoundPlaying(s)) PlaySound(s);
}

void snd_tick(void)
{
    if (!g_ready) return;
    Sound amb = g_sound[SFX_AMBIENT][0];
    if (!IsSoundPlaying(amb)) PlaySound(amb);
}
