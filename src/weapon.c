#include "weapon.h"
#include <string.h>
#include <stdlib.h>
#include <stdio.h>

static WeaponDef g_weapons[WEAPON_COUNT];
static int       g_nweapons;
static ShopItem  g_shop[SHOP_ITEMS];
static int       g_nshop;

static void unscore(char *s)
{
    for (; *s; s++) if (*s == '_') *s = ' ';
}

static int next_token(const char **p, char *out, int cap)
{
    const char *s = *p;
    while (*s == ' ' || *s == '\t') s++;
    if (*s == '\0' || *s == '\n' || *s == '\r') { *p = s; return 0; }
    int n = 0;
    while (*s && *s != ' ' && *s != '\t' && *s != '\n' && *s != '\r') {
        if (n < cap - 1) out[n++] = *s;
        s++;
    }
    out[n] = '\0';
    *p = s;
    return 1;
}

void weapons_load(const char *text, int len)
{
    g_nweapons = 0;
    g_nshop = 0;
    if (!text || len <= 0) return;

    char line[256];
    int pos = 0;
    while (pos < len) {
        int n = 0;
        while (pos < len && text[pos] != '\n' && n < (int)sizeof(line) - 1) line[n++] = text[pos++];
        while (pos < len && text[pos] != '\n') pos++;
        pos++;
        line[n] = '\0';
        if (n == 0 || line[0] == ';') continue;

        const char *p = line;
        char tok[32];
        if (!next_token(&p, tok, sizeof(tok))) continue;

        int is_weapon = (strcmp(tok, "WEAPON") == 0);
        int is_item = (strcmp(tok, "ITEM") == 0);
        if (!is_weapon && !is_item) continue;

        char id[16], name[24], buf[32];
        if (!next_token(&p, id, sizeof(id))) continue;
        if (!next_token(&p, name, sizeof(name))) continue;
        unscore(name);

        float vals[8] = { 0 };
        for (int i = 0; i < 8; i++) {
            if (!next_token(&p, buf, sizeof(buf))) break;
            vals[i] = (float)atof(buf);
        }

        if (is_weapon && g_nweapons < WEAPON_COUNT) {
            WeaponDef *wd = &g_weapons[g_nweapons];
            snprintf(wd->id, sizeof(wd->id), "%s", id);
            snprintf(wd->name, sizeof(wd->name), "%s", name);
            wd->damage    = vals[0];
            wd->rpm       = vals[1];
            wd->mag       = (int)vals[2];
            wd->spread    = vals[3];
            wd->range     = vals[4];
            wd->price     = (int)vals[5];
            wd->automatic = (int)vals[6];
            wd->pellets   = (int)vals[7] > 0 ? (int)vals[7] : 1;

            if (wd->price > 0 && g_nshop < SHOP_ITEMS) {
                ShopItem *si = &g_shop[g_nshop++];
                snprintf(si->id, sizeof(si->id), "%s", wd->id);
                snprintf(si->name, sizeof(si->name), "%s", wd->name);
                si->price = wd->price;
                si->is_weapon = 1;
                si->weapon_index = g_nweapons;
            }
            g_nweapons++;
        } else if (is_item && g_nshop < SHOP_ITEMS) {
            ShopItem *si = &g_shop[g_nshop++];
            snprintf(si->id, sizeof(si->id), "%s", id);
            snprintf(si->name, sizeof(si->name), "%s", name);
            si->price = (int)vals[5];
            si->is_weapon = 0;
            si->weapon_index = -1;
        }
    }
}

const WeaponDef *weapon_get(int index)
{
    if (index < 0 || index >= g_nweapons) index = 0;
    return &g_weapons[index];
}

int weapon_index_by_id(const char *id)
{
    for (int i = 0; i < g_nweapons; i++)
        if (strcmp(g_weapons[i].id, id) == 0) return i;
    return 0;
}

int weapon_count(void){ return g_nweapons; }
const ShopItem *shop_item(int i){ return (i >= 0 && i < g_nshop) ? &g_shop[i] : &g_shop[0]; }
int shop_count(void){ return g_nshop; }
