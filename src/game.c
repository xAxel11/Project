#include "game.h"
#include "render.h"
#include "mathx.h"
#include "audio.h"
#include <stdio.h>
#include <stdarg.h>
#include <string.h>

#define PLAYER_WALK 4.3f
#define PLAYER_RUN  7.4f

Actor *player_of(World *w)
{
    if (w->player < 0 || w->player >= MAX_ACTORS) return NULL;
    return w->actors[w->player].used ? &w->actors[w->player] : NULL;
}

void world_log(World *w, const char *fmt, ...)
{
    LogLine *l = &w->log[w->log_head % MAX_LOG];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(l->text, sizeof(l->text), fmt, ap);
    va_end(ap);
    l->age = 0.0f;
    w->log_head++;
}

void world_big(World *w, const char *text)
{
    snprintf(w->big_text, sizeof(w->big_text), "%s", text);
    w->big_text_t = 3.2f;
}

// ================================================================== spawning

// one in seven people in this city is a heavyset one
static int Util_chance_heavy(void){ return irand(0, 6) == 0; }

int actor_spawn(World *w, ActorKind kind, Vector3 pos)
{
    for (int i = 0; i < MAX_ACTORS; i++) {
        Actor *a = &w->actors[i];
        if (a->used) continue;

        memset(a, 0, sizeof(*a));
        a->used = 1;
        a->kind = kind;
        a->pos = pos;
        a->hp = a->hp_max = 100.0f;
        a->vehicle = -1;
        a->seat = -1;
        a->crew_id = -1;
        a->target = -1;
        a->accuracy = 0.6f;
        a->weapon = 0;
        a->yaw = frandrange(0.0f, 2.0f * PI);
        a->aim_yaw = a->yaw;
        a->ai = AI_WANDER;
        a->think_t = frandrange(0.0f, 3.0f);

        a->build_h = frandrange(0.94f, 1.07f);
        a->build_g = frandrange(0.88f, 1.14f);
        if (Util_chance_heavy()) a->build_g = frandrange(1.30f, 1.62f);
        a->build_s = frandrange(0.94f, 1.14f);
        a->outfit = irand(0, OUTFIT_COUNT - 1);
        a->headwear = (irand(0, 3) == 0) ? irand(1, 2) : 0;
        a->beard = (irand(0, 2) == 0) ? irand(1, 2) : 0;

        unsigned char tone = (unsigned char)irand(120, 225);
        a->skin = (Color){ tone, (unsigned char)(tone * 0.78f), (unsigned char)(tone * 0.66f), 255 };
        a->hair = (Color){ (unsigned char)irand(25, 90), (unsigned char)irand(20, 70), (unsigned char)irand(18, 60), 255 };
        a->shirt = (Color){ (unsigned char)irand(60, 210), (unsigned char)irand(60, 210), (unsigned char)irand(60, 210), 255 };
        a->under = (Color){ (unsigned char)irand(40, 235), (unsigned char)irand(40, 235), (unsigned char)irand(40, 235), 255 };
        a->trousers = (Color){ (unsigned char)irand(40, 110), (unsigned char)irand(40, 110), (unsigned char)irand(50, 130), 255 };

        switch (kind) {
            case AK_PLAYER:
                a->shirt = (Color){ 44, 52, 70, 255 };
                a->trousers = (Color){ 30, 32, 40, 255 };
                a->outfit = OUTFIT_JACKET;
                a->under = (Color){ 180, 176, 168, 255 };
                a->build_g = 1.0f; a->build_h = 1.03f; a->build_s = 1.10f;
                a->headwear = 0; a->beard = 1;
                a->weapon = weapon_index_by_id("pistol");
                a->hp = a->hp_max = 220.0f;
                a->accuracy = 1.0f;
                a->ai = AI_IDLE;
                break;
            case AK_CREW:
                a->hp = a->hp_max = 170.0f;
                a->weapon = weapon_index_by_id("pistol");
                a->accuracy = 0.75f;
                a->ai = AI_FOLLOW;
                break;
            case AK_ENEMY:
                a->shirt = (Color){ (unsigned char)irand(70, 120), 40, 46, 255 };
                a->trousers = (Color){ 34, 34, 40, 255 };
                a->weapon = weapon_index_by_id("pistol");
                a->hp = a->hp_max = 90.0f;
                a->accuracy = 0.55f;
                a->ai = AI_COMBAT;
                break;
            case AK_COP:
                a->shirt = (Color){ 36, 48, 96, 255 };
                a->trousers = (Color){ 24, 28, 48, 255 };
                a->outfit = OUTFIT_JACKET;
                a->under = (Color){ 210, 212, 220, 255 };
                a->headwear = 1;
                a->build_g = frandrange(0.95f, 1.2f);
                a->weapon = weapon_index_by_id("pistol");
                a->hp = a->hp_max = 110.0f;
                a->accuracy = 0.7f;
                a->ai = AI_COMBAT;
                break;
            default: break;
        }
        a->mag = weapon_get(a->weapon)->mag;
        return i;
    }
    return -1;
}

int vehicle_spawn(World *w, VehicleKind kind, Vector3 pos, float yaw)
{
    for (int i = 0; i < MAX_VEHICLES; i++) {
        Vehicle *v = &w->vehicles[i];
        if (v->used) continue;

        int ll = v->light_l, lr = v->light_r;   // light handles are permanent
        memset(v, 0, sizeof(*v));
        v->light_l = ll; v->light_r = lr;
        v->used = 1;
        v->kind = kind;
        v->pos = pos;
        v->yaw = yaw;
        v->hp = 220.0f;
        v->driver = -1;
        for (int s = 0; s < 4; s++) v->seats[s] = -1;

        static const Color palette[] = {
            { 150, 40, 40, 255 }, { 40, 60, 130, 255 }, { 190, 180, 170, 255 },
            { 40, 44, 50, 255 },  { 70, 110, 90, 255 }, { 180, 140, 60, 255 }
        };
        v->paint = (kind == VK_COP) ? (Color){ 235, 238, 245, 255 } : palette[irand(0, 5)];
        return i;
    }
    return -1;
}

void spawn_particles(World *w, Vector3 pos, Vector3 dir, int count, int kind)
{
    for (int n = 0; n < count; n++) {
        for (int i = 0; i < MAX_PARTICLES; i++) {
            Particle *p = &w->particles[i];
            if (p->used) continue;
            p->used = 1;
            p->pos = pos;
            float spread = (kind == 4) ? 0.25f : 1.0f;
            p->vel = v3(dir.x * frandrange(1.0f, 5.0f) + frandrange(-2.4f, 2.4f) * spread,
                        frandrange(0.6f, 4.2f),
                        dir.z * frandrange(1.0f, 5.0f) + frandrange(-2.4f, 2.4f) * spread);
            p->kind = kind;
            p->max_life = p->life = (kind == 1) ? frandrange(0.9f, 1.8f) : frandrange(0.25f, 0.6f);
            p->size = (kind == 1) ? frandrange(0.3f, 0.8f) : frandrange(0.05f, 0.14f);
            switch (kind) {
                case 0: p->tint = (Color){ 255, 200, 120, 255 }; break;
                case 1: p->tint = (Color){ 90, 90, 96, 255 }; break;
                case 2: p->tint = (Color){ 150, 30, 34, 255 }; break;
                case 3: p->tint = (Color){ 180, 205, 220, 255 }; break;
                default: p->tint = (Color){ 255, 232, 170, 255 }; p->vel.y *= 0.2f; break;
            }
            break;
        }
    }
}

// =============================================================== world setup

static void spawn_traffic(World *w, int cars, int peds)
{
    for (int i = 0; i < cars; i++) {
        Vector3 p = city_random_spawn(&w->city);
        int vk = irand(0, 2);
        float yaw = (float)irand(0, 3) * PI * 0.5f;
        int idx = vehicle_spawn(w, (VehicleKind)vk, p, yaw);
        if (idx < 0) break;

        // two thirds of them are going somewhere
        if (irand(0, 2) > 0) {
            int drv = actor_spawn(w, AK_PED, p);
            if (drv >= 0) {
                vehicle_enter(w, drv, idx);
                w->actors[drv].ai = AI_DRIVE;
                w->actors[drv].goal = city_next_node(&w->city, p, yaw);
                w->actors[drv].think_t = 6.0f;
            }
        }
    }
    for (int i = 0; i < peds; i++) {
        Vector3 p = city_random_spawn(&w->city);
        p.x += frandrange(-6.0f, 6.0f);
        p.z += frandrange(-6.0f, 6.0f);
        if (city_blocked(&w->city, p.x, p.z, 0.6f)) continue;
        int idx = actor_spawn(w, AK_PED, p);
        if (idx < 0) break;
        w->actors[idx].weapon = 0;
    }
}

void world_init(World *w)
{
    memset(w, 0, sizeof(*w));
    w->player = -1;
    for (int i = 0; i < MAX_CREW; i++) { w->crew[i] = -1; w->crew_loyalty[i] = 0.62f; }
    w->money = 500;
    w->traitor = -1;
    w->cam_dist = 6.4f;
    w->cam_pitch = 0.26f;
    w->medkits = 1;
}

// Called once the city is in memory: builds the shared cube mesh, reserves a
// pair of headlight slots for every vehicle, then fills the streets.
void world_populate(World *w)
{
    MeshBuilder mb;
    mb_init(&mb, 36);
    mb_box(&mb, v3(0, 0, 0), v3(1, 1, 1), 1.0f, WHITE, 0);
    w->cube = mb_finish(&mb);
    w->limb  = rnd_make_limb(8, 0.74f);
    w->trunk = rnd_make_limb(8, 0.96f);
    w->disc  = rnd_make_limb(14, 1.0f);      // flattened into a contact shadow

    // shadows blend, so they use raylib's default shader rather than ours
    w->shadow_mat = LoadMaterialDefault();
    w->shadow_mat.maps[MATERIAL_MAP_DIFFUSE].color = (Color){ 0, 0, 0, 120 };

    Image white = GenImageColor(4, 4, WHITE);
    Texture2D flat_albedo = LoadTextureFromImage(white);
    UnloadImage(white);
    Image nrm = GenImageColor(4, 4, (Color){ 128, 128, 255, 60 });
    Texture2D flat_normal = LoadTextureFromImage(nrm);
    UnloadImage(nrm);
    w->body_mat = rnd_material(flat_albedo, flat_normal, 0);
    w->flat_mat = w->body_mat;

    // clothing and skin come out of the same wad as the city
    w->mat_skin    = rnd_material(w->city.tex[TG_SKIN],    w->city.norm[TG_SKIN], 0);
    w->mat_denim   = rnd_material(w->city.tex[TG_DENIM],   w->city.norm[TG_DENIM], 0);
    w->mat_leather = rnd_material(w->city.tex[TG_LEATHER], w->city.norm[TG_LEATHER], 0);
    w->mat_cloth   = rnd_material(w->city.tex[TG_CLOTH],   w->city.norm[TG_CLOTH], 0);
    w->mat_hair    = rnd_material(w->city.tex[TG_HAIR],    w->city.norm[TG_HAIR], 0);

    for (int i = 0; i < MAX_VEHICLES; i++) {
        w->vehicles[i].light_l = rnd_add_light(v3(0, -100, 0), v3(1.0f, 0.95f, 0.82f), 26.0f, 2.4f, 0);
        w->vehicles[i].light_r = rnd_add_light(v3(0, -100, 0), v3(1.0f, 0.95f, 0.82f), 26.0f, 2.4f, 0);
        rnd_set_light_active(w->vehicles[i].light_l, 0);
        rnd_set_light_active(w->vehicles[i].light_r, 0);
    }

    const LandmarkRec *hide = city_landmark(&w->city, LM_HIDEOUT);
    Vector3 start = hide ? v3(hide->x, 0.0f, hide->z + 4.0f) : v3(0, 0, 0);

    w->player = actor_spawn(w, AK_PLAYER, start);

    const char *crew_names[MAX_CREW] = { "Rook", "Dice" };
    Color crew_shirt[MAX_CREW] = { { 58, 84, 62, 255 }, { 128, 52, 48, 255 } };
    for (int i = 0; i < MAX_CREW; i++) {
        Vector3 p = v3(start.x + (i == 0 ? -2.0f : 2.0f), 0.0f, start.z - 1.5f);
        int idx = actor_spawn(w, AK_CREW, p);
        w->crew[i] = idx;
        if (idx >= 0) {
            Actor *ca = &w->actors[idx];
            ca->crew_id = i;
            ca->shirt = crew_shirt[i];
            ca->ai = AI_FOLLOW;
            if (i == 0) {          // Rook: heavy, bearded, in a leather vest
                ca->outfit = OUTFIT_VEST;
                ca->build_g = 1.42f; ca->build_h = 1.06f; ca->build_s = 1.22f;
                ca->beard = 2; ca->headwear = 0;
                ca->under = (Color){ 120, 40, 44, 255 };
            } else {               // Dice: wiry, hooded
                ca->outfit = OUTFIT_HOODIE;
                ca->build_g = 0.90f; ca->build_h = 0.98f; ca->build_s = 0.96f;
                ca->beard = 0; ca->headwear = 2;
                ca->under = (Color){ 40, 42, 48, 255 };
            }
        }
    }
    (void)crew_names;

    spawn_traffic(w, 14, 26);

    // a car parked outside the hideout, so the first job can start with wheels
    vehicle_spawn(w, VK_MUSCLE, v3(start.x + 6.0f, 0.0f, start.z + 6.0f), 0.0f);

    mission_init(w);
    world_log(w, "Rook and Dice are waiting. Find the marker.");
}

void world_shutdown(World *w)
{
    if (w->cube.vertexCount) UnloadMesh(w->cube);
    if (w->limb.vertexCount) UnloadMesh(w->limb);
    if (w->trunk.vertexCount) UnloadMesh(w->trunk);
    if (w->disc.vertexCount) UnloadMesh(w->disc);
    city_unload(&w->city);
}

// ================================================================ the player

static Vector3 camera_forward(World *w)
{
    float cp = cosf(w->cam_pitch);
    return Vector3Normalize(v3(sinf(w->cam_yaw) * cp, -sinf(w->cam_pitch), cosf(w->cam_yaw) * cp));
}

static void update_camera(World *w, float dt)
{
    Actor *p = player_of(w);
    if (!p) return;

    Vector3 focus = v3(p->pos.x, p->pos.y + 1.55f, p->pos.z);
    float dist = w->cam_dist;

    if (p->vehicle >= 0) {
        Vehicle *v = &w->vehicles[p->vehicle];
        focus = v3(v->pos.x, v->pos.y + 1.9f, v->pos.z);
        dist = 9.5f + v->engine * 2.5f;
    }

    Vector3 back = Vector3Negate(camera_forward(w));
    Vector3 want = Vector3Add(focus, Vector3Scale(back, dist));
    if (want.y < 0.7f) want.y = 0.7f;

    // do not put the camera inside a wall
    if (city_blocked(&w->city, want.x, want.z, 0.4f)) {
        for (float t = 0.85f; t > 0.15f; t -= 0.15f) {
            Vector3 test = Vector3Add(focus, Vector3Scale(back, dist * t));
            if (!city_blocked(&w->city, test.x, test.z, 0.4f)) { want = test; break; }
        }
    }

    w->cam.position = Vector3Lerp(w->cam.position, want, fminf2(1.0f, dt * 14.0f));
    w->cam.target = focus;
    w->cam.up = v3(0, 1, 0);
    w->cam.fovy = 64.0f;
    w->cam.projection = CAMERA_PERSPECTIVE;

    if (w->cam_shake > 0.001f) {
        w->cam.position.x += frandrange(-1.0f, 1.0f) * w->cam_shake * 0.35f;
        w->cam.position.y += frandrange(-1.0f, 1.0f) * w->cam_shake * 0.35f;
        w->cam_shake = fmaxf2(0.0f, w->cam_shake - dt * 2.2f);
    }
}

static void player_input(World *w, float dt)
{
    Actor *p = player_of(w);
    if (!p || p->pose == POSE_DOWN) return;

    Vector2 md = GetMouseDelta();
    w->cam_yaw -= md.x * 0.0032f;
    w->cam_pitch = fclampf(w->cam_pitch + md.y * 0.0028f, -0.35f, 1.15f);

    int in_car = (p->vehicle >= 0);

    if (in_car) {
        Vehicle *v = &w->vehicles[p->vehicle];
        if (v->driver == w->player) {
            float throttle = 0.0f, steer = 0.0f;
            if (IsKeyDown(KEY_W)) throttle += 1.0f;
            if (IsKeyDown(KEY_S)) throttle -= 1.0f;
            if (IsKeyDown(KEY_A)) steer += 1.0f;
            if (IsKeyDown(KEY_D)) steer -= 1.0f;
            float hb = IsKeyDown(KEY_SPACE) ? 1.0f : 0.0f;
            vehicle_drive_input(w, p->vehicle, throttle, steer, hb, dt);
        }
        if (IsKeyPressed(KEY_F)) {
            vehicle_exit(w, w->player);
            for (int i = 0; i < MAX_CREW; i++)
                if (w->crew[i] >= 0 && w->actors[w->crew[i]].vehicle >= 0) vehicle_exit(w, w->crew[i]);
        }
        p->aim_yaw = w->cam_yaw;
        return;
    }

    Vector3 fwd = v3(sinf(w->cam_yaw), 0.0f, cosf(w->cam_yaw));
    Vector3 right = v3(fwd.z, 0.0f, -fwd.x);
    Vector3 wish = v3(0, 0, 0);
    if (IsKeyDown(KEY_W)) wish = Vector3Add(wish, fwd);
    if (IsKeyDown(KEY_S)) wish = Vector3Subtract(wish, fwd);
    if (IsKeyDown(KEY_A)) wish = Vector3Subtract(wish, right);
    if (IsKeyDown(KEY_D)) wish = Vector3Add(wish, right);

    int running = IsKeyDown(KEY_LEFT_SHIFT);
    float speed = running ? PLAYER_RUN : PLAYER_WALK;
    actor_move(w, p, wish, speed, dt);

    p->aim_yaw = w->cam_yaw;
    int moving = (fabsf(wish.x) + fabsf(wish.z)) > 0.01f;
    int aiming = IsMouseButtonDown(MOUSE_BUTTON_RIGHT);
    if (aiming || IsMouseButtonDown(MOUSE_BUTTON_LEFT)) {
        p->yaw = turn_toward(p->yaw, w->cam_yaw, dt * 14.0f);
        p->alert = 1.0f;
    } else if (moving) {
        p->yaw = turn_toward(p->yaw, yaw_to(v3(0, 0, 0), wish), dt * 12.0f);
        p->alert = fmaxf2(0.0f, p->alert - dt);
    }

    // shooting
    const WeaponDef *wd = weapon_get(p->weapon);
    int want_fire = wd->automatic ? IsMouseButtonDown(MOUSE_BUTTON_LEFT) : IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
    if (want_fire) {
        Vector3 aim = Vector3Add(w->cam.position, Vector3Scale(camera_forward(w), 160.0f));
        actor_fire(w, w->player, aim);
    }
    if (IsKeyPressed(KEY_R) && p->mag < wd->mag) {
        p->reload_t = 1.9f;
        snd_play(SFX_RELOAD, 0.75f, 1.0f);
    }

    for (int i = 0; i < weapon_count() && i < 5; i++) {
        if (IsKeyPressed(KEY_ONE + i) && (i == 0 || w->owned[i])) {
            p->weapon = i;
            p->mag = weapon_get(i)->mag;
            world_log(w, "%s.", weapon_get(i)->name);
        }
    }

    if (IsKeyPressed(KEY_H) && w->medkits > 0 && p->hp < p->hp_max) {
        w->medkits--;
        p->hp = p->hp_max;
        world_log(w, "Patched up.");
    }

    if (IsKeyPressed(KEY_F)) {
        int veh = vehicle_nearest(w, p->pos, 4.2f);
        if (veh >= 0) {
            vehicle_enter(w, w->player, veh);
            for (int i = 0; i < MAX_CREW; i++) {
                int c = w->crew[i];
                if (c >= 0 && w->actors[c].used && !w->actors[c].hostile
                    && v3_dist_flat(w->actors[c].pos, p->pos) < 16.0f)
                    vehicle_enter(w, c, veh);
            }
            if (w->vehicles[veh].driver == w->player) world_log(w, "Engine's warm.");
        }
    }
}

// ================================================================== the heat

void world_add_wanted(World *w, float amount)
{
    w->wanted_heat = fclampf(w->wanted_heat + amount, 0.0f, 5.99f);
    int level = (int)w->wanted_heat;
    if (level > w->wanted) {
        w->wanted = level;
        world_log(w, "Wanted level %d.", w->wanted);
    }
    w->wanted_cool = 0.0f;
}

static void update_wanted(World *w, float dt)
{
    Actor *p = player_of(w);
    if (!p) return;

    if (w->wanted > 0) {
        int cops_near = 0;
        for (int i = 0; i < MAX_ACTORS; i++) {
            Actor *a = &w->actors[i];
            if (!a->used || a->kind != AK_COP || a->pose == POSE_DOWN) continue;
            float d = v3_dist_flat(a->pos, p->pos);
            if (d < 55.0f) cops_near++;
        }

        // spawn pressure scales with the stars
        static float spawn_t = 0.0f;
        spawn_t -= dt;
        int want_cops = w->wanted * 2;
        if (spawn_t <= 0.0f && cops_near < want_cops) {
            spawn_t = fmaxf2(1.4f, 6.0f - (float)w->wanted * 0.8f);
            float ang = frandrange(0.0f, 2.0f * PI);
            float dist = frandrange(38.0f, 60.0f);
            Vector3 at = v3(p->pos.x + cosf(ang) * dist, 0.0f, p->pos.z + sinf(ang) * dist);
            if (!city_blocked(&w->city, at.x, at.z, 1.0f)) {
                int idx = actor_spawn(w, AK_COP, at);
                if (idx >= 0) {
                    Actor *c = &w->actors[idx];
                    c->weapon = (w->wanted >= 3) ? weapon_index_by_id("smg") : weapon_index_by_id("pistol");
                    c->mag = weapon_get(c->weapon)->mag;
                    c->accuracy = 0.55f + 0.08f * (float)w->wanted;
                    c->ai = AI_COMBAT;
                }
                if (w->wanted >= 3 && irand(0, 1)) {
                    int v = vehicle_spawn(w, VK_COP, at, frandrange(0.0f, 6.28f));
                    if (v >= 0) w->vehicles[v].hp = 260.0f;
                }
            }
        }

        // cooling off: no cop has eyes on you for a while
        int seen = 0;
        for (int i = 0; i < MAX_ACTORS && !seen; i++) {
            Actor *a = &w->actors[i];
            if (!a->used || a->kind != AK_COP || a->pose == POSE_DOWN) continue;
            if (v3_dist_flat(a->pos, p->pos) < 42.0f &&
                city_los(&w->city, v3(a->pos.x, 1.4f, a->pos.z), v3(p->pos.x, 1.4f, p->pos.z)))
                seen = 1;
        }
        if (!seen) {
            w->wanted_cool += dt;
            if (w->wanted_cool > 9.0f) {
                w->wanted_cool = 0.0f;
                w->wanted_heat = fmaxf2(0.0f, w->wanted_heat - 1.0f);
                w->wanted = (int)w->wanted_heat;
                if (w->wanted == 0) world_log(w, "You lost them.");
            }
        } else {
            w->wanted_cool = 0.0f;
        }
    }
}

static float Util_angle_of(Vector3 d){ return atan2f(d.x, d.z); }

// ================================================================== bullets

void actor_kill(World *w, int idx, int by_player_gang)
{
    Actor *a = &w->actors[idx];
    if (a->pose == POSE_DOWN) return;

    a->pose = POSE_DOWN;
    a->ai = AI_DEAD;
    a->hp = 0.0f;
    a->vel = v3(0, 0, 0);
    if (a->vehicle >= 0) vehicle_exit(w, idx);
    spawn_particles(w, v3(a->pos.x, a->pos.y + 1.1f, a->pos.z), v3(0, 1, 0), 10, 2);

    if (by_player_gang) {
        if (a->kind == AK_PED) {
            world_add_wanted(w, 1.2f);
            world_log(w, "Civilian down. That is heat you did not need.");
        } else if (a->kind == AK_COP) {
            world_add_wanted(w, 1.6f);
        } else {
            mission_notify_kill(w, idx);
        }
        if (a->kind == AK_CREW && a->crew_id >= 0)
            w->crew_loyalty[a->crew_id] = 0.0f;
    } else if (a->kind == AK_CREW && a->crew_id >= 0) {
        world_log(w, "%s is down!", a->crew_id == 0 ? "Rook" : "Dice");
        w->crew_loyalty[a->crew_id] = fclampf(w->crew_loyalty[a->crew_id] - 0.1f, 0.0f, 1.0f);
    }
}

static void damage_actor(World *w, int idx, float dmg, int from_gang)
{
    Actor *a = &w->actors[idx];
    if (a->pose == POSE_DOWN) return;

    if (a->armour > 0.0f) {
        float soak = fminf2(a->armour, dmg * 0.6f);
        a->armour -= soak;
        dmg -= soak;
    }
    a->hp -= dmg;
    a->hurt_t = 0.25f;
    a->alert = 1.0f;

    if (a->kind == AK_PED && a->ai != AI_FLEE) { a->ai = AI_FLEE; a->panic = 1.0f; }
    if (a->kind == AK_CREW && from_gang && a->crew_id >= 0)
        w->crew_loyalty[a->crew_id] = fclampf(w->crew_loyalty[a->crew_id] - 0.06f, 0.0f, 1.0f);

    if (a->hp <= 0.0f) actor_kill(w, idx, from_gang);
}

static void update_bullets(World *w, float dt)
{
    for (int i = 0; i < MAX_BULLETS; i++) {
        Bullet *b = &w->bullets[i];
        if (!b->used) continue;

        b->life -= dt;
        if (b->life <= 0.0f) { b->used = 0; continue; }

        b->trail = b->pos;
        Vector3 next = Vector3Add(b->pos, Vector3Scale(b->dir, b->speed * dt));

        // actors
        int hit = -1;
        float hit_t = 2.0f;
        for (int a = 0; a < MAX_ACTORS; a++) {
            Actor *ac = &w->actors[a];
            if (!ac->used || a == b->owner || ac->pose == POSE_DOWN) continue;
            if (actor_in_gang(w, a) && b->from_player_gang) continue;
            if (!actor_in_gang(w, a) && !b->from_player_gang && ac->kind != AK_PED) continue;

            Vector3 seg = Vector3Subtract(next, b->pos);
            Vector3 to = Vector3Subtract(v3(ac->pos.x, ac->pos.y + 1.0f, ac->pos.z), b->pos);
            float seg_len2 = Vector3DotProduct(seg, seg);
            float t = (seg_len2 > 0.0001f) ? fclampf(Vector3DotProduct(to, seg) / seg_len2, 0.0f, 1.0f) : 0.0f;
            Vector3 closest = Vector3Add(b->pos, Vector3Scale(seg, t));
            float dx = closest.x - ac->pos.x;
            float dz = closest.z - ac->pos.z;
            float dy = closest.y - (ac->pos.y + 1.0f);
            if (dx * dx + dz * dz < 0.36f && fabsf(dy) < 1.05f && t < hit_t) { hit = a; hit_t = t; }
        }

        if (hit >= 0) {
            Actor *ac = &w->actors[hit];
            float dmg = b->damage;
            Vector3 impact = Vector3Add(b->pos, Vector3Scale(Vector3Subtract(next, b->pos), hit_t));
            if (impact.y > ac->pos.y + 1.55f) dmg *= 2.4f;      // head
            w->actors[hit].death_yaw = Util_angle_of(b->dir);
            damage_actor(w, hit, dmg, b->from_player_gang);
            spawn_particles(w, impact, Vector3Negate(b->dir), 5, 2);
            snd_play_at(SFX_FLESH, impact, 0.8f, frandrange(0.9f, 1.1f));
            if (b->from_player_gang && b->owner == w->player) w->hit_marker = 0.22f;
            b->used = 0;
            continue;
        }

        // vehicles
        for (int v = 0; v < MAX_VEHICLES; v++) {
            Vehicle *ve = &w->vehicles[v];
            if (!ve->used) continue;
            if (v3_dist_flat(ve->pos, next) < 2.4f && next.y < 2.2f) {
                ve->hp -= b->damage * 0.5f;
                spawn_particles(w, next, Vector3Negate(b->dir), 3, 0);
                snd_play_at(SFX_RICOCHET, next, 0.55f, frandrange(0.85f, 1.2f));
                b->used = 0;
                break;
            }
        }
        if (!b->used) continue;

        // world
        if (next.y < 0.05f || city_blocked(&w->city, next.x, next.z, 0.05f)) {
            spawn_particles(w, next, Vector3Negate(b->dir), 4, 0);
            snd_play_at(SFX_IMPACT, next, 0.5f, frandrange(0.85f, 1.25f));
            b->used = 0;
            continue;
        }
        b->pos = next;
    }
}

static void update_particles(World *w, float dt)
{
    for (int i = 0; i < MAX_PARTICLES; i++) {
        Particle *p = &w->particles[i];
        if (!p->used) continue;
        p->life -= dt;
        if (p->life <= 0.0f) { p->used = 0; continue; }
        p->vel.y -= (p->kind == 1 ? -1.4f : 13.0f) * dt;
        p->vel.x *= 1.0f - 2.2f * dt;
        p->vel.z *= 1.0f - 2.2f * dt;
        p->pos = Vector3Add(p->pos, Vector3Scale(p->vel, dt));
        if (p->pos.y < 0.03f && p->kind != 1) { p->pos.y = 0.03f; p->vel.y *= -0.25f; p->vel.x *= 0.6f; p->vel.z *= 0.6f; }
    }
}

// gunfire empties the pavement
static void scare_civilians(World *w, Vector3 at)
{
    for (int i = 0; i < MAX_ACTORS; i++) {
        Actor *a = &w->actors[i];
        if (!a->used || a->kind != AK_PED || a->pose == POSE_DOWN) continue;
        if (v3_dist_flat(a->pos, at) > 26.0f) continue;
        a->ai = AI_FLEE;
        a->panic = 1.0f;
    }
}

// ===================================================================== sound

static void update_audio(World *w, float dt)
{
    Actor *p = player_of(w);
    if (!p) return;

    snd_listener(w->cam.position, w->cam_yaw);
    snd_tick();

    // engine, pitched by how hard the car is working
    if (p->vehicle >= 0) {
        Vehicle *v = &w->vehicles[p->vehicle];
        snd_engine(1, v->engine);
    } else {
        snd_engine(0, 0.0f);
    }

    // footsteps, timed off the walk cycle
    static float step_t = 0.0f;
    float speed = sqrtf(p->vel.x * p->vel.x + p->vel.z * p->vel.z);
    if (p->vehicle < 0 && speed > 0.6f) {
        step_t -= dt * speed;
        if (step_t <= 0.0f) {
            step_t = 2.6f;
            snd_play(SFX_FOOTSTEP, 0.35f, frandrange(0.85f, 1.15f));
        }
    }

    // the nearest siren, if anyone is looking for you
    float nearest_cop = 999.0f;
    for (int i = 0; i < MAX_ACTORS; i++) {
        Actor *a = &w->actors[i];
        if (!a->used || a->kind != AK_COP || a->pose == POSE_DOWN) continue;
        nearest_cop = fminf2(nearest_cop, v3_dist_flat(a->pos, p->pos));
    }
    snd_siren(w->wanted > 0 && nearest_cop < 90.0f, nearest_cop);
}

// ==================================================================== update

void world_update(World *w, float dt)
{
    w->time += dt;
    if (w->state == GS_PLAY) w->play_time += dt;

    for (int i = 0; i < MAX_LOG; i++) w->log[i].age += dt;
    if (w->big_text_t > 0.0f) w->big_text_t -= dt;
    if (w->hit_marker > 0.0f) w->hit_marker -= dt;

    if (w->state != GS_PLAY) {
        update_camera(w, dt);
        return;
    }

    Actor *p = player_of(w);
    int fired_before[MAX_ACTORS];
    for (int i = 0; i < MAX_ACTORS; i++) fired_before[i] = (w->actors[i].flash_t > 0.0f);

    player_input(w, dt);

    for (int i = 0; i < MAX_ACTORS; i++)
        if (w->actors[i].used) actor_update(w, i, dt);

    for (int i = 0; i < MAX_ACTORS; i++)
        if (w->actors[i].used && !fired_before[i] && w->actors[i].flash_t > 0.0f)
            scare_civilians(w, w->actors[i].pos);

    for (int i = 0; i < MAX_VEHICLES; i++)
        if (w->vehicles[i].used) vehicle_update(w, i, dt);

    update_bullets(w, dt);
    update_particles(w, dt);
    update_wanted(w, dt);
    update_audio(w, dt);
    mission_update(w, dt);
    update_camera(w, dt);

    if (p && p->hp <= 0.0f && p->pose != POSE_DOWN) {
        actor_kill(w, w->player, 0);
        world_big(w, "WASTED");
        world_log(w, "You woke up somewhere else, lighter.");
    }
    if (p && p->pose == POSE_DOWN) {
        w->fade += dt;
        if (w->fade > 2.6f) {
            // respawn at the hideout, minus a cut
            const LandmarkRec *hide = city_landmark(&w->city, LM_HIDEOUT);
            p->pos = hide ? v3(hide->x, 0.0f, hide->z + 3.0f) : v3(0, 0, 0);
            p->hp = p->hp_max * 0.6f;
            p->pose = POSE_STAND;
            p->down_t = 0.0f;
            p->ai = AI_IDLE;
            w->money = (int)((float)w->money * 0.85f);
            w->wanted = 0; w->wanted_heat = 0.0f;
            w->fade = 0.0f;
            for (int i = 0; i < MAX_CREW; i++) {
                int c = w->crew[i];
                if (c >= 0 && w->actors[c].used && w->actors[c].pose == POSE_DOWN && !w->actors[c].hostile) {
                    w->actors[c].pose = POSE_STAND;
                    w->actors[c].down_t = 0.0f;
                    w->actors[c].hp = w->actors[c].hp_max * 0.7f;
                    w->actors[c].ai = AI_FOLLOW;
                    w->actors[c].pos = p->pos;
                }
            }
        }
    }
}

// ====================================================================== draw

// Cheap contact shadows. Not a shadow map, but it stops everything looking
// like it is hovering a centimetre off the pavement.
static void draw_shadow(World *w, Vector3 pos, float rx, float rz, float alpha)
{
    Material mat = w->shadow_mat;
    mat.maps[MATERIAL_MAP_DIFFUSE].color = (Color){ 0, 0, 0, (unsigned char)(alpha * 255.0f) };
    // the ground layers run from y=0 (road) to y=0.08 (grass), so sit above them
    Matrix m = MatrixScale(rx * 2.0f, 0.02f, rz * 2.0f);
    m = MatrixMultiply(m, MatrixTranslate(pos.x, 0.14f, pos.z));
    DrawMesh(w->disc, mat, m);
}

static void draw_all_shadows(World *w)
{
    for (int i = 0; i < MAX_ACTORS; i++) {
        Actor *a = &w->actors[i];
        if (!a->used || a->vehicle >= 0) continue;
        float d = v3_dist_flat(a->pos, w->cam.position);
        if (d > 70.0f) continue;
        float g = (a->build_g > 0.01f) ? a->build_g : 1.0f;
        float spread = (a->pose == POSE_DOWN) ? 0.85f : 0.42f * g;
        draw_shadow(w, a->pos, spread, spread * (a->pose == POSE_DOWN ? 1.5f : 1.0f),
                    0.42f * fclampf(1.0f - d / 70.0f, 0.15f, 1.0f));
    }
    for (int i = 0; i < MAX_VEHICLES; i++) {
        Vehicle *v = &w->vehicles[i];
        if (!v->used) continue;
        float d = v3_dist_flat(v->pos, w->cam.position);
        if (d > 90.0f) continue;
        // roughly the car's footprint, turned with it
        float c = fabsf(cosf(v->yaw)), sn = fabsf(sinf(v->yaw));
        float rx = 1.05f * c + 2.3f * sn;
        float rz = 2.3f * c + 1.05f * sn;
        draw_shadow(w, v->pos, rx, rz, 0.45f * fclampf(1.0f - d / 90.0f, 0.15f, 1.0f));
    }
}

static void draw_particles(World *w)
{
    for (int i = 0; i < MAX_PARTICLES; i++) {
        Particle *p = &w->particles[i];
        if (!p->used) continue;
        float t = p->life / p->max_life;
        float s = p->size * (p->kind == 1 ? (2.0f - t) : t);
        Color c = p->tint;
        c.a = (unsigned char)(255.0f * fclampf(t, 0.0f, 1.0f));
        Matrix m = MatrixScale(s, s, s);
        m = MatrixMultiply(m, MatrixTranslate(p->pos.x, p->pos.y, p->pos.z));
        Material mat = w->body_mat;
        mat.maps[MATERIAL_MAP_DIFFUSE].color = c;
        DrawMesh(w->cube, mat, m);
    }
}

// Everything that should show up in a puddle.
static void draw_reflected_pass(World *w)
{
    Camera3D mirror = rnd_mirror_camera(w->cam);
    rnd_reflect_begin();
    BeginMode3D(mirror);
    rnd_upload(w->cam.position, w->time);
    city_draw_reflected(&w->city);

    for (int i = 0; i < MAX_VEHICLES; i++)
        if (w->vehicles[i].used && v3_dist_flat(w->vehicles[i].pos, w->cam.position) < 60.0f)
            vehicle_draw(w, &w->vehicles[i]);

    for (int i = 0; i < MAX_ACTORS; i++) {
        Actor *a = &w->actors[i];
        if (!a->used || a->vehicle >= 0) continue;
        if (v3_dist_flat(a->pos, w->cam.position) > 45.0f) continue;
        actor_draw(w, a);
    }

    EndMode3D();
    rnd_reflect_end();
}

void world_draw(World *w)
{
    draw_reflected_pass(w);

    rnd_post_begin();
    ClearBackground((Color){ 8, 9, 14, 255 });
    rnd_draw_sky(w->cam, w->time);

    BeginMode3D(w->cam);
    rnd_upload(w->cam.position, w->time);

    city_draw(&w->city);
    draw_all_shadows(w);

    for (int i = 0; i < MAX_VEHICLES; i++)
        if (w->vehicles[i].used && v3_dist_flat(w->vehicles[i].pos, w->cam.position) < 190.0f)
            vehicle_draw(w, &w->vehicles[i]);

    for (int i = 0; i < MAX_ACTORS; i++) {
        Actor *a = &w->actors[i];
        if (!a->used || a->vehicle >= 0) continue;
        if (v3_dist_flat(a->pos, w->cam.position) > 150.0f) continue;
        actor_draw(w, a);
    }

    draw_particles(w);

    // tracers
    for (int i = 0; i < MAX_BULLETS; i++) {
        Bullet *b = &w->bullets[i];
        if (!b->used) continue;
        DrawLine3D(b->trail, b->pos, (Color){ 255, 226, 160, 220 });
    }

    // objective marker
    if (w->mission.marker_valid) {
        float bob = sinf(w->time * 3.0f) * 0.35f;
        Vector3 m = v3(w->mission.marker.x, 3.4f + bob, w->mission.marker.z);
        Material mat = w->body_mat;
        mat.maps[MATERIAL_MAP_DIFFUSE].color = (Color){ 250, 210, 90, 255 };
        Matrix t = MatrixScale(0.7f, 1.2f, 0.7f);
        t = MatrixMultiply(t, MatrixRotateY(w->time * 1.6f));
        t = MatrixMultiply(t, MatrixTranslate(m.x, m.y, m.z));
        DrawMesh(w->cube, mat, t);
    }

    EndMode3D();
    rnd_post_present(w->time);
}
