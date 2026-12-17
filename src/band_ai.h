#ifndef BAND_AI_H
#define BAND_AI_H

#include "band_decision.h"
#include "band_http.h"

#ifdef __cplusplus
extern "C" {
#endif

#define BAND_MAX_PROVIDERS 24

typedef enum {
    BAND_WIRE_OPENAI_COMPAT = 0,
    BAND_WIRE_ANTHROPIC,
    BAND_WIRE_GEMINI
} band_wire_adapter_t;

typedef struct {
    char id[32];
    char name[48];
    band_wire_adapter_t adapter;
    char base_url[256];
    char proxy_url[256];
    char api_key[256];
    char default_decision_model[96];
    char default_language_model[96];
    char default_image_model[96];
    bool supports_image;
    bool supports_image_edit;
    bool supports_browser_direct;
    bool requires_key;
} band_provider_cfg_t;

typedef struct {
    band_provider_cfg_t providers[BAND_MAX_PROVIDERS];
    int count;
} band_ai_registry_t;

typedef struct {
    bool offline_mode;
    bool use_decision_llm;
    bool session_only_keys;
    char decision_provider[32];
    char decision_model[96];
    char language_provider[32];
    char language_model[96];
    char image_provider[32];
    char image_model[96];
} band_ai_config_t;

typedef struct {
    band_emotion_t emotion;
    char thought[256];
    char speech[256];
    char memory_note[128];
    bool heeds_suggestion;
    bool parsed_ok;
} band_lang_reply_t;

typedef enum {
    BAND_PTIER_STATIC = 0,
    BAND_PTIER_VARIANTS_27,
    BAND_PTIER_ANIMATED_27
} band_portrait_tier_t;

typedef struct {
    band_portrait_tier_t tier;
    int api_calls;
    int est_tokens;
    char summary[160];
} band_portrait_cost_t;

#define BAND_PORTRAIT_CELL 96
#define BAND_ANIM_FRAMES   4

typedef struct {
    bool active;
    bool done;
    bool ok;
    bool canceled;
    band_portrait_tier_t tier;
    int total_steps;
    int completed_steps;
    uint32_t inflight_req;
    band_provider_cfg_t provider;
    char model[96];
    char char_desc[256];
    uint8_t *atlas_rgba; /* freed by caller via band_portrait_job_free */
    int atlas_w;
    int atlas_h;
    char error[192];
} band_portrait_job_t;

/* Provider registry & defaults */
void band_ai_registry_init_builtin(band_ai_registry_t *reg);
bool band_ai_registry_load_json(band_ai_registry_t *reg, const char *json_str, char *err, size_t cap);
bool band_ai_registry_load_file(band_ai_registry_t *reg, const char *path, char *err, size_t cap);
band_provider_cfg_t *band_ai_registry_find(band_ai_registry_t *reg, const char *id);
const band_provider_cfg_t *band_ai_registry_find_const(const band_ai_registry_t *reg, const char *id);
void band_ai_config_default(band_ai_config_t *cfg);

/* Chat requests across 3 wire adapters (caller frees *out_body_heap) */
bool band_ai_build_chat_req(const band_provider_cfg_t *prov, const char *model_override,
                            const char *system_prompt, const char *user_prompt,
                            float temperature, int max_tokens,
                            band_http_req_t *out_req, char **out_body_heap);
bool band_ai_parse_chat_resp(band_wire_adapter_t adapter, const char *resp_json,
                             char *out_text, size_t out_cap);

/* Language Brain parser + offline fallback */
bool band_ai_parse_language_reply(const char *llm_text, band_lang_reply_t *out);
void band_ai_offline_language_reply(const band_char_t *c, band_emo_event_t evt,
                                    band_comply_t comply, band_lang_reply_t *out);

/* 3-tier portrait cost estimator, request builder, base64/PNG/JPEG decoder & async job */
void band_ai_estimate_portrait_cost(band_portrait_tier_t tier, const band_provider_cfg_t *prov,
                                    band_portrait_cost_t *out);
bool band_ai_build_image_req(const band_provider_cfg_t *prov, const char *model_override,
                             const char *prompt, band_http_req_t *out_req, char **out_body_heap);
bool band_ai_decode_image_b64(const char *resp_json, uint8_t **out_rgba, int *out_w, int *out_h);
size_t band_ai_base64_decode(const char *in, uint8_t *out, size_t out_cap);

bool band_portrait_job_start(band_portrait_job_t *job, band_http_client_t *cli,
                             const band_provider_cfg_t *prov, const char *model_override,
                             band_portrait_tier_t tier, const char *char_desc);
bool band_portrait_job_poll(band_portrait_job_t *job, band_http_client_t *cli);
void band_portrait_job_cancel(band_portrait_job_t *job, band_http_client_t *cli);
void band_portrait_job_free(band_portrait_job_t *job);

#ifdef __cplusplus
}
#endif

#endif /* BAND_AI_H */
