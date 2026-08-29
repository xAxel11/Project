// The city: loaded from gang.wad, merged into one mesh per material, and
// queried for collision by everything that walks or drives on it.
#ifndef CITY_H
#define CITY_H

#include "raylib.h"
#include "wad.h"
#include "texgen.h"
#include "citydata.h"

typedef struct {
    float x0, z0, x1, z1;   // footprint on the ground plane
    float h;                // height, for line of sight
} Solid;

#define CGRID_CELL 16.0f
#define CGRID_MAX  48

typedef struct {
    int count;
    int idx[CGRID_MAX];
} CityCell;

typedef struct {
    Wad wad;
    CityHeader head;
    const BuildingRec *buildings;
    const PropRec     *props;
    const LandmarkRec *marks;
    const int32_t     *blocks;

    Texture2D tex[TG_COUNT];
    Texture2D norm[TG_COUNT];
    Material  mat[TG_COUNT];
    Mesh      mesh[TG_COUNT];
    int       has_mesh[TG_COUNT];

    Solid    *solids;
    int       nsolids;
    CityCell *cells;
    int       cell_w, cell_h;
    float     origin;        // world coordinate of cell 0
    float     extent;        // half size of the city

    int       nlights;
} City;

typedef void (*ProgressFn)(const char *stage, float t);

int   city_load(City *c, const char *wad_path, ProgressFn progress);
void  city_unload(City *c);
void  city_draw(City *c);
void  city_draw_reflected(City *c);   // skips the ground itself

int   city_blocked(const City *c, float x, float z, float r);
Vector3 city_slide(const City *c, Vector3 from, Vector3 to, float r);
int   city_los(const City *c, Vector3 a, Vector3 b);
int   city_on_road(const City *c, float x, float z);
Vector3 city_nearest_road(const City *c, Vector3 p);
Vector3 city_random_spawn(const City *c);
// Road network: intersections are the nodes traffic drives between.
Vector3 city_next_node(const City *c, Vector3 pos, float yaw);
const LandmarkRec *city_landmark(const City *c, int kind);

#endif // CITY_H
