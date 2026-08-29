// makewad - builds gang.wad
//
// Everything the game loads at runtime is generated here: every texture is
// synthesised procedurally, the city is laid out block by block, and the
// story script and weapon tables are packed alongside them. Run by build.bat
// / build.sh before the game is compiled.
//
//   makewad <out.wad> [--dump-dir <dir>]

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <stdint.h>

#include "../src/wad.h"
#include "../src/texgen.h"
#include "../src/citydata.h"

// ------------------------------------------------------------ lump assembly

#define MAX_LUMPS 128

typedef struct {
    char           name[WAD_NAME_LEN];
    unsigned char *data;
    int            size;
} Pending;

static Pending g_lumps[MAX_LUMPS];
static int     g_count;

static void add_lump(const char *name, const void *data, int size)
{
    if (g_count >= MAX_LUMPS) { fprintf(stderr, "too many lumps\n"); exit(1); }
    Pending *p = &g_lumps[g_count++];
    memset(p->name, 0, WAD_NAME_LEN);
    for (int i = 0; i < WAD_NAME_LEN && name[i]; i++) p->name[i] = name[i];
    p->data = (unsigned char *)malloc((size_t)size);
    memcpy(p->data, data, (size_t)size);
    p->size = size;
}

static void add_text_lump(const char *name, const char *text)
{
    add_lump(name, text, (int)strlen(text));
}

static void write_wad(const char *path)
{
    FILE *f = fopen(path, "wb");
    if (!f) { fprintf(stderr, "cannot write %s\n", path); exit(1); }

    WadHeader h;
    memcpy(h.magic, WAD_MAGIC, 4);
    h.numlumps = g_count;
    h.infotableofs = 0;
    fwrite(&h, sizeof(h), 1, f);

    WadLump *dir = (WadLump *)calloc((size_t)g_count, sizeof(WadLump));
    for (int i = 0; i < g_count; i++) {
        dir[i].filepos = (int32_t)ftell(f);
        dir[i].size = g_lumps[i].size;
        memcpy(dir[i].name, g_lumps[i].name, WAD_NAME_LEN);
        fwrite(g_lumps[i].data, 1, (size_t)g_lumps[i].size, f);
    }

    h.infotableofs = (int32_t)ftell(f);
    fwrite(dir, sizeof(WadLump), (size_t)g_count, f);
    fseek(f, 0, SEEK_SET);
    fwrite(&h, sizeof(h), 1, f);
    fclose(f);

    long total = 0;
    for (int i = 0; i < g_count; i++) total += g_lumps[i].size;
    printf("  %s: %d lumps, %ld KB payload\n", path, g_count, total / 1024);
    free(dir);
}

// ----------------------------------------------------------------- textures

static void add_texture_lump(const char *name, TexImg *img, int emissive)
{
    int bytes = img->w * img->h * 4;
    int total = (int)sizeof(WadTexHeader) + bytes;
    unsigned char *buf = (unsigned char *)malloc((size_t)total);

    WadTexHeader th;
    th.width = img->w;
    th.height = img->h;
    th.flags = emissive ? 1 : 0;
    th.reserved = 0;
    memcpy(buf, &th, sizeof(th));
    memcpy(buf + sizeof(th), img->px, (size_t)bytes);

    add_lump(name, buf, total);
    free(buf);
}

// 24 bit BMP, for eyeballing the generator output during development
static void dump_bmp(const char *path, TexImg *img)
{
    FILE *f = fopen(path, "wb");
    if (!f) return;
    int row = (img->w * 3 + 3) & ~3;
    int datasize = row * img->h;
    unsigned char header[54];
    memset(header, 0, sizeof(header));
    header[0] = 'B'; header[1] = 'M';
    int filesize = 54 + datasize;
    memcpy(header + 2, &filesize, 4);
    int offset = 54; memcpy(header + 10, &offset, 4);
    int hdrsize = 40; memcpy(header + 14, &hdrsize, 4);
    memcpy(header + 18, &img->w, 4);
    memcpy(header + 22, &img->h, 4);
    short planes = 1, bpp = 24;
    memcpy(header + 26, &planes, 2);
    memcpy(header + 28, &bpp, 2);
    memcpy(header + 34, &datasize, 4);
    fwrite(header, 1, 54, f);

    unsigned char *line = (unsigned char *)calloc((size_t)row, 1);
    for (int y = img->h - 1; y >= 0; y--) {
        for (int x = 0; x < img->w; x++) {
            unsigned char *p = img->px + ((size_t)y * img->w + x) * 4;
            line[x * 3 + 0] = p[2];
            line[x * 3 + 1] = p[1];
            line[x * 3 + 2] = p[0];
        }
        fwrite(line, 1, (size_t)row, f);
    }
    free(line);
    fclose(f);
}

// --------------------------------------------------------------- city build

#define GRID 7
#define BLOCK_SIZE 64.0f
#define ROAD_WIDTH 16.0f

static BuildingRec g_buildings[512];
static int         g_nbuild;
static PropRec     g_props[2048];
static int         g_nprops;
static LandmarkRec g_marks[LM_COUNT];
static int         g_nmarks;

static unsigned g_seed = 20260828u;
static unsigned xrand(void)
{
    g_seed ^= g_seed << 13; g_seed ^= g_seed >> 17; g_seed ^= g_seed << 5;
    return g_seed;
}
static float frand(void){ return (float)(xrand() & 0xFFFFFF) / (float)0xFFFFFF; }
static float frange(float a, float b){ return a + (b - a) * frand(); }

static void push_building(float x, float z, float w, float d, float h,
                          int wall, int roof, int flags, float dx, float dz)
{
    if (g_nbuild >= 512) return;
    BuildingRec *b = &g_buildings[g_nbuild++];
    b->x = x; b->z = z; b->w = w; b->d = d; b->h = h;
    b->wall_tex = wall; b->roof_tex = roof;
    b->seed = (int32_t)(xrand() & 0x7FFFFFFF);
    b->flags = flags;
    b->door_x = dx; b->door_z = dz;
}

static void push_prop(float x, float z, float yaw, int kind, int param)
{
    if (g_nprops >= 2048) return;
    PropRec *p = &g_props[g_nprops++];
    p->x = x; p->z = z; p->yaw = yaw; p->kind = kind; p->param = param;
}

static void push_mark(const char *name, int kind, float x, float z, float yaw)
{
    if (g_nmarks >= LM_COUNT) return;
    LandmarkRec *m = &g_marks[g_nmarks++];
    memset(m->name, 0, sizeof(m->name));
    snprintf(m->name, sizeof(m->name), "%s", name);
    m->x = x; m->z = z; m->yaw = yaw; m->kind = kind;
}

static float block_centre(int i){ return ((float)i - (float)(GRID - 1) * 0.5f) * BLOCK_SIZE; }

// One ordinary city block. Buildings on the perimeter are pushed flush to the
// pavement so the street is walled on both sides - that enclosure is most of
// what makes a place feel like a city rather than a car park with towers.
static void build_block(float cx, float cz)
{
    float half = (BLOCK_SIZE - ROAD_WIDTH) * 0.5f - 5.0f;
    int cells = (frand() > 0.45f) ? 2 : 3;
    float cell = (half * 2.0f) / (float)cells;
    float gap = 0.7f;

    for (int gz = 0; gz < cells; gz++) {
        for (int gx = 0; gx < cells; gx++) {
            int on_edge = (gx == 0 || gx == cells - 1 || gz == 0 || gz == cells - 1);
            if (!on_edge && frand() > 0.55f) continue;      // courtyards behind the frontage
            if (on_edge && frand() > 0.94f) continue;       // the occasional missing tooth

            float x0 = cx - half + cell * (float)gx + gap;
            float x1 = x0 + cell - gap * 2.0f;
            float z0 = cz - half + cell * (float)gz + gap;
            float z1 = z0 + cell - gap * 2.0f;

            if (gx == 0)          x0 = cx - half;
            if (gx == cells - 1)  x1 = cx + half;
            if (gz == 0)          z0 = cz - half;
            if (gz == cells - 1)  z1 = cz + half;

            float bx = (x0 + x1) * 0.5f, bz = (z0 + z1) * 0.5f;
            float w = x1 - x0, d = z1 - z0;

            float h = frange(11.0f, 30.0f);
            if (frand() > 0.80f) h = frange(30.0f, 54.0f);
            if (!on_edge) h = frange(8.0f, 18.0f);

            int wall = TG_BRICK;
            float roll = frand();
            if (roll > 0.70f) wall = TG_FACADE;
            else if (roll > 0.42f) wall = TG_CONCRETE;
            if (h > 30.0f && frand() > 0.35f) wall = TG_FACADE;

            push_building(bx, bz, w, d, h, wall, TG_ROOF, 0, 0.0f, 0.0f);
        }
    }
}

static void build_park(float cx, float cz)
{
    float half = (BLOCK_SIZE - ROAD_WIDTH) * 0.5f - 6.0f;
    int trees = 10 + (int)(frand() * 10.0f);
    for (int i = 0; i < trees; i++)
        push_prop(cx + frange(-half, half), cz + frange(-half, half), frange(0.0f, 6.28f), PROP_TREE, (int)(frand() * 3.0f));
    for (int i = 0; i < 4; i++)
        push_prop(cx + frange(-half * 0.7f, half * 0.7f), cz + frange(-half * 0.7f, half * 0.7f),
                  frange(0.0f, 6.28f), PROP_BENCH, 0);
}

static void build_lot(float cx, float cz)
{
    float half = (BLOCK_SIZE - ROAD_WIDTH) * 0.5f - 6.0f;
    for (int i = 0; i < 6; i++)
        push_prop(cx + frange(-half, half), cz + frange(-half, half), frange(0.0f, 6.28f), PROP_BARRIER, 0);
    push_prop(cx + half * 0.6f, cz - half * 0.6f, 0.0f, PROP_DUMPSTER, 0);
}

// A landmark block: one wide shell with a door on the south face.
static void build_landmark(float cx, float cz, const char *name, int kind, float height, int wall)
{
    float half = (BLOCK_SIZE - ROAD_WIDTH) * 0.5f - 5.0f;
    float w = half * 1.6f, d = half * 1.3f;
    float door_z = cz + d * 0.5f;
    push_building(cx, cz, w, d, height, wall, TG_ROOF, 1 | 2, cx, door_z);
    push_mark(name, kind, cx, door_z + 2.2f, 0.0f);

    push_prop(cx, door_z + 0.35f, 0.0f, PROP_NEON, (kind == LM_GUNSHOP || kind == LM_STORE) ? 0 : 1);
    push_prop(cx - w * 0.35f, door_z + 1.0f, 0.0f, PROP_HYDRANT, 0);
}

static void generate_city(void)
{
    // Which blocks are special. Everything else is filled with generic stock.
    struct { int gx, gz, kind; const char *name; float h; int wall; } specials[] = {
        { 1, 1, LM_HIDEOUT,  "HIDEOUT",  14.0f, TG_BRICK    },
        { 5, 1, LM_GUNSHOP,  "GUNSHOP",  12.0f, TG_METAL    },
        { 1, 5, LM_STORE,    "STORE",    10.0f, TG_BRICK    },
        { 3, 5, LM_GARAGE,   "GARAGE",   11.0f, TG_METAL    },
        { 5, 5, LM_DROP,     "DROP",      9.0f, TG_CONCRETE },
        { 5, 3, LM_STASH,    "STASH",    16.0f, TG_BRICK    },
        { 3, 3, LM_BANK,     "BANK",     30.0f, TG_FACADE   },
        { 0, 6, LM_DOCKS,    "DOCKS",     8.0f, TG_METAL    },
        { 1, 3, LM_CALLOWAY, "CALLOWAY", 22.0f, TG_CONCRETE },
    };
    int nspecial = (int)(sizeof(specials) / sizeof(specials[0]));

    static int32_t kind_flat[GRID * GRID];
    int kind_grid[GRID][GRID];
    for (int z = 0; z < GRID; z++)
        for (int x = 0; x < GRID; x++)
            kind_grid[z][x] = (frand() > 0.86f) ? BLK_PARK : ((frand() > 0.90f) ? BLK_LOT : BLK_BUILDINGS);

    for (int i = 0; i < nspecial; i++)
        kind_grid[specials[i].gz][specials[i].gx] = BLK_LANDMARK;

    for (int gz = 0; gz < GRID; gz++)
        for (int gx = 0; gx < GRID; gx++)
            kind_flat[gz * GRID + gx] = kind_grid[gz][gx];
    add_lump("CITYBLK", kind_flat, (int)sizeof(kind_flat));

    for (int gz = 0; gz < GRID; gz++) {
        for (int gx = 0; gx < GRID; gx++) {
            float cx = block_centre(gx), cz = block_centre(gz);
            switch (kind_grid[gz][gx]) {
                case BLK_PARK: build_park(cx, cz); break;
                case BLK_LOT:  build_lot(cx, cz);  break;
                case BLK_LANDMARK: {
                    for (int i = 0; i < nspecial; i++) {
                        if (specials[i].gx == gx && specials[i].gz == gz) {
                            build_landmark(cx, cz, specials[i].name, specials[i].kind,
                                           specials[i].h, specials[i].wall);
                            break;
                        }
                    }
                    break;
                }
                default: build_block(cx, cz); break;
            }
        }
    }

    // Street furniture along every kerb.
    float kerb = (BLOCK_SIZE - ROAD_WIDTH) * 0.5f - 1.5f;
    for (int gz = 0; gz < GRID; gz++) {
        for (int gx = 0; gx < GRID; gx++) {
            float cx = block_centre(gx), cz = block_centre(gz);
            push_prop(cx - kerb, cz - kerb, 0.0f, PROP_STREETLIGHT, 0);
            push_prop(cx + kerb, cz - kerb, 0.0f, PROP_STREETLIGHT, 0);
            if (gz == GRID - 1) {
                push_prop(cx - kerb, cz + kerb, 0.0f, PROP_STREETLIGHT, 0);
                push_prop(cx + kerb, cz + kerb, 0.0f, PROP_STREETLIGHT, 0);
            }
            if ((gx + gz) % 3 == 0) push_prop(cx + kerb * 0.4f, cz - kerb, 0.0f, PROP_HYDRANT, 0);
            if ((gx + gz) % 4 == 1) push_prop(cx - kerb * 0.5f, cz + kerb, 1.57f, PROP_DUMPSTER, 0);
        }
    }
}

static void write_city_lumps(void)
{
    CityHeader h;
    h.version = CITY_VERSION;
    h.grid_w = GRID; h.grid_h = GRID;
    h.block_size = BLOCK_SIZE;
    h.road_width = ROAD_WIDTH;
    h.num_buildings = g_nbuild;
    h.num_props = g_nprops;
    h.num_landmarks = g_nmarks;
    h.pad = 0;

    int total = (int)sizeof(CityHeader)
              + g_nbuild * (int)sizeof(BuildingRec)
              + g_nprops * (int)sizeof(PropRec)
              + g_nmarks * (int)sizeof(LandmarkRec);

    unsigned char *buf = (unsigned char *)malloc((size_t)total);
    unsigned char *w = buf;
    memcpy(w, &h, sizeof(h)); w += sizeof(h);
    memcpy(w, g_buildings, (size_t)g_nbuild * sizeof(BuildingRec)); w += g_nbuild * sizeof(BuildingRec);
    memcpy(w, g_props, (size_t)g_nprops * sizeof(PropRec)); w += g_nprops * sizeof(PropRec);
    memcpy(w, g_marks, (size_t)g_nmarks * sizeof(LandmarkRec));

    add_lump("CITYDAT", buf, total);
    free(buf);
    printf("  city: %d buildings, %d props, %d landmarks\n", g_nbuild, g_nprops, g_nmarks);
}

// -------------------------------------------------------------------- main

extern const char *kStoryScript;
extern const char *kWeaponTable;

int main(int argc, char **argv)
{
    const char *out = (argc > 1) ? argv[1] : "gang.wad";
    const char *dump = NULL;
    for (int i = 2; i < argc - 1; i++)
        if (strcmp(argv[i], "--dump-dir") == 0) dump = argv[i + 1];

    printf("makewad: building %s\n", out);

    const int SIZE = 384;
    for (int k = 0; k < TG_COUNT; k++) {
        // clothing tiles over small surfaces and never gets a close look
        int size = (k >= TG_SKIN) ? 192 : SIZE;
        TexMaterial m = tg_build((TexKind)k, size, 1000u + (unsigned)k * 137u);
        add_texture_lump(tg_lump_name((TexKind)k), &m.albedo, m.emissive);
        add_texture_lump(tg_normal_lump_name((TexKind)k), &m.normal, 0);
        if (dump) {
            char path[512];
            snprintf(path, sizeof(path), "%s/%s.bmp", dump, tg_lump_name((TexKind)k));
            dump_bmp(path, &m.albedo);
            snprintf(path, sizeof(path), "%s/%s.bmp", dump, tg_normal_lump_name((TexKind)k));
            dump_bmp(path, &m.normal);
        }
        tg_free_material(&m);
    }
    printf("  textures: %d materials (world %dpx, clothing 192px)\n", TG_COUNT, SIZE);

    generate_city();
    write_city_lumps();

    add_text_lump("STORY", kStoryScript);
    add_text_lump("WEAPONS", kWeaponTable);

    write_wad(out);
    return 0;
}
