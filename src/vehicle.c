#include "game.h"
#include "render.h"
#include "mathx.h"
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

void vehicle_draw(World *w, const Vehicle *v)
{
    if (!v->used) return;
    CarSpec s = spec_of(v->kind);

    Matrix body = MatrixMultiply(MatrixRotateY(-v->yaw), MatrixTranslate(v->pos.x, v->pos.y, v->pos.z));

    Color paint = v->paint;
    Color dark  = (Color){ (unsigned char)(paint.r * 0.45f), (unsigned char)(paint.g * 0.45f),
                           (unsigned char)(paint.b * 0.45f), 255 };
    Color glass = (Color){ 30, 38, 52, 255 };
    Color tyre  = (Color){ 26, 26, 30, 255 };

    draw_part(w, body, v3(0.0f, 0.62f, 0.0f), v3(s.wid, s.hgt, s.len), paint);
    draw_part(w, body, v3(0.0f, 0.62f + s.hgt * 0.5f + s.cabin * 0.5f, -0.15f),
              v3(s.wid * 0.86f, s.cabin, s.len * 0.46f), glass);
    // wheel arches / sills
    draw_part(w, body, v3(0.0f, 0.30f, 0.0f), v3(s.wid * 1.02f, 0.22f, s.len * 0.92f), dark);

    float wheel_r = 0.36f;
    float wx = s.wid * 0.52f, wz = s.len * 0.32f;
    float spin = v->wheel_spin;
    for (int i = 0; i < 4; i++) {
        float sx = (i & 1) ? wx : -wx;
        float sz = (i < 2) ? wz : -wz;
        Matrix m = MatrixScale(0.22f, wheel_r * 2.0f, wheel_r * 2.0f);
        m = MatrixMultiply(m, MatrixRotateX(spin));
        if (i < 2) m = MatrixMultiply(m, MatrixRotateY(-v->steer * 0.5f));
        m = MatrixMultiply(m, MatrixTranslate(sx, wheel_r, sz));
        m = MatrixMultiply(m, body);
        Material mat = w->body_mat;
        mat.maps[MATERIAL_MAP_DIFFUSE].color = tyre;
        DrawMesh(w->cube, mat, m);
    }

    // lamps
    Color head = (Color){ 255, 240, 210, 255 };
    Color tail = (Color){ 220, 60, 50, 255 };
    draw_part(w, body, v3(-wx * 0.72f, 0.66f, s.len * 0.5f), v3(0.34f, 0.18f, 0.08f), head);
    draw_part(w, body, v3( wx * 0.72f, 0.66f, s.len * 0.5f), v3(0.34f, 0.18f, 0.08f), head);
    draw_part(w, body, v3(-wx * 0.72f, 0.66f, -s.len * 0.5f), v3(0.34f, 0.16f, 0.08f), tail);
    draw_part(w, body, v3( wx * 0.72f, 0.66f, -s.len * 0.5f), v3(0.34f, 0.16f, 0.08f), tail);

    if (v->kind == VK_COP) {
        float t = sinf(v->siren_t * 9.0f);
        Color a = (t > 0.0f) ? (Color){ 60, 90, 255, 255 } : (Color){ 30, 30, 60, 255 };
        Color b = (t > 0.0f) ? (Color){ 40, 30, 60, 255 } : (Color){ 255, 60, 60, 255 };
        draw_part(w, body, v3(-0.35f, 0.62f + s.hgt * 0.5f + s.cabin + 0.1f, -0.1f), v3(0.5f, 0.16f, 0.3f), a);
        draw_part(w, body, v3( 0.35f, 0.62f + s.hgt * 0.5f + s.cabin + 0.1f, -0.1f), v3(0.5f, 0.16f, 0.3f), b);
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

    // look ahead; if the way is blocked, slow down and turn harder
    Vector3 fwd = yaw_forward(v->yaw);
    Vector3 probe = v3(v->pos.x + fwd.x * 7.0f, 0.0f, v->pos.z + fwd.z * 7.0f);
    int blocked = city_blocked(&w->city, probe.x, probe.z, 1.6f);

    float steer = fclampf(err * 1.6f, -1.0f, 1.0f);
    float throttle = blocked ? 0.15f : (fabsf(err) > 1.1f ? 0.42f : 1.0f);
    if (v3_dist_flat(v->pos, goal) < 6.0f) throttle = -0.35f;

    vehicle_drive_input(w, veh_idx, throttle, steer, blocked ? 0.35f : 0.0f, dt);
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
