#include "wad.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int name_eq(const char *lump_name, const char *wanted)
{
    for (int i = 0; i < WAD_NAME_LEN; i++) {
        char a = lump_name[i];
        char b = wanted[i] ? wanted[i] : '\0';
        if (a >= 'a' && a <= 'z') a = (char)(a - 32);
        if (b >= 'a' && b <= 'z') b = (char)(b - 32);
        if (a != b) return 0;
        if (!b) return 1;
    }
    return 1;
}

int wad_open(Wad *wad, const char *path)
{
    memset(wad, 0, sizeof(*wad));

    FILE *f = fopen(path, "rb");
    if (!f) return 0;

    fseek(f, 0, SEEK_END);
    long len = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (len < (long)sizeof(WadHeader)) { fclose(f); return 0; }

    wad->data = (unsigned char *)malloc((size_t)len);
    if (!wad->data) { fclose(f); return 0; }
    if (fread(wad->data, 1, (size_t)len, f) != (size_t)len) {
        fclose(f); free(wad->data); wad->data = NULL; return 0;
    }
    fclose(f);
    wad->size = (size_t)len;

    WadHeader *h = (WadHeader *)wad->data;
    if (memcmp(h->magic, WAD_MAGIC, 4) != 0) { wad_close(wad); return 0; }
    if (h->numlumps <= 0 || h->infotableofs < 0) { wad_close(wad); return 0; }
    if ((size_t)h->infotableofs + (size_t)h->numlumps * sizeof(WadLump) > wad->size) {
        wad_close(wad); return 0;
    }

    wad->lumps = (WadLump *)(wad->data + h->infotableofs);
    wad->count = h->numlumps;
    return 1;
}

void wad_close(Wad *wad)
{
    if (wad->data) free(wad->data);
    wad->data = NULL;
    wad->lumps = NULL;
    wad->count = 0;
    wad->size = 0;
}

int wad_find(const Wad *wad, const char *name)
{
    for (int i = 0; i < wad->count; i++)
        if (name_eq(wad->lumps[i].name, name)) return i;
    return -1;
}

const unsigned char *wad_get(const Wad *wad, const char *name, int *out_size)
{
    int i = wad_find(wad, name);
    if (i < 0) { if (out_size) *out_size = 0; return NULL; }

    WadLump *l = &wad->lumps[i];
    if (l->filepos < 0 || (size_t)l->filepos + (size_t)l->size > wad->size) {
        if (out_size) *out_size = 0;
        return NULL;
    }
    if (out_size) *out_size = l->size;
    return wad->data + l->filepos;
}

const char *wad_lump_name(const Wad *wad, int index, char out[WAD_NAME_LEN + 1])
{
    out[0] = '\0';
    if (index < 0 || index >= wad->count) return out;
    memcpy(out, wad->lumps[index].name, WAD_NAME_LEN);
    out[WAD_NAME_LEN] = '\0';
    for (int i = WAD_NAME_LEN - 1; i >= 0 && out[i] == ' '; i--) out[i] = '\0';
    return out;
}
