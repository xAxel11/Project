#include "game.h"
#include "mathx.h"
#include <stdio.h>
#include <string.h>

#define UI_INK        (Color){ 236, 238, 244, 255 }
#define UI_DIM    (Color){ 150, 156, 168, 255 }
#define UI_GOLD       (Color){ 236, 196, 92, 255 }
#define UI_BLOOD      (Color){ 214, 66, 58, 255 }
#define UI_GREEN   (Color){ 110, 198, 138, 255 }
#define UI_PANEL      (Color){ 8, 9, 13, 210 }

static void panel(int x, int y, int w, int h)
{
    DrawRectangle(x, y, w, h, UI_PANEL);
    DrawRectangleLines(x, y, w, h, (Color){ 60, 64, 76, 180 });
}

static void centred(const char *s, int y, int size, Color c)
{
    int w = MeasureText(s, size);
    DrawText(s, GetScreenWidth() / 2 - w / 2, y, size, c);
}

// ------------------------------------------------------------------ minimap

void ui_minimap(World *w, int x, int y, int size)
{
    Actor *p = player_of(w);
    if (!p) return;

    float span = 105.0f;          // world units across the map
    float scale = (float)size / span;
    int cx = x + size / 2, cy = y + size / 2;

    DrawRectangle(x, y, size, size, (Color){ 10, 12, 16, 220 });
    BeginScissorMode(x, y, size, size);

    float P = w->city.head.block_size;
    int G = w->city.head.grid_w;
    // the road grid
    for (int i = 0; i <= G; i++) {
        float line = (((float)i - (float)(G - 1) * 0.5f) * P) - P * 0.5f;
        float sx = (float)cx + (line - p->pos.x) * scale;
        float sy = (float)cy + (line - p->pos.z) * scale;
        DrawRectangle((int)sx - 2, y, 4, size, (Color){ 42, 46, 56, 255 });
        DrawRectangle(x, (int)sy - 2, size, 4, (Color){ 42, 46, 56, 255 });
    }

    // landmarks
    for (int i = 0; i < w->city.head.num_landmarks; i++) {
        const LandmarkRec *lm = &w->city.marks[i];
        float sx = (float)cx + (lm->x - p->pos.x) * scale;
        float sy = (float)cy + (lm->z - p->pos.z) * scale;
        Color c = (lm->kind == LM_GUNSHOP) ? UI_GREEN : (Color){ 90, 110, 150, 255 };
        DrawRectangle((int)sx - 3, (int)sy - 3, 6, 6, c);
    }

    // people
    for (int i = 0; i < MAX_ACTORS; i++) {
        Actor *a = &w->actors[i];
        if (!a->used || a->pose == POSE_DOWN) continue;
        float sx = (float)cx + (a->pos.x - p->pos.x) * scale;
        float sy = (float)cy + (a->pos.z - p->pos.z) * scale;
        if (sx < x || sy < y || sx > x + size || sy > y + size) continue;
        Color c;
        if (i == w->player) continue;
        else if (a->kind == AK_CREW && !a->hostile) c = UI_GREEN;
        else if (a->kind == AK_COP) c = (Color){ 90, 130, 255, 255 };
        else if (actor_is_hostile(w, a)) c = UI_BLOOD;
        else continue;
        DrawCircle((int)sx, (int)sy, 2.5f, c);
    }

    // objective
    if (w->mission.marker_valid) {
        float dx = (w->mission.marker.x - p->pos.x) * scale;
        float dz = (w->mission.marker.z - p->pos.z) * scale;
        float len = sqrtf(dx * dx + dz * dz);
        float lim = (float)size * 0.46f;
        if (len > lim) { dx = dx / len * lim; dz = dz / len * lim; }
        DrawCircle(cx + (int)dx, cy + (int)dz, 4.0f, UI_GOLD);
        DrawCircleLines(cx + (int)dx, cy + (int)dz, 7.0f, UI_GOLD);
    }

    // you, always pointing up-ish with your facing
    Vector2 me = { (float)cx, (float)cy };
    Vector2 nose = { cx + sinf(p->yaw) * 8.0f, cy + cosf(p->yaw) * 8.0f };
    DrawCircleV(me, 3.5f, UI_INK);
    DrawLineEx(me, nose, 2.0f, UI_INK);

    EndScissorMode();
    DrawRectangleLines(x, y, size, size, (Color){ 70, 74, 88, 255 });
}

// ---------------------------------------------------------------------- HUD

void ui_draw_hud(World *w)
{
    Actor *p = player_of(w);
    if (!p) return;
    int sw = GetScreenWidth(), sh = GetScreenHeight();

    // crosshair
    if (p->vehicle < 0) {
        int cx = sw / 2, cy = sh / 2;
        Color cc = (w->hit_marker > 0.0f) ? UI_BLOOD : (Color){ 230, 230, 235, 190 };
        int gap = 6, len = 9;
        DrawRectangle(cx - gap - len, cy - 1, len, 2, cc);
        DrawRectangle(cx + gap, cy - 1, len, 2, cc);
        DrawRectangle(cx - 1, cy - gap - len, 2, len, cc);
        DrawRectangle(cx - 1, cy + gap, 2, len, cc);
    }

    int talking = (w->state == GS_DIALOGUE || w->state == GS_BRIEF);
    char buf[96];

    // vitals
    if (!talking) {
    panel(14, sh - 92, 250, 78);
    DrawText("HEALTH", 26, sh - 82, 12, UI_DIM);
    DrawRectangle(80, sh - 83, 170, 10, (Color){ 30, 12, 12, 255 });
    float hp_frac = fclampf(p->hp / p->hp_max, 0.0f, 1.0f);
    Color hp_col = (hp_frac > 0.6f) ? (Color){ 110, 198, 138, 255 }
                 : (hp_frac > 0.3f) ? (Color){ 226, 186, 84, 255 }
                                    : (Color){ 226, 74, 62, 255 };
    DrawRectangle(80, sh - 83, (int)(170.0f * hp_frac), 10, hp_col);
    if (p->armour > 0.0f) {
        DrawText("ARMOUR", 26, sh - 66, 12, UI_DIM);
        DrawRectangle(80, sh - 67, 170, 8, (Color){ 14, 20, 30, 255 });
        DrawRectangle(80, sh - 67, (int)(170.0f * fclampf(p->armour / 100.0f, 0.0f, 1.0f)), 8,
                      (Color){ 90, 150, 230, 255 });
    }

    const WeaponDef *wd = weapon_get(p->weapon);
    if (wd->mag > 0) snprintf(buf, sizeof(buf), "%s  %d/%d", wd->name, p->mag, wd->mag);
    else snprintf(buf, sizeof(buf), "%s", wd->name);
    DrawText(buf, 26, sh - 46, 20, p->reload_t > 0.0f ? UI_GOLD : UI_INK);
    if (p->reload_t > 0.0f) DrawText("reloading", 26, sh - 26, 12, UI_GOLD);
    }

    // money and heat
    snprintf(buf, sizeof(buf), "$%d", w->money);
    int mw = MeasureText(buf, 30);
    DrawText(buf, sw - 24 - mw, 16, 30, UI_GOLD);

    for (int i = 0; i < 5; i++) {
        int on = (i < w->wanted);
        DrawText("*", sw - 30 - i * 22, 54, 34, on ? UI_BLOOD : (Color){ 50, 52, 60, 255 });
    }

    ui_minimap(w, sw - 190, 96, 176);

    // objective
    const MissionDef *m = mission_current(w);
    if (m) {
        panel(14, 14, 430, 62);
        DrawText(m->title, 26, 22, 22, UI_INK);
        const Objective *o = mission_objective(w);
        if (w->mission.phase == MR_IDLE) {
            DrawText("Go to the marker and press E", 26, 48, 16, UI_GOLD);
        } else if (o) {
            char line[128];
            if (o->kind == OBJ_KILL)
                snprintf(line, sizeof(line), "%s  (%d/%d)", o->text, w->mission.kills_done, o->arg);
            else if (o->kind == OBJ_SURVIVE)
                snprintf(line, sizeof(line), "%s  (%ds)", o->text, (int)w->mission.timer + 1);
            else
                snprintf(line, sizeof(line), "%s", o->text);
            DrawText(line, 26, 48, 16, UI_GOLD);
        }
    }

    // crew status
    int cy = 100;
    for (int i = 0; i < MAX_CREW; i++) {
        int idx = w->crew[i];
        if (idx < 0 || !w->actors[idx].used) continue;
        Actor *c = &w->actors[idx];
        const char *nm = (i == 0) ? "ROOK" : "DICE";
        Color nc = c->hostile ? UI_BLOOD : (c->pose == POSE_DOWN ? UI_DIM : UI_INK);
        DrawText(nm, 22, cy, 14, nc);
        DrawRectangle(70, cy + 2, 90, 7, (Color){ 26, 28, 34, 255 });
        DrawRectangle(70, cy + 2, (int)(90.0f * fclampf(c->hp / c->hp_max, 0.0f, 1.0f)), 7,
                      c->hostile ? UI_BLOOD : UI_GREEN);
        // loyalty
        DrawRectangle(70, cy + 11, 90, 3, (Color){ 26, 28, 34, 255 });
        DrawRectangle(70, cy + 11, (int)(90.0f * fclampf(w->crew_loyalty[i], 0.0f, 1.0f)), 3,
                      w->crew_loyalty[i] > 0.5f ? UI_GOLD : (Color){ 150, 80, 60, 255 });
        cy += 26;
    }

    // context prompt
    const char *prompt = NULL;
    const LandmarkRec *gun = city_landmark(&w->city, LM_GUNSHOP);
    if (gun && v3_dist_flat(p->pos, v3(gun->x, 0, gun->z)) < 6.0f) prompt = "[E]  Ammu-Nation";
    else if (w->mission.phase == MR_IDLE && m) {
        const LandmarkRec *g = city_landmark(&w->city, m->giver);
        if (g && v3_dist_flat(p->pos, v3(g->x, 0, g->z)) < 7.0f) prompt = "[E]  take the job";
    } else {
        const Objective *o = mission_objective(w);
        if (o && o->kind == OBJ_LOOT && v3_dist_flat(p->pos, w->mission.marker) < 7.0f)
            prompt = "[E]  take the money";
    }
    if (!prompt && p->vehicle < 0 && vehicle_nearest(w, p->pos, 4.2f) >= 0) prompt = "[F]  get in";
    if (!prompt && p->vehicle >= 0) prompt = "[F]  get out";
    if (prompt && !talking) {
        int pw = MeasureText(prompt, 20);
        panel(sw / 2 - pw / 2 - 14, sh - 148, pw + 28, 34);
        centred(prompt, sh - 141, 20, UI_INK);
    }

    // log
    int ly = talking ? sh - 260 : sh - 130;
    for (int i = 0; i < MAX_LOG; i++) {
        int slot = (w->log_head - 1 - i + MAX_LOG * 4) % MAX_LOG;
        LogLine *l = &w->log[slot];
        if (l->text[0] == '\0' || l->age > 9.0f) continue;
        float a = fclampf(1.6f - l->age / 6.0f, 0.0f, 1.0f);
        DrawText(l->text, 18, ly, 15, (Color){ 236, 238, 244, (unsigned char)(a * 220.0f) });
        ly -= 19;
    }

    if (w->big_text_t > 0.0f) {
        float a = fclampf(w->big_text_t, 0.0f, 1.0f);
        int size = 46;
        int tw = MeasureText(w->big_text, size);
        DrawText(w->big_text, sw / 2 - tw / 2, sh / 2 - 130, size,
                 (Color){ 244, 226, 180, (unsigned char)(a * 255.0f) });
    }

    if (w->fade > 0.0f) {
        float a = fclampf(w->fade / 2.6f, 0.0f, 1.0f);
        DrawRectangle(0, 0, sw, sh, (Color){ 0, 0, 0, (unsigned char)(a * 220.0f) });
    }

    if (w->debug) {
        DrawFPS(sw / 2 - 40, 8);
        char d[128];
        snprintf(d, sizeof(d), "pos %.0f %.0f  heat %.1f  loyal %.2f/%.2f  phase %d",
                 p->pos.x, p->pos.z, w->wanted_heat, w->crew_loyalty[0], w->crew_loyalty[1],
                 (int)w->mission.phase);
        DrawText(d, 14, 84, 13, UI_DIM);
    }
}

// --------------------------------------------------------------------- shop

void ui_draw_shop(World *w)
{
    int sw = GetScreenWidth(), sh = GetScreenHeight();
    DrawRectangle(0, 0, sw, sh, (Color){ 4, 5, 8, 200 });

    int x = sw / 2 - 260, y = 110;
    panel(x, y, 520, 340);
    DrawText("AMMU-NATION", x + 24, y + 20, 30, UI_GOLD);
    char buf[64];
    snprintf(buf, sizeof(buf), "$%d", w->money);
    DrawText(buf, x + 520 - 24 - MeasureText(buf, 26), y + 24, 26, UI_INK);

    int iy = y + 76;
    for (int i = 0; i < shop_count(); i++) {
        const ShopItem *si = shop_item(i);
        int sel = (i == w->shop_sel);
        int owned = si->is_weapon && w->owned[si->weapon_index];

        if (sel) DrawRectangle(x + 16, iy - 6, 488, 38, (Color){ 40, 44, 56, 255 });
        DrawText(si->name, x + 32, iy, 22, sel ? UI_INK : UI_DIM);

        if (owned) {
            DrawText("OWNED", x + 400, iy + 3, 18, UI_GREEN);
        } else {
            snprintf(buf, sizeof(buf), "$%d", si->price);
            Color pc = (w->money >= si->price) ? UI_GOLD : (Color){ 130, 70, 60, 255 };
            DrawText(buf, x + 400, iy + 3, 20, pc);
        }
        iy += 40;
    }

    DrawText("W/S choose    ENTER buy    ESC leave", x + 24, y + 296, 16, UI_DIM);
}

// ----------------------------------------------------------------- dialogue

static const StoryLine *current_lines(World *w, int *count)
{
    const MissionDef *m = mission_current(w);
    *count = 0;
    if (!m) return NULL;
    switch (w->mission.phase) {
        case MR_BRIEF:   *count = m->nsay; return m->say;
        case MR_DEBRIEF: *count = m->ndone; return m->done;
        case MR_FAILED:  *count = m->nfail; return m->fail;
        default: return NULL;
    }
}

static const char *speaker_name(const char *id)
{
    if (strcmp(id, "rook") == 0) return "ROOK";
    if (strcmp(id, "dice") == 0) return "DICE";
    if (strcmp(id, "cal") == 0)  return "MRS CALLOWAY";
    return "MARLOW";
}

void ui_draw_dialogue(World *w)
{
    int sw = GetScreenWidth(), sh = GetScreenHeight();
    int count = 0;
    const StoryLine *lines = current_lines(w, &count);
    if (!lines || count == 0) return;

    int i = iclamp(w->dialogue_line, 0, count - 1);
    DrawRectangle(0, sh - 210, sw, 210, (Color){ 5, 6, 9, 225 });
    DrawRectangle(0, sh - 212, sw, 2, (Color){ 70, 74, 90, 255 });

    DrawText(speaker_name(lines[i].speaker), 60, sh - 176, 24, UI_GOLD);
    DrawText(lines[i].text, 60, sh - 138, 22, UI_INK);

    // The Cut: the one line where the answer is yours
    const MissionDef *m = mission_current(w);
    if (m && strcmp(m->id, "m5") == 0 && w->mission.phase == MR_BRIEF && i == count - 1) {
        DrawText("[1]  Give him the forty. Keep him close.", 60, sh - 92, 20, UI_GREEN);
        DrawText("[2]  A third, like everyone else.", 60, sh - 64, 20, UI_BLOOD);
    } else {
        DrawText("SPACE", 60, sh - 66, 18, UI_DIM);
    }
}

void ui_draw_brief(World *w)
{
    const MissionDef *m = mission_current(w);
    if (!m) return;
    int sw = GetScreenWidth();
    panel(sw / 2 - 330, 60, 660, 110);
    DrawText(m->title, sw / 2 - 310, 78, 30, UI_GOLD);
    DrawText(m->brief, sw / 2 - 310, 118, 18, UI_DIM);
    char pay[64];
    snprintf(pay, sizeof(pay), "pays $%d", m->pay);
    DrawText(pay, sw / 2 + 200, 78, 20, UI_INK);
    ui_draw_dialogue(w);
}

// ------------------------------------------------------------------ screens

void ui_draw_title(World *w)
{
    int sw = GetScreenWidth(), sh = GetScreenHeight();
    DrawRectangle(0, 0, sw, sh, (Color){ 4, 5, 8, 190 });

    centred("THREE WAY SPLIT", (int)(sh * 0.22f), 68, UI_INK);
    centred("a city, a crew of three, and arithmetic nobody agrees on",
            (int)(sh * 0.22f) + 78, 20, UI_DIM);

    int y = (int)(sh * 0.46f);
    centred("WASD move    SHIFT run    MOUSE aim    LMB fire    R reload", y, 18, UI_DIM); y += 28;
    centred("F enter or leave a car    E take the job, loot, shop    H medkit", y, 18, UI_DIM); y += 28;
    centred("1-5 weapons    TAB pause    F3 debug", y, 18, UI_DIM); y += 46;

    float pulse = 0.5f + 0.5f * sinf(w->time * 4.0f);
    centred("PRESS ENTER", y, 26, (Color){ 236, 196, 92, (unsigned char)(120 + 135 * pulse) });
}

void ui_draw_pause(World *w)
{
    (void)w;
    int sw = GetScreenWidth(), sh = GetScreenHeight();
    DrawRectangle(0, 0, sw, sh, (Color){ 4, 5, 8, 170 });
    centred("PAUSED", sh / 2 - 40, 52, UI_INK);
    centred("TAB resume     ESC quit to title", sh / 2 + 24, 20, UI_DIM);
}

void ui_draw_over(World *w)
{
    int sw = GetScreenWidth(), sh = GetScreenHeight();
    DrawRectangle(0, 0, sw, sh, (Color){ 4, 5, 8, 225 });

    const char *headline = "THREE WAY SPLIT";
    const char *body1 = "";
    const char *body2 = "";

    if (w->traitor == 1) {
        headline = "TWO WAY SPLIT";
        body1 = "Dice took his forty percent out of the vault and out of the city.";
        body2 = "You and Rook divided what was left, and neither of you counted it twice.";
    } else if (w->traitor == 2) {
        headline = "NO SPLIT AT ALL";
        body1 = "Mrs Calloway sold the route, the timing, and the three of you with it.";
        body2 = "She is not holding the money any more. You are.";
    } else {
        headline = "THREE WAY SPLIT";
        body1 = "Nobody turned. In this city that counts as a miracle and a warning.";
        body2 = "Rook wanted out. Dice wanted more. You took the train anyway.";
    }

    centred(headline, (int)(sh * 0.26f), 60, UI_GOLD);
    centred(body1, (int)(sh * 0.26f) + 90, 20, UI_INK);
    centred(body2, (int)(sh * 0.26f) + 120, 20, UI_INK);

    char buf[128];
    snprintf(buf, sizeof(buf), "walked away with $%d      jobs done %d      %d minutes in Ashgate",
             w->money, w->mission.completed, (int)(w->play_time / 60.0f));
    centred(buf, (int)(sh * 0.26f) + 176, 18, UI_DIM);

    snprintf(buf, sizeof(buf), "Rook %d%% loyal      Dice %d%% loyal",
             (int)(w->crew_loyalty[0] * 100.0f), (int)(w->crew_loyalty[1] * 100.0f));
    centred(buf, (int)(sh * 0.26f) + 204, 18, UI_DIM);

    centred("ENTER to walk it again", (int)(sh * 0.26f) + 262, 22, UI_GOLD);
}

void ui_draw_loading(const char *stage, float t, float time)
{
    int sw = GetScreenWidth(), sh = GetScreenHeight();

    // sodium-lit gradient behind the title
    DrawRectangleGradientV(0, 0, sw, sh, (Color){ 8, 9, 14, 255 }, (Color){ 26, 20, 18, 255 });
    for (int i = 0; i < 40; i++) {
        float fx = hash2(i, 3, 7u) * (float)sw;
        float fy = hash2(i, 9, 11u) * (float)sh * 0.75f;
        float tw = 0.4f + 0.6f * sinf(time * 2.0f + (float)i);
        DrawRectangle((int)fx, (int)fy, 2, 2, (Color){ 240, 200, 140, (unsigned char)(60 * tw) });
    }

    centred("THREE WAY SPLIT", (int)(sh * 0.34f), 64, (Color){ 236, 238, 244, 255 });
    centred("loading Ashgate", (int)(sh * 0.34f) + 76, 18, UI_DIM);

    int bw = sw / 2, bx = sw / 4, by = (int)(sh * 0.62f);
    DrawRectangle(bx, by, bw, 10, (Color){ 24, 26, 32, 255 });
    DrawRectangle(bx, by, (int)(bw * fclampf(t, 0.0f, 1.0f)), 10, UI_GOLD);
    DrawRectangleLines(bx, by, bw, 10, (Color){ 70, 74, 88, 255 });
    DrawText(stage, bx, by + 20, 16, UI_DIM);

    char pct[16];
    snprintf(pct, sizeof(pct), "%d%%", (int)(t * 100.0f));
    DrawText(pct, bx + bw - MeasureText(pct, 16), by + 20, 16, UI_DIM);
}
