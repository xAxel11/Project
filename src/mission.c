#include "game.h"
#include "mission.h"
#include "mathx.h"
#include "audio.h"
#include <string.h>
#include <stdio.h>
#include <stdlib.h>

static MissionDef g_missions[MAX_MISSIONS];
static int        g_nmissions;

// ------------------------------------------------------------------ parsing

static int str_ieq(const char *a, const char *b)
{
    for (;; a++, b++) {
        char ca = *a, cb = *b;
        if (ca >= 'a' && ca <= 'z') ca = (char)(ca - 32);
        if (cb >= 'a' && cb <= 'z') cb = (char)(cb - 32);
        if (ca != cb) return 0;
        if (!ca) return 1;
    }
}

static int landmark_by_name(const char *s)
{
    static const char *names[LM_COUNT] = {
        "HIDEOUT", "GUNSHOP", "STORE", "GARAGE", "DROP", "STASH", "BANK", "DOCKS", "CALLOWAY"
    };
    for (int i = 0; i < LM_COUNT; i++)
        if (str_ieq(s, names[i])) return i;
    return -1;
}

static const char *skip_spaces(const char *p){ while (*p == ' ' || *p == '\t') p++; return p; }

static const char *word(const char *p, char *out, int cap)
{
    p = skip_spaces(p);
    int n = 0;
    while (*p && *p != ' ' && *p != '\t') { if (n < cap - 1) out[n++] = *p; p++; }
    out[n] = '\0';
    return p;
}

static void add_line(StoryLine *arr, int *count, const char *p)
{
    if (*count >= MAX_STORY_LINES) return;
    char speaker[12];
    p = word(p, speaker, sizeof(speaker));
    p = skip_spaces(p);
    StoryLine *l = &arr[(*count)++];
    snprintf(l->speaker, sizeof(l->speaker), "%s", speaker);
    snprintf(l->text, sizeof(l->text), "%s", p);
}

void missions_load(const char *text, int len)
{
    g_nmissions = 0;
    if (!text || len <= 0) return;

    MissionDef *m = NULL;
    char line[512];
    int pos = 0;

    while (pos < len) {
        int n = 0;
        while (pos < len && text[pos] != '\n' && n < (int)sizeof(line) - 1) line[n++] = text[pos++];
        while (pos < len && text[pos] != '\n') pos++;
        pos++;
        line[n] = '\0';
        while (n > 0 && (line[n - 1] == '\r' || line[n - 1] == ' ')) line[--n] = '\0';
        if (n == 0 || line[0] == ';') continue;

        char key[16];
        const char *p = word(line, key, sizeof(key));
        p = skip_spaces(p);

        if (strcmp(key, "MISSION") == 0) {
            if (g_nmissions >= MAX_MISSIONS) { m = NULL; continue; }
            m = &g_missions[g_nmissions++];
            memset(m, 0, sizeof(*m));
            snprintf(m->id, sizeof(m->id), "%s", p);
            m->giver = LM_HIDEOUT;
            continue;
        }
        if (!m) continue;

        if      (strcmp(key, "TITLE") == 0) snprintf(m->title, sizeof(m->title), "%s", p);
        else if (strcmp(key, "BRIEF") == 0) snprintf(m->brief, sizeof(m->brief), "%s", p);
        else if (strcmp(key, "PAY") == 0)   m->pay = atoi(p);
        else if (strcmp(key, "NEXT") == 0)  snprintf(m->next, sizeof(m->next), "%s", p);
        else if (strcmp(key, "GIVER") == 0) {
            int lm = landmark_by_name(p);
            if (lm >= 0) m->giver = lm;
        }
        else if (strcmp(key, "SAY") == 0)  add_line(m->say, &m->nsay, p);
        else if (strcmp(key, "DONE") == 0) add_line(m->done, &m->ndone, p);
        else if (strcmp(key, "FAIL") == 0) add_line(m->fail, &m->nfail, p);
        else if (strcmp(key, "OBJ") == 0 && m->nobj < MAX_OBJECTIVES) {
            char verb[16], arg[24];
            p = word(p, verb, sizeof(verb));
            Objective *o = &m->obj[m->nobj++];
            o->landmark = -1;
            o->arg = 0;

            if      (strcmp(verb, "goto") == 0)    o->kind = OBJ_GOTO;
            else if (strcmp(verb, "kill") == 0)    o->kind = OBJ_KILL;
            else if (strcmp(verb, "loot") == 0)    o->kind = OBJ_LOOT;
            else if (strcmp(verb, "escape") == 0)  o->kind = OBJ_ESCAPE;
            else if (strcmp(verb, "survive") == 0) o->kind = OBJ_SURVIVE;
            else if (strcmp(verb, "deliver") == 0) o->kind = OBJ_DELIVER;
            else o->kind = OBJ_GOTO;

            if (o->kind != OBJ_ESCAPE) {
                p = word(p, arg, sizeof(arg));
                int lm = landmark_by_name(arg);
                if (lm >= 0) o->landmark = lm;
                else o->arg = atoi(arg);
            }
            p = skip_spaces(p);
            snprintf(o->text, sizeof(o->text), "%s", p);
        }
    }
}

int missions_count(void){ return g_nmissions; }
const MissionDef *mission_get(int i){ return (i >= 0 && i < g_nmissions) ? &g_missions[i] : NULL; }

// ------------------------------------------------------------------ runtime

const MissionDef *mission_current(World *w){ return mission_get(w->mission.index); }

const Objective *mission_objective(World *w)
{
    const MissionDef *m = mission_current(w);
    if (!m || w->mission.phase != MR_RUNNING) return NULL;
    if (w->mission.obj_index >= m->nobj) return NULL;
    return &m->obj[w->mission.obj_index];
}

static Vector3 landmark_pos(World *w, int lm)
{
    const LandmarkRec *r = city_landmark(&w->city, lm);
    return r ? v3(r->x, 0.0f, r->z) : v3(0, 0, 0);
}

void mission_init(World *w)
{
    memset(&w->mission, 0, sizeof(w->mission));
    w->mission.index = 0;
    w->mission.phase = MR_IDLE;
    w->traitor = -1;
}

static void clear_spawned(World *w)
{
    MissionRunner *mr = &w->mission;
    for (int i = 0; i < mr->nspawned; i++) {
        int idx = mr->spawned[i];
        if (idx >= 0 && idx < MAX_ACTORS && w->actors[idx].used && w->actors[idx].mission_tag)
            w->actors[idx].used = 0;
    }
    mr->nspawned = 0;
}

static void spawn_enemies(World *w, Vector3 at, int count, int weapon)
{
    MissionRunner *mr = &w->mission;
    for (int i = 0; i < count; i++) {
        float ang = (float)i / (float)count * 2.0f * PI + frandrange(-0.3f, 0.3f);
        float dist = frandrange(11.0f, 22.0f);
        Vector3 p = v3(at.x + cosf(ang) * dist, 0.0f, at.z + sinf(ang) * dist);
        for (int tries = 0; tries < 8 && city_blocked(&w->city, p.x, p.z, 0.6f); tries++) {
            dist += 2.5f;
            p = v3(at.x + cosf(ang) * dist, 0.0f, at.z + sinf(ang) * dist);
        }
        int idx = actor_spawn(w, AK_ENEMY, p);
        if (idx < 0) return;
        Actor *a = &w->actors[idx];
        a->weapon = weapon;
        a->mag = weapon_get(weapon)->mag;
        a->ai = AI_COMBAT;
        a->mission_tag = 1;
        a->accuracy = 0.55f + 0.05f * (float)w->mission.index;
        if (mr->nspawned < 24) mr->spawned[mr->nspawned++] = idx;
    }
}

// The two ways this crew can come apart.
static void fire_betrayal(World *w)
{
    MissionRunner *mr = &w->mission;
    if (mr->betrayal_fired) return;
    mr->betrayal_fired = 1;

    int dice_idx = w->crew[1];
    if (w->crew_loyalty[1] < 0.45f && dice_idx >= 0 && w->actors[dice_idx].used) {
        // Dice takes the money and turns
        w->traitor = 1;
        Actor *d = &w->actors[dice_idx];
        d->hostile = 1;
        d->kind = AK_CREW;
        d->ai = AI_COMBAT;
        d->hp = d->hp_max = 180.0f;
        d->weapon = weapon_index_by_id("smg");
        d->mag = weapon_get(d->weapon)->mag;
        d->accuracy = 0.9f;
        world_log(w, "DICE: You should have paid me when I asked nicely.");
        world_big(w, "DICE TAKES THE MONEY");
        w->money -= 12000;
        if (w->money < 0) w->money = 0;
        spawn_enemies(w, d->pos, 3, weapon_index_by_id("pistol"));
    } else {
        // Calloway sold the route to the police
        w->traitor = 2;
        world_log(w, "ROOK: Cops. All four exits. She knew the route, Marlow.");
        world_big(w, "CALLOWAY SOLD YOU");
        world_add_wanted(w, 4.5f);
        Actor *p = player_of(w);
        if (p) spawn_enemies(w, p->pos, 4, weapon_index_by_id("smg"));
    }
}

static void begin_objective(World *w)
{
    MissionRunner *mr = &w->mission;
    const MissionDef *m = mission_current(w);
    if (!m || mr->obj_index >= m->nobj) return;

    const Objective *o = &m->obj[mr->obj_index];
    mr->kills_done = 0;
    mr->timer = (o->kind == OBJ_SURVIVE) ? (float)o->arg : 0.0f;
    mr->marker_valid = 0;

    if (o->landmark >= 0) {
        mr->marker = landmark_pos(w, o->landmark);
        mr->marker_valid = 1;
    } else {
        Actor *p = player_of(w);
        if (p) { mr->marker = p->pos; mr->marker_valid = (o->kind != OBJ_ESCAPE); }
    }

    int weapon = (mr->index >= 5) ? weapon_index_by_id("smg")
               : (mr->index >= 3) ? weapon_index_by_id("shotgun")
                                  : weapon_index_by_id("pistol");

    if (o->kind == OBJ_KILL) spawn_enemies(w, mr->marker, o->arg, weapon);
    if (o->kind == OBJ_SURVIVE) spawn_enemies(w, mr->marker, 4, weapon);

    // The Bank comes apart at the vault.
    if (strcmp(m->id, "m6") == 0 && o->kind == OBJ_LOOT) fire_betrayal(w);
}

static void finish_mission(World *w, int success)
{
    MissionRunner *mr = &w->mission;
    const MissionDef *m = mission_current(w);
    if (!m) return;

    clear_spawned(w);

    if (success) {
        w->money += m->pay;
        mr->completed++;
        for (int i = 0; i < MAX_CREW; i++) {
            int idx = w->crew[i];
            if (idx >= 0 && w->actors[idx].used && !w->actors[idx].hostile)
                w->crew_loyalty[i] = fclampf(w->crew_loyalty[i] + 0.07f, 0.0f, 1.0f);
        }
        world_log(w, "Job done. %s paid %d.", m->title, m->pay);
        snd_play(SFX_MISSION, 0.8f, 1.0f);
        mr->phase = MR_DEBRIEF;
    } else {
        for (int i = 0; i < MAX_CREW; i++)
            w->crew_loyalty[i] = fclampf(w->crew_loyalty[i] - 0.12f, 0.0f, 1.0f);
        world_log(w, "%s went wrong.", m->title);
        mr->phase = MR_FAILED;
    }
    mr->phase_t = 0.0f;
    w->dialogue_line = 0;
    w->state = GS_DIALOGUE;
}

void mission_notify_kill(World *w, int actor_idx)
{
    MissionRunner *mr = &w->mission;
    if (mr->phase != MR_RUNNING) return;
    const Objective *o = mission_objective(w);
    if (!o || o->kind != OBJ_KILL) {
        if (o && o->kind == OBJ_SURVIVE) mr->kills_done++;
        return;
    }
    if (actor_idx >= 0 && actor_idx < MAX_ACTORS && w->actors[actor_idx].mission_tag)
        mr->kills_done++;
    else
        mr->kills_done++;   // any hostile counts; the city is not a spreadsheet
}

void mission_interact(World *w)
{
    MissionRunner *mr = &w->mission;
    Actor *p = player_of(w);
    if (!p) return;

    if (mr->phase == MR_IDLE) {
        const MissionDef *m = mission_current(w);
        if (!m) return;
        Vector3 g = landmark_pos(w, m->giver);
        if (v3_dist_flat(p->pos, g) < 7.0f) {
            mr->phase = MR_BRIEF;
            mr->phase_t = 0.0f;
            w->dialogue_line = 0;
            w->state = GS_BRIEF;
        }
        return;
    }

    const Objective *o = mission_objective(w);
    if (o && o->kind == OBJ_LOOT) {
        Vector3 g = (o->landmark >= 0) ? landmark_pos(w, o->landmark) : mr->marker;
        if (v3_dist_flat(p->pos, g) < 7.0f) {
            int take = 400 + irand(0, 600);
            w->money += take;
            world_log(w, "Took %d on the way out.", take);
            mr->obj_index++;
            if (mr->obj_index >= mission_current(w)->nobj) finish_mission(w, 1);
            else begin_objective(w);
        }
    }
}

void mission_advance_dialogue(World *w)
{
    MissionRunner *mr = &w->mission;
    const MissionDef *m = mission_current(w);
    if (!m) return;

    int count = 0;
    if (mr->phase == MR_BRIEF)        count = m->nsay;
    else if (mr->phase == MR_DEBRIEF) count = m->ndone;
    else if (mr->phase == MR_FAILED)  count = m->nfail;

    w->dialogue_line++;
    if (w->dialogue_line < count) return;

    if (mr->phase == MR_BRIEF) {
        mr->phase = MR_RUNNING;
        mr->obj_index = 0;
        begin_objective(w);
        w->state = GS_PLAY;
        world_big(w, m->title);
        return;
    }

    if (mr->phase == MR_DEBRIEF) {
        // The Cut records what you decided; everything after remembers it.
        if (strcmp(m->id, "m5") == 0) {
            if (w->crew_paid_extra) {
                w->crew_loyalty[1] = fclampf(w->crew_loyalty[1] + 0.4f, 0.0f, 1.0f);
                w->crew_loyalty[0] = fclampf(w->crew_loyalty[0] - 0.08f, 0.0f, 1.0f);
            } else {
                w->crew_loyalty[1] = fclampf(w->crew_loyalty[1] - 0.45f, 0.0f, 1.0f);
                w->crew_loyalty[0] = fclampf(w->crew_loyalty[0] + 0.06f, 0.0f, 1.0f);
            }
        }
        if (mr->index + 1 >= missions_count()) {
            mr->finale = 1;
            w->state = GS_OVER;
            return;
        }
        mr->index++;
        mr->phase = MR_IDLE;
        mr->obj_index = 0;
        w->state = GS_PLAY;
        const MissionDef *nx = mission_current(w);
        if (nx) world_log(w, "Next: %s. Head for the marker.", nx->title);
        return;
    }

    // failed: retry the same job
    mr->phase = MR_IDLE;
    mr->obj_index = 0;
    w->state = GS_PLAY;
}

void mission_update(World *w, float dt)
{
    MissionRunner *mr = &w->mission;
    mr->phase_t += dt;
    Actor *p = player_of(w);
    if (!p) return;

    const MissionDef *m = mission_current(w);
    if (!m) return;

    if (mr->phase == MR_IDLE) {
        mr->marker = landmark_pos(w, m->giver);
        mr->marker_valid = 1;
        return;
    }
    if (mr->phase != MR_RUNNING) return;

    const Objective *o = mission_objective(w);
    if (!o) { finish_mission(w, 1); return; }

    if (o->landmark >= 0) { mr->marker = landmark_pos(w, o->landmark); mr->marker_valid = 1; }

    int done = 0;
    switch (o->kind) {
        case OBJ_GOTO:
            done = (v3_dist_flat(p->pos, mr->marker) < 7.0f);
            break;
        case OBJ_KILL:
            done = (mr->kills_done >= o->arg);
            break;
        case OBJ_LOOT:
            done = 0;   // needs the use key, handled in mission_interact
            break;
        case OBJ_ESCAPE:
            mr->marker_valid = 0;
            done = (w->wanted <= 0);
            break;
        case OBJ_SURVIVE:
            mr->timer -= dt;
            if (fmodf(mr->timer, 9.0f) < dt && mr->timer > 4.0f)
                spawn_enemies(w, p->pos, 2, weapon_index_by_id("pistol"));
            done = (mr->timer <= 0.0f);
            break;
        case OBJ_DELIVER:
            done = (p->vehicle >= 0 && v3_dist_flat(p->pos, mr->marker) < 9.0f);
            break;
    }

    if (done) {
        mr->obj_index++;
        if (mr->obj_index >= m->nobj) finish_mission(w, 1);
        else begin_objective(w);
    }

    if (p->hp <= 0.0f) finish_mission(w, 0);
}
