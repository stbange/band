#undef NDEBUG
#include <assert.h>
#include <lua.h>
#include <lauxlib.h>
#include <lualib.h>
#ifdef BAND_USING_LUAJIT
#include <luajit.h>
#else
int luaopen_bit(lua_State *L);
#endif
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#define MAX_COV_FILES 32
#define MAX_COV_LINES 512

typedef struct {
    char path[512];
    bool active[MAX_COV_LINES];
    int hits[MAX_COV_LINES];
} lua_cov_file_t;

static lua_cov_file_t g_cov[MAX_COV_FILES];
static int g_cov_count = 0;

static lua_cov_file_t *find_or_add_cov(const char *path) {
    if (!path || strstr(path, "game/scripts/") == NULL) return NULL;
    for (int i = 0; i < g_cov_count; i++) {
        if (strcmp(g_cov[i].path, path) == 0) return &g_cov[i];
    }
    if (g_cov_count >= MAX_COV_FILES) return NULL;
    lua_cov_file_t *cf = &g_cov[g_cov_count++];
    memset(cf, 0, sizeof(*cf));
    snprintf(cf->path, sizeof(cf->path), "%s", path);
    return cf;
}

static void register_func_lines(lua_State *L, int fn_idx, lua_cov_file_t *cf) {
    if (!lua_isfunction(L, fn_idx) || lua_iscfunction(L, fn_idx)) return;
    lua_Debug ar;
    lua_pushvalue(L, fn_idx);
    if (lua_getinfo(L, ">SL", &ar)) {
        lua_cov_file_t *target = cf;
        if (!target && ar.source && ar.source[0] == '@') target = find_or_add_cov(ar.source + 1);
        if (target && lua_istable(L, -1)) {
            lua_pushnil(L);
            while (lua_next(L, -2) != 0) {
                if (lua_isnumber(L, -2)) {
                    int ln = (int)lua_tointeger(L, -2);
                    if (ln > 0 && ln < MAX_COV_LINES) target->active[ln] = true;
                }
                lua_pop(L, 1);
            }
        }
        if (lua_istable(L, -1)) lua_pop(L, 1);
    }
}

static void scan_table_funcs(lua_State *L, int tbl_idx, int depth) {
    if (depth > 3 || !lua_istable(L, tbl_idx)) return;
    int abs_idx = (tbl_idx > 0) ? tbl_idx : (lua_gettop(L) + tbl_idx + 1);
    lua_pushnil(L);
    while (lua_next(L, abs_idx) != 0) {
        if (lua_isfunction(L, -1) && !lua_iscfunction(L, -1)) {
            register_func_lines(L, -1, NULL);
        } else if (lua_istable(L, -1)) {
            scan_table_funcs(L, -1, depth + 1);
        }
        lua_pop(L, 1);
    }
}

static void lua_line_hook(lua_State *L, lua_Debug *ar) {
    if (ar->event != LUA_HOOKLINE || ar->currentline <= 0 || ar->currentline >= MAX_COV_LINES) return;
    if (lua_getinfo(L, "S", ar) && ar->source && ar->source[0] == '@') {
        lua_cov_file_t *cf = find_or_add_cov(ar->source + 1);
        if (cf) {
            cf->active[ar->currentline] = true;
            cf->hits[ar->currentline]++;
        }
    }
}

static int l_band_cov_dofile(lua_State *L) {
    const char *path = luaL_checkstring(L, 1);
    if (luaL_loadfile(L, path) != 0) return lua_error(L);
    lua_cov_file_t *cf = find_or_add_cov(path);
    if (cf) register_func_lines(L, -1, cf);
    lua_call(L, 0, LUA_MULTRET);
    return lua_gettop(L) - 1;
}

static int l_band_cov_scan_globals(lua_State *L) {
    lua_pushvalue(L, LUA_GLOBALSINDEX);
    scan_table_funcs(L, -1, 0);
    lua_pop(L, 1);
    return 0;
}

int main(void) {
    lua_State *L = luaL_newstate();
    assert(L != NULL);
    luaL_openlibs(L);
#ifdef BAND_USING_LUAJIT
    luaJIT_setmode(L, 0, LUAJIT_MODE_ENGINE | LUAJIT_MODE_OFF);
    lua_getglobal(L, "require");
    lua_pushstring(L, "bit");
    lua_call(L, 1, 1);
    lua_setglobal(L, "bit");
#else
    lua_pushcfunction(L, luaopen_bit);
    lua_pushstring(L, "bit");
    lua_call(L, 1, 1);
    lua_setglobal(L, "bit");
#endif

    lua_pushstring(L, BAND_SOURCE_DIR);
    lua_setglobal(L, "BAND_SOURCE_DIR");
    lua_pushcfunction(L, l_band_cov_dofile);
    lua_setglobal(L, "band_cov_dofile");
    lua_pushcfunction(L, l_band_cov_scan_globals);
    lua_setglobal(L, "band_cov_scan_globals");

    lua_sethook(L, lua_line_hook, LUA_MASKLINE, 0);

    const char *driver = BAND_SOURCE_DIR "/tests/lua/test_band_lua.lua";
    if (luaL_dofile(L, driver) != 0) {
        fprintf(stderr, "Lua unit suite failed: %s\n", lua_tostring(L, -1));
        lua_close(L);
        return 1;
    }
    l_band_cov_scan_globals(L);

    FILE *fp = fopen(BAND_BINARY_DIR "/lua_coverage.info", "w");
    assert(fp != NULL);
    for (int i = 0; i < g_cov_count; i++) {
        fprintf(fp, "TN:\nSF:%s\n", g_cov[i].path);
        for (int ln = 1; ln < MAX_COV_LINES; ln++) {
            if (g_cov[i].active[ln]) fprintf(fp, "DA:%d,%d\n", ln, g_cov[i].hits[ln]);
        }
        fprintf(fp, "end_of_record\n");
    }
    fclose(fp);

    lua_close(L);
    printf("[PASS] test_lua_scripts (%d files tracked)\n", g_cov_count);
    return 0;
}
