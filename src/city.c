#include "city.h"
#include "render.h"
#include "mathx.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

// ------------------------------------------------------------------ loading

static Texture2D texture_from_lump(const Wad *wad, const char *name, int *emissive)
{
    Texture2D tex = { 0 };
    int size = 0;
    const unsigned char *lump = wad_get(wad, name, &size);
    if (!lump || size < (int)sizeof(WadTexHeader)) return tex;

    WadTexHeader th;
    memcpy(&th, lump, sizeof(th));
    if (emissive) *emissive = th.flags & 1;

    int bytes = th.width * th.height * 4;
    if (size < (int)sizeof(th) + bytes) return tex;

    Image img = { 0 };
    img.width = th.width;
    img.height = th.height;
    img.mipmaps = 1;
    img.format = PIXELFORMAT_UNCOMPRESSED_R8G8B8A8;
    img.data = malloc((size_t)bytes);
    memcpy(img.data, lump + sizeof(th), (size_t)bytes);

    tex = LoadTextureFromImage(img);
    UnloadImage(img);

    GenTextureMipmaps(&tex);
    SetTextureFilter(tex, TEXTURE_FILTER_TRILINEAR);
    SetTextureWrap(tex, TEXTURE_WRAP_REPEAT);
    return tex;
}

// ------------------------------------------------------------- spatial grid

static void grid_build(City *c)
{
    c->origin = -c->extent;
    c->cell_w = (int)((c->extent * 2.0f) / CGRID_CELL) + 2;
    c->cell_h = c->cell_w;
    c->cells = (CityCell *)calloc((size_t)c->cell_w * (size_t)c->cell_h, sizeof(CityCell));

    for (int i = 0; i < c->nsolids; i++) {
        Solid *s = &c->solids[i];
        int x0 = iclamp((int)((s->x0 - c->origin) / CGRID_CELL), 0, c->cell_w - 1);
        int x1 = iclamp((int)((s->x1 - c->origin) / CGRID_CELL), 0, c->cell_w - 1);
        int z0 = iclamp((int)((s->z0 - c->origin) / CGRID_CELL), 0, c->cell_h - 1);
        int z1 = iclamp((int)((s->z1 - c->origin) / CGRID_CELL), 0, c->cell_h - 1);
        for (int z = z0; z <= z1; z++) {
            for (int x = x0; x <= x1; x++) {
                CityCell *cell = &c->cells[z * c->cell_w + x];
                if (cell->count < CGRID_MAX) cell->idx[cell->count++] = i;
            }
        }
    }
}

static void push_solid(City *c, int *cap, float x0, float z0, float x1, float z1, float h)
{
    if (c->nsolids >= *cap) {
        *cap *= 2;
        c->solids = (Solid *)realloc(c->solids, (size_t)*cap * sizeof(Solid));
    }
    Solid *s = &c->solids[c->nsolids++];
    s->x0 = x0; s->z0 = z0; s->x1 = x1; s->z1 = z1; s->h = h;
}

// --------------------------------------------------------------- geometry

typedef struct { MeshBuilder mb; int used; } Batch;

static void ground_quad(MeshBuilder *mb, float x0, float z0, float x1, float z1,
                        float y, float uv_scale, Color col)
{
    float s = 1.0f / uv_scale;
    mb_quad(mb, v3(x0, y, z0), v3(x0, y, z1), v3(x1, y, z1), v3(x1, y, z0),
            v3(0, 1, 0), v3(1, 0, 0),
            x0 * s, z0 * s, x1 * s, z1 * s, col);
}

static void build_prop(City *c, Batch *batch, const PropRec *p, int *solid_cap)
{
    Color grey  = (Color){ 150, 152, 158, 255 };
    Color dark  = (Color){  80,  84,  92, 255 };
    Color green = (Color){ 120, 190, 110, 255 };
    Color brown = (Color){ 138, 100,  66, 255 };

    switch (p->kind) {
        case PROP_STREETLIGHT: {
            mb_box(&batch[TG_METAL].mb, v3(p->x, 3.0f, p->z), v3(0.28f, 6.0f, 0.28f), 2.0f, dark, 1);
            mb_box(&batch[TG_METAL].mb, v3(p->x, 6.05f, p->z + 0.6f), v3(0.24f, 0.2f, 1.4f), 2.0f, dark, 1);
            mb_box(&batch[TG_METAL].mb, v3(p->x, 5.85f, p->z + 1.25f), v3(0.7f, 0.22f, 0.7f), 1.0f,
                   (Color){ 255, 214, 150, 255 }, 0);
            batch[TG_METAL].used = 1;
            rnd_add_light(v3(p->x, 5.6f, p->z + 1.25f), v3(1.00f, 0.72f, 0.38f), 22.0f, 2.1f, 0);
            c->nlights++;
            break;
        }
        case PROP_NEON: {
            int blue = p->param ? 1 : 0;
            TexKind k = blue ? TG_NEON_BLUE : TG_NEON_RED;
            mb_box_yaw(&batch[k].mb, v3(p->x, 4.6f, p->z), v3(3.4f, 1.1f, 0.25f), p->yaw, 3.4f, WHITE);
            batch[k].used = 1;
            rnd_add_light(v3(p->x, 4.6f, p->z + 0.5f),
                          blue ? v3(0.30f, 0.62f, 1.0f) : v3(1.0f, 0.22f, 0.28f),
                          12.0f, 1.25f, 1);
            c->nlights++;
            break;
        }
        case PROP_HYDRANT:
            mb_box(&batch[TG_METAL].mb, v3(p->x, 0.45f, p->z), v3(0.42f, 0.9f, 0.42f), 1.0f,
                   (Color){ 190, 60, 50, 255 }, 1);
            batch[TG_METAL].used = 1;
            break;
        case PROP_BENCH:
            mb_box_yaw(&batch[TG_METAL].mb, v3(p->x, 0.45f, p->z), v3(2.0f, 0.14f, 0.6f), p->yaw, 1.0f, brown);
            mb_box_yaw(&batch[TG_METAL].mb, v3(p->x, 0.85f, p->z - 0.25f), v3(2.0f, 0.7f, 0.12f), p->yaw, 1.0f, brown);
            batch[TG_METAL].used = 1;
            break;
        case PROP_TREE: {
            float h = 4.0f + (float)(p->param % 3) * 1.4f;
            mb_box(&batch[TG_CONCRETE].mb, v3(p->x, h * 0.35f, p->z), v3(0.55f, h * 0.7f, 0.55f), 1.5f, brown, 1);
            batch[TG_CONCRETE].used = 1;
            mb_box(&batch[TG_GRASS].mb, v3(p->x, h * 0.9f, p->z), v3(3.2f, 2.6f, 3.2f), 2.0f, green, 0);
            mb_box(&batch[TG_GRASS].mb, v3(p->x, h * 1.35f, p->z), v3(2.1f, 1.6f, 2.1f), 2.0f, green, 0);
            batch[TG_GRASS].used = 1;
            push_solid(c, solid_cap, p->x - 0.5f, p->z - 0.5f, p->x + 0.5f, p->z + 0.5f, h);
            break;
        }
        case PROP_BARRIER:
            mb_box_yaw(&batch[TG_CONCRETE].mb, v3(p->x, 0.5f, p->z), v3(2.4f, 1.0f, 0.6f), p->yaw, 2.0f, grey);
            batch[TG_CONCRETE].used = 1;
            push_solid(c, solid_cap, p->x - 1.2f, p->z - 0.4f, p->x + 1.2f, p->z + 0.4f, 1.0f);
            break;
        case PROP_DUMPSTER:
            mb_box_yaw(&batch[TG_METAL].mb, v3(p->x, 0.8f, p->z), v3(2.6f, 1.6f, 1.5f), p->yaw, 2.0f,
                       (Color){ 70, 110, 80, 255 });
            batch[TG_METAL].used = 1;
            push_solid(c, solid_cap, p->x - 1.4f, p->z - 0.9f, p->x + 1.4f, p->z + 0.9f, 1.6f);
            break;
        default: break;
    }
}

// Places a box against a wall face. `along` runs across the face, `out` is
// how far it sticks into the street.
static void face_box(MeshBuilder *mb, float fx, float fz, float nx, float nz,
                     float along_off, float y, float along_size, float height,
                     float depth, float out, float uv, Color col)
{
    Vector3 centre, size;
    if (nx != 0.0f) {
        centre = v3(fx + nx * (out + depth * 0.5f), y, fz + along_off);
        size = v3(depth, height, along_size);
    } else {
        centre = v3(fx + along_off, y, fz + nz * (out + depth * 0.5f));
        size = v3(along_size, height, depth);
    }
    mb_box(mb, centre, size, uv, col, 1);
}

// Same, but the texture fits the panel's height exactly and tiles across it.
static void face_panel(MeshBuilder *mb, float fx, float fz, float nx, float nz,
                       float along_off, float y, float along_size, float height,
                       float depth, float out, float u_repeat, Color col)
{
    Vector3 centre, size;
    if (nx != 0.0f) {
        centre = v3(fx + nx * (out + depth * 0.5f), y, fz + along_off);
        size = v3(depth, height, along_size);
    } else {
        centre = v3(fx + along_off, y, fz + nz * (out + depth * 0.5f));
        size = v3(along_size, height, depth);
    }
    mb_box_uv(mb, centre, size, u_repeat, height, col, 1);
}

// Ground floor shopfront, sign band, awning, neon, air conditioning and the
// odd fire escape. This is what turns a box into a street.
static void dress_face(City *c, Batch *batch, const BuildingRec *b,
                       float nx, float nz, float width, unsigned seed)
{
    float fx = b->x + nx * b->w * 0.5f;
    float fz = b->z + nz * b->d * 0.5f;
    float usable = width - 1.0f;
    if (usable < 3.0f) return;

    unsigned rs = seed;
    #define RND ((float)((rs = rs * 1103515245u + 12345u) >> 8 & 0xFFFF) / 65535.0f)

    // Every shop gets its own colour, so a row of them does not read as one
    // texture repeated down the street.
    Color shop_tint = (Color){ (unsigned char)(215 + RND * 40), (unsigned char)(200 + RND * 55),
                               (unsigned char)(185 + RND * 70), 255 };
    static const Color kSignTints[8] = {
        { 255, 120, 150, 255 }, { 120, 200, 255, 255 }, { 255, 200, 110, 255 },
        { 150, 255, 170, 255 }, { 235, 140, 255, 255 }, { 255, 240, 200, 255 },
        { 255, 105, 90, 255 },  { 130, 235, 235, 255 }
    };
    Color sign_tint = kSignTints[(int)(RND * 8.0f) & 7];
    static const Color kAwningTints[6] = {
        { 235, 120, 110, 255 }, { 120, 180, 235, 255 }, { 235, 210, 130, 255 },
        { 130, 205, 150, 255 }, { 225, 225, 230, 255 }, { 200, 140, 200, 255 }
    };
    Color awning_tint = kAwningTints[(int)(RND * 6.0f) % 6];

    // --- shopfront glass, one unit per ~3.6m
    float shop_h = 3.4f;
    face_panel(&batch[TG_SHOP].mb, fx, fz, nx, nz, 0.0f, shop_h * 0.5f + 0.1f,
               usable, shop_h, 0.22f, 0.06f, 3.6f, shop_tint);
    batch[TG_SHOP].used = 1;

    // a warm pool of light on the pavement outside
    rnd_add_light(v3(fx + nx * 2.2f, 2.2f, fz + nz * 2.2f), v3(1.0f, 0.80f, 0.52f), 11.0f, 1.6f, 0);
    c->nlights++;

    // --- sign band above the glass
    face_panel(&batch[TG_SIGN].mb, fx, fz, nx, nz, 0.0f, shop_h + 0.65f,
               usable * 0.92f, 0.9f, 0.26f, 0.10f, 3.6f, sign_tint);
    batch[TG_SIGN].used = 1;
    rnd_add_light(v3(fx + nx * 1.3f, shop_h + 0.65f, fz + nz * 1.3f),
                  v3((float)sign_tint.r / 255.0f * 0.9f, (float)sign_tint.g / 255.0f * 0.9f,
                     (float)sign_tint.b / 255.0f * 0.9f), 8.0f, 1.0f, 0);
    c->nlights++;

    // --- awning over about half of them
    if (RND > 0.45f) {
        Color canvas = awning_tint;
        face_box(&batch[TG_AWNING].mb, fx, fz, nx, nz, 0.0f, shop_h + 0.06f,
                 usable * 0.86f, 0.16f, 1.6f, 0.10f, 2.2f, canvas);
        // valance hanging off the front edge
        face_box(&batch[TG_AWNING].mb, fx, fz, nx, nz, 0.0f, shop_h - 0.18f,
                 usable * 0.86f, 0.36f, 0.1f, 1.70f, 2.2f, canvas);
        batch[TG_AWNING].used = 1;
    }

    // --- projecting neon, the thing that makes a street feel like a street
    if (RND > 0.40f) {
        int which = (int)(RND * 3.0f) % 3;
        TexKind k = (which == 0) ? TG_NEON_RED : (which == 1) ? TG_NEON_BLUE : TG_NEON_GREEN;
        Vector3 col = (which == 0) ? v3(1.0f, 0.20f, 0.26f)
                    : (which == 1) ? v3(0.28f, 0.60f, 1.0f)
                                   : v3(0.32f, 1.0f, 0.46f);
        float sy = 5.2f + RND * 2.5f;
        float along = (RND - 0.5f) * usable * 0.6f;
        int vertical = (RND > 0.5f);

        if (vertical)
            face_box(&batch[k].mb, fx, fz, nx, nz, along, sy, 0.55f, 2.8f, 0.9f, 0.15f, 1.6f, WHITE);
        else
            face_box(&batch[k].mb, fx, fz, nx, nz, along, sy, 3.0f, 0.75f, 0.8f, 0.15f, 3.0f, WHITE);
        batch[k].used = 1;

        rnd_add_light(v3(fx + nx * 1.6f, sy, fz + nz * 1.6f), col, 13.0f, 1.5f, 1);
        c->nlights++;
    }

    // --- rubbish against the frontage
    int junk = (int)(RND * 3.0f);
    for (int i = 0; i < junk; i++) {
        float along = (RND - 0.5f) * usable * 0.85f;
        float pick = RND;
        if (pick > 0.55f) {
            face_box(&batch[TG_METAL].mb, fx, fz, nx, nz, along, 0.35f, 0.75f, 0.7f, 0.7f, 0.55f, 1.0f,
                     (Color){ 34, 36, 34, 255 });                        // bin bags
            face_box(&batch[TG_METAL].mb, fx, fz, nx, nz, along + 0.5f, 0.26f, 0.55f, 0.52f, 0.55f, 0.75f, 1.0f,
                     (Color){ 30, 32, 30, 255 });
        } else {
            face_box(&batch[TG_CONCRETE].mb, fx, fz, nx, nz, along, 0.30f, 0.7f, 0.6f, 0.6f, 0.6f, 1.0f,
                     (Color){ 150, 122, 84, 255 });                      // crates
            face_box(&batch[TG_CONCRETE].mb, fx, fz, nx, nz, along + 0.15f, 0.75f, 0.55f, 0.5f, 0.5f, 0.65f, 1.0f,
                     (Color){ 138, 112, 78, 255 });
            batch[TG_CONCRETE].used = 1;
        }
        batch[TG_METAL].used = 1;
    }

    // --- air conditioning boxes up the wall
    int units = (int)(RND * 3.0f);
    for (int i = 0; i < units; i++) {
        float uy = 5.5f + RND * fmaxf2(b->h - 8.0f, 1.0f);
        if (uy > b->h - 1.2f) continue;
        float along = (RND - 0.5f) * usable * 0.8f;
        face_box(&batch[TG_METAL].mb, fx, fz, nx, nz, along, uy, 0.85f, 0.65f, 0.55f, 0.0f, 1.0f,
                 (Color){ 120, 122, 126, 255 });
        batch[TG_METAL].used = 1;
    }

    // --- fire escape on the brick blocks
    if (b->wall_tex == TG_BRICK && b->h > 12.0f && RND > 0.55f) {
        float along = (RND - 0.5f) * usable * 0.5f;
        for (float y = 4.2f; y < b->h - 2.0f; y += 3.1f) {
            face_box(&batch[TG_METAL].mb, fx, fz, nx, nz, along, y, 2.6f, 0.10f, 1.5f, 0.0f, 1.2f,
                     (Color){ 58, 60, 64, 255 });                       // platform
            face_box(&batch[TG_METAL].mb, fx, fz, nx, nz, along, y + 0.5f, 2.6f, 0.08f, 0.08f, 1.42f, 1.0f,
                     (Color){ 66, 68, 72, 255 });                       // rail
            face_box(&batch[TG_METAL].mb, fx, fz, nx, nz, along + 1.1f, y + 1.55f, 0.5f, 3.0f, 0.08f, 1.15f, 1.0f,
                     (Color){ 52, 54, 58, 255 });                       // ladder run
        }
        batch[TG_METAL].used = 1;
    }
    #undef RND
}

int city_load(City *c, const char *wad_path, ProgressFn progress)
{
    memset(c, 0, sizeof(*c));

    if (progress) progress("opening gang.wad", 0.02f);
    if (!wad_open(&c->wad, wad_path)) return 0;

    int size = 0;
    const unsigned char *lump = wad_get(&c->wad, "CITYDAT", &size);
    if (!lump || size < (int)sizeof(CityHeader)) return 0;

    memcpy(&c->head, lump, sizeof(CityHeader));
    if (c->head.version != CITY_VERSION) {
        TraceLog(LOG_WARNING, "CITY: wad version %d, expected %d", c->head.version, CITY_VERSION);
        return 0;
    }

    const unsigned char *p = lump + sizeof(CityHeader);
    c->buildings = (const BuildingRec *)p;   p += (size_t)c->head.num_buildings * sizeof(BuildingRec);
    c->props     = (const PropRec *)p;       p += (size_t)c->head.num_props * sizeof(PropRec);
    c->marks     = (const LandmarkRec *)p;
    c->blocks    = (const int32_t *)wad_get(&c->wad, "CITYBLK", NULL);

    c->extent = c->head.block_size * (float)c->head.grid_w * 0.5f;

    // textures
    for (int i = 0; i < TG_COUNT; i++) {
        int emissive = 0;
        if (progress) progress("uploading materials", 0.05f + 0.45f * ((float)i / (float)TG_COUNT));
        c->tex[i]  = texture_from_lump(&c->wad, tg_lump_name((TexKind)i), &emissive);
        c->norm[i] = texture_from_lump(&c->wad, tg_normal_lump_name((TexKind)i), NULL);
        c->mat[i]  = rnd_material(c->tex[i], c->norm[i], emissive);
    }

    // geometry batches, one per material
    if (progress) progress("laying out the city", 0.55f);
    Batch *batch = (Batch *)calloc(TG_COUNT, sizeof(Batch));
    static const int kBatchVerts[TG_COUNT] = {
        60000,   // asphalt
        60000,   // sidewalk
        170000,  // brick
        170000,  // concrete
        170000,  // facade
        60000,   // roof
        220000,  // metal - fire escapes, AC units, poles
        40000,   // grass
        30000, 30000, 30000,   // neon red / blue / green
        110000,  // tile
        110000,  // shopfronts
        50000,   // signs
        50000    // awnings
    };
    for (int i = 0; i < TG_COUNT; i++) mb_init(&batch[i].mb, kBatchVerts[i]);

    int solid_cap = 512;
    c->solids = (Solid *)malloc((size_t)solid_cap * sizeof(Solid));

    float P = c->head.block_size;
    float R = c->head.road_width;
    int   G = c->head.grid_w;
    float half_plot = (P - R) * 0.5f;
    float edge = c->extent;

    // roads: full strips one way, gap-filling segments the other, so no coplanar overlap
    for (int i = 0; i <= G; i++) {
        float zc = ((float)i - 0.5f) * P - c->extent + P * 0.5f;
        zc = (((float)i - (float)(G - 1) * 0.5f) * P) - P * 0.5f;
        ground_quad(&batch[TG_ASPHALT].mb, -edge, zc - R * 0.5f, edge, zc + R * 0.5f, 0.0f, 8.0f, WHITE);
    }
    for (int i = 0; i <= G; i++) {
        float xc = (((float)i - (float)(G - 1) * 0.5f) * P) - P * 0.5f;
        for (int j = 0; j < G; j++) {
            float cz = ((float)j - (float)(G - 1) * 0.5f) * P;
            ground_quad(&batch[TG_ASPHALT].mb, xc - R * 0.5f, cz - half_plot, xc + R * 0.5f, cz + half_plot,
                        0.0f, 8.0f, WHITE);
        }
    }
    batch[TG_ASPHALT].used = 1;

    // lane markings, slightly proud of the asphalt
    for (int i = 0; i <= G; i++) {
        float zc = (((float)i - (float)(G - 1) * 0.5f) * P) - P * 0.5f;
        for (float x = -edge; x < edge; x += 6.0f)
            ground_quad(&batch[TG_TILE].mb, x, zc - 0.16f, x + 3.2f, zc + 0.16f, 0.02f, 3.0f,
                        (Color){ 220, 210, 150, 255 });
        float xc = zc;
        for (int j = 0; j < G; j++) {
            float cz = ((float)j - (float)(G - 1) * 0.5f) * P;
            for (float z = cz - half_plot; z < cz + half_plot; z += 6.0f)
                ground_quad(&batch[TG_TILE].mb, xc - 0.16f, z, xc + 0.16f, z + 3.2f, 0.02f, 3.0f,
                            (Color){ 220, 210, 150, 255 });
        }
    }
    batch[TG_TILE].used = 1;

    // block ground: sidewalk band plus the plot interior
    for (int gz = 0; gz < G; gz++) {
        for (int gx = 0; gx < G; gx++) {
            float cx = ((float)gx - (float)(G - 1) * 0.5f) * P;
            float cz = ((float)gz - (float)(G - 1) * 0.5f) * P;
            int kind = c->blocks ? c->blocks[gz * G + gx] : BLK_BUILDINGS;

            float inner = half_plot - 5.0f;

            // pavement as a band round the plot, not a plaza
            ground_quad(&batch[TG_SIDEWALK].mb, cx - half_plot, cz - half_plot, cx + half_plot, cz - inner, 0.06f, 3.0f, WHITE);
            ground_quad(&batch[TG_SIDEWALK].mb, cx - half_plot, cz + inner, cx + half_plot, cz + half_plot, 0.06f, 3.0f, WHITE);
            ground_quad(&batch[TG_SIDEWALK].mb, cx - half_plot, cz - inner, cx - inner, cz + inner, 0.06f, 3.0f, WHITE);
            ground_quad(&batch[TG_SIDEWALK].mb, cx + inner, cz - inner, cx + half_plot, cz + inner, 0.06f, 3.0f, WHITE);
            batch[TG_SIDEWALK].used = 1;

            // kerbstones along the road edge
            Color kerb_col = (Color){ 190, 190, 196, 255 };
            mb_box(&batch[TG_CONCRETE].mb, v3(cx, 0.07f, cz - half_plot), v3(half_plot * 2.0f, 0.15f, 0.36f), 1.2f, kerb_col, 1);
            mb_box(&batch[TG_CONCRETE].mb, v3(cx, 0.07f, cz + half_plot), v3(half_plot * 2.0f, 0.15f, 0.36f), 1.2f, kerb_col, 1);
            mb_box(&batch[TG_CONCRETE].mb, v3(cx - half_plot, 0.07f, cz), v3(0.36f, 0.15f, half_plot * 2.0f), 1.2f, kerb_col, 1);
            mb_box(&batch[TG_CONCRETE].mb, v3(cx + half_plot, 0.07f, cz), v3(0.36f, 0.15f, half_plot * 2.0f), 1.2f, kerb_col, 1);
            batch[TG_CONCRETE].used = 1;

            // traffic signals on alternating corners
            if (((gx + gz) & 1) == 0) {
                float lx = cx + half_plot - 1.3f, lz = cz - half_plot + 1.3f;
                Color pole = (Color){ 44, 46, 50, 255 };
                mb_box(&batch[TG_METAL].mb, v3(lx, 2.6f, lz), v3(0.20f, 5.2f, 0.20f), 2.0f, pole, 1);
                mb_box(&batch[TG_METAL].mb, v3(lx, 5.05f, lz - 1.5f), v3(0.15f, 0.15f, 3.0f), 2.0f, pole, 1);
                mb_box(&batch[TG_METAL].mb, v3(lx, 4.55f, lz - 2.8f), v3(0.34f, 0.95f, 0.30f), 1.0f,
                       (Color){ 24, 26, 28, 255 }, 1);
                mb_box(&batch[TG_METAL].mb, v3(lx, 4.24f, lz - 2.97f), v3(0.20f, 0.20f, 0.06f), 1.0f,
                       (Color){ 120, 255, 150, 255 }, 1);
                batch[TG_METAL].used = 1;
                rnd_add_light(v3(lx, 4.24f, lz - 3.2f), v3(0.30f, 0.95f, 0.45f), 6.0f, 0.9f, 0);
                c->nlights++;
            }

            if (kind == BLK_PARK) {
                ground_quad(&batch[TG_GRASS].mb, cx - inner, cz - inner, cx + inner, cz + inner,
                            0.08f, 6.0f, WHITE);
                batch[TG_GRASS].used = 1;
            } else {
                // service yard behind the shopfronts
                ground_quad(&batch[TG_ASPHALT].mb, cx - inner, cz - inner, cx + inner, cz + inner,
                            0.07f, 8.0f, (Color){ 176, 176, 182, 255 });
            }
        }
    }

    // buildings
    if (progress) progress("raising the blocks", 0.70f);
    for (int i = 0; i < c->head.num_buildings; i++) {
        const BuildingRec *b = &c->buildings[i];
        int wall = iclamp(b->wall_tex, 0, TG_COUNT - 1);
        int roof = iclamp(b->roof_tex, 0, TG_COUNT - 1);

        unsigned s = (unsigned)b->seed;
        float tint = 0.80f + 0.20f * ((float)(s & 0xFF) / 255.0f);
        Color col = (Color){ (unsigned char)(255 * tint), (unsigned char)(252 * tint),
                             (unsigned char)(248 * tint), 255 };

        float uv = (wall == TG_FACADE) ? 11.0f : 4.5f;
        mb_box(&batch[wall].mb, v3(b->x, b->h * 0.5f, b->z), v3(b->w, b->h, b->d), uv, col, 1);
        batch[wall].used = 1;

        // roof slab and a parapet lip
        mb_box(&batch[roof].mb, v3(b->x, b->h + 0.15f, b->z), v3(b->w + 0.5f, 0.3f, b->d + 0.5f), 4.0f, WHITE, 1);
        batch[roof].used = 1;

        push_solid(c, &solid_cap, b->x - b->w * 0.5f, b->z - b->d * 0.5f,
                                  b->x + b->w * 0.5f, b->z + b->d * 0.5f, b->h);

        // which of this building's walls front a street
        {
            float P2 = c->head.block_size;
            int G2 = c->head.grid_w;
            int gx = (int)roundf(b->x / P2 + (float)(G2 - 1) * 0.5f);
            int gz = (int)roundf(b->z / P2 + (float)(G2 - 1) * 0.5f);
            float bcx = ((float)gx - (float)(G2 - 1) * 0.5f) * P2;
            float bcz = ((float)gz - (float)(G2 - 1) * 0.5f) * P2;
            float plot = (P2 - c->head.road_width) * 0.5f;
            float reach = plot - 7.0f;

            if (b->x + b->w * 0.5f >  bcx + reach) dress_face(c, batch, b,  1.0f, 0.0f, b->d, s + 11u);
            if (b->x - b->w * 0.5f <  bcx - reach) dress_face(c, batch, b, -1.0f, 0.0f, b->d, s + 29u);
            if (b->z + b->d * 0.5f >  bcz + reach) dress_face(c, batch, b, 0.0f,  1.0f, b->w, s + 47u);
            if (b->z - b->d * 0.5f <  bcz - reach) dress_face(c, batch, b, 0.0f, -1.0f, b->w, s + 71u);
        }

        // a lit doorway on landmark buildings
        if (b->flags & 2) {
            mb_box(&batch[TG_TILE].mb, v3(b->door_x, 1.4f, b->door_z + 0.15f), v3(3.0f, 2.8f, 0.3f), 2.0f,
                   (Color){ 240, 225, 190, 255 }, 1);
            rnd_add_light(v3(b->door_x, 2.6f, b->door_z + 1.4f), v3(1.0f, 0.86f, 0.62f), 11.0f, 1.5f, 0);
            c->nlights++;
        }
    }

    // props
    if (progress) progress("hanging the lights", 0.85f);
    for (int i = 0; i < c->head.num_props; i++)
        build_prop(c, batch, &c->props[i], &solid_cap);

    for (int i = 0; i < TG_COUNT; i++) {
        if (batch[i].used && batch[i].mb.count > 0) {
            c->mesh[i] = mb_finish(&batch[i].mb);
            c->has_mesh[i] = 1;
        } else {
            mb_free(&batch[i].mb);
        }
    }
    free(batch);

    if (progress) progress("indexing collision", 0.95f);
    grid_build(c);

    TraceLog(LOG_INFO, "CITY: %d buildings, %d props, %d solids, %d lights",
             c->head.num_buildings, c->head.num_props, c->nsolids, c->nlights);
    return 1;
}

void city_unload(City *c)
{
    for (int i = 0; i < TG_COUNT; i++) {
        if (c->has_mesh[i]) UnloadMesh(c->mesh[i]);
        if (c->tex[i].id) UnloadTexture(c->tex[i]);
        if (c->norm[i].id) UnloadTexture(c->norm[i]);
    }
    free(c->solids);
    free(c->cells);
    wad_close(&c->wad);
    memset(c, 0, sizeof(*c));
}

// How mirror-like each surface is once the rain has been through.
static float material_wetness(int kind)
{
    switch (kind) {
        case TG_ASPHALT:  return 0.95f;
        case TG_SIDEWALK: return 0.34f;
        case TG_TILE:     return 0.45f;
        case TG_GRASS:    return 0.0f;
        default:          return 0.0f;
    }
}

void city_draw(City *c)
{
    Matrix id = MatrixIdentity();
    rnd_set_uv_scale(1.0f, 1.0f);
    for (int i = 0; i < TG_COUNT; i++) {
        if (!c->has_mesh[i]) continue;
        rnd_set_wetness(material_wetness(i));
        DrawMesh(c->mesh[i], c->mat[i], id);
    }
    rnd_set_wetness(0.0f);
}

// The mirrored pass: everything except the ground planes, which would just
// reflect themselves.
void city_draw_reflected(City *c)
{
    Matrix id = MatrixIdentity();
    rnd_set_uv_scale(1.0f, 1.0f);
    rnd_set_wetness(0.0f);
    for (int i = 0; i < TG_COUNT; i++) {
        if (!c->has_mesh[i]) continue;
        if (i == TG_ASPHALT || i == TG_SIDEWALK || i == TG_GRASS) continue;
        DrawMesh(c->mesh[i], c->mat[i], id);
    }
}

// -------------------------------------------------------------- collision

static const CityCell *cell_at(const City *c, float x, float z)
{
    int cx = (int)((x - c->origin) / CGRID_CELL);
    int cz = (int)((z - c->origin) / CGRID_CELL);
    if (cx < 0 || cz < 0 || cx >= c->cell_w || cz >= c->cell_h) return NULL;
    return &c->cells[cz * c->cell_w + cx];
}

int city_blocked(const City *c, float x, float z, float r)
{
    if (x < -c->extent + 1.0f || x > c->extent - 1.0f) return 1;
    if (z < -c->extent + 1.0f || z > c->extent - 1.0f) return 1;

    for (int oz = -1; oz <= 1; oz++) {
        for (int ox = -1; ox <= 1; ox++) {
            const CityCell *cell = cell_at(c, x + (float)ox * CGRID_CELL, z + (float)oz * CGRID_CELL);
            if (!cell) continue;
            for (int i = 0; i < cell->count; i++) {
                const Solid *s = &c->solids[cell->idx[i]];
                float nx = fclampf(x, s->x0, s->x1);
                float nz = fclampf(z, s->z0, s->z1);
                float dx = x - nx, dz = z - nz;
                if (dx * dx + dz * dz < r * r) return 1;
            }
        }
    }
    return 0;
}

Vector3 city_slide(const City *c, Vector3 from, Vector3 to, float r)
{
    Vector3 out = from;
    Vector3 try_x = v3(to.x, to.y, from.z);
    if (!city_blocked(c, try_x.x, try_x.z, r)) out.x = to.x;
    Vector3 try_z = v3(out.x, to.y, to.z);
    if (!city_blocked(c, try_z.x, try_z.z, r)) out.z = to.z;
    out.y = to.y;
    return out;
}

int city_los(const City *c, Vector3 a, Vector3 b)
{
    float dist = v3_dist_flat(a, b);
    if (dist < 0.001f) return 1;
    int steps = (int)(dist / 1.2f) + 1;
    if (steps > 140) steps = 140;
    float eye = (a.y + b.y) * 0.5f;
    for (int i = 1; i < steps; i++) {
        float t = (float)i / (float)steps;
        float x = flerpf(a.x, b.x, t);
        float z = flerpf(a.z, b.z, t);
        const CityCell *cell = cell_at(c, x, z);
        if (!cell) continue;
        for (int k = 0; k < cell->count; k++) {
            const Solid *s = &c->solids[cell->idx[k]];
            if (s->h < eye) continue;
            if (x >= s->x0 && x <= s->x1 && z >= s->z0 && z <= s->z1) return 0;
        }
    }
    return 1;
}

int city_on_road(const City *c, float x, float z)
{
    float P = c->head.block_size, R = c->head.road_width;
    float half_plot = (P - R) * 0.5f;
    float ox = fmodf(fabsf(x + c->extent), P);
    float oz = fmodf(fabsf(z + c->extent), P);
    // roads sit at the block boundary; plots occupy the middle of each period
    float bx = fabsf(ox - P * 0.5f), bz = fabsf(oz - P * 0.5f);
    return (bx > half_plot * 0.98f) || (bz > half_plot * 0.98f);
}

Vector3 city_nearest_road(const City *c, Vector3 p)
{
    float P = c->head.block_size;
    float gx = roundf((p.x + P * 0.5f) / P) * P - P * 0.5f;
    float gz = roundf((p.z + P * 0.5f) / P) * P - P * 0.5f;
    if (fabsf(p.x - gx) < fabsf(p.z - gz)) return v3(gx, p.y, p.z);
    return v3(p.x, p.y, gz);
}

Vector3 city_random_spawn(const City *c)
{
    float P = c->head.block_size;
    int G = c->head.grid_w;
    for (int attempt = 0; attempt < 32; attempt++) {
        int i = irand(0, G);
        float line = (((float)i - (float)(G - 1) * 0.5f) * P) - P * 0.5f;
        float along = frandrange(-c->extent + 8.0f, c->extent - 8.0f);
        Vector3 p = (irand(0, 1)) ? v3(along, 0.0f, line) : v3(line, 0.0f, along);
        if (!city_blocked(c, p.x, p.z, 1.2f)) return p;
    }
    return v3(0.0f, 0.0f, 0.0f);
}

// The next junction a car heading this way should aim for. Mostly straight
// on, sometimes a turn, never a U-turn, and always offset into the near lane.
Vector3 city_next_node(const City *c, Vector3 pos, float yaw)
{
    int G = c->head.grid_w;
    float P = c->head.block_size;

    int i = iclamp((int)roundf((pos.x + P * 0.5f) / P + (float)(G - 1) * 0.5f), 0, G);
    int j = iclamp((int)roundf((pos.z + P * 0.5f) / P + (float)(G - 1) * 0.5f), 0, G);

    Vector3 fwd = yaw_forward(yaw);
    int along_x = fabsf(fwd.x) > fabsf(fwd.z);
    int step = (along_x ? (fwd.x > 0.0f ? 1 : -1) : (fwd.z > 0.0f ? 1 : -1));

    float roll = frand01();
    int ni = i, nj = j;
    if (roll < 0.60f) {
        if (along_x) ni = i + step; else nj = j + step;
    } else {
        int turn = (frand01() > 0.5f) ? 1 : -1;
        if (along_x) nj = j + turn; else ni = i + turn;
    }

    if (ni < 0 || ni > G || nj < 0 || nj > G) {   // hit the edge, turn instead
        ni = iclamp(i + (along_x ? 0 : ((frand01() > 0.5f) ? 1 : -1)), 0, G);
        nj = iclamp(j + (along_x ? ((frand01() > 0.5f) ? 1 : -1) : 0), 0, G);
    }

    float gx = ((float)ni - (float)(G - 1) * 0.5f) * P - P * 0.5f;
    float gz = ((float)nj - (float)(G - 1) * 0.5f) * P - P * 0.5f;

    Vector3 goal = v3(gx, 0.0f, gz);
    Vector3 dir = Vector3Normalize(Vector3Subtract(goal, v3(pos.x, 0.0f, pos.z)));
    Vector3 right = v3(dir.z, 0.0f, -dir.x);
    return Vector3Add(goal, Vector3Scale(right, 3.4f));         // keep to one side
}

const LandmarkRec *city_landmark(const City *c, int kind)
{
    for (int i = 0; i < c->head.num_landmarks; i++)
        if (c->marks[i].kind == kind) return &c->marks[i];
    return (c->head.num_landmarks > 0) ? &c->marks[0] : NULL;
}
