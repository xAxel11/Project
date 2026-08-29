#include "game.h"
#include "render.h"
#include "mathx.h"
#include "audio.h"
#include <string.h>
#include <stdio.h>

// =============================================================== the rig
//
// Nobody here is a skinned mesh. Every person is nine boxes hung off a body
// transform, posed each frame from one phase value, the aim yaw and a
// collapse timer. It animates walking, running, aiming, recoil, sitting in a
// car and dying without a single keyframe.

static void seg(World *w, Matrix frame, Vector3 size, Material mat, Color tint, Mesh mesh)
{
    (void)w;
    Matrix m = MatrixScale(size.x, size.y, size.z);
    m = MatrixMultiply(m, frame);
    mat.maps[MATERIAL_MAP_DIFFUSE].color = tint;
    DrawMesh(mesh, mat, m);
}

// A part centred on a point rather than hanging from a joint.
static void part(World *w, Matrix body, Vector3 centre, Vector3 size,
                 Material mat, Color tint, Mesh mesh)
{
    Matrix f = MatrixTranslate(centre.x, centre.y + size.y * 0.5f, centre.z);
    f = MatrixMultiply(f, body);
    seg(w, f, size, mat, tint, mesh);
}

static void part_box(World *w, Matrix body, Vector3 centre, Vector3 size, Color tint)
{
    Matrix m = MatrixScale(size.x, size.y, size.z);
    m = MatrixMultiply(m, MatrixTranslate(centre.x, centre.y, centre.z));
    m = MatrixMultiply(m, body);
    Material mat = w->body_mat;
    mat.maps[MATERIAL_MAP_DIFFUSE].color = tint;
    DrawMesh(w->cube, mat, m);
}

static Matrix joint(Matrix parent, Vector3 pivot, float pitch, float roll)
{
    Matrix m = MatrixRotateZ(roll);
    m = MatrixMultiply(m, MatrixRotateX(pitch));
    m = MatrixMultiply(m, MatrixTranslate(pivot.x, pivot.y, pivot.z));
    return MatrixMultiply(m, parent);
}

static Matrix descend(Matrix frame, float len, float pitch)
{
    Matrix m = MatrixRotateX(pitch);
    m = MatrixMultiply(m, MatrixTranslate(0.0f, -len, 0.0f));
    return MatrixMultiply(m, frame);
}

// Each weapon gets its own shape in the hand: you can tell what someone is
// carrying from across the street.
static void gun_part(World *w, Matrix hand, Vector3 off, Vector3 size, float pitch, Color col)
{
    Matrix m = MatrixScale(size.x, size.y, size.z);
    if (pitch != 0.0f) m = MatrixMultiply(m, MatrixRotateX(pitch));
    m = MatrixMultiply(m, MatrixTranslate(off.x, off.y, off.z));
    m = MatrixMultiply(m, hand);
    Material mat = w->mat_leather;
    mat.maps[MATERIAL_MAP_DIFFUSE].color = col;
    DrawMesh(w->cube, mat, m);
}

static void draw_weapon(World *w, Matrix hand, const char *id)
{
    Color steel = (Color){ 44, 46, 52, 255 };
    Color dark  = (Color){ 28, 29, 34, 255 };
    Color wood  = (Color){ 104, 68, 40, 255 };

    if (id[0] == 's' && id[1] == 'm') {            // smg
        gun_part(w, hand, v3(0, 0, 0.06f),    v3(0.070f, 0.115f, 0.30f), 0, steel);
        gun_part(w, hand, v3(0, -0.11f, 0.02f), v3(0.048f, 0.19f, 0.06f), 0.20f, dark);   // magazine
        gun_part(w, hand, v3(0, 0.005f, 0.27f), v3(0.038f, 0.038f, 0.18f), 0, dark);      // barrel
        gun_part(w, hand, v3(0, -0.01f, -0.15f), v3(0.045f, 0.065f, 0.16f), 0, dark);     // stock
    } else if (id[0] == 's' && id[1] == 'h') {     // shotgun
        gun_part(w, hand, v3(0, 0.01f, 0.20f),  v3(0.052f, 0.058f, 0.58f), 0, steel);
        gun_part(w, hand, v3(0, -0.05f, 0.18f), v3(0.062f, 0.055f, 0.16f), 0, dark);      // pump
        gun_part(w, hand, v3(0, -0.02f, -0.16f), v3(0.058f, 0.10f, 0.28f), 0.10f, wood);  // stock
    } else if (id[0] == 'r') {                     // rifle
        gun_part(w, hand, v3(0, 0, 0.10f),      v3(0.066f, 0.105f, 0.36f), 0, steel);
        gun_part(w, hand, v3(0, 0.005f, 0.40f), v3(0.040f, 0.040f, 0.34f), 0, dark);      // barrel
        gun_part(w, hand, v3(0, -0.11f, 0.04f), v3(0.046f, 0.20f, 0.07f), 0.30f, dark);   // magazine
        gun_part(w, hand, v3(0, -0.02f, -0.18f), v3(0.055f, 0.095f, 0.22f), 0, dark);     // stock
        gun_part(w, hand, v3(0, 0.085f, 0.12f), v3(0.042f, 0.042f, 0.17f), 0, steel);     // optic
    } else {                                       // pistol
        gun_part(w, hand, v3(0, 0, 0.05f),      v3(0.055f, 0.085f, 0.24f), 0, steel);
        gun_part(w, hand, v3(0, -0.09f, -0.04f), v3(0.050f, 0.135f, 0.075f), 0.28f, dark);
    }
}

static void draw_arm(World *w, Matrix body, Vector3 shoulder, float pitch, float roll,
                     float elbow, Material sleeve, Color sleeve_col, Color skin, float thick)
{
    const float upper = 0.30f, fore = 0.28f;
    Matrix sh = joint(body, shoulder, pitch, roll);
    seg(w, sh, v3(0.145f * thick, upper, 0.150f * thick), sleeve, sleeve_col, w->limb);

    Matrix el = descend(sh, upper, elbow);
    seg(w, el, v3(0.120f * thick, fore, 0.126f * thick), sleeve, sleeve_col, w->limb);

    Matrix wrist = descend(el, fore, 0.0f);
    seg(w, wrist, v3(0.105f, 0.14f, 0.115f), w->mat_skin, skin, w->limb);
}

static void draw_leg(World *w, Matrix body, float side, float hip_y, float pitch, float knee,
                     Material trouser, Color trouser_col, float thick)
{
    const float thigh = 0.44f, shin = 0.42f;
    Matrix hip = joint(body, v3(side * 0.125f * thick, hip_y, 0.0f), pitch, 0.0f);
    seg(w, hip, v3(0.225f * thick, thigh, 0.235f * thick), trouser, trouser_col, w->limb);

    Matrix kn = descend(hip, thigh, knee);
    seg(w, kn, v3(0.180f * thick, shin, 0.190f * thick), trouser, trouser_col, w->limb);

    Matrix ankle = descend(kn, shin, 0.0f);
    Matrix shoe = MatrixScale(0.175f, 0.11f, 0.31f);
    shoe = MatrixMultiply(shoe, MatrixTranslate(0.0f, -0.055f, 0.06f));
    shoe = MatrixMultiply(shoe, ankle);
    Material mat = w->mat_leather;
    mat.maps[MATERIAL_MAP_DIFFUSE].color = (Color){ 46, 44, 42, 255 };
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

    a->idle_t += dt;
    if (a->recoil > 0.0f) a->recoil = fmaxf2(0.0f, a->recoil - dt * 5.5f);
    if (a->flash_t > 0.0f) a->flash_t -= dt;
    if (a->hurt_t > 0.0f) a->hurt_t -= dt;
}

void actor_draw(World *w, const Actor *a)
{
    if (!a->used) return;

    rnd_set_uv_scale(1.25f, 1.6f);

    float H = (a->build_h > 0.01f) ? a->build_h : 1.0f;
    float G = (a->build_g > 0.01f) ? a->build_g : 1.0f;
    float S = (a->build_s > 0.01f) ? a->build_s : 1.0f;

    float collapse = a->down_t;
    float body_y = a->pos.y + a->bob * (1.0f - collapse);

    Matrix body = MatrixRotateY(-a->yaw);
    if (collapse > 0.001f) {
        // fall away from whatever hit you, not always forwards
        float rel = wrap_pi(a->death_yaw - a->yaw);
        Matrix fall = MatrixRotateY(rel);
        fall = MatrixMultiply(fall, MatrixRotateX(collapse * PI * 0.5f));
        fall = MatrixMultiply(fall, MatrixRotateY(-rel));
        body = MatrixMultiply(fall, body);
        body_y = a->pos.y + 0.20f * collapse;
    } else {
        // breathing, plus a flinch when hit
        float breath = sinf(a->idle_t * 1.7f) * 0.016f;
        float flinch = fclampf(a->hurt_t * 2.2f, 0.0f, 1.0f) * 0.30f;
        body = MatrixMultiply(MatrixRotateX(-a->lean * 0.5f + flinch), body);
        body_y += breath * (1.0f - fminf2(1.0f, sqrtf(a->vel.x * a->vel.x + a->vel.z * a->vel.z)));
    }
    body = MatrixMultiply(body, MatrixTranslate(a->pos.x, body_y, a->pos.z));

    Color skin = a->skin, shirt = a->shirt, trousers = a->trousers, under = a->under;
    if (a->hurt_t > 0.0f) {
        float f = fclampf(a->hurt_t * 4.0f, 0.0f, 1.0f);
        shirt = (Color){ (unsigned char)flerpf(shirt.r, 255, f), (unsigned char)flerpf(shirt.g, 90, f),
                         (unsigned char)flerpf(shirt.b, 90, f), 255 };
    }
    Color trim = (Color){ (unsigned char)(shirt.r * 0.60f), (unsigned char)(shirt.g * 0.60f),
                          (unsigned char)(shirt.b * 0.60f), 255 };

    // ---- what they are wearing decides which materials the parts use
    Material torso_mat = w->mat_cloth, sleeve_mat = w->mat_cloth, leg_mat = w->mat_denim;
    Color sleeve_col = shirt;
    int bare_arms = 0, long_hem = 0, hood = 0;

    switch (a->outfit) {
        case OUTFIT_JACKET: torso_mat = w->mat_leather; sleeve_mat = w->mat_leather; break;
        case OUTFIT_HOODIE: torso_mat = w->mat_cloth;   sleeve_mat = w->mat_cloth; hood = 1; break;
        case OUTFIT_VEST:   torso_mat = w->mat_leather; bare_arms = 1; break;
        case OUTFIT_TANK:   torso_mat = w->mat_cloth;   bare_arms = 1; break;
        case OUTFIT_COAT:   torso_mat = w->mat_cloth;   sleeve_mat = w->mat_cloth; long_hem = 1; break;
        default: break;
    }
    if (bare_arms) { sleeve_mat = w->mat_skin; sleeve_col = skin; }

    float chest_w = 0.415f * (0.55f + 0.45f * G) * S;
    float belly_w = 0.375f * G * 1.06f;
    float depth_c = 0.27f * (0.7f + 0.3f * G);
    float depth_b = 0.26f * G;
    float arm_x   = chest_w * 0.46f;
    float hip_y   = 0.90f * H;

    int sitting = (a->pose == POSE_SIT);
    float swing = 0.0f, arm_swing = 0.0f, knee_l = 0.0f, knee_r = 0.0f;
    if (!sitting && collapse < 0.5f) {
        float amp = (a->pose == POSE_RUN) ? 0.80f : 0.46f;
        swing = sinf(a->anim_phase) * amp;
        arm_swing = -swing * 0.75f;
        knee_l = fmaxf2(0.0f, -sinf(a->anim_phase)) * (a->pose == POSE_RUN ? 1.25f : 0.65f);
        knee_r = fmaxf2(0.0f,  sinf(a->anim_phase)) * (a->pose == POSE_RUN ? 1.25f : 0.65f);
    }

    // ---- torso: hips, belly, chest, shoulders
    part(w, body, v3(0.0f, hip_y + 0.04f, 0.0f), v3(belly_w * 0.98f, 0.24f * H, depth_b), torso_mat, trim, w->trunk);
    part(w, body, v3(0.0f, hip_y + 0.20f * H, 0.0f), v3(belly_w, 0.28f * H, depth_b), torso_mat, shirt, w->trunk);
    part(w, body, v3(0.0f, hip_y + 0.46f * H, 0.0f), v3(chest_w, 0.28f * H, depth_c), torso_mat, shirt, w->trunk);
    part(w, body, v3(0.0f, hip_y + 0.70f * H, 0.0f), v3(chest_w * 1.03f, 0.09f * H, depth_c * 0.96f),
         torso_mat, trim, w->trunk);

    if (long_hem)
        part(w, body, v3(0.0f, hip_y - 0.30f * H, 0.0f), v3(belly_w * 1.02f, 0.34f * H, depth_b * 1.02f),
             torso_mat, shirt, w->trunk);

    // an open jacket showing the shirt underneath
    if (a->outfit == OUTFIT_JACKET || a->outfit == OUTFIT_COAT) {
        part_box(w, body, v3(0.0f, hip_y + 0.42f * H, depth_c * 0.5f + 0.005f),
                 v3(chest_w * 0.32f, 0.52f * H, 0.03f), under);
        part_box(w, body, v3(-chest_w * 0.22f, hip_y + 0.48f * H, depth_c * 0.5f + 0.02f),
                 v3(chest_w * 0.16f, 0.40f * H, 0.04f), trim);
        part_box(w, body, v3( chest_w * 0.22f, hip_y + 0.48f * H, depth_c * 0.5f + 0.02f),
                 v3(chest_w * 0.16f, 0.40f * H, 0.04f), trim);
    }
    if (a->outfit == OUTFIT_TANK || a->outfit == OUTFIT_VEST) {
        // straps over the shoulders
        part_box(w, body, v3(-chest_w * 0.28f, hip_y + 0.72f * H, 0.0f), v3(0.09f, 0.10f, depth_c), shirt);
        part_box(w, body, v3( chest_w * 0.28f, hip_y + 0.72f * H, 0.0f), v3(0.09f, 0.10f, depth_c), shirt);
    }
    if (hood)
        part(w, body, v3(0.0f, hip_y + 0.72f * H, -depth_c * 0.42f),
             v3(chest_w * 0.62f, 0.26f * H, 0.20f), torso_mat, trim, w->trunk);

    // ---- head
    float head_y = hip_y + 0.80f * H;
    part(w, body, v3(0.0f, head_y - 0.06f, 0.0f), v3(0.135f, 0.10f, 0.145f), w->mat_skin, skin, w->trunk);  // neck
    part(w, body, v3(0.0f, head_y + 0.02f, 0.0f), v3(0.215f, 0.235f, 0.230f), w->mat_skin, skin, w->trunk);
    part_box(w, body, v3(0.0f, head_y + 0.10f, 0.112f), v3(0.175f, 0.035f, 0.02f), (Color){ 42, 36, 32, 255 });
    part_box(w, body, v3(0.0f, head_y + 0.075f, 0.118f), v3(0.045f, 0.06f, 0.035f), skin);   // nose
    part_box(w, body, v3(-0.108f, head_y + 0.10f, 0.0f), v3(0.03f, 0.07f, 0.06f), skin);     // ears
    part_box(w, body, v3( 0.108f, head_y + 0.10f, 0.0f), v3(0.03f, 0.07f, 0.06f), skin);

    if (a->beard > 0) {
        float bl = (a->beard == 2) ? 0.13f : 0.06f;
        part(w, body, v3(0.0f, head_y + 0.06f - bl, 0.028f), v3(0.185f, bl, 0.20f),
             w->mat_hair, a->hair, w->trunk);
    }

    if (a->headwear == 1) {           // ball cap
        part(w, body, v3(0.0f, head_y + 0.225f, 0.0f), v3(0.225f, 0.075f, 0.235f), w->mat_cloth, trim, w->trunk);
        part_box(w, body, v3(0.0f, head_y + 0.245f, 0.145f), v3(0.20f, 0.025f, 0.13f), trim);
    } else if (a->headwear == 2) {    // beanie
        part(w, body, v3(0.0f, head_y + 0.21f, 0.0f), v3(0.235f, 0.115f, 0.245f), w->mat_cloth, trim, w->trunk);
    } else {
        part(w, body, v3(0.0f, head_y + 0.215f, -0.006f), v3(0.228f, 0.075f, 0.238f),
             w->mat_hair, a->hair, w->trunk);
    }

    // ---- legs
    if (sitting) {
        Matrix hipL = joint(body, v3(-0.128f, hip_y + 0.02f, 0.0f), -1.35f, 0.0f);
        seg(w, hipL, v3(0.195f, 0.44f, 0.205f), leg_mat, trousers, w->limb);
        seg(w, descend(hipL, 0.44f, 1.35f), v3(0.16f, 0.42f, 0.175f), leg_mat, trousers, w->limb);
        Matrix hipR = joint(body, v3(0.128f, hip_y + 0.02f, 0.0f), -1.35f, 0.0f);
        seg(w, hipR, v3(0.195f, 0.44f, 0.205f), leg_mat, trousers, w->limb);
        seg(w, descend(hipR, 0.44f, 1.35f), v3(0.16f, 0.42f, 0.175f), leg_mat, trousers, w->limb);
    } else {
        float lt = 0.92f + 0.26f * G;
        draw_leg(w, body, -1.0f, hip_y + 0.02f,  swing, knee_l, leg_mat, trousers, lt);
        draw_leg(w, body,  1.0f, hip_y + 0.02f, -swing, knee_r, leg_mat, trousers, lt);
    }

    // ---- arms
    float aiming = (a->pose == POSE_AIM || (a->alert > 0.4f && !sitting)) ? 1.0f : 0.0f;
    float aim_offset = wrap_pi(a->aim_yaw - a->yaw);
    float shoulder_y = hip_y + 0.66f * H;

    float rp = flerpf(arm_swing, -1.42f + a->recoil * 0.5f, aiming);
    float lp = flerpf(-arm_swing, -1.30f, aiming);
    float rr = flerpf(0.06f + (G - 1.0f) * 0.35f, -0.08f + aim_offset * 0.35f, aiming);
    float lr = flerpf(-0.06f - (G - 1.0f) * 0.35f, 0.26f + aim_offset * 0.35f, aiming);
    float re = flerpf(0.28f, 0.10f, aiming);
    float le = flerpf(0.28f, 0.65f, aiming);
    if (sitting) { rp = -1.15f; lp = -1.15f; rr = 0.30f; lr = -0.30f; re = le = 0.85f; }

    // reloading: the support hand drops to the magazine and comes back up
    if (a->reload_t > 0.0f) {
        float k = 1.0f - fclampf(a->reload_t / 1.9f, 0.0f, 1.0f);
        float dip = sinf(fclampf(k, 0.0f, 1.0f) * PI);
        lp = flerpf(lp, -0.35f, dip);
        lr = flerpf(lr, 0.55f, dip);
        le = flerpf(le, 1.35f, dip);
        rp = flerpf(rp, -1.15f, dip * 0.6f);
    }

    float arm_thick = 1.12f + 0.45f * (G - 0.9f) + (bare_arms ? 0.06f : 0.0f);

    // deltoids, so the arm reads as joined to the body rather than pinned on
    part(w, body, v3(-arm_x, shoulder_y - 0.09f, 0.0f),
         v3(0.185f * arm_thick, 0.17f, 0.19f * arm_thick), sleeve_mat, sleeve_col, w->trunk);
    part(w, body, v3( arm_x, shoulder_y - 0.09f, 0.0f),
         v3(0.185f * arm_thick, 0.17f, 0.19f * arm_thick), sleeve_mat, sleeve_col, w->trunk);

    draw_arm(w, body, v3(-arm_x, shoulder_y, 0.0f), lp, lr, le, sleeve_mat, sleeve_col, skin, arm_thick);
    draw_arm(w, body, v3( arm_x, shoulder_y, 0.0f), rp, rr, re, sleeve_mat, sleeve_col, skin, arm_thick);

    // ---- weapon
    if (a->weapon > 0 && collapse < 0.4f) {
        float reach = aiming > 0.5f ? 0.54f : 0.24f;
        float gy = aiming > 0.5f ? shoulder_y - 0.12f : shoulder_y - 0.48f;
        Matrix hand = MatrixRotateX(aiming > 0.5f ? -a->recoil * 0.22f : 1.0f);
        hand = MatrixMultiply(hand, MatrixTranslate(arm_x, gy, reach));
        hand = MatrixMultiply(hand, body);
        draw_weapon(w, hand, weapon_get(a->weapon)->id);
    }

    // ---- muzzle flash
    if (a->flash_t > 0.0f) {
        Vector3 fwd = yaw_forward(a->aim_yaw);
        Vector3 mp = v3(a->pos.x + fwd.x * 0.9f, a->pos.y + shoulder_y - 0.1f, a->pos.z + fwd.z * 0.9f);
        float sz = 0.30f + a->flash_t * 2.6f;
        Matrix m = MatrixScale(sz, sz * 0.7f, sz);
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
        snd_play_at(SFX_RELOAD, a->pos, 0.7f, 1.0f);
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

    const char *wid = wd->id;
    SfxId shot = SFX_PISTOL;
    if (wid[0] == 's' && wid[1] == 'm') shot = SFX_SMG;
    else if (wid[0] == 's' && wid[1] == 'h') shot = SFX_SHOTGUN;
    else if (wid[0] == 'r') shot = SFX_RIFLE;
    snd_play_at(shot, muzzle, (idx == w->player) ? 0.95f : 0.8f, frandrange(0.94f, 1.07f));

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

        // civilian traffic: aim for the next junction, then the one after
        if (idx != w->player && v->driver == idx && a->ai == AI_DRIVE) {
            a->think_t -= dt;
            if (a->think_t <= 0.0f || v3_dist_flat(v->pos, a->goal) < 7.0f) {
                a->goal = city_next_node(&w->city, v->pos, v->yaw);
                a->think_t = 18.0f;
            }
            vehicle_ai_drive(w, a->vehicle, a->goal, dt);
        }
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
                if (enemy >= 0) {
                    a->target = enemy;
                    a->ai = AI_COMBAT;
                    snd_play_at(SFX_ALERT, a->pos, 0.7f, frandrange(0.9f, 1.15f));
                }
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
