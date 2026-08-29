#include "texgen.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>

// ---------------------------------------------------------------- utilities

static float tclampf(float v, float lo, float hi){ return v < lo ? lo : (v > hi ? hi : v); }
static float tlerp(float a, float b, float t){ return a + (b - a) * t; }

static float thash(int x, int y, unsigned seed)
{
    unsigned h = (unsigned)x * 374761393u + (unsigned)y * 668265263u + seed * 2654435761u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return (float)((h ^ (h >> 16)) & 0xFFFFFF) / (float)0xFFFFFF;
}

static float tsmooth(float t){ return t * t * (3.0f - 2.0f * t); }

// tiling value noise: wraps every `period` cells so textures repeat seamlessly
static float tnoise(float x, float y, int period, unsigned seed)
{
    int xi = (int)floorf(x), yi = (int)floorf(y);
    float xf = x - (float)xi, yf = y - (float)yi;
    int x0 = ((xi % period) + period) % period, x1 = (x0 + 1) % period;
    int y0 = ((yi % period) + period) % period, y1 = (y0 + 1) % period;
    float u = tsmooth(xf), v = tsmooth(yf);
    float a = thash(x0, y0, seed), b = thash(x1, y0, seed);
    float c = thash(x0, y1, seed), d = thash(x1, y1, seed);
    return tlerp(tlerp(a, b, u), tlerp(c, d, u), v);
}

static float tfbm(float x, float y, int period, int octaves, unsigned seed)
{
    float sum = 0.0f, amp = 0.5f, norm = 0.0f;
    int p = period;
    for (int i = 0; i < octaves; i++) {
        sum  += tnoise(x * (float)p / (float)period, y * (float)p / (float)period, p, seed + (unsigned)i * 7919u) * amp;
        norm += amp;
        amp  *= 0.5f;
        p    *= 2;
    }
    return norm > 0.0f ? sum / norm : 0.0f;
}

TexImg tg_alloc(int w, int h)
{
    TexImg img;
    img.w = w; img.h = h;
    img.px = (unsigned char *)calloc((size_t)w * (size_t)h * 4u, 1);
    return img;
}

void tg_free(TexImg *img)
{
    if (img->px) free(img->px);
    img->px = NULL; img->w = img->h = 0;
}

static void set_px(TexImg *img, int x, int y, float r, float g, float b, float a)
{
    unsigned char *p = img->px + ((size_t)y * (size_t)img->w + (size_t)x) * 4u;
    p[0] = (unsigned char)tclampf(r * 255.0f, 0.0f, 255.0f);
    p[1] = (unsigned char)tclampf(g * 255.0f, 0.0f, 255.0f);
    p[2] = (unsigned char)tclampf(b * 255.0f, 0.0f, 255.0f);
    p[3] = (unsigned char)tclampf(a * 255.0f, 0.0f, 255.0f);
}

// Sobel the height field into a tangent space normal map; spec goes in alpha.
static TexImg height_to_normal(const float *height, const float *spec, int size, float strength)
{
    TexImg n = tg_alloc(size, size);
    for (int y = 0; y < size; y++) {
        for (int x = 0; x < size; x++) {
            int xm = (x - 1 + size) % size, xp = (x + 1) % size;
            int ym = (y - 1 + size) % size, yp = (y + 1) % size;

            float tl = height[ym * size + xm], t = height[ym * size + x], tr = height[ym * size + xp];
            float l  = height[y  * size + xm],                            r  = height[y  * size + xp];
            float bl = height[yp * size + xm], b = height[yp * size + x], br = height[yp * size + xp];

            float dx = (tr + 2.0f * r + br) - (tl + 2.0f * l + bl);
            float dy = (bl + 2.0f * b + br) - (tl + 2.0f * t + tr);

            float nx = -dx * strength;
            float ny = -dy * strength;
            float nz = 1.0f;
            float len = sqrtf(nx * nx + ny * ny + nz * nz);
            nx /= len; ny /= len; nz /= len;

            float s = spec ? spec[y * size + x] : 0.25f;
            set_px(&n, x, y, nx * 0.5f + 0.5f, ny * 0.5f + 0.5f, nz * 0.5f + 0.5f, s);
        }
    }
    return n;
}

// ------------------------------------------------------------- the surfaces

static void gen_asphalt(TexImg *a, float *h, float *s, int size, unsigned seed)
{
    for (int y = 0; y < size; y++) {
        for (int x = 0; x < size; x++) {
            float fx = (float)x / (float)size * 8.0f, fy = (float)y / (float)size * 8.0f;
            float grain  = tfbm(fx * 6.0f, fy * 6.0f, 48, 4, seed);
            float mottle = tfbm(fx, fy, 8, 3, seed + 11u);
            float patch  = tfbm(fx * 0.5f, fy * 0.5f, 4, 2, seed + 31u);

            // cracks: ridged noise pinched to thin dark veins
            float veins = fabsf(tfbm(fx * 1.5f, fy * 1.5f, 12, 3, seed + 57u) - 0.5f) * 2.0f;
            float crack = tclampf(1.0f - veins * 11.0f, 0.0f, 1.0f);

            float tone = 0.135f + grain * 0.075f + mottle * 0.045f;
            if (patch > 0.62f) tone += 0.035f;                 // old repair patch
            tone -= crack * 0.055f;

            set_px(a, x, y, tone, tone * 1.01f, tone * 1.07f, 0.0f);
            h[y * size + x] = grain * 0.45f + mottle * 0.18f - crack * 0.12f;
            s[y * size + x] = 0.10f + patch * 0.22f;           // faint wet sheen
        }
    }
}

static void gen_sidewalk(TexImg *a, float *h, float *s, int size, unsigned seed)
{
    int slab = size / 6;
    for (int y = 0; y < size; y++) {
        for (int x = 0; x < size; x++) {
            int sx = x / slab, sy = y / slab;
            int inx = x % slab, iny = y % slab;
            float grout = (inx < 2 || iny < 2) ? 1.0f : 0.0f;

            float slab_tone = 0.40f + thash(sx, sy, seed) * 0.10f;
            float speck = tfbm((float)x / (float)size * 40.0f, (float)y / (float)size * 40.0f, 64, 3, seed + 5u);
            float stain = tfbm((float)x / (float)size * 3.0f, (float)y / (float)size * 3.0f, 4, 3, seed + 71u);

            float tone = slab_tone + speck * 0.10f - stain * 0.09f;
            if (grout > 0.5f) tone *= 0.78f;

            // chipped edges
            float edge = (inx < 4 || iny < 4 || inx > slab - 5 || iny > slab - 5) ? 1.0f : 0.0f;
            if (edge > 0.5f && speck > 0.62f) tone *= 0.85f;

            set_px(a, x, y, tone * 1.02f, tone, tone * 0.96f, 0.0f);
            h[y * size + x] = (grout > 0.5f ? -1.0f : 0.0f) + speck * 0.28f;
            s[y * size + x] = 0.13f;
        }
    }
}

static void gen_brick(TexImg *a, float *h, float *s, int size, unsigned seed)
{
    int bh = size / 12;          // brick height
    int bw = size / 5;           // brick width
    int mortar = 2;
    for (int y = 0; y < size; y++) {
        int row = y / bh;
        int offset = (row & 1) ? bw / 2 : 0;
        for (int x = 0; x < size; x++) {
            int bx = ((x + offset) % size) / bw;
            int inx = ((x + offset) % size) % bw, iny = y % bh;
            int is_mortar = (inx < mortar || iny < mortar);

            float noise = tfbm((float)x / (float)size * 30.0f, (float)y / (float)size * 30.0f, 48, 3, seed + 3u);
            float grime = tfbm((float)x / (float)size * 2.0f, (float)y / (float)size * 4.0f, 4, 3, seed + 91u);

            float r, g, b, hh, sp;
            if (is_mortar) {
                float t = 0.52f + noise * 0.12f;
                r = t; g = t * 0.98f; b = t * 0.93f;
                hh = -1.0f; sp = 0.06f;
            } else {
                float v = thash(bx, row, seed);
                float base = 0.30f + v * 0.16f;
                r = base + 0.16f + noise * 0.09f;
                g = base * 0.55f + noise * 0.06f;
                b = base * 0.42f + noise * 0.05f;
                if (v > 0.88f) { r *= 0.72f; g *= 0.78f; b *= 0.86f; }   // the odd dark brick
                hh = 0.35f + noise * 0.4f; sp = 0.10f;
            }
            float soot = tclampf(grime * 1.3f - 0.35f, 0.0f, 1.0f) * 0.55f;
            r = tlerp(r, 0.14f, soot); g = tlerp(g, 0.13f, soot); b = tlerp(b, 0.13f, soot);

            set_px(a, x, y, r, g, b, 0.0f);
            h[y * size + x] = hh;
            s[y * size + x] = sp;
        }
    }
}

static void gen_concrete(TexImg *a, float *h, float *s, int size, unsigned seed)
{
    for (int y = 0; y < size; y++) {
        for (int x = 0; x < size; x++) {
            float fx = (float)x / (float)size, fy = (float)y / (float)size;
            float coarse = tfbm(fx * 5.0f, fy * 5.0f, 8, 4, seed);
            float fine   = tfbm(fx * 40.0f, fy * 40.0f, 64, 3, seed + 17u);
            // rain streaks running down the wall
            float streak = tfbm(fx * 26.0f, fy * 1.2f, 32, 3, seed + 45u);
            float streak_mask = tclampf((streak - 0.52f) * 3.4f, 0.0f, 1.0f) * tclampf(fy * 1.4f, 0.0f, 1.0f);

            float tone = 0.44f + coarse * 0.13f + fine * 0.07f;
            tone -= streak_mask * 0.13f;

            // panel seams every half texture
            int seam = ((x % (size / 2)) < 2 || (y % (size / 2)) < 2) ? 1 : 0;
            if (seam) tone *= 0.80f;

            set_px(a, x, y, tone * 1.01f, tone, tone * 0.97f, 0.0f);
            h[y * size + x] = fine * 0.5f + coarse * 0.2f - (seam ? 1.0f : 0.0f);
            s[y * size + x] = 0.09f;
        }
    }
}

static void gen_facade(TexImg *a, float *h, float *s, int size, unsigned seed)
{
    int cols = 3, rows = 4;
    int cw = size / cols, ch = size / rows;
    for (int y = 0; y < size; y++) {
        for (int x = 0; x < size; x++) {
            int cx = x / cw, cy = y / ch;
            int inx = x % cw, iny = y % ch;
            int frame = (inx < 4 || iny < 4 || inx > cw - 5 || iny > ch - 5);

            float lit_roll = thash(cx, cy, seed);
            int   lit = lit_roll > 0.62f;
            float flick = thash(cx * 3 + 1, cy * 7 + 2, seed + 3u);

            float r, g, b, em = 0.0f, hh, sp;
            if (frame) {
                float t = 0.16f + thash(cx, cy, seed + 9u) * 0.04f;
                r = t; g = t; b = t * 1.05f;
                hh = 0.9f; sp = 0.20f;
            } else {
                // glass: dark blue reflection gradient, warm interior when lit
                float grad = (float)iny / (float)ch;
                r = 0.055f + grad * 0.03f;
                g = 0.075f + grad * 0.045f;
                b = 0.115f + grad * 0.075f;
                if (lit) {
                    float warm = 0.55f + flick * 0.45f;
                    r = tlerp(r, 0.98f, warm * 0.85f);
                    g = tlerp(g, 0.80f, warm * 0.80f);
                    b = tlerp(b, 0.50f, warm * 0.70f);
                    em = 0.55f + warm * 0.45f;
                    // silhouettes of furniture in the window
                    if (iny > ch * 4 / 5 && thash(x / 10, cy, seed + 21u) > 0.80f) {
                        r *= 0.45f; g *= 0.43f; b *= 0.40f; em *= 0.45f;
                    }
                }
                hh = -0.35f; sp = 0.85f;
            }
            set_px(a, x, y, r, g, b, em);
            h[y * size + x] = hh;
            s[y * size + x] = sp;
        }
    }
}

static void gen_roof(TexImg *a, float *h, float *s, int size, unsigned seed)
{
    for (int y = 0; y < size; y++) {
        for (int x = 0; x < size; x++) {
            float fx = (float)x / (float)size, fy = (float)y / (float)size;
            float gravel = tfbm(fx * 60.0f, fy * 60.0f, 96, 3, seed);
            float tar    = tfbm(fx * 4.0f, fy * 4.0f, 8, 3, seed + 13u);
            float tone = 0.10f + gravel * 0.13f + tar * 0.05f;
            set_px(a, x, y, tone, tone * 0.98f, tone * 0.95f, 0.0f);
            h[y * size + x] = gravel * 0.9f;
            s[y * size + x] = 0.05f;
        }
    }
}

static void gen_metal(TexImg *a, float *h, float *s, int size, unsigned seed)
{
    int rib = size / 16;
    for (int y = 0; y < size; y++) {
        for (int x = 0; x < size; x++) {
            float inx = (float)(x % rib) / (float)rib;
            float ridge = sinf(inx * 3.14159265f);
            float scratch = tfbm((float)x / (float)size * 50.0f, (float)y / (float)size * 8.0f, 64, 3, seed);
            float rust = tclampf(tfbm((float)x / (float)size * 3.0f, (float)y / (float)size * 3.0f, 4, 3, seed + 61u) * 1.6f - 0.75f, 0.0f, 1.0f);

            float tone = 0.30f + ridge * 0.16f + scratch * 0.07f;
            float r = tone, g = tone, b = tone * 1.04f;
            r = tlerp(r, 0.34f, rust); g = tlerp(g, 0.16f, rust); b = tlerp(b, 0.08f, rust);

            set_px(a, x, y, r, g, b, 0.0f);
            h[y * size + x] = ridge * 1.2f + scratch * 0.15f;
            s[y * size + x] = 0.45f * (1.0f - rust);
        }
    }
}

static void gen_grass(TexImg *a, float *h, float *s, int size, unsigned seed)
{
    for (int y = 0; y < size; y++) {
        for (int x = 0; x < size; x++) {
            float fx = (float)x / (float)size, fy = (float)y / (float)size;
            float blades = tfbm(fx * 70.0f, fy * 70.0f, 96, 3, seed);
            float clump  = tfbm(fx * 6.0f, fy * 6.0f, 8, 3, seed + 23u);
            float dirt   = tclampf(tfbm(fx * 3.0f, fy * 3.0f, 4, 3, seed + 37u) * 1.7f - 0.85f, 0.0f, 1.0f);

            float g = 0.20f + clump * 0.14f + blades * 0.10f;
            float r = g * 0.55f, b = g * 0.40f;
            r = tlerp(r, 0.26f, dirt); g = tlerp(g, 0.20f, dirt); b = tlerp(b, 0.14f, dirt);

            set_px(a, x, y, r, g, b, 0.0f);
            h[y * size + x] = blades * 0.7f;
            s[y * size + x] = 0.04f;
        }
    }
}

static void gen_neon(TexImg *a, float *h, float *s, int size, unsigned seed, float hr, float hg, float hb)
{
    for (int y = 0; y < size; y++) {
        for (int x = 0; x < size; x++) {
            float fx = (float)x / (float)size, fy = (float)y / (float)size;
            // a bright bar with a soft falloff, plus tube ends
            float band = 1.0f - tclampf(fabsf(fy - 0.5f) * 3.4f, 0.0f, 1.0f);
            float pulse = 0.85f + 0.15f * tnoise(fx * 8.0f, 0.0f, 8, seed);
            float glow = band * band * pulse;
            float edge = tclampf(1.0f - fabsf(fx - 0.5f) * 2.05f, 0.0f, 1.0f);
            glow *= tclampf(edge * 3.0f, 0.0f, 1.0f);

            float r = hr * glow + 0.02f, g = hg * glow + 0.02f, b = hb * glow + 0.025f;
            set_px(a, x, y, r, g, b, glow);
            h[y * size + x] = band * 0.3f;
            s[y * size + x] = 0.6f;
        }
    }
}

// A shop unit: dark frame, plate glass, warm interior, shelves in silhouette.
static void gen_shop(TexImg *a, float *h, float *s, int size, unsigned seed)
{
    for (int y = 0; y < size; y++) {
        for (int x = 0; x < size; x++) {
            float fx = (float)x / (float)size, fy = (float)y / (float)size;
            int frame = (fx < 0.05f || fx > 0.95f || fy < 0.04f || fy > 0.90f);
            int mullion = (fabsf(fx - 0.5f) < 0.018f) || (fabsf(fy - 0.62f) < 0.014f);
            int door = (fx > 0.62f && fx < 0.86f && fy > 0.12f);

            float r, g, b, em = 0.0f, hh, sp;
            if (frame || mullion) {
                float t = 0.13f + tfbm(fx * 20.0f, fy * 20.0f, 32, 2, seed) * 0.05f;
                r = t; g = t; b = t * 1.06f; hh = 1.0f; sp = 0.3f;
            } else {
                // interior: warm light falling off toward the back of the shop
                float depth = 1.0f - fy * 0.55f;
                float glow = 0.55f + 0.45f * tfbm(fx * 5.0f, fy * 5.0f, 8, 3, seed + 5u);
                r = 0.72f * depth * glow;
                g = 0.60f * depth * glow;
                b = 0.40f * depth * glow;
                em = 0.52f * depth * glow;

                // shelving and stock, blocked in as silhouettes
                float shelf = fmodf(fy * 6.0f, 1.0f);
                if (fy < 0.55f && shelf < 0.34f && tnoise(fx * 12.0f, floorf(fy * 6.0f), 16, seed + 9u) > 0.42f) {
                    r *= 0.30f; g *= 0.30f; b *= 0.32f; em *= 0.22f;
                }
                if (door) { r *= 0.72f; g *= 0.74f; b *= 0.80f; em *= 0.6f; }
                hh = -0.4f; sp = 0.75f;
            }
            set_px(a, x, y, r, g, b, em);
            h[y * size + x] = hh;
            s[y * size + x] = sp;
        }
    }
}

// A lit sign board: bright bars standing in for lettering.
static void gen_sign(TexImg *a, float *h, float *s, int size, unsigned seed)
{
    float hue = thash(3, 7, seed);
    float cr = 0.35f + hue * 0.65f, cg = 0.35f + thash(11, 5, seed) * 0.6f, cb = 0.4f + thash(2, 9, seed) * 0.6f;

    for (int y = 0; y < size; y++) {
        for (int x = 0; x < size; x++) {
            float fx = (float)x / (float)size, fy = (float)y / (float)size;
            int border = (fx < 0.04f || fx > 0.96f || fy < 0.08f || fy > 0.92f);

            float r = 0.05f, g = 0.05f, b = 0.06f, em = 0.0f;
            if (!border && fy > 0.30f && fy < 0.70f) {
                // word-shaped blocks with gaps
                float cell = fx * 9.0f;
                float block = tnoise(floorf(cell) + 0.5f, 1.0f, 9, seed + 3u);
                float within = fmodf(cell, 1.0f);
                if (block > 0.34f && within > 0.12f && within < 0.88f) {
                    r = cr; g = cg; b = cb; em = 1.0f;
                }
            }
            if (border) { r = 0.10f; g = 0.10f; b = 0.11f; }
            set_px(a, x, y, r, g, b, em);
            h[y * size + x] = border ? 0.8f : 0.0f;
            s[y * size + x] = 0.35f;
        }
    }
}

// Striped canvas awning.
static void gen_awning(TexImg *a, float *h, float *s, int size, unsigned seed)
{
    float base_r = 0.55f + thash(1, 1, seed) * 0.4f;
    float base_g = 0.18f + thash(2, 2, seed) * 0.45f;
    float base_b = 0.18f + thash(3, 3, seed) * 0.45f;

    for (int y = 0; y < size; y++) {
        for (int x = 0; x < size; x++) {
            float fx = (float)x / (float)size, fy = (float)y / (float)size;
            int stripe = ((int)(fx * 8.0f)) & 1;
            float wear = tfbm(fx * 12.0f, fy * 12.0f, 16, 3, seed);
            float r, g, b;
            if (stripe) { r = base_r; g = base_g; b = base_b; }
            else        { r = 0.82f; g = 0.80f; b = 0.76f; }
            float grime = tclampf(tfbm(fx * 3.0f, fy * 3.0f, 4, 3, seed + 7u) * 1.4f - 0.55f, 0.0f, 1.0f);
            r = tlerp(r, 0.22f, grime * 0.5f) * (0.9f + wear * 0.2f);
            g = tlerp(g, 0.21f, grime * 0.5f) * (0.9f + wear * 0.2f);
            b = tlerp(b, 0.20f, grime * 0.5f) * (0.9f + wear * 0.2f);
            set_px(a, x, y, r, g, b, 0.0f);
            // gentle ribbing across the canvas
            h[y * size + x] = sinf(fx * 8.0f * 3.14159f) * 0.35f + wear * 0.2f;
            s[y * size + x] = 0.12f;
        }
    }
}

static void gen_tile(TexImg *a, float *h, float *s, int size, unsigned seed)
{
    int t = size / 8;
    for (int y = 0; y < size; y++) {
        for (int x = 0; x < size; x++) {
            int inx = x % t, iny = y % t;
            int grout = (inx < 2 || iny < 2);
            float marble = tfbm((float)x / (float)size * 9.0f, (float)y / (float)size * 9.0f, 16, 4, seed);
            float vein = tclampf(1.0f - fabsf(marble - 0.5f) * 9.0f, 0.0f, 1.0f);
            float tone = 0.55f + marble * 0.16f + vein * 0.14f;
            if (grout) tone *= 0.55f;
            set_px(a, x, y, tone * 1.01f, tone, tone * 0.98f, 0.0f);
            h[y * size + x] = grout ? -1.0f : vein * 0.1f;
            s[y * size + x] = grout ? 0.1f : 0.55f;
        }
    }
}

// ------------------------------------------------------- people and clothing

static void gen_skin(TexImg *a, float *h, float *s, int size, unsigned seed)
{
    for (int y = 0; y < size; y++) {
        for (int x = 0; x < size; x++) {
            float fx = (float)x / (float)size, fy = (float)y / (float)size;
            float pores = tfbm(fx * 60.0f, fy * 60.0f, 96, 3, seed);
            float blotch = tfbm(fx * 7.0f, fy * 7.0f, 8, 3, seed + 13u);
            float tone = 0.86f + pores * 0.10f + blotch * 0.08f;
            set_px(a, x, y, tone, tone * 0.965f, tone * 0.935f, 0.0f);
            h[y * size + x] = pores * 0.35f;
            s[y * size + x] = 0.16f + blotch * 0.08f;
        }
    }
}

static void gen_denim(TexImg *a, float *h, float *s, int size, unsigned seed)
{
    for (int y = 0; y < size; y++) {
        for (int x = 0; x < size; x++) {
            float fx = (float)x / (float)size, fy = (float)y / (float)size;
            // grain along the diagonal, from noise rather than a sine, so it
            // does not moire when the texture is minified on a moving limb
            float grain = tfbm((fx + fy) * 26.0f, (fx - fy) * 26.0f, 32, 3, seed);
            float slub  = tfbm(fx * 9.0f, fy * 9.0f, 16, 3, seed + 17u);
            float fade  = tfbm(fx * 2.5f, fy * 2.5f, 4, 2, seed + 31u);
            float wear  = tclampf(fade * 1.8f - 0.9f, 0.0f, 1.0f);

            float base = 0.88f + grain * 0.10f + slub * 0.06f;
            base = tlerp(base, 1.16f, wear * 0.45f);
            set_px(a, x, y, base * 0.84f, base * 0.93f, base * 1.12f, 0.0f);
            h[y * size + x] = grain * 0.30f + slub * 0.12f;
            s[y * size + x] = 0.09f;
        }
    }
}

static void gen_leather(TexImg *a, float *h, float *s, int size, unsigned seed)
{
    for (int y = 0; y < size; y++) {
        for (int x = 0; x < size; x++) {
            float fx = (float)x / (float)size, fy = (float)y / (float)size;
            float grain = tfbm(fx * 34.0f, fy * 34.0f, 48, 4, seed);
            float creases = fabsf(tfbm(fx * 9.0f, fy * 9.0f, 16, 3, seed + 7u) - 0.5f) * 2.0f;
            float crease = tclampf(1.0f - creases * 12.0f, 0.0f, 1.0f);
            float sheen = tfbm(fx * 3.0f, fy * 3.0f, 4, 2, seed + 19u);

            float tone = 0.86f + grain * 0.12f - crease * 0.08f;
            set_px(a, x, y, tone * 1.02f, tone * 0.98f, tone * 0.96f, 0.0f);
            h[y * size + x] = grain * 0.28f - crease * 0.22f;
            s[y * size + x] = 0.38f + sheen * 0.26f;      // leather catches the streetlights
        }
    }
}

static void gen_cloth(TexImg *a, float *h, float *s, int size, unsigned seed)
{
    for (int y = 0; y < size; y++) {
        for (int x = 0; x < size; x++) {
            float fx = (float)x / (float)size, fy = (float)y / (float)size;
            float fuzz = tfbm(fx * 40.0f, fy * 40.0f, 48, 3, seed);
            float nap  = tfbm(fx * 11.0f, fy * 11.0f, 16, 3, seed + 5u);
            float soil = tclampf(tfbm(fx * 2.5f, fy * 2.5f, 4, 3, seed + 23u) * 1.5f - 0.8f, 0.0f, 1.0f);

            float tone = 0.92f + fuzz * 0.07f + nap * 0.05f;
            tone = tlerp(tone, 0.72f, soil * 0.35f);
            set_px(a, x, y, tone, tone * 0.995f, tone * 0.985f, 0.0f);
            h[y * size + x] = fuzz * 0.22f + nap * 0.10f;
            s[y * size + x] = 0.06f;
        }
    }
}

static void gen_hair(TexImg *a, float *h, float *s, int size, unsigned seed)
{
    for (int y = 0; y < size; y++) {
        for (int x = 0; x < size; x++) {
            float fx = (float)x / (float)size, fy = (float)y / (float)size;
            float strands = tfbm(fx * 80.0f, fy * 9.0f, 96, 3, seed);
            float clump = tfbm(fx * 14.0f, fy * 5.0f, 16, 3, seed + 3u);
            float tone = 0.62f + strands * 0.34f + clump * 0.18f;
            set_px(a, x, y, tone, tone * 0.96f, tone * 0.92f, 0.0f);
            h[y * size + x] = strands * 0.9f;
            s[y * size + x] = 0.22f + clump * 0.2f;
        }
    }
}

// ------------------------------------------------------------------ builder

TexMaterial tg_build(TexKind kind, int size, unsigned seed)
{
    TexMaterial m;
    memset(&m, 0, sizeof(m));
    m.albedo = tg_alloc(size, size);

    float *h = (float *)calloc((size_t)size * (size_t)size, sizeof(float));
    float *s = (float *)calloc((size_t)size * (size_t)size, sizeof(float));

    float strength = 2.0f;
    switch (kind) {
        case TG_ASPHALT:  gen_asphalt(&m.albedo, h, s, size, seed);  strength = 0.55f; break;
        case TG_SIDEWALK: gen_sidewalk(&m.albedo, h, s, size, seed); strength = 0.85f; break;
        case TG_BRICK:    gen_brick(&m.albedo, h, s, size, seed);    strength = 2.4f; break;
        case TG_CONCRETE: gen_concrete(&m.albedo, h, s, size, seed); strength = 1.1f; break;
        case TG_FACADE:   gen_facade(&m.albedo, h, s, size, seed);   strength = 2.6f; m.emissive = 1; break;
        case TG_ROOF:     gen_roof(&m.albedo, h, s, size, seed);     strength = 1.4f; break;
        case TG_METAL:    gen_metal(&m.albedo, h, s, size, seed);    strength = 2.2f; break;
        case TG_GRASS:    gen_grass(&m.albedo, h, s, size, seed);    strength = 1.0f; break;
        case TG_NEON_RED: gen_neon(&m.albedo, h, s, size, seed, 1.0f, 0.16f, 0.22f); m.emissive = 1; break;
        case TG_NEON_BLUE:gen_neon(&m.albedo, h, s, size, seed, 0.22f, 0.55f, 1.0f); m.emissive = 1; break;
        case TG_NEON_GREEN:gen_neon(&m.albedo, h, s, size, seed, 0.28f, 1.0f, 0.42f); m.emissive = 1; break;
        case TG_SHOP:     gen_shop(&m.albedo, h, s, size, seed);   strength = 2.0f; m.emissive = 1; break;
        case TG_SIGN:     gen_sign(&m.albedo, h, s, size, seed);   strength = 1.4f; m.emissive = 1; break;
        case TG_AWNING:   gen_awning(&m.albedo, h, s, size, seed); strength = 1.5f; break;
        case TG_SKIN:     gen_skin(&m.albedo, h, s, size, seed);    strength = 0.5f; break;
        case TG_DENIM:    gen_denim(&m.albedo, h, s, size, seed);   strength = 0.35f; break;
        case TG_LEATHER:  gen_leather(&m.albedo, h, s, size, seed); strength = 0.60f; break;
        case TG_CLOTH:    gen_cloth(&m.albedo, h, s, size, seed);   strength = 0.30f; break;
        case TG_HAIR:     gen_hair(&m.albedo, h, s, size, seed);    strength = 1.3f; break;
        case TG_TILE:     gen_tile(&m.albedo, h, s, size, seed);     strength = 1.6f; break;
        default:          gen_concrete(&m.albedo, h, s, size, seed); break;
    }

    m.normal = height_to_normal(h, s, size, strength);
    free(h);
    free(s);
    return m;
}

void tg_free_material(TexMaterial *m)
{
    tg_free(&m->albedo);
    tg_free(&m->normal);
}

static const char *kAlbedoNames[TG_COUNT] = {
    "T_ASPHLT", "T_SIDEWK", "T_BRICK", "T_CONCRT", "T_FACADE",
    "T_ROOF",   "T_METAL",  "T_GRASS", "T_NEONR",  "T_NEONB", "T_NEONG",
    "T_TILE",   "T_SHOP",   "T_SIGN",  "T_AWNING",
    "T_SKIN",   "T_DENIM",  "T_LEATH", "T_CLOTH", "T_HAIR"
};
static const char *kNormalNames[TG_COUNT] = {
    "N_ASPHLT", "N_SIDEWK", "N_BRICK", "N_CONCRT", "N_FACADE",
    "N_ROOF",   "N_METAL",  "N_GRASS", "N_NEONR",  "N_NEONB", "N_NEONG",
    "N_TILE",   "N_SHOP",   "N_SIGN",  "N_AWNING",
    "N_SKIN",   "N_DENIM",  "N_LEATH", "N_CLOTH", "N_HAIR"
};

const char *tg_lump_name(TexKind kind){ return kAlbedoNames[(int)kind % TG_COUNT]; }
const char *tg_normal_lump_name(TexKind kind){ return kNormalNames[(int)kind % TG_COUNT]; }
