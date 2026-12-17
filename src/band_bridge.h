#ifndef BAND_BRIDGE_H
#define BAND_BRIDGE_H

#include "band_ai.h"
#include "band_char_io.h"
#include "engine/eng_lua.h"

#ifdef __cplusplus
extern "C" {
#endif

#define BAND_LOG_MAX 32
#define BAND_SFX_QUEUE_MAX 8

typedef enum {
    BAND_SFX_STEP = 0,
    BAND_SFX_TURN,
    BAND_SFX_BUMP,
    BAND_SFX_SWORD,
    BAND_SFX_BOW,
    BAND_SFX_SPELL,
    BAND_SFX_POTION,
    BAND_SFX_GUARD,
    BAND_SFX_ENEMY_HIT,
    BAND_SFX_PORTAL,
    BAND_SFX_CAMP,
    BAND_SFX_GOLD,
    BAND_SFX_VICTORY,
    BAND_SFX_DEFEAT,
    BAND_SFX_COUNT
} band_sfx_id_t;

typedef struct {
    char speaker[48];
    band_emotion_t emotion;
    char thought[256];
    char speech[256];
    bool is_system;
} band_log_entry_t;

typedef struct {
    band_roster_t roster;
    band_combat_t combat;
    bool in_combat;
    band_suggestion_t suggestion;
    band_ai_registry_t ai_reg;
    band_ai_config_t ai_cfg;
    band_http_client_t *http;
    band_portrait_job_t portrait_job;

    uint32_t pending_decision_req;
    int pending_decision_slot;
    uint32_t pending_lang_req;
    int pending_lang_member;
    band_emo_event_t pending_lang_evt;
    band_comply_t pending_lang_comply;
    float ai_turn_timer;
    bool headless_fast;

    char zone[24];
    uint64_t world_seed;
    int sector;
    int tile_x;
    int tile_z;
    int facing; /* 0:N(-Z), 1:E(+X), 2:S(+Z), 3:W(-X) */
    char world_name[64];
    char quest_title[96];
    int quest_act;
    char pending_sim_fx[24];

    uint32_t sfx_clips[BAND_SFX_COUNT];
    band_sfx_id_t sfx_queue[BAND_SFX_QUEUE_MAX];
    int sfx_queue_count;

    band_log_entry_t logs[BAND_LOG_MAX];
    int log_count;
} band_bridge_t;

band_bridge_t *band_bridge_create(const char *providers_path);
void band_bridge_destroy(band_bridge_t *b);
void band_bridge_init_default_party(band_bridge_t *b);

int band_bridge_preload_audio(band_bridge_t *b, eng_runtime_t *rt);
void band_bridge_queue_sfx(band_bridge_t *b, band_sfx_id_t sfx);
bool band_bridge_preload_scripts(band_bridge_t *b, eng_runtime_t *rt, char *err, size_t cap);
void band_bridge_push_log(band_bridge_t *b, const char *speaker, band_emotion_t emo,
                          const char *thought, const char *speech, bool is_system);

bool band_bridge_process_cmd_json(band_bridge_t *b, const char *cmd_json, char *out_reply, size_t cap);
void band_bridge_step(band_bridge_t *b, eng_runtime_t *rt, float dt);
char *band_bridge_build_state_json(const band_bridge_t *b);

bool band_bridge_trigger_companion_speech(band_bridge_t *b, int member_idx, band_emo_event_t evt,
                                          band_comply_t comply, const char *context_msg);
bool band_bridge_submit_player_action(band_bridge_t *b, const band_action_t *act, char *err, size_t cap);

#ifdef __cplusplus
}
#endif

#endif /* BAND_BRIDGE_H */
