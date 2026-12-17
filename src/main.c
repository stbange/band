#include "band_bridge.h"
#include "band_ui.h"
#include "engine/engine.h"

#include <SDL3/SDL.h>
#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    eng_runtime_t *rt;
    eng_ui_t *eui;
    band_bridge_t *bridge;
    band_ui_t *bui;
    int max_frames;
    int frame;
    bool headless;
    const char *screenshot_path;
    const char *capture_sheet;
} band_app_t;

static band_app_t g_app;

static bool band_step_frame(band_app_t *app) {
    eng_input_t *inp = eng_runtime_input(app->rt);
    eng_platform_t *plat = eng_runtime_platform(app->rt);
    eng_renderer_t *rend = eng_runtime_renderer(app->rt);

    float dt = 1.0f / 60.0f;
    eng_input_begin_frame(inp, dt);

    SDL_Event ev;
    while (SDL_PollEvent(&ev)) {
        if (ev.type == SDL_EVENT_TEXT_INPUT) {
            band_ui_inject_text(app->bui, ev.text.text);
        } else if (ev.type == SDL_EVENT_DROP_FILE) {
            band_ui_handle_drop_file(app->bui, app->bridge, ev.drop.data);
        } else if (ev.type == SDL_EVENT_KEY_DOWN && band_ui_is_editing(app->bui)) {
            if (ev.key.key == SDLK_BACKSPACE) band_ui_inject_key(app->bui, BAND_KEY_BACKSPACE);
            else if (ev.key.key == SDLK_RETURN) band_ui_inject_key(app->bui, BAND_KEY_ENTER);
            else if (ev.key.key == SDLK_DELETE) band_ui_inject_key(app->bui, BAND_KEY_DEL);
            else if (ev.key.key == SDLK_ESCAPE) band_ui_open_modal(app->bui, BAND_MODAL_NONE);
            continue;
        } else if (ev.type == SDL_EVENT_KEY_DOWN && !ev.key.repeat) {
            if (ev.key.key == SDLK_F) band_ui_open_modal(app->bui, band_ui_active_modal(app->bui) == BAND_MODAL_CAMP ? BAND_MODAL_NONE : BAND_MODAL_CAMP);
            else if (ev.key.key == SDLK_C) band_ui_open_modal(app->bui, band_ui_active_modal(app->bui) == BAND_MODAL_CREATOR ? BAND_MODAL_NONE : BAND_MODAL_CREATOR);
            else if (ev.key.key == SDLK_P) band_ui_open_modal(app->bui, band_ui_active_modal(app->bui) == BAND_MODAL_SETTINGS ? BAND_MODAL_NONE : BAND_MODAL_SETTINGS);
            else if (ev.key.key == SDLK_ESCAPE && band_ui_active_modal(app->bui) != BAND_MODAL_NONE) band_ui_open_modal(app->bui, BAND_MODAL_NONE);
        }
        eng_input_process_event(inp, plat, &ev);
    }

    SDL_Window *kw = SDL_GetKeyboardFocus();
    if (kw && !SDL_TextInputActive(kw)) SDL_StartTextInput(kw);

    eng_xr_t *xr = eng_runtime_xr(app->rt);
    bool xr_active = (xr && eng_xr_is_active(xr));
    if (xr_active) {
        eng_camera_t *cam = eng_runtime_camera(app->rt);
        eng_xr_sync_frame(xr, cam->pos, cam->rot, inp);
    }

    char err[256] = {0};
    if (!eng_runtime_step(app->rt, dt, err, sizeof(err))) {
        fprintf(stderr, "Step error: %s\n", err);
        return false;
    }
    band_bridge_step(app->bridge, app->rt, dt);

    if (!xr_active) {
        int ww = 1280, wh = 720, pw = 1280, ph = 720;
        eng_platform_get_size(plat, &ww, &wh);
        eng_platform_get_pixel_size(plat, &pw, &ph);
        eng_renderer_resize(rend, pw, ph);

        if (!eng_runtime_render(app->rt, err, sizeof(err))) {
            fprintf(stderr, "Render error: %s\n", err);
            return false;
        }

        eng_vec2_t mp = eng_input_mouse_pos(inp);
        eng_ui_begin_frame(app->eui, ww, wh, mp.x, mp.y, eng_input_down(inp, "fire"), eng_input_mouse_wheel(inp));
        eng_ui_set_fb_size(app->eui, pw, ph);
        band_ui_draw(app->bui, app->eui, app->bridge, inp, dt);
        if (eng_ui_is_help_open(app->eui)) eng_ui_draw_help(app->eui, app->rt);
        eng_ui_render(app->eui);

        app->frame++;
        if (app->screenshot_path && (app->max_frames <= 0 || app->frame == app->max_frames)) {
            eng_capture_screenshot(rend, app->screenshot_path);
        }
        eng_platform_swap(plat);
    }
    return !eng_platform_should_quit(plat);
}

#ifdef __EMSCRIPTEN__
static void band_em_loop(void) {
    if (!band_step_frame(&g_app)) emscripten_cancel_main_loop();
}
EMSCRIPTEN_KEEPALIVE void band_web_resize(int w, int h) {
    if (g_app.rt && w > 0 && h > 0) eng_platform_set_size(eng_runtime_platform(g_app.rt), w, h);
}
EMSCRIPTEN_KEEPALIVE void band_web_inject_action(const char *act, int down) {
    if (g_app.rt && act) eng_input_inject_action(eng_runtime_input(g_app.rt), act, down != 0);
}
EMSCRIPTEN_KEEPALIVE void band_web_set_touch(int on) {
    if (g_app.bui) band_ui_set_touch_mode(g_app.bui, on != 0);
    if (g_app.rt) eng_input_set_touch_active(eng_runtime_input(g_app.rt), on != 0);
}
EMSCRIPTEN_KEEPALIVE void band_web_open_modal(int m) {
    if (g_app.bui) band_ui_open_modal(g_app.bui, (band_modal_t)m);
}
EMSCRIPTEN_KEEPALIVE int band_web_drop_file(const char *path) {
    return (g_app.bui && g_app.bridge && path) ? (band_ui_handle_drop_file(g_app.bui, g_app.bridge, path) ? 1 : 0) : 0;
}
EMSCRIPTEN_KEEPALIVE int band_web_export_card(const char *path) {
    return (g_app.bui && g_app.bridge && path) ? (band_ui_creator_export_card(g_app.bui, g_app.bridge, 0, path) ? 1 : 0) : 0;
}
EMSCRIPTEN_KEEPALIVE void band_web_submit_xr_frame(int fbo_id, const float *head7,
                                                   const float *eyes64, const int *vp8,
                                                   const float *hands24) {
    eng_xr_t *xr = g_app.rt ? eng_runtime_xr(g_app.rt) : NULL;
    if (!xr || !head7 || !eyes64 || !vp8) return;
    eng_xr_pose_t hp = { { head7[0], head7[1], head7[2] }, { head7[3], head7[4], head7[5], head7[6] }, true };
    eng_xr_eye_t eyes[2];
    memset(eyes, 0, sizeof(eyes));
    for (int e = 0; e < 2; e++) {
        memcpy(eyes[e].view.m, eyes64 + e * 32, sizeof(float) * 16);
        memcpy(eyes[e].proj.m, eyes64 + e * 32 + 16, sizeof(float) * 16);
        memcpy(eyes[e].viewport, vp8 + e * 4, sizeof(int) * 4);
    }
    eng_xr_hand_t hands[2];
    memset(hands, 0, sizeof(hands));
    if (hands24) {
        for (int h = 0; h < 2; h++) {
            const float *f = hands24 + h * 12;
            hands[h].pose = (eng_xr_pose_t){ { f[0], f[1], f[2] }, { f[3], f[4], f[5], f[6] }, f[11] > 0.5f };
            hands[h].trigger = f[7];
            hands[h].grip = f[8];
            hands[h].thumbstick = (eng_vec2_t){ f[9], f[10] };
        }
    }
    eng_xr_submit_frame_state(xr, (uint32_t)fbo_id, &hp, eyes, hands);
    char err[256] = {0};
    eng_runtime_render(g_app.rt, err, sizeof(err));
}
EMSCRIPTEN_KEEPALIVE void band_web_end_xr(void) {
    eng_xr_t *xr = g_app.rt ? eng_runtime_xr(g_app.rt) : NULL;
    if (xr) eng_xr_end_session(xr);
}
#endif

static int run_playtest(band_app_t *app, const char *test_vpath, int max_frames) {
    char err[256] = {0};
    char *tcode = (char *)eng_vfs_read_all(eng_runtime_vfs(app->rt), test_vpath, NULL);
    if (!tcode) { fprintf(stderr, "Missing playtest script '%s'\n", test_vpath); return 1; }
    bool ok = eng_runtime_exec_lua(app->rt, test_vpath, tcode, err, sizeof(err));
    free(tcode);
    if (!ok) { fprintf(stderr, "Playtest load error: %s\n", err); return 1; }

    app->bridge->headless_fast = true;
    int limit = max_frames > 0 ? max_frames : 300;
    float dt = 1.0f / 60.0f;
    for (int f = 1; f <= limit; f++) {
        eng_input_begin_frame(eng_runtime_input(app->rt), dt);
        char fcmd[48], done_buf[8] = {0};
        snprintf(fcmd, sizeof(fcmd), "playtest_frame(%d)", f);
        if (!eng_runtime_exec_lua(app->rt, "pt_f", fcmd, err, sizeof(err)) ||
            !eng_runtime_step(app->rt, dt, err, sizeof(err))) {
            fprintf(stderr, "Playtest step error: %s\n", err);
            return 1;
        }
        band_bridge_step(app->bridge, app->rt, dt);
        if (!eng_runtime_render(app->rt, err, sizeof(err))) {
            fprintf(stderr, "Playtest render error: %s\n", err);
            return 1;
        }
        eng_runtime_exec_lua(app->rt, "pt_d", "return game.state.playtest_done and '1' or '0'", done_buf, sizeof(done_buf));
        if (done_buf[0] == '1') break;
    }
    if (!eng_runtime_exec_lua(app->rt, "pt_v", "playtest_verify()", err, sizeof(err))) {
        fprintf(stderr, "Playtest failed: %s\n", err);
        return 1;
    }
    printf("[PLAYTEST PASS] game (%s)\n", test_vpath);
    return 0;
}

int main(int argc, char **argv) {
    const char *repo_root = "engine", *game_dir = "game", *test_vpath = NULL;
    const char *capture_sheet = NULL, *screenshot_path = NULL;
    bool headless = false, use_cli = false;
    uint64_t seed = 42u;
    int max_frames = 0, win_w = 1280, win_h = 720;

    for (int i = 1; i < argc; i++) {
        const char *a = argv[i];
        if (strcmp(a, "--version") == 0) {
            printf("Band 0.1.0 (%s)\n", eng_version_string());
            return 0;
        } else if (strcmp(a, "--doctor") == 0 || strcmp(a, "--fuzz-seeds") == 0 ||
                   strcmp(a, "--selfcheck") == 0 || strcmp(a, "--gen-stubs") == 0 ||
                   strcmp(a, "--new") == 0) {
            use_cli = true;
        } else if (strcmp(a, "--headless") == 0) { headless = true; }
        else if (strcmp(a, "--repo-root") == 0 && i + 1 < argc) { repo_root = argv[++i]; }
        else if (strcmp(a, "--game") == 0 && i + 1 < argc) { game_dir = argv[++i]; }
        else if (strcmp(a, "--test") == 0 && i + 1 < argc) { test_vpath = argv[++i]; }
        else if (strcmp(a, "--seed") == 0 && i + 1 < argc) { seed = (uint64_t)strtoull(argv[++i], NULL, 10); }
        else if ((strcmp(a, "--max-frames") == 0 || strcmp(a, "--frames") == 0) && i + 1 < argc) { max_frames = atoi(argv[++i]); }
        else if (strcmp(a, "--capture-sheet") == 0 && i + 1 < argc) { capture_sheet = argv[++i]; }
        else if (strcmp(a, "--screenshot") == 0 && i + 1 < argc) { screenshot_path = argv[++i]; }
        else if (strcmp(a, "--width") == 0 && i + 1 < argc) { win_w = atoi(argv[++i]); }
        else if (strcmp(a, "--height") == 0 && i + 1 < argc) { win_h = atoi(argv[++i]); }
    }
    if (use_cli) return eng_cli_run(argc, argv);

    eng_runtime_cfg_t rcfg = eng_runtime_default_cfg();
    rcfg.repo_root = repo_root;
    rcfg.game_dir = game_dir;
    rcfg.headless = headless;
    rcfg.seed = seed;
    rcfg.width = win_w > 0 ? win_w : 1280;
    rcfg.height = win_h > 0 ? win_h : 720;

    memset(&g_app, 0, sizeof(g_app));
    g_app.rt = eng_runtime_create(&rcfg);
    if (!g_app.rt) return 1;

    char prov_path[512];
    snprintf(prov_path, sizeof(prov_path), "%s/data/providers.json", game_dir);
    g_app.bridge = band_bridge_create(prov_path);

    char err[256] = {0};
    if (!g_app.bridge ||
        !band_bridge_preload_scripts(g_app.bridge, g_app.rt, err, sizeof(err)) ||
        !eng_runtime_boot_game(g_app.rt, err, sizeof(err))) {
        fprintf(stderr, "Boot failed: %s\n", err);
        band_bridge_destroy(g_app.bridge);
        eng_runtime_destroy(g_app.rt);
        return 1;
    }

    eng_runtime_exec_lua(g_app.rt, "band_ui_flag", "game.state._band_native_ui = true", NULL, 0);
    band_bridge_step(g_app.bridge, g_app.rt, 0.0f);

    int rc = 0;
    if (test_vpath) {
        rc = run_playtest(&g_app, test_vpath, max_frames);
    } else {
        g_app.eui = eng_ui_create();
        g_app.bui = band_ui_create();
        band_ui_load_presets(g_app.bui, eng_runtime_vfs(g_app.rt), eng_runtime_assets(g_app.rt));
        g_app.max_frames = max_frames;
        g_app.headless = headless;
        g_app.screenshot_path = screenshot_path;
        g_app.capture_sheet = capture_sheet;

#ifdef __EMSCRIPTEN__
        emscripten_set_main_loop(band_em_loop, 0, 1);
#else
        while (band_step_frame(&g_app)) {
            if (max_frames > 0 && g_app.frame >= max_frames) break;
            if (headless && max_frames == 0 && g_app.frame >= 5) break;
        }
        if (capture_sheet && !eng_doctor_capture_sheet(g_app.rt, capture_sheet)) rc = 1;
        band_ui_destroy(g_app.bui);
        eng_ui_destroy(g_app.eui);
#endif
    }

#ifndef __EMSCRIPTEN__
    band_bridge_destroy(g_app.bridge);
    eng_runtime_destroy(g_app.rt);
#endif
    return rc;
}
