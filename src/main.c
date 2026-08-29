// THREE WAY SPLIT - entry point.
//
// Boots a window, runs the loading screen while gang.wad is unpacked into
// GPU memory, then hands over to the game loop.

#include "raylib.h"
#include "game.h"
#include "render.h"
#include "mathx.h"
#include "audio.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

static const char *find_wad(int argc, char **argv)
{
    static char path[1024];
    const char *candidates[] = { "gang.wad", "assets/gang.wad", "../gang.wad", "build/gang.wad" };

    if (argc > 1 && FileExists(argv[1])) { snprintf(path, sizeof(path), "%s", argv[1]); return path; }

    for (int i = 0; i < 4; i++) {
        if (FileExists(candidates[i])) { snprintf(path, sizeof(path), "%s", candidates[i]); return path; }
        snprintf(path, sizeof(path), "%s%s", GetApplicationDirectory(), candidates[i]);
        if (FileExists(path)) return path;
    }
    snprintf(path, sizeof(path), "gang.wad");
    return path;
}

// The loading screen is not a lie: every stage below really is the work.
static World g_world;
static float g_load_t;
static char  g_load_stage[64] = "starting up";

static void draw_loading_frame(void)
{
    BeginDrawing();
    ClearBackground((Color){ 8, 9, 14, 255 });
    ui_draw_loading(g_load_stage, g_load_t, (float)GetTime());
    EndDrawing();
}

static void on_progress(const char *stage, float t)
{
    snprintf(g_load_stage, sizeof(g_load_stage), "%s", stage);
    g_load_t = t;
    draw_loading_frame();
}

// Development harness: --shots <dir> plays a scripted sequence and writes
// screenshots, so the renderer and HUD can be checked without a human at the
// keyboard. Harmless in a normal build; ignored unless the flag is passed.
static int   g_shots = 0;
static char  g_shot_dir[512];
static int   g_frame;

static void shot(const char *name)
{
    // raylib resolves screenshot paths against the working directory, so the
    // harness writes into wherever it was launched from.
    char path[640];
    snprintf(path, sizeof(path), "%s%s.png", g_shot_dir, name);
    TakeScreenshot(path);
}

int main(int argc, char **argv)
{
    for (int i = 1; i < argc - 1; i++)
        if (strcmp(argv[i], "--shots") == 0) {
            g_shots = 1;
            snprintf(g_shot_dir, sizeof(g_shot_dir), "%s", argv[i + 1]);
            if (g_shot_dir[0] && g_shot_dir[strlen(g_shot_dir) - 1] != '/') strcat(g_shot_dir, "/");
        }

    for (int i = 1; i < argc - 1; i++)
        if (strcmp(argv[i], "--export-audio") == 0) {
            SetTraceLogLevel(LOG_WARNING);
            InitWindow(64, 64, "audio export");
            int n = snd_export(argv[i + 1]);
            CloseWindow();
            printf("exported %d sounds to %s\n", n, argv[i + 1]);
            return 0;
        }

    SetTraceLogLevel(LOG_WARNING);
    SetConfigFlags(FLAG_MSAA_4X_HINT | FLAG_VSYNC_HINT | FLAG_WINDOW_RESIZABLE);
    InitWindow(1600, 900, "Three Way Split");
    SetWindowMinSize(1024, 576);
    SetExitKey(KEY_NULL);
    SetTargetFPS(144);

    snd_init();
    rnd_init();
    rnd_post_init(GetScreenWidth(), GetScreenHeight());
    world_init(&g_world);

    const char *wad_path = find_wad(argc, argv);
    on_progress("opening gang.wad", 0.01f);

    if (!city_load(&g_world.city, wad_path, on_progress)) {
        while (!WindowShouldClose()) {
            BeginDrawing();
            ClearBackground((Color){ 20, 6, 6, 255 });
            DrawText("gang.wad is missing or corrupt.", 60, 60, 30, RAYWHITE);
            DrawText(wad_path, 60, 110, 20, GRAY);
            DrawText("Run build.bat (or build.sh) to generate it, then start again.",
                     60, 150, 20, GRAY);
            EndDrawing();
        }
        CloseWindow();
        return 1;
    }

    on_progress("loading the script", 0.96f);
    int len = 0;
    const unsigned char *story = wad_get(&g_world.city.wad, "STORY", &len);
    missions_load((const char *)story, len);
    const unsigned char *weps = wad_get(&g_world.city.wad, "WEAPONS", &len);
    weapons_load((const char *)weps, len);

    on_progress("waking the crew", 0.99f);
    world_populate(&g_world);
    g_world.owned[0] = 1;
    g_world.owned[weapon_index_by_id("pistol")] = 1;

    on_progress("ready", 1.0f);
    g_world.state = GS_TITLE;

    while (!WindowShouldClose()) {
        float dt = GetFrameTime();
        if (dt > 0.05f) dt = 0.05f;
        if (IsWindowResized()) rnd_post_init(GetScreenWidth(), GetScreenHeight());

        // ------------------------------------------------------- state input
        switch (g_world.state) {
            case GS_TITLE:
                if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE)) {
                    g_world.state = GS_PLAY;
                    DisableCursor();
                }
                break;

            case GS_PLAY: {
                if (IsKeyPressed(KEY_TAB)) { g_world.state = GS_PAUSE; EnableCursor(); }
                if (IsKeyPressed(KEY_F3)) g_world.debug = !g_world.debug;
                if (IsKeyPressed(KEY_E)) {
                    Actor *p = player_of(&g_world);
                    const LandmarkRec *gun = city_landmark(&g_world.city, LM_GUNSHOP);
                    if (p && gun && v3_dist_flat(p->pos, v3(gun->x, 0, gun->z)) < 6.0f) {
                        g_world.state = GS_SHOP;
                        g_world.shop_sel = 0;
                        EnableCursor();
                    } else {
                        mission_interact(&g_world);
                        if (g_world.state == GS_BRIEF) EnableCursor();
                    }
                }
                break;
            }

            case GS_PAUSE:
                if (IsKeyPressed(KEY_TAB)) { g_world.state = GS_PLAY; DisableCursor(); }
                if (IsKeyPressed(KEY_ESCAPE)) { g_world.state = GS_TITLE; EnableCursor(); }
                break;

            case GS_SHOP: {
                int n = shop_count();
                if (IsKeyPressed(KEY_S) || IsKeyPressed(KEY_DOWN)) {
                    g_world.shop_sel = (g_world.shop_sel + 1) % n;
                    snd_play(SFX_UI_MOVE, 0.5f, 1.0f);
                }
                if (IsKeyPressed(KEY_W) || IsKeyPressed(KEY_UP)) {
                    g_world.shop_sel = (g_world.shop_sel + n - 1) % n;
                    snd_play(SFX_UI_MOVE, 0.5f, 1.0f);
                }
                if (IsKeyPressed(KEY_ENTER)) {
                    const ShopItem *si = shop_item(g_world.shop_sel);
                    Actor *p = player_of(&g_world);
                    if (si->is_weapon && g_world.owned[si->weapon_index]) {
                        world_log(&g_world, "You already carry one.");
                    } else if (g_world.money < si->price) {
                        world_log(&g_world, "Not enough money.");
                    } else {
                        g_world.money -= si->price;
                        snd_play(SFX_UI_BUY, 0.7f, 1.0f);
                        if (si->is_weapon) {
                            g_world.owned[si->weapon_index] = 1;
                            if (p) { p->weapon = si->weapon_index; p->mag = weapon_get(p->weapon)->mag; }
                            world_log(&g_world, "Bought a %s.", si->name);
                        } else if (strcmp(si->id, "armour") == 0) {
                            if (p) p->armour = 100.0f;
                            world_log(&g_world, "Armour on.");
                        } else {
                            g_world.medkits++;
                            world_log(&g_world, "Field kit in the bag.");
                        }
                    }
                }
                if (IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_TAB)) {
                    g_world.state = GS_PLAY;
                    DisableCursor();
                }
                break;
            }

            case GS_BRIEF:
            case GS_DIALOGUE: {
                const MissionDef *m = mission_current(&g_world);
                int is_choice = 0;
                if (m && strcmp(m->id, "m5") == 0 && g_world.mission.phase == MR_BRIEF)
                    is_choice = (g_world.dialogue_line == m->nsay - 1);

                if (is_choice) {
                    if (IsKeyPressed(KEY_ONE)) {
                        g_world.crew_paid_extra = 1;
                        world_log(&g_world, "You gave Dice his forty.");
                        mission_advance_dialogue(&g_world);
                        if (g_world.state == GS_PLAY) DisableCursor();
                    } else if (IsKeyPressed(KEY_TWO)) {
                        g_world.crew_paid_extra = 0;
                        world_log(&g_world, "You told Dice to count again.");
                        mission_advance_dialogue(&g_world);
                        if (g_world.state == GS_PLAY) DisableCursor();
                    }
                } else if (IsKeyPressed(KEY_SPACE) || IsKeyPressed(KEY_ENTER)
                           || IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
                    mission_advance_dialogue(&g_world);
                    if (g_world.state == GS_PLAY) DisableCursor();
                }
                break;
            }

            case GS_OVER:
                if (IsKeyPressed(KEY_ENTER)) {
                    // fresh run, same city
                    City keep = g_world.city;
                    Mesh cube = g_world.cube;
                    Material body = g_world.body_mat;
                    world_init(&g_world);
                    g_world.city = keep;
                    g_world.cube = cube;
                    g_world.body_mat = body;
                    g_world.flat_mat = body;
                    rnd_clear_lights();
                    world_populate(&g_world);
                    g_world.owned[weapon_index_by_id("pistol")] = 1;
                    g_world.state = GS_PLAY;
                    DisableCursor();
                }
                break;

            default: break;
        }

        if (g_shots) {
            Actor *p = player_of(&g_world);
            g_frame++;
            if (g_frame == 2) { g_world.state = GS_PLAY; }
            if (p) {
                if (g_frame < 60) {
                    g_world.cam_yaw = 0.6f;
                    p->alert = 1.0f;
                }
                if (g_frame >= 30 && g_frame < 52) { g_world.cam_dist = 2.9f; g_world.cam_pitch = 0.12f; }
                if (g_frame == 52) { g_world.cam_dist = 6.4f; g_world.cam_pitch = 0.26f; }
                if (g_frame == 60) {
                    // stage a firefight just up the street
                    Vector3 fwd = yaw_forward(g_world.cam_yaw);
                    for (int k = 0; k < 4; k++) {
                        Vector3 at = Vector3Add(p->pos, Vector3Scale(fwd, 16.0f + (float)k * 2.0f));
                        at.x += (float)(k - 2) * 2.5f;
                        int e = actor_spawn(&g_world, AK_ENEMY, at);
                        if (e >= 0) {
                            g_world.actors[e].weapon = weapon_index_by_id("smg");
                            g_world.actors[e].mag = 30;
                            g_world.actors[e].ai = AI_COMBAT;
                        }
                    }
                    world_add_wanted(&g_world, 2.0f);
                    world_big(&g_world, "SMALL MONEY");
                }
                if (g_frame > 60 && g_frame < 130) {
                    Vector3 aim = Vector3Add(g_world.cam.position,
                                             Vector3Scale(yaw_forward(g_world.cam_yaw), 60.0f));
                    actor_fire(&g_world, g_world.player, aim);
                }
                if (g_frame == 160) {
                    int veh = vehicle_nearest(&g_world, p->pos, 200.0f);
                    if (veh >= 0) {
                        g_world.vehicles[veh].pos = Vector3Add(p->pos, v3(3.0f, 0.0f, 3.0f));
                        vehicle_enter(&g_world, g_world.player, veh);
                        for (int i = 0; i < MAX_CREW; i++)
                            if (g_world.crew[i] >= 0) vehicle_enter(&g_world, g_world.crew[i], veh);
                    }
                }
                if (g_frame > 160 && g_frame < 230 && p->vehicle >= 0)
                    vehicle_drive_input(&g_world, p->vehicle, 1.0f, 0.06f, 0.0f, dt);
            }
        }

        world_update(&g_world, dt);

        // ------------------------------------------------------------- frame
        BeginDrawing();
        ClearBackground((Color){ 8, 9, 14, 255 });
        world_draw(&g_world);

        switch (g_world.state) {
            case GS_TITLE:    ui_draw_title(&g_world); break;
            case GS_PAUSE:    ui_draw_hud(&g_world); ui_draw_pause(&g_world); break;
            case GS_SHOP:     ui_draw_hud(&g_world); ui_draw_shop(&g_world); break;
            case GS_BRIEF:    ui_draw_hud(&g_world); ui_draw_brief(&g_world); break;
            case GS_DIALOGUE: ui_draw_hud(&g_world); ui_draw_dialogue(&g_world); break;
            case GS_OVER:     ui_draw_over(&g_world); break;
            default:          ui_draw_hud(&g_world); break;
        }
        EndDrawing();

        if (g_shots) {
            if (g_frame == 48)  shot("00_closeup");
            if (g_frame == 58)  shot("01_street");
            if (g_frame == 120) shot("02_firefight");
            if (g_frame == 225) shot("03_driving");
            if (g_frame == 240) { g_world.state = GS_BRIEF; g_world.mission.phase = MR_BRIEF; g_world.dialogue_line = 0; }
            if (g_frame == 250) shot("04_brief");
            if (g_frame == 260) { g_world.state = GS_SHOP; g_world.money = 9000; }
            if (g_frame == 270) shot("05_shop");
            if (g_frame == 280) { g_world.state = GS_TITLE; }
            if (g_frame == 290) shot("06_title");
            if (g_frame == 299) {
                int moving = 0, parked = 0, peds = 0, drivers = 0;
                for (int i = 0; i < MAX_VEHICLES; i++) {
                    if (!g_world.vehicles[i].used) continue;
                    if (fabsf(g_world.vehicles[i].speed) > 1.0f) moving++; else parked++;
                    if (g_world.vehicles[i].driver >= 0) drivers++;
                }
                for (int i = 0; i < MAX_ACTORS; i++) if (g_world.actors[i].used) peds++;
                fprintf(stderr, "[harness] vehicles moving %d / parked %d, drivers %d, actors %d, audio %s\n",
                        moving, parked, drivers, peds, snd_ready() ? "on" : "unavailable");
            }
            if (g_frame >= 300) break;
        }
    }

    world_shutdown(&g_world);
    snd_shutdown();
    rnd_post_shutdown();
    rnd_shutdown();
    CloseWindow();
    return 0;
}
