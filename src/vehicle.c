#include "game.h"
#include "render.h"
#include "mathx.h"
#include "audio.h"
#include <string.h>

// Arcade driving: one speed scalar along the car's facing, steering that only
// bites once you are rolling, and a hard stop when the city says no.

typedef struct { float len, wid, hgt, cabin, accel, top, grip; } CarSpec;

static CarSpec spec_of(VehicleKind k)
{
    switch (k) {
        case VK_VAN:    { CarSpec s = { 4.9f, 2.1f, 1.05f, 1.25f, 10.0f, 21.0f, 1.5f }; return s; }
        case VK_MUSCLE: { CarSpec s = { 4.6f, 2.0f, 0.78f, 0.60f, 19.0f, 34.0f, 2.1f }; return s; }
        case VK_COP:    { CarSpec s = { 4.5f, 1.95f, 0.82f, 0.66f, 17.0f, 31.0f, 2.2f }; return s; }
        default:        { CarSpec s = { 4.3f, 1.88f, 0.80f, 0.62f, 14.0f, 27.0f, 1.9f }; return s; }
    }
}

static void draw_part(World *w, Matrix body, Vector3 centre, Vector3 size, Color col)
{
    Matrix m = MatrixScale(size.x, size.y, size.z);
    m = MatrixMultiply(m, MatrixTranslate(centre.x, centre.y, centre.z));
    m = MatrixMultiply(m, body);
    Material mat = w->body_mat;
    mat.maps[MATERIAL_MAP_DIFFUSE].color = col;
    DrawMesh(w->cube, mat, m);
}

// A part rotated about its own X axis - lets the glass rake back.
static void draw_part_rot(World *w, Matrix body, Vector3 centre, Vector3 size, float pitch, Color col)
{
    Matrix m = MatrixScale(size.x, size.y, size.z);
    m = MatrixMultiply(m, MatrixRotateX(pitch));
    m = MatrixMultiply(m, MatrixTranslate(centre.x, centre.y, centre.z));
    m = MatrixMultiply(m, body);
    Material mat = w->body_mat;
    mat.maps[MATERIAL_MAP_DIFFUSE].color = col;
    DrawMesh(w->cube, mat, m);
}

void vehicle_draw(World *w, const Vehicle *v)
{
    if (!v->used) return;
    CarSpec s = spec_of(v->kind);

    Matrix body = MatrixMultiply(MatrixRotateY(-v->yaw), MatrixTranslate(v->pos.x, v->pos.y, v->pos.z));

    Color paint = v->paint;
    Color dark  = (Color){ (unsigned char)(paint.r * 0.55f), (unsigned char)(paint.g * 0.55f),
                           (unsigned char)(paint.b * 0.55f), 255 };
    Color trim  = (Color){ 28, 29, 33, 255 };
    Color chrome= (Color){ 168, 172, 180, 255 };
    Color glass = (Color){ 22, 28, 40, 255 };
    Color tyre  = (Color){ 20, 20, 23, 255 };
    Color rim   = (Color){ 130, 134, 142, 255 };

    float W = s.wid, L = s.len;
    float wheel_r = 0.34f;
    float sill_y = wheel_r + 0.06f;              // body sits just above the tyres

    // --- lower body and a narrower upper body: two steps read as shoulders
    draw_part(w, body, v3(0.0f, sill_y + 0.22f, 0.0f), v3(W, 0.44f, L), paint);
    draw_part(w, body, v3(0.0f, sill_y + 0.52f, -0.05f), v3(W * 0.97f, 0.26f, L * 0.94f), paint);

    // bonnet and boot sit lower than the cabin
    draw_part(w, body, v3(0.0f, sill_y + 0.62f, L * 0.30f), v3(W * 0.93f, 0.12f, L * 0.34f), paint);
    draw_part(w, body, v3(0.0f, sill_y + 0.62f, -L * 0.33f), v3(W * 0.93f, 0.12f, L * 0.28f), paint);

    // --- cabin
    float cab_y = sill_y + 0.52f + s.cabin * 0.5f + 0.06f;
    draw_part(w, body, v3(0.0f, cab_y, -L * 0.06f), v3(W * 0.86f, s.cabin, L * 0.42f), paint);
    // side glass, inset so the pillars show
    draw_part(w, body, v3(-W * 0.435f, cab_y + 0.02f, -L * 0.06f), v3(0.03f, s.cabin * 0.62f, L * 0.33f), glass);
    draw_part(w, body, v3( W * 0.435f, cab_y + 0.02f, -L * 0.06f), v3(0.03f, s.cabin * 0.62f, L * 0.33f), glass);
    // raked windscreen and rear glass
    draw_part_rot(w, body, v3(0.0f, cab_y + 0.03f, L * 0.13f), v3(W * 0.80f, s.cabin * 0.78f, 0.05f), -0.42f, glass);
    draw_part_rot(w, body, v3(0.0f, cab_y + 0.03f, -L * 0.26f), v3(W * 0.78f, s.cabin * 0.70f, 0.05f), 0.46f, glass);
    // roof
    draw_part(w, body, v3(0.0f, cab_y + s.cabin * 0.5f, -L * 0.06f), v3(W * 0.84f, 0.07f, L * 0.40f), dark);

    // --- sills, bumpers, arches
    draw_part(w, body, v3(0.0f, sill_y - 0.06f, 0.0f), v3(W * 1.02f, 0.14f, L * 0.90f), trim);
    draw_part(w, body, v3(0.0f, sill_y + 0.16f, L * 0.5f), v3(W * 1.01f, 0.22f, 0.16f), trim);
    draw_part(w, body, v3(0.0f, sill_y + 0.16f, -L * 0.5f), v3(W * 1.01f, 0.22f, 0.16f), trim);
    draw_part(w, body, v3(0.0f, sill_y + 0.30f, L * 0.5f + 0.03f), v3(W * 0.55f, 0.07f, 0.06f), chrome);

    // --- wheels, proud of the body where they belong
    float wx = W * 0.5f + 0.02f, wz = L * 0.31f;
    for (int i = 0; i < 4; i++) {
        float sx = (i & 1) ? wx : -wx;
        float sz = (i < 2) ? wz : -wz;
        Matrix m = MatrixScale(0.20f, wheel_r * 2.0f, wheel_r * 2.0f);
        m = MatrixMultiply(m, MatrixRotateX(v->wheel_spin));
        if (i < 2) m = MatrixMultiply(m, MatrixRotateY(-v->steer * 0.5f));
        m = MatrixMultiply(m, MatrixTranslate(sx, wheel_r, sz));
        m = MatrixMultiply(m, body);
        Material mat = w->body_mat;
        mat.maps[MATERIAL_MAP_DIFFUSE].color = tyre;
        DrawMesh(w->cube, mat, m);

        Matrix hub = MatrixScale(0.06f, wheel_r * 1.05f, wheel_r * 1.05f);
        hub = MatrixMultiply(hub, MatrixRotateX(v->wheel_spin));
        if (i < 2) hub = MatrixMultiply(hub, MatrixRotateY(-v->steer * 0.5f));
        hub = MatrixMultiply(hub, MatrixTranslate(sx + (sx > 0 ? 0.09f : -0.09f), wheel_r, sz));
        hub = MatrixMultiply(hub, body);
        mat.maps[MATERIAL_MAP_DIFFUSE].color = rim;
        DrawMesh(w->cube, mat, hub);
    }

    // --- lamps
    Color head = (Color){ 255, 244, 214, 255 };
    Color tail = (Color){ 226, 54, 44, 255 };
    draw_part(w, body, v3(-W * 0.34f, sill_y + 0.42f, L * 0.5f + 0.02f), v3(0.36f, 0.15f, 0.07f), head);
    draw_part(w, body, v3( W * 0.34f, sill_y + 0.42f, L * 0.5f + 0.02f), v3(0.36f, 0.15f, 0.07f), head);
    draw_part(w, body, v3(-W * 0.34f, sill_y + 0.42f, -L * 0.5f - 0.02f), v3(0.34f, 0.13f, 0.07f), tail);
    draw_part(w, body, v3( W * 0.34f, sill_y + 0.42f, -L * 0.5f - 0.02f), v3(0.34f, 0.13f, 0.07f), tail);

    if (v->kind == VK_COP) {
        float t = sinf(v->siren_t * 9.0f);
        Color a = (t > 0.0f) ? (Color){ 70, 110, 255, 255 } : (Color){ 26, 28, 52, 255 };
        Color b = (t > 0.0f) ? (Color){ 40, 26, 52, 255 } : (Color){ 255, 62, 58, 255 };
        float ly = cab_y + s.cabin * 0.5f + 0.12f;
        draw_part(w, body, v3(-0.32f, ly, -L * 0.06f), v3(0.44f, 0.14f, 0.26f), a);
        draw_part(w, body, v3( 0.32f, ly, -L * 0.06f), v3(0.44f, 0.14f, 0.26f), b);
        draw_part(w, body, v3(0.0f, ly, -L * 0.06f), v3(0.22f, 0.10f, 0.20f), trim);
    }
}

int vehicle_nearest(World *w, Vector3 pos, float max_dist)
{
    int best = -1;
    float bd = max_dist;
    for (int i = 0; i < MAX_VEHICLES; i++) {
        if (!w->vehicles[i].used) continue;
        float d = v3_dist_flat(w->vehicles[i].pos, pos);
        if (d < bd) { bd = d; best = i; }
    }
    return best;
}

void vehicle_enter(World *w, int actor_idx, int veh_idx)
{
    if (veh_idx < 0 || actor_idx < 0) return;
    Vehicle *v = &w->vehicles[veh_idx];
    Actor *a = &w->actors[actor_idx];
    if (!v->used || a->vehicle >= 0) return;

    int seat = -1;
    if (v->driver < 0) seat = 0;
    else for (int i = 1; i < 4; i++) if (v->seats[i] < 0) { seat = i; break; }
    if (seat < 0) return;

    if (seat == 0) v->driver = actor_idx;
    v->seats[seat] = actor_idx;
    a->vehicle = veh_idx;
    a->seat = seat;
    a->pose = POSE_SIT;
}

void vehicle_exit(World *w, int actor_idx)
{
    Actor *a = &w->actors[actor_idx];
    if (a->vehicle < 0) return;
    Vehicle *v = &w->vehicles[a->vehicle];

    if (v->driver == actor_idx) v->driver = -1;
    for (int i = 0; i < 4; i++) if (v->seats[i] == actor_idx) v->seats[i] = -1;

    float c = cosf(v->yaw), s = sinf(v->yaw);
    Vector3 side = v3(-2.2f, 0.0f, 0.0f);
    Vector3 out = v3(v->pos.x + side.x * c + side.z * s, 0.0f, v->pos.z - side.x * s + side.z * c);
    if (city_blocked(&w->city, out.x, out.z, 0.5f)) {
        side.x = 2.2f;
        out = v3(v->pos.x + side.x * c, 0.0f, v->pos.z - side.x * s);
    }
    a->pos = out;
    a->vehicle = -1;
    a->seat = -1;
    a->pose = POSE_STAND;
    a->vel = v3(0, 0, 0);
}

void vehicle_drive_input(World *w, int veh_idx, float throttle, float steer, float handbrake, float dt)
{
    Vehicle *v = &w->vehicles[veh_idx];
    if (!v->used) return;
    CarSpec s = spec_of(v->kind);

    float target_steer = fclampf(steer, -1.0f, 1.0f);
    v->steer = flerpf(v->steer, target_steer, fminf2(1.0f, dt * 7.0f));

    if (throttle > 0.01f)       v->speed += s.accel * throttle * dt;
    else if (throttle < -0.01f) v->speed += s.accel * 1.35f * throttle * dt;

    float drag = 0.62f + handbrake * 3.4f;
    v->speed -= v->speed * drag * dt;
    if (fabsf(v->speed) < 0.08f) v->speed = 0.0f;
    v->speed = fclampf(v->speed, -s.top * 0.35f, s.top);

    float grip = s.grip * (1.0f - handbrake * 0.55f);
    float turn_rate = grip * fclampf(fabsf(v->speed) / 9.0f, 0.0f, 1.0f) * fsignf(v->speed);
    v->yaw += v->steer * turn_rate * dt;

    Vector3 fwd = yaw_forward(v->yaw);
    Vector3 want = v3(v->pos.x + fwd.x * v->speed * dt, v->pos.y, v->pos.z + fwd.z * v->speed * dt);

    float radius = s.wid * 0.55f;
    Vector3 nose = v3(want.x + fwd.x * s.len * 0.45f, 0.0f, want.z + fwd.z * s.len * 0.45f);
    if (city_blocked(&w->city, nose.x, nose.z, radius)) {
        float impact = fabsf(v->speed);
        v->speed = -v->speed * 0.22f;
        v->hp -= impact * 1.4f;
        if (impact > 8.0f) {
            spawn_particles(w, nose, v3(0, 1, 0), 12, 0);
            snd_play_at(SFX_CRASH, v->pos, fminf2(1.0f, impact * 0.06f), frandrange(0.9f, 1.1f));
            w->cam_shake = fmaxf2(w->cam_shake, fminf2(0.6f, impact * 0.03f));
        }
    } else {
        v->pos = want;
    }

    v->vel = v3(fwd.x * v->speed, 0.0f, fwd.z * v->speed);
    v->wheel_spin += v->speed * dt * 2.6f;
    v->engine = fclampf(fabsf(v->speed) / s.top, 0.0f, 1.0f);

    // headlights sweep with the car
    Vector3 lp = v3(v->pos.x + fwd.x * (s.len * 0.5f + 3.4f), 0.85f, v->pos.z + fwd.z * (s.len * 0.5f + 3.4f));
    Vector3 right = v3(fwd.z, 0.0f, -fwd.x);
    rnd_light_move(v->light_l, Vector3Add(lp, Vector3Scale(right, -0.7f)));
    rnd_light_move(v->light_r, Vector3Add(lp, Vector3Scale(right, 0.7f)));
}

void vehicle_ai_drive(World *w, int veh_idx, Vector3 goal, float dt)
{
    Vehicle *v = &w->vehicles[veh_idx];
    float to_goal = yaw_to(v->pos, goal);
    float err = wrap_pi(to_goal - v->yaw);

    Vector3 fwd = yaw_forward(v->yaw);
    float look = 5.0f + fabsf(v->speed) * 0.55f;
    Vector3 probe = v3(v->pos.x + fwd.x * look, 0.0f, v->pos.z + fwd.z * look);
    int blocked = city_blocked(&w->city, probe.x, probe.z, 1.7f);

    // brake for the car in front, and for anyone crossing
    float nearest = 999.0f;
    for (int i = 0; i < MAX_VEHICLES; i++) {
        if (i == veh_idx || !w->vehicles[i].used) continue;
        Vector3 to = Vector3Subtract(w->vehicles[i].pos, v->pos);
        float ahead = to.x * fwd.x + to.z * fwd.z;
        if (ahead < 0.5f || ahead > look + 4.0f) continue;
        float lateral = fabsf(to.x * fwd.z - to.z * fwd.x);
        if (lateral < 2.6f) nearest = fminf2(nearest, ahead);
    }
    for (int i = 0; i < MAX_ACTORS; i++) {
        Actor *a = &w->actors[i];
        if (!a->used || a->vehicle >= 0 || a->pose == POSE_DOWN) continue;
        Vector3 to = Vector3Subtract(a->pos, v->pos);
        float ahead = to.x * fwd.x + to.z * fwd.z;
        if (ahead < 0.5f || ahead > look) continue;
        float lateral = fabsf(to.x * fwd.z - to.z * fwd.x);
        if (lateral < 2.2f) nearest = fminf2(nearest, ahead);
    }

    float steer = fclampf(err * 1.7f, -1.0f, 1.0f);
    float throttle = (fabsf(err) > 1.1f) ? 0.45f : 0.85f;
    float brake = 0.0f;

    if (blocked) { throttle = 0.10f; brake = 0.35f; }
    if (nearest < 7.0f) { throttle = 0.0f; brake = 0.7f; }
    if (nearest < 4.0f) { throttle = -0.25f; brake = 1.0f; }
    if (v3_dist_flat(v->pos, goal) < 5.0f) throttle = fminf2(throttle, 0.35f);

    // Steering only bites while rolling, so a car stopped nose-first against a
    // wall can never turn out of it. Back up with opposite lock instead.
    if (fabsf(v->speed) < 0.8f && (blocked || nearest < 6.0f)) v->stuck_t += dt;
    else v->stuck_t = fmaxf2(0.0f, v->stuck_t - dt * 2.5f);

    if (v->stuck_t > 1.0f) {
        throttle = -0.7f;
        steer = -steer;
        brake = 0.0f;
        if (v->stuck_t > 3.2f) v->stuck_t = 0.0f;   // try forward again
    }

    vehicle_drive_input(w, veh_idx, throttle, steer, brake, dt);
}

void vehicle_update(World *w, int idx, float dt)
{
    Vehicle *v = &w->vehicles[idx];
    if (!v->used) return;

    v->siren_t += dt;

    if (v->driver < 0) {
        // parked: bleed off any momentum
        vehicle_drive_input(w, idx, 0.0f, 0.0f, 1.0f, dt);
        rnd_set_light_active(v->light_l, 0);
        rnd_set_light_active(v->light_r, 0);
    } else {
        rnd_set_light_active(v->light_l, 1);
        rnd_set_light_active(v->light_r, 1);
    }

    if (v->hp <= 0.0f && v->used) {
        spawn_particles(w, v3(v->pos.x, v->pos.y + 1.0f, v->pos.z), v3(0, 1, 0), 26, 1);
        for (int i = 0; i < 4; i++)
            if (v->seats[i] >= 0) {
                int a = v->seats[i];
                vehicle_exit(w, a);
                w->actors[a].hp -= 45.0f;
            }
        rnd_set_light_active(v->light_l, 0);
        rnd_set_light_active(v->light_r, 0);
        v->used = 0;
    }
}
