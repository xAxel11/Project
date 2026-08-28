// A real id-style WAD archive: 12 byte header, lump directory at the tail.
// Everything the game needs at runtime - textures, city data, the story
// script, weapon tables - lives in one gang.wad built by tools/makewad.c.
#ifndef WAD_H
#define WAD_H

#include <stdint.h>
#include <stddef.h>

#define WAD_MAGIC "GWAD"
#define WAD_NAME_LEN 8

typedef struct {
    char    magic[4];        // "GWAD"
    int32_t numlumps;
    int32_t infotableofs;
} WadHeader;

typedef struct {
    int32_t filepos;
    int32_t size;
    char    name[WAD_NAME_LEN];   // not null terminated when full
} WadLump;

typedef struct {
    unsigned char *data;     // whole archive, read once
    size_t         size;
    WadLump       *lumps;    // points into data
    int            count;
} Wad;

// A texture lump: raw RGBA8 with a tiny header so the loader knows the size.
typedef struct {
    int32_t width;
    int32_t height;
    int32_t flags;           // 1 = has emissive alpha channel
    int32_t reserved;
} WadTexHeader;

int   wad_open(Wad *wad, const char *path);
void  wad_close(Wad *wad);
int   wad_find(const Wad *wad, const char *name);              // -1 if absent
const unsigned char *wad_get(const Wad *wad, const char *name, int *out_size);
const char *wad_lump_name(const Wad *wad, int index, char out[WAD_NAME_LEN + 1]);

#endif // WAD_H
