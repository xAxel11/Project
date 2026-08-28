// Binary layout of the city lumps inside gang.wad. Shared by the packer
// (tools/makewad.c) and the runtime so both agree on the bytes.
#ifndef CITYDATA_H
#define CITYDATA_H

#include <stdint.h>

#define CITY_VERSION 3

enum {
    BLK_BUILDINGS = 0,
    BLK_PARK,
    BLK_LOT,
    BLK_LANDMARK
};

enum {
    PROP_STREETLIGHT = 0,
    PROP_NEON,
    PROP_HYDRANT,
    PROP_BENCH,
    PROP_TREE,
    PROP_BARRIER,
    PROP_DUMPSTER
};

enum {
    LM_HIDEOUT = 0,
    LM_GUNSHOP,
    LM_STORE,
    LM_GARAGE,
    LM_DROP,
    LM_STASH,
    LM_BANK,
    LM_DOCKS,
    LM_CALLOWAY,
    LM_COUNT
};

typedef struct {
    int32_t version;
    int32_t grid_w, grid_h;
    float   block_size;      // block pitch, road included
    float   road_width;
    int32_t num_buildings;
    int32_t num_props;
    int32_t num_landmarks;
    int32_t pad;
} CityHeader;

typedef struct {
    float   x, z;            // centre on the ground plane
    float   w, d;            // footprint
    float   h;               // height
    int32_t wall_tex;
    int32_t roof_tex;
    int32_t seed;
    int32_t flags;           // 1 = landmark shell, 2 = has a door
    float   door_x, door_z;  // where the door faces, if any
} BuildingRec;

typedef struct {
    float   x, z, yaw;
    int32_t kind;
    int32_t param;
} PropRec;

typedef struct {
    char    name[16];
    float   x, z, yaw;
    int32_t kind;
} LandmarkRec;

#endif // CITYDATA_H
