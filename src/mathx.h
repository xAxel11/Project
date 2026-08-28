// Small maths helpers shared across the game. Header-only on purpose.
#ifndef MATHX_H
#define MATHX_H

#include <math.h>
#include <stdlib.h>
#include "raylib.h"
#include "raymath.h"

#ifndef PI
#define PI 3.14159265358979323846f
#endif
#define DEG2RADF (PI/180.0f)
#define RAD2DEGF (180.0f/PI)

static inline float fclampf(float v, float lo, float hi){ return v < lo ? lo : (v > hi ? hi : v); }
static inline int   iclamp(int v, int lo, int hi){ return v < lo ? lo : (v > hi ? hi : v); }
static inline float flerpf(float a, float b, float t){ return a + (b - a) * t; }
static inline float fsignf(float v){ return v < 0.0f ? -1.0f : (v > 0.0f ? 1.0f : 0.0f); }
static inline float fminf2(float a, float b){ return a < b ? a : b; }
static inline float fmaxf2(float a, float b){ return a > b ? a : b; }

// deterministic-ish rng, seeded per world
static inline float frand01(void){ return (float)rand() / (float)RAND_MAX; }
static inline float frandrange(float a, float b){ return a + (b - a) * frand01(); }
static inline int   irand(int lo, int hi){ return lo + rand() % (hi - lo + 1); }

// hash noise used by the texture generator and the city layout
static inline float hash2(int x, int y, unsigned seed){
    unsigned h = (unsigned)x * 374761393u + (unsigned)y * 668265263u + seed * 2654435761u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return (float)((h ^ (h >> 16)) & 0xFFFFFF) / (float)0xFFFFFF;
}

static inline float smoothstepf(float t){ return t * t * (3.0f - 2.0f * t); }

static inline float vnoise2(float x, float y, unsigned seed){
    int xi = (int)floorf(x), yi = (int)floorf(y);
    float xf = x - (float)xi, yf = y - (float)yi;
    float u = smoothstepf(xf), v = smoothstepf(yf);
    float a = hash2(xi, yi, seed),     b = hash2(xi + 1, yi, seed);
    float c = hash2(xi, yi + 1, seed), d = hash2(xi + 1, yi + 1, seed);
    return flerpf(flerpf(a, b, u), flerpf(c, d, u), v);
}

static inline float fbm2(float x, float y, int octaves, unsigned seed){
    float sum = 0.0f, amp = 0.5f, freq = 1.0f, norm = 0.0f;
    for (int i = 0; i < octaves; i++){
        sum  += vnoise2(x * freq, y * freq, seed + (unsigned)i * 7919u) * amp;
        norm += amp;
        amp  *= 0.5f;
        freq *= 2.0f;
    }
    return norm > 0.0f ? sum / norm : 0.0f;
}

// angle helpers (radians)
static inline float wrap_pi(float a){
    while (a >  PI) a -= 2.0f * PI;
    while (a < -PI) a += 2.0f * PI;
    return a;
}
static inline float turn_toward(float cur, float target, float max_step){
    float d = wrap_pi(target - cur);
    if (fabsf(d) <= max_step) return target;
    return cur + fsignf(d) * max_step;
}

static inline Vector3 v3(float x, float y, float z){ Vector3 v = { x, y, z }; return v; }
static inline Vector3 v3_flat(Vector3 a){ return v3(a.x, 0.0f, a.z); }
static inline float   v3_dist_flat(Vector3 a, Vector3 b){
    float dx = a.x - b.x, dz = a.z - b.z;
    return sqrtf(dx * dx + dz * dz);
}
static inline float yaw_to(Vector3 from, Vector3 to){ return atan2f(to.x - from.x, to.z - from.z); }
static inline Vector3 yaw_forward(float yaw){ return v3(sinf(yaw), 0.0f, cosf(yaw)); }

#endif // MATHX_H
