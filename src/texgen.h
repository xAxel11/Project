// Procedural material generation.
//
// The game ships no image files. Every surface in the city is synthesised
// here - albedo plus a height field that is differentiated into a tangent
// space normal map - and baked into gang.wad at build time.
//
//   albedo RGB = colour, A = emissive mask (lit windows, neon)
//   normal RGB = tangent space normal, A = specular intensity
#ifndef TEXGEN_H
#define TEXGEN_H

typedef struct {
    int w, h;
    unsigned char *px;      // RGBA8, w*h*4 bytes
} TexImg;

typedef enum {
    TG_ASPHALT = 0,
    TG_SIDEWALK,
    TG_BRICK,
    TG_CONCRETE,
    TG_FACADE,        // office glass with lit windows in the emissive channel
    TG_ROOF,
    TG_METAL,
    TG_GRASS,
    TG_NEON_RED,
    TG_NEON_BLUE,
    TG_NEON_GREEN,
    TG_TILE,          // interior floor
    TG_SHOP,          // ground floor plate glass, lit from inside
    TG_SIGN,          // illuminated sign board
    TG_AWNING,        // striped canvas
    TG_SKIN,          // faces and hands
    TG_DENIM,         // jeans
    TG_LEATHER,       // jackets, vests, boots
    TG_CLOTH,         // hoodies, shirts, canvas
    TG_HAIR,          // hair and beards
    TG_COUNT
} TexKind;

typedef struct {
    TexImg albedo;
    TexImg normal;
    int    emissive;      // albedo alpha carries an emissive mask
} TexMaterial;

TexImg   tg_alloc(int w, int h);
void     tg_free(TexImg *img);
TexMaterial tg_build(TexKind kind, int size, unsigned seed);
void     tg_free_material(TexMaterial *m);
const char *tg_lump_name(TexKind kind);       // 8 char albedo lump name
const char *tg_normal_lump_name(TexKind kind);

#endif // TEXGEN_H
