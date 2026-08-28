// Mission and story runtime. The script itself lives in the STORY lump.
#ifndef MISSION_H
#define MISSION_H

#include "raylib.h"

#define MAX_OBJECTIVES 8
#define MAX_STORY_LINES 8
#define MAX_MISSIONS   16

typedef enum {
    OBJ_GOTO = 0, OBJ_KILL, OBJ_LOOT, OBJ_ESCAPE, OBJ_SURVIVE, OBJ_DELIVER
} ObjKind;

typedef struct {
    ObjKind kind;
    int     arg;              // count or seconds
    int     landmark;         // LM_* or -1
    char    text[96];
} Objective;

typedef struct {
    char speaker[12];
    char text[160];
} StoryLine;

typedef struct {
    char      id[12];
    char      title[40];
    char      brief[200];
    int       giver;          // LM_*
    int       pay;
    Objective obj[MAX_OBJECTIVES];
    int       nobj;
    StoryLine say[MAX_STORY_LINES];   int nsay;
    StoryLine done[MAX_STORY_LINES];  int ndone;
    StoryLine fail[MAX_STORY_LINES];  int nfail;
    char      next[12];
} MissionDef;

typedef enum { MR_IDLE = 0, MR_BRIEF, MR_RUNNING, MR_DEBRIEF, MR_FAILED } MissionPhase;

typedef struct {
    int          index;          // current mission
    MissionPhase phase;
    int          obj_index;
    int          kills_done;
    float        timer;
    float        phase_t;
    int          spawned[24];
    int          nspawned;
    Vector3      marker;         // where the objective arrow points
    int          marker_valid;
    int          completed;
    int          betrayal_fired;
    int          finale;
} MissionRunner;

typedef struct World World;

void missions_load(const char *text, int len);
int  missions_count(void);
const MissionDef *mission_get(int i);

void mission_init(World *w);
void mission_update(World *w, float dt);
void mission_interact(World *w);            // player pressed use
void mission_notify_kill(World *w, int actor_idx);
const MissionDef *mission_current(World *w);
const Objective  *mission_objective(World *w);
void mission_advance_dialogue(World *w);

#endif // MISSION_H
