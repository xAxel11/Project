// Weapon definitions, parsed from the WEAPONS lump in gang.wad.
#ifndef WEAPON_H
#define WEAPON_H

#define WEAPON_COUNT 5
#define SHOP_ITEMS   7

typedef struct {
    char  id[16];
    char  name[24];
    float damage;
    float rpm;
    int   mag;
    float spread;      // degrees
    float range;
    int   price;
    int   automatic;
    int   pellets;
} WeaponDef;

typedef struct {
    char  id[16];
    char  name[24];
    int   price;
    int   is_weapon;
    int   weapon_index;
} ShopItem;

void  weapons_load(const char *text, int len);
const WeaponDef *weapon_get(int index);
int   weapon_index_by_id(const char *id);
int   weapon_count(void);
const ShopItem *shop_item(int i);
int   shop_count(void);

#endif // WEAPON_H
