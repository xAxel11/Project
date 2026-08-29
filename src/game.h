// Shared world state. Every system reads and writes through World.
#ifndef GAME_H
#define GAME_H

#include "raylib.h"
#include "city.h"
#include "weapon.h"

#define MAX_ACTORS     120
#define MAX_VEHICLES    48
#define MAX_BULLETS    256
#define MAX_PARTICLES  768
#define MAX_CREW         2
#define MAX_LOG          6

typedef enum { AK_NONE = 0, AK_PLAYER, AK_CREW, AK_PED, AK_ENEMY, AK_COP } ActorKind;
typedef enum { AI_IDLE = 0, AI_WANDER, AI_FOLLOW, AI_COMBAT, AI_FLEE, AI_DEAD, AI_DRIVE } AiState;
typedef enum { POSE_STAND = 0, POSE_WALK, POSE_RUN, POSE_AIM, POSE_SIT, POSE_DOWN } Pose;

typedef struct {
    int       used;
    ActorKind kind;
    Vector3   pos, vel;
    float     yaw;          // body facing
    float     aim_yaw;      // where the gun points
    float     hp, hp_max, armour;

    Pose      pose;
    float     anim_phase;
    float     lean, bob;
    float     down_t;       // 0..1 collapse
    float     recoil, flash_t, hurt_t;

    int       weapon, mag, ammo;
    float     fire_cd, reload_t, burst_t;
    float     accuracy;

    AiState   ai;
    int       target;       // actor index
    Vector3   goal;
    float     think_t, alert, panic, patience;
    int       hostile;      // shoots at the player's gang

    int       crew_id;      // 0 Rook, 1 Dice, else -1
    int       vehicle, seat;
    int       mission_tag;  // spawned by the current mission

    Color     shirt, trousers, skin, hair;

    // build and wardrobe, rolled once at spawn
    float     build_h;     // overall height scale
    float     build_g;     // girth: skinny through heavyset
    float     build_s;     // shoulder width
    int       outfit;      // OUTFIT_*
    int       headwear;    // 0 none, 1 cap, 2 beanie
    int       beard;       // 0 none, 1 stubble, 2 full
    Color     under;       // shirt showing under an open jacket
    float     death_yaw;   // direction the shot came from, so they fall away from it
    float     idle_t;      // breathing
} Actor;

enum { OUTFIT_JACKET = 0, OUTFIT_HOODIE, OUTFIT_VEST, OUTFIT_TANK, OUTFIT_COAT, OUTFIT_COUNT };

typedef enum { VK_SEDAN = 0, VK_VAN, VK_MUSCLE, VK_COP } VehicleKind;

typedef struct {
    int     used;
    VehicleKind kind;
    Vector3 pos, vel;
    float   yaw, speed, steer, wheel_spin;
    float   hp;
    Color   paint;
    int     driver;             // actor index or -1
    int     seats[4];
    int     locked;
    float   siren_t;
    float   stuck_t;
    int     light_l, light_r;   // headlight handles
    float   engine;
} Vehicle;

typedef struct {
    int     used;
    Vector3 pos, vel;
    float   life, max_life, size;
    Color   tint;
    int     kind;               // 0 spark 1 smoke 2 blood 3 glass 4 muzzle
} Particle;

typedef struct {
    int     used;
    Vector3 pos, dir;
    float   speed, life, damage;
    int     owner;
    int     from_player_gang;
    Vector3 trail;
} Bullet;

typedef struct {
    char  text[96];
    float age;
} LogLine;

typedef enum {
    GS_LOADING = 0, GS_TITLE, GS_PLAY, GS_PAUSE, GS_SHOP, GS_DIALOGUE, GS_BRIEF, GS_OVER, GS_CREDITS
} GameState;

typedef struct World World;

#include "mission.h"

struct World {
    City      city;
    GameState state;
    float     time, play_time;

    Actor     actors[MAX_ACTORS];
    Vehicle   vehicles[MAX_VEHICLES];
    Bullet    bullets[MAX_BULLETS];
    Particle  particles[MAX_PARTICLES];
    int       player;          // actor index
    int       crew[MAX_CREW];  // actor indices

    Camera3D  cam;
    float     cam_yaw, cam_pitch, cam_dist, cam_shake;

    int       money;
    int       wanted;          // 0..5
    float     wanted_heat, wanted_cool;
    int       owned[WEAPON_COUNT];
    int       medkits;

    float     crew_loyalty[MAX_CREW];
    int       crew_paid_extra;
    int       traitor;         // -1 none, 0 Rook, 1 Dice, 2 Calloway

    MissionRunner mission;

    LogLine   log[MAX_LOG];
    int       log_head;

    float     dialogue_t;
    int       dialogue_line;
    int       shop_sel;
    float     hit_marker;
    float     fade;
    char      big_text[64];
    float     big_text_t;

    Mesh      cube;
    Mesh      limb;         // tapered
    Mesh      trunk;        // straight sided
    Material  body_mat;
    Material  flat_mat;
    Material  mat_skin, mat_denim, mat_leather, mat_cloth, mat_hair;
    Material  shadow_mat;   // default shader, so it can blend
    Mesh      disc;         // blob shadow
    int       debug;
};

// ------------------------------------------------------------------- game.c
void world_init(World *w);
void world_populate(World *w);
void world_shutdown(World *w);
void world_update(World *w, float dt);
void world_draw(World *w);
void world_log(World *w, const char *fmt, ...);
void world_big(World *w, const char *text);

int  actor_spawn(World *w, ActorKind kind, Vector3 pos);
void actor_kill(World *w, int idx, int by_player_gang);
int  vehicle_spawn(World *w, VehicleKind kind, Vector3 pos, float yaw);
void spawn_particles(World *w, Vector3 pos, Vector3 dir, int count, int kind);
void world_add_wanted(World *w, float amount);
Actor *player_of(World *w);

// ------------------------------------------------------------------ actor.c
void actor_update(World *w, int idx, float dt);
void actor_draw(World *w, const Actor *a);
void actor_animate(Actor *a, float dt);
int  actor_nearest_hostile(World *w, int idx, float max_dist);
void actor_face(Actor *a, Vector3 target, float dt, float rate);
void actor_move(World *w, Actor *a, Vector3 wish, float speed, float dt);
void actor_fire(World *w, int idx, Vector3 aim_point);
int  actor_is_hostile(const World *w, const Actor *a);
int  actor_in_gang(const World *w, int idx);

// ---------------------------------------------------------------- vehicle.c
void vehicle_update(World *w, int idx, float dt);
void vehicle_draw(World *w, const Vehicle *v);
int  vehicle_nearest(World *w, Vector3 pos, float max_dist);
void vehicle_enter(World *w, int actor_idx, int veh_idx);
void vehicle_exit(World *w, int actor_idx);
void vehicle_drive_input(World *w, int veh_idx, float throttle, float steer, float handbrake, float dt);
void vehicle_ai_drive(World *w, int veh_idx, Vector3 goal, float dt);

// --------------------------------------------------------------------- ui.c
void ui_draw_hud(World *w);
void ui_draw_shop(World *w);
void ui_draw_dialogue(World *w);
void ui_draw_brief(World *w);
void ui_draw_title(World *w);
void ui_draw_pause(World *w);
void ui_draw_over(World *w);
void ui_draw_loading(const char *stage, float t, float time);
void ui_minimap(World *w, int x, int y, int size);

#endif // GAME_H
