#include "game.h"
#include "render.h"
#include "mathx.h"
#include <string.h>
#include <stdio.h>

// =============================================================== the rig
//
// Nobody here is a skinned mesh. Every person is nine boxes hung off a body
// transform, posed each frame from one phase value, the aim yaw and a
// collapse timer. It animates walking, running, aiming, recoil, sitting in a
// car and dying without a single keyframe.

static void draw_seg(World *w, Matrix frame, Vector3 size, Color col)
{
    Matrix m = MatrixScale(size.x, size.y, size.z);
    m = MatrixMultiply(m, MatrixTranslate(0.0f, -size.y * 0.5f, 0.0f));   // hang from the joint
    m = MatrixMultiply(m, frame);
    Material mat = w->body_mat;
    mat.maps[MATERIAL_MAP_DIFFUSE].color = col;
    DrawMesh(w->cube, mat, m);
}

static void draw_block(World *w, Matrix body, Vector3 centre, Vector3 size, Color col)
{
    Matrix m = MatrixScale(size.x, size.y, size.z);
    m = MatrixMultiply(m, MatrixTranslate(centre.x, centre.y, centre.z));
    m = MatrixMultiply(m, body);
    Material mat = w->body_mat;
    mat.maps[MATERIAL_MAP_DIFFUSE].color = col;
    DrawMesh(w->cube, mat, m);
}

// A joint frame: rotate about the pivot, in the parent's space.
static Matrix joint(Matrix parent, Vector3 pivot, float pitch, float roll)
{
    Matrix m = MatrixRotateZ(roll);
    m = MatrixMultiply(m, MatrixRotateX(pitch));
    m = MatrixMultiply(m, MatrixTranslate(pivot.x, pivot.y, pivot.z));
    return MatrixMultiply(m, parent);
}

// Walk the chain down by `len` in the current frame's local space.
static Matrix descend(Matrix frame, float len, float pitch)
{
    Matrix m = MatrixRotateX(pitch);
    m = MatrixMultiply(m, MatrixTranslate(0.0f, -len, 0.0f));
    return MatrixMultiply(m, frame);
}

// Two-segment arm: upper arm, elbow, forearm, hand.
static void draw_arm(World *w, Matrix body, float side, float pitch, float roll,
                     float elbow, Color sleeve, Color skin)
{
    const float upper = 0.30f, fore = 0.28f;
    Matrix sh = joint(body, v3(side * 0.29f, 1.44f, 0.0f), pitch, roll);
    draw_seg(w, sh, v3(0.135f, upper, 0.145f), sleeve);

    Matrix el = descend(sh, upper, elbow);
    draw_seg(w, el, v3(0.115f, fore, 0.125f), sleeve);

    Matrix wrist = descend(el, fore, 0.0f);
    draw_seg(w, wrist, v3(0.105f, 0.13f, 0.115f), skin);
}

// Two-segment leg: thigh, knee, shin, shoe.
static void draw_leg(World *w, Matrix body, float side, float pitch, float knee, Color trousers)
{
    const float thigh = 0.44f, shin = 0.42f;
    Matrix hip = joint(body, v3(side * 0.125f, 0.90f, 0.0f), pitch, 0.0f);
    draw_seg(w, hip, v3(0.175f, thigh, 0.195f), trousers);

    Matrix kn = descend(hip, thigh, knee);
    draw_seg(w, kn, v3(0.155f, shin, 0.175f), trousers);

    Matrix ankle = descend(kn, shin, 0.0f);
    Matrix shoe = MatrixScale(0.17f, 0.10f, 0.30f);
    shoe = MatrixMultiply(shoe, MatrixTranslate(0.0f, -0.05f, 0.055f));
    shoe = MatrixMultiply(shoe, ankle);
    Material mat = w->body_mat;
    mat.maps[MATERIAL_MAP_DIFFUSE].color = (Color){ 32, 32, 36, 255 };
    DrawMesh(w->cube, mat, shoe);
}

void actor_animate(Actor *a, float dt)
{
    float speed = sqrtf(a->vel.x * a->vel.x + a->vel.z * a->vel.z);

    if (a->pose == POSE_DOWN) {
        a->down_t = fminf2(1.0f, a->down_t + dt * 2.6f);
    } else if (a->vehicle >= 0) {
        a->pose = POSE_SIT;
    } else if (speed > 4.6f) {
        a->pose = POSE_RUN;
    } else if (speed > 0.35f) {
        a->pose = POSE_WALK;
    } else {
        a->pose = (a->alert > 0.35f || a->kind == AK_PLAYER) ? POSE_AIM : POSE_STAND;
    }

    float cadence = (a->pose == POSE_RUN) ? 2.05f : 2.6f;
    a->anim_phase += speed * cadence * dt;
    if (a->anim_phase > 2.0f * PI * 64.0f) a->anim_phase -= 2.0f * PI * 64.0f;

    float target_lean = (a->pose == POSE_RUN) ? 0.22f : (a->pose == POSE_WALK ? 0.08f : 0.0f);
    a->lean = flerpf(a->lean, target_lean, fminf2(1.0f, dt * 6.0f));
    a->bob  = fabsf(sinf(a->anim_phase)) * (a->pose == POSE_RUN ? 0.07f : 0.035f);

    if (a->recoil > 0.0f) a->recoil = fmaxf2(0.0f, a->recoil - dt * 5.5f);
    if (a->flash_t > 0.0f) a->flash_t -= dt;
    if (a->hurt_t > 0.0f) a->hurt_t -= dt;
}

void actor_draw(World *w, const Actor *a)
{
    if (!a->used) return;

    float collapse = a->down_t;
    float body_y = a->pos.y + a->bob * (1.0f - collapse);

    Matrix body = MatrixRotateY(-a->yaw);
    if (collapse > 0.001f) {
        body = MatrixMultiply(MatrixRotateX(collapse * PI * 0.5f), body);
        body_y = a->pos.y + 0.18f * collapse;
    } else {
        body = MatrixMultiply(MatrixRotateX(-a->lean * 0.5f), body);
    }
    body = MatrixMultiply(body, MatrixTranslate(a->pos.x, body_y, a->pos.z));

    Color skin = a->skin, shirt = a->shirt, trousers = a->trousers;
    if (a->hurt_t > 0.0f) {
        float f = fclampf(a->hurt_t * 4.0f, 0.0f, 1.0f);
        shirt = (Color){ (unsigned char)flerpf(shirt.r, 255, f), (unsigned char)flerpf(shirt.g, 90, f),
                         (unsigned char)flerpf(shirt.b, 90, f), 255 };
    }
    Color jacket_dark = (Color){ (unsigned char)(shirt.r * 0.62f), (unsigned char)(shirt.g * 0.62f),
                                 (unsigned char)(shirt.b * 0.62f), 255 };

    int sitting = (a->pose == POSE_SIT);
    float swing = 0.0f, arm_swing = 0.0f, knee_l = 0.0f, knee_r = 0.0f;
    if (!sitting && collapse < 0.5f) {
        float amp = (a->pose == POSE_RUN) ? 0.80f : 0.46f;
        swing = sinf(a->anim_phase) * amp;
        arm_swing = -swing * 0.75f;
        // knees only bend on the back swing, which is what sells a walk
        knee_l = fmaxf2(0.0f, -sinf(a->anim_phase)) * (a->pose == POSE_RUN ? 1.25f : 0.65f);
        knee_r = fmaxf2(0.0f,  sinf(a->anim_phase)) * (a->pose == POSE_RUN ? 1.25f : 0.65f);
    }

    // ---- torso: chest over a narrower waist, with a jacket hem
    draw_block(w, body, v3(0.0f, 1.30f, 0.0f), v3(0.47f, 0.36f, 0.27f), shirt);        // chest
    draw_block(w, body, v3(0.0f, 1.05f, 0.0f), v3(0.40f, 0.24f, 0.23f), shirt);        // waist
    draw_block(w, body, v3(0.0f, 0.96f, 0.0f), v3(0.46f, 0.14f, 0.27f), jacket_dark);  // hem
    draw_block(w, body, v3(0.0f, 1.50f, 0.0f), v3(0.34f, 0.09f, 0.26f), jacket_dark);  // collar
    draw_block(w, body, v3(0.0f, 1.56f, 0.0f), v3(0.13f, 0.07f, 0.14f), skin);         // neck

    // ---- head
    draw_block(w, body, v3(0.0f, 1.70f, 0.0f), v3(0.22f, 0.24f, 0.23f), skin);
    draw_block(w, body, v3(0.0f, 1.82f, -0.005f), v3(0.235f, 0.075f, 0.245f), a->hair);
    draw_block(w, body, v3(0.0f, 1.72f, 0.118f), v3(0.185f, 0.045f, 0.02f),
               (Color){ 40, 36, 34, 255 });                                            // brow line

    // ---- legs
    if (sitting) {
        Matrix hipL = joint(body, v3(-0.125f, 0.92f, 0.0f), -1.35f, 0.0f);
        draw_seg(w, hipL, v3(0.175f, 0.44f, 0.195f), trousers);
        draw_seg(w, descend(hipL, 0.44f, 1.35f), v3(0.155f, 0.42f, 0.175f), trousers);
        Matrix hipR = joint(body, v3(0.125f, 0.92f, 0.0f), -1.35f, 0.0f);
        draw_seg(w, hipR, v3(0.175f, 0.44f, 0.195f), trousers);
        draw_seg(w, descend(hipR, 0.44f, 1.35f), v3(0.155f, 0.42f, 0.175f), trousers);
    } else {
        draw_leg(w, body, -1.0f,  swing, knee_l, trousers);
        draw_leg(w, body,  1.0f, -swing, knee_r, trousers);
    }

    // ---- arms
    float aiming = (a->pose == POSE_AIM || (a->alert > 0.4f && !sitting)) ? 1.0f : 0.0f;
    float aim_offset = wrap_pi(a->aim_yaw - a->yaw);

    float rp = flerpf(arm_swing, -1.42f + a->recoil * 0.5f, aiming);
    float lp = flerpf(-arm_swing, -1.30f, aiming);
    float rr = flerpf(0.05f, -0.08f + aim_offset * 0.35f, aiming);
    float lr = flerpf(-0.05f, 0.26f + aim_offset * 0.35f, aiming);
    float re = flerpf(0.28f, 0.10f, aiming);
    float le = flerpf(0.28f, 0.65f, aiming);       // support hand comes across
    if (sitting) { rp = -1.15f; lp = -1.15f; rr = 0.30f; lr = -0.30f; re = le = 0.85f; }

    draw_arm(w, body, -1.0f, lp, lr, le, shirt, skin);
    draw_arm(w, body,  1.0f, rp, rr, re, shirt, skin);

    // ---- weapon in the right hand
    if (a->weapon > 0 && collapse < 0.4f) {
        float reach = aiming > 0.5f ? 0.56f : 0.26f;
        float gy = aiming > 0.5f ? 1.33f : 0.98f;
        Matrix gun = MatrixScale(0.075f, 0.115f, 0.40f);
        gun = MatrixMultiply(gun, MatrixRotateX(aiming > 0.5f ? 0.0f : 1.0f));
        gun = MatrixMultiply(gun, MatrixTranslate(0.30f, gy, reach));
        gun = MatrixMultiply(gun, body);
        Material mat = w->body_mat;
        mat.maps[MATERIAL_MAP_DIFFUSE].color = (Color){ 38, 40, 46, 255 };
        DrawMesh(w->cube, mat, gun);

        Matrix grip = MatrixScale(0.06f, 0.13f, 0.07f);
        grip = MatrixMultiply(grip, MatrixTranslate(0.30f, gy - 0.09f, reach - 0.11f));
        grip = MatrixMultiply(grip, body);
        DrawMesh(w->cube, mat, grip);
    }

    // ---- muzzle flash
    if (a->flash_t > 0.0f) {
        Vector3 fwd = yaw_forward(a->aim_yaw);
        Vector3 mp = v3(a->pos.x + fwd.x * 0.9f, a->pos.y + 1.34f, a->pos.z + fwd.z * 0.9f);
        float s = 0.30f + a->flash_t * 2.6f;
        Matrix m = MatrixScale(s, s * 0.7f, s);
        m = MatrixMultiply(m, MatrixTranslate(mp.x, mp.y, mp.z));
        Material mat = w->body_mat;
        mat.maps[MATERIAL_MAP_DIFFUSE].color = (Color){ 255, 226, 150, 255 };
        DrawMesh(w->cube, mat, m);
    }
}

// ==================================================================== rules

int actor_in_gang(const World *w, int idx)
{
    if (idx == w->player) return 1;
    for (int i = 0; i < MAX_CREW; i++)
        if (w->crew[i] == idx) {
            const Actor *a = &w->actors[idx];
            return !a->hostile;
        }
    return 0;
}

int actor_is_hostile(const World *w, const Actor *a)
{
    if (!a->used || a->pose == POSE_DOWN) return 0;
    if (a->kind == AK_ENEMY || a->kind == AK_COP) return 1;
    if (a->kind == AK_CREW && a->hostile) return 1;
    (void)w;
    return 0;
}

// ================================================================= movement

void actor_face(Actor *a, Vector3 target, float dt, float rate)
{
    float want = yaw_to(a->pos, target);
    a->yaw = turn_toward(a->yaw, want, rate * dt);
    a->aim_yaw = turn_toward(a->aim_yaw, want, rate * 1.6f * dt);
}

void actor_move(World *w, Actor *a, Vector3 wish, float speed, float dt)
{
    float len = sqrtf(wish.x * wish.x + wish.z * wish.z);
    if (len > 0.001f) { wish.x /= len; wish.z /= len; }
    else { wish.x = wish.z = 0.0f; }

    Vector3 want_vel = v3(wish.x * speed, 0.0f, wish.z * speed);
    float accel = (len > 0.01f) ? 11.0f : 15.0f;
    a->vel.x = flerpf(a->vel.x, want_vel.x, fminf2(1.0f, accel * dt));
    a->vel.z = flerpf(a->vel.z, want_vel.z, fminf2(1.0f, accel * dt));

    Vector3 to = v3(a->pos.x + a->vel.x * dt, a->pos.y, a->pos.z + a->vel.z * dt);
    Vector3 result = city_slide(&w->city, a->pos, to, 0.42f);
    if (fabsf(result.x - to.x) > 0.0001f) a->vel.x *= 0.2f;
    if (fabsf(result.z - to.z) > 0.0001f) a->vel.z *= 0.2f;
    a->pos = result;
}

// ================================================================== combat

int actor_nearest_hostile(World *w, int idx, float max_dist)
{
    Actor *self = &w->actors[idx];
    int self_gang = actor_in_gang(w, idx);
    int best = -1;
    float best_d = max_dist;

    for (int i = 0; i < MAX_ACTORS; i++) {
        Actor *o = &w->actors[i];
        if (!o->used || i == idx || o->pose == POSE_DOWN) continue;

        int o_hostile = actor_is_hostile(w, o);
        int o_gang = actor_in_gang(w, i);
        int enemy = self_gang ? o_hostile : (o_gang && (self->kind == AK_ENEMY || self->kind == AK_COP));
        if (!enemy) continue;

        float d = v3_dist_flat(self->pos, o->pos);
        if (d >= best_d) continue;
        if (!city_los(&w->city, v3(self->pos.x, 1.3f, self->pos.z), v3(o->pos.x, 1.3f, o->pos.z))) continue;
        best_d = d;
        best = i;
    }
    return best;
}

void actor_fire(World *w, int idx, Vector3 aim_point)
{
    Actor *a = &w->actors[idx];
    const WeaponDef *wd = weapon_get(a->weapon);
    if (a->fire_cd > 0.0f || a->reload_t > 0.0f) return;

    if (wd->mag > 0 && a->mag <= 0) {
        a->reload_t = 1.9f;
        return;
    }

    a->fire_cd = 60.0f / fmaxf2(wd->rpm, 30.0f);
    if (wd->mag > 0) a->mag--;
    a->recoil = 1.0f;
    a->flash_t = 0.05f;

    Vector3 muzzle = v3(a->pos.x, a->pos.y + 1.34f, a->pos.z);
    Vector3 dir = Vector3Subtract(aim_point, muzzle);
    dir.y *= 0.35f;
    dir = Vector3Normalize(dir);

    for (int p = 0; p < wd->pellets; p++) {
        float spread = wd->spread * DEG2RADF * (1.0f / fmaxf2(a->accuracy, 0.2f));
        float yaw_err = frandrange(-spread, spread);
        float pitch_err = frandrange(-spread, spread) * 0.4f;

        Vector3 d = dir;
        float cy = cosf(yaw_err), sy = sinf(yaw_err);
        Vector3 rotated = v3(d.x * cy - d.z * sy, d.y + pitch_err, d.x * sy + d.z * cy);
        d = Vector3Normalize(rotated);

        for (int b = 0; b < MAX_BULLETS; b++) {
            Bullet *bu = &w->bullets[b];
            if (bu->used) continue;
            bu->used = 1;
            bu->pos = Vector3Add(muzzle, Vector3Scale(d, 0.7f));
            bu->trail = bu->pos;
            bu->dir = d;
            bu->speed = 118.0f;
            bu->life = wd->range / 118.0f;
            // The city would be unplayable if four SMGs did full damage at once.
        bu->damage = (idx == w->player) ? wd->damage : wd->damage * 0.34f;
            bu->owner = idx;
            bu->from_player_gang = actor_in_gang(w, idx);
            break;
        }
    }

    spawn_particles(w, Vector3Add(muzzle, Vector3Scale(dir, 0.9f)), dir, 4, 4);
    w->cam_shake = fmaxf2(w->cam_shake, (idx == w->player) ? 0.16f : 0.0f);
}

// ====================================================================== AI

static void ai_wander(World *w, Actor *a, float dt)
{
    a->think_t -= dt;
    if (a->think_t <= 0.0f || v3_dist_flat(a->pos, a->goal) < 2.0f) {
        a->think_t = frandrange(3.0f, 8.0f);
        float ang = frandrange(0.0f, 2.0f * PI);
        float dist = frandrange(8.0f, 26.0f);
        a->goal = v3(a->pos.x + cosf(ang) * dist, 0.0f, a->pos.z + sinf(ang) * dist);
        if (city_blocked(&w->city, a->goal.x, a->goal.z, 1.0f)) a->goal = a->pos;
    }

    Vector3 wish = Vector3Subtract(a->goal, a->pos);
    actor_move(w, a, wish, 1.9f, dt);
    if (v3_dist_flat(a->pos, a->goal) > 1.0f) actor_face(a, a->goal, dt, 4.0f);
}

static void ai_flee(World *w, Actor *a, float dt)
{
    a->panic = fmaxf2(0.0f, a->panic - dt * 0.12f);
    Vector3 away = a->pos;
    Actor *p = player_of(w);
    if (p) away = Vector3Subtract(Vector3Scale(a->pos, 2.0f), p->pos);
    Vector3 wish = Vector3Subtract(away, a->pos);
    actor_move(w, a, wish, 5.4f, dt);
    if (v3_dist_flat(a->pos, away) > 0.5f) actor_face(a, away, dt, 7.0f);
    if (a->panic <= 0.0f) a->ai = AI_WANDER;
}

static void ai_combat(World *w, int idx, float dt)
{
    Actor *a = &w->actors[idx];
    const WeaponDef *wd = weapon_get(a->weapon);

    if (a->target < 0 || !w->actors[a->target].used || w->actors[a->target].pose == POSE_DOWN)
        a->target = actor_nearest_hostile(w, idx, 75.0f);

    if (a->target < 0) {
        a->ai = (a->kind == AK_CREW) ? AI_FOLLOW : AI_WANDER;
        a->alert = fmaxf2(0.0f, a->alert - dt * 0.4f);
        a->patience = 0.0f;
        return;
    }

    // reaction time, so a fresh contact is not an instant hail of fire
    if (a->patience <= 0.0f) a->patience = frandrange(0.45f, 1.25f);
    a->patience -= dt;

    Actor *t = &w->actors[a->target];
    float dist = v3_dist_flat(a->pos, t->pos);
    a->alert = 1.0f;
    actor_face(a, t->pos, dt, 7.5f);

    float ideal = fminf2(wd->range * 0.55f, 16.0f);
    Vector3 wish = v3(0, 0, 0);
    if (dist > ideal + 2.0f)      wish = Vector3Subtract(t->pos, a->pos);
    else if (dist < ideal - 5.0f) wish = Vector3Subtract(a->pos, t->pos);
    else {
        // sidestep so firefights are not two statues shooting
        Vector3 to = Vector3Normalize(Vector3Subtract(t->pos, a->pos));
        float s = sinf(w->time * 1.4f + (float)idx);
        wish = v3(-to.z * s, 0.0f, to.x * s);
    }
    actor_move(w, a, wish, (a->kind == AK_COP) ? 4.4f : 4.0f, dt);

    int has_los = city_los(&w->city, v3(a->pos.x, 1.35f, a->pos.z), v3(t->pos.x, 1.35f, t->pos.z));
    if (has_los && dist < wd->range && a->patience <= 0.0f) {
        a->burst_t -= dt;
        // short bursts with real gaps between them
        if (a->burst_t < -frandrange(0.9f, 1.9f)) a->burst_t = frandrange(0.2f, 0.55f);
        if (a->burst_t > 0.0f) {
            Vector3 at = v3(t->pos.x, t->pos.y + 1.0f, t->pos.z);
            // lead badly at distance: the further away, the wilder the shot
            float slop = fminf2(dist * 0.045f, 2.2f);
            at.x += frandrange(-slop, slop);
            at.z += frandrange(-slop, slop);
            actor_fire(w, idx, at);
        }
    }
}

static void ai_follow(World *w, int idx, float dt)
{
    Actor *a = &w->actors[idx];
    Actor *p = player_of(w);
    if (!p) return;

    int enemy = actor_nearest_hostile(w, idx, 42.0f);
    if (enemy >= 0) { a->target = enemy; a->ai = AI_COMBAT; return; }

    // stand off the player's shoulder, side depending on which of the two you are
    float side = (a->crew_id == 0) ? -1.0f : 1.0f;
    Vector3 fwd = yaw_forward(p->yaw);
    Vector3 right = v3(fwd.z, 0.0f, -fwd.x);
    Vector3 slot = Vector3Add(p->pos, Vector3Scale(right, 2.4f * side));
    slot = Vector3Add(slot, Vector3Scale(fwd, 1.3f));

    float d = v3_dist_flat(a->pos, slot);
    if (d > 1.4f) {
        float speed = (d > 9.0f) ? 6.4f : (d > 4.0f ? 4.6f : 2.4f);
        actor_move(w, a, Vector3Subtract(slot, a->pos), speed, dt);
        actor_face(a, slot, dt, 6.0f);
    } else {
        actor_move(w, a, v3(0, 0, 0), 0.0f, dt);
        a->yaw = turn_toward(a->yaw, p->yaw, dt * 4.0f);
        a->aim_yaw = a->yaw;
    }

    // teleport back if the city swallowed them
    if (v3_dist_flat(a->pos, p->pos) > 90.0f) {
        a->pos = Vector3Add(p->pos, v3(1.5f, 0.0f, 1.5f));
        a->vel = v3(0, 0, 0);
    }
}

void actor_update(World *w, int idx, float dt)
{
    Actor *a = &w->actors[idx];
    if (!a->used) return;

    if (a->fire_cd > 0.0f) a->fire_cd -= dt;
    if (a->reload_t > 0.0f) {
        a->reload_t -= dt;
        if (a->reload_t <= 0.0f) {
            const WeaponDef *wd = weapon_get(a->weapon);
            a->mag = wd->mag;
        }
    }

    if (a->pose == POSE_DOWN) { actor_animate(a, dt); return; }

    if (a->vehicle >= 0) {
        Vehicle *v = &w->vehicles[a->vehicle];
        Vector3 seat_off = (a->seat == 0) ? v3(-0.42f, 0.72f, 0.15f) : v3(0.42f, 0.72f, 0.15f);
        if (a->seat >= 2) seat_off = v3((a->seat == 2) ? -0.42f : 0.42f, 0.72f, -0.85f);
        float c = cosf(v->yaw), s = sinf(v->yaw);
        a->pos = v3(v->pos.x + seat_off.x * c + seat_off.z * s,
                    v->pos.y + seat_off.y - 0.9f,
                    v->pos.z - seat_off.x * s + seat_off.z * c);
        a->yaw = v->yaw;
        a->aim_yaw = v->yaw;
        a->vel = v3(0, 0, 0);
        actor_animate(a, dt);
        return;
    }

    if (idx != w->player) {
        switch (a->ai) {
            case AI_WANDER: {
                int enemy = (a->kind == AK_ENEMY || a->kind == AK_COP)
                          ? actor_nearest_hostile(w, idx, 55.0f) : -1;
                if (enemy >= 0) { a->target = enemy; a->ai = AI_COMBAT; }
                else ai_wander(w, a, dt);
                break;
            }
            case AI_FOLLOW: ai_follow(w, idx, dt); break;
            case AI_COMBAT: ai_combat(w, idx, dt); break;
            case AI_FLEE:   ai_flee(w, a, dt); break;
            case AI_IDLE:
            default:
                actor_move(w, a, v3(0, 0, 0), 0.0f, dt);
                break;
        }
        a->alert = fmaxf2(0.0f, a->alert - dt * 0.25f);
    }

    actor_animate(a, dt);
}
