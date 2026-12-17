#include "band_ai.h"
#include "engine/eng_mem.h"
#include "engine/eng_serde.h"
#include "stb_image.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static bool parse_adapter(const char *s, band_wire_adapter_t *out) {
    if (!s) return false;
    if (strcmp(s, "openai_compat") == 0) { *out = BAND_WIRE_OPENAI_COMPAT; return true; }
    if (strcmp(s, "anthropic") == 0)     { *out = BAND_WIRE_ANTHROPIC;     return true; }
    if (strcmp(s, "gemini") == 0)        { *out = BAND_WIRE_GEMINI;        return true; }
    return false;
}

void band_ai_registry_init_builtin(band_ai_registry_t *reg) {
    if (!reg) return;
    memset(reg, 0, sizeof(*reg));
    static const band_provider_cfg_t K_BUILTIN[] = {
        { "claude", "Claude API (Anthropic)", BAND_WIRE_ANTHROPIC,
          "https://api.anthropic.com/v1", "", "",
          "claude-haiku-4-5", "claude-sonnet-4-5", "", false, false, true, true },
        { "openai", "OpenAI API", BAND_WIRE_OPENAI_COMPAT,
          "https://api.openai.com/v1", "", "",
          "gpt-4o-mini", "gpt-4o", "gpt-image-1", true, true, false, true },
        { "gemini", "Gemini API (Google)", BAND_WIRE_GEMINI,
          "https://generativelanguage.googleapis.com/v1beta", "", "",
          "gemini-2.5-flash", "gemini-2.5-flash", "gemini-2.5-flash-image", true, true, true, true },
        { "openrouter", "OpenRouter", BAND_WIRE_OPENAI_COMPAT,
          "https://openrouter.ai/api/v1", "", "",
          "openai/gpt-4o-mini", "anthropic/claude-sonnet-4-5", "google/gemini-2.5-flash-image", true, false, true, true },
        { "venice", "Venice API", BAND_WIRE_OPENAI_COMPAT,
          "https://api.venice.ai/api/v1", "", "",
          "llama-3.3-70b", "venice-uncensored", "venice-sd35", true, true, false, true },
        { "openuncensored", "OpenUncensored API", BAND_WIRE_OPENAI_COMPAT,
          "https://api.openuncensored.com/v1", "", "",
          "deepseek-v4.1-flash-1214-uncensored", "deepseek-v4.1-flash-1214-uncensored", "flux-uncensored", true, false, false, true },
        { "ollama", "Ollama (Local)", BAND_WIRE_OPENAI_COMPAT,
          "http://127.0.0.1:11434/v1", "", "",
          "llama3.2", "llama3.2", "", false, false, true, false }
    };
    size_t n = sizeof(K_BUILTIN) / sizeof(K_BUILTIN[0]);
    for (size_t i = 0; i < n; i++) reg->providers[reg->count++] = K_BUILTIN[i];
}

bool band_ai_registry_load_json(band_ai_registry_t *reg, const char *json_str, char *err, size_t cap) {
    if (!reg || !json_str) return false;
    eng_arena_t ar;
    if (!eng_arena_init(&ar, 32768)) return false;

    char jerr[128] = {0};
    eng_json_val_t *root = eng_json_parse(&ar, json_str, jerr, sizeof(jerr));
    const eng_json_val_t *arr = root ? eng_json_get(root, "providers") : NULL;
    if (!arr || arr->type != ENG_JSON_ARR) {
        if (err && cap > 0) snprintf(err, cap, "Invalid providers.json: %s", jerr[0] ? jerr : "missing providers[]");
        eng_arena_destroy(&ar);
        return false;
    }

    memset(reg, 0, sizeof(*reg));
    for (size_t i = 0; i < arr->u.arr.len && reg->count < BAND_MAX_PROVIDERS; i++) {
        const eng_json_val_t *it = arr->u.arr.items[i];
        if (!it || it->type != ENG_JSON_OBJ) continue;
        const char *id = eng_json_get_str(it, "id", "");
        const char *ad = eng_json_get_str(it, "adapter", "");
        band_wire_adapter_t adapter;
        if (!id[0] || !parse_adapter(ad, &adapter)) continue;

        band_provider_cfg_t *p = &reg->providers[reg->count++];
        snprintf(p->id, sizeof(p->id), "%s", id);
        snprintf(p->name, sizeof(p->name), "%s", eng_json_get_str(it, "name", id));
        p->adapter = adapter;
        snprintf(p->base_url, sizeof(p->base_url), "%s", eng_json_get_str(it, "base_url", ""));
        snprintf(p->proxy_url, sizeof(p->proxy_url), "%s", eng_json_get_str(it, "proxy_url", ""));
        snprintf(p->default_decision_model, sizeof(p->default_decision_model), "%s",
                 eng_json_get_str(it, "decision_model", ""));
        snprintf(p->default_language_model, sizeof(p->default_language_model), "%s",
                 eng_json_get_str(it, "language_model", ""));
        snprintf(p->default_image_model, sizeof(p->default_image_model), "%s",
                 eng_json_get_str(it, "image_model", ""));
        p->supports_image = eng_json_get_bool(it, "supports_image", false);
        p->supports_image_edit = eng_json_get_bool(it, "supports_image_edit", false);
        p->supports_browser_direct = eng_json_get_bool(it, "supports_browser_direct", false);
        p->requires_key = eng_json_get_bool(it, "requires_key", true);
    }
    eng_arena_destroy(&ar);
    return reg->count > 0;
}

bool band_ai_registry_load_file(band_ai_registry_t *reg, const char *path, char *err, size_t cap) {
    if (!reg || !path) return false;
    FILE *fp = fopen(path, "rb");
    if (!fp) {
        if (err && cap > 0) snprintf(err, cap, "Cannot open %s", path);
        return false;
    }
    fseek(fp, 0, SEEK_END);
    long sz = ftell(fp);
    fseek(fp, 0, SEEK_SET);
    if (sz <= 0 || sz > 262144) {
        fclose(fp);
        if (err && cap > 0) snprintf(err, cap, "Invalid size for %s", path);
        return false;
    }
    char *buf = (char *)malloc((size_t)sz + 1u);
    if (!buf) { fclose(fp); return false; }
    size_t rd = fread(buf, 1, (size_t)sz, fp);
    fclose(fp);
    buf[rd] = '\0';
    bool ok = band_ai_registry_load_json(reg, buf, err, cap);
    free(buf);
    return ok;
}

band_provider_cfg_t *band_ai_registry_find(band_ai_registry_t *reg, const char *id) {
    if (!reg || !id) return NULL;
    for (int i = 0; i < reg->count; i++) {
        if (strcmp(reg->providers[i].id, id) == 0) return &reg->providers[i];
    }
    return NULL;
}

const band_provider_cfg_t *band_ai_registry_find_const(const band_ai_registry_t *reg, const char *id) {
    return band_ai_registry_find((band_ai_registry_t *)reg, id);
}

void band_ai_config_default(band_ai_config_t *cfg) {
    if (!cfg) return;
    memset(cfg, 0, sizeof(*cfg));
    cfg->offline_mode = true;
    cfg->use_decision_llm = false;
    cfg->session_only_keys = false;
    snprintf(cfg->decision_provider, sizeof(cfg->decision_provider), "openai");
    snprintf(cfg->decision_model, sizeof(cfg->decision_model), "gpt-4o-mini");
    snprintf(cfg->language_provider, sizeof(cfg->language_provider), "claude");
    snprintf(cfg->language_model, sizeof(cfg->language_model), "claude-sonnet-4-5");
    snprintf(cfg->image_provider, sizeof(cfg->image_provider), "openai");
    snprintf(cfg->image_model, sizeof(cfg->image_model), "gpt-image-1");
}

typedef struct {
    char *buf;
    size_t len;
    size_t cap;
} str_buf_t;

static bool sb_append_n(str_buf_t *sb, const char *s, size_t n) {
    if (sb->len + n + 1u > sb->cap) {
        size_t nc = sb->cap ? sb->cap * 2u : 1024u;
        while (nc < sb->len + n + 1u) nc *= 2u;
        char *nb = (char *)realloc(sb->buf, nc);
        if (!nb) return false;
        sb->buf = nb;
        sb->cap = nc;
    }
    memcpy(sb->buf + sb->len, s, n);
    sb->len += n;
    sb->buf[sb->len] = '\0';
    return true;
}

static bool sb_append(str_buf_t *sb, const char *s) {
    return sb_append_n(sb, s, strlen(s));
}

static void sb_append_json_str(str_buf_t *sb, const char *s) {
    sb_append_n(sb, "\"", 1);
    for (const unsigned char *p = (const unsigned char *)(s ? s : ""); *p; p++) {
        if (*p == '"') sb_append_n(sb, "\\\"", 2);
        else if (*p == '\\') sb_append_n(sb, "\\\\", 2);
        else if (*p == '\n') sb_append_n(sb, "\\n", 2);
        else if (*p == '\r') sb_append_n(sb, "\\r", 2);
        else if (*p == '\t') sb_append_n(sb, "\\t", 2);
        else if (*p < 0x20u) {
            char esc[8];
            snprintf(esc, sizeof(esc), "\\u%04x", (unsigned)*p);
            sb_append(sb, esc);
        } else {
            sb_append_n(sb, (const char *)p, 1);
        }
    }
    sb_append_n(sb, "\"", 1);
}

static void build_url(const band_provider_cfg_t *prov, const char *suffix, char *out, size_t cap) {
    char base[256];
    snprintf(base, sizeof(base), "%s", prov->base_url);
    size_t bl = strlen(base);
    while (bl > 0 && base[bl - 1] == '/') base[--bl] = '\0';
    snprintf(out, cap, "%s%s%s", prov->proxy_url, base, suffix);
}

bool band_ai_build_chat_req(const band_provider_cfg_t *prov, const char *model_override,
                            const char *system_prompt, const char *user_prompt,
                            float temperature, int max_tokens,
                            band_http_req_t *out_req, char **out_body_heap) {
    if (!prov || !prov->base_url[0] || !out_req || !out_body_heap) return false;
    const char *model = (model_override && model_override[0]) ? model_override : prov->default_language_model;
    if (!model[0]) return false;

    memset(out_req, 0, sizeof(*out_req));
    snprintf(out_req->method, sizeof(out_req->method), "POST");
    out_req->timeout_ms = 25000;

    int mt = max_tokens > 0 ? max_tokens : 384;
    str_buf_t sb = {0};
    char num[96];

    if (prov->adapter == BAND_WIRE_OPENAI_COMPAT) {
        build_url(prov, "/chat/completions", out_req->url, sizeof(out_req->url));
        snprintf(out_req->headers[out_req->header_count++], sizeof(out_req->headers[0]), "Content-Type: application/json");
        if (prov->api_key[0]) {
            snprintf(out_req->headers[out_req->header_count++], sizeof(out_req->headers[0]), "Authorization: Bearer %s", prov->api_key);
        }
        sb_append(&sb, "{\"model\":");
        sb_append_json_str(&sb, model);
        snprintf(num, sizeof(num), ",\"temperature\":%.2f,\"max_tokens\":%d,\"messages\":[", temperature, mt);
        sb_append(&sb, num);
        if (system_prompt && system_prompt[0]) {
            sb_append(&sb, "{\"role\":\"system\",\"content\":");
            sb_append_json_str(&sb, system_prompt);
            sb_append(&sb, "},");
        }
        sb_append(&sb, "{\"role\":\"user\",\"content\":");
        sb_append_json_str(&sb, user_prompt ? user_prompt : "");
        sb_append(&sb, "}]}");
    } else if (prov->adapter == BAND_WIRE_ANTHROPIC) {
        build_url(prov, "/messages", out_req->url, sizeof(out_req->url));
        snprintf(out_req->headers[out_req->header_count++], sizeof(out_req->headers[0]), "Content-Type: application/json");
        snprintf(out_req->headers[out_req->header_count++], sizeof(out_req->headers[0]), "x-api-key: %s", prov->api_key);
        snprintf(out_req->headers[out_req->header_count++], sizeof(out_req->headers[0]), "anthropic-version: 2023-06-01");
        if (prov->supports_browser_direct) {
            snprintf(out_req->headers[out_req->header_count++], sizeof(out_req->headers[0]), "anthropic-dangerous-direct-browser-access: true");
        }
        sb_append(&sb, "{\"model\":");
        sb_append_json_str(&sb, model);
        snprintf(num, sizeof(num), ",\"max_tokens\":%d,\"temperature\":%.2f", mt, temperature);
        sb_append(&sb, num);
        if (system_prompt && system_prompt[0]) {
            sb_append(&sb, ",\"system\":");
            sb_append_json_str(&sb, system_prompt);
        }
        sb_append(&sb, ",\"messages\":[{\"role\":\"user\",\"content\":");
        sb_append_json_str(&sb, user_prompt ? user_prompt : "");
        sb_append(&sb, "}]}");
    } else {
        char suffix[512];
        if (prov->api_key[0]) snprintf(suffix, sizeof(suffix), "/models/%s:generateContent?key=%s", model, prov->api_key);
        else snprintf(suffix, sizeof(suffix), "/models/%s:generateContent", model);
        build_url(prov, suffix, out_req->url, sizeof(out_req->url));
        snprintf(out_req->headers[out_req->header_count++], sizeof(out_req->headers[0]), "Content-Type: application/json");
        sb_append(&sb, "{");
        if (system_prompt && system_prompt[0]) {
            sb_append(&sb, "\"system_instruction\":{\"parts\":[{\"text\":");
            sb_append_json_str(&sb, system_prompt);
            sb_append(&sb, "}]},");
        }
        sb_append(&sb, "\"contents\":[{\"role\":\"user\",\"parts\":[{\"text\":");
        sb_append_json_str(&sb, user_prompt ? user_prompt : "");
        snprintf(num, sizeof(num), "}]}],\"generationConfig\":{\"temperature\":%.2f,\"maxOutputTokens\":%d}}",
                 temperature, mt);
        sb_append(&sb, num);
    }

    *out_body_heap = sb.buf;
    out_req->body = sb.buf;
    out_req->body_len = sb.len;
    return sb.buf != NULL;
}

bool band_ai_parse_chat_resp(band_wire_adapter_t adapter, const char *resp_json,
                             char *out_text, size_t out_cap) {
    if (!resp_json || !out_text || out_cap == 0) return false;
    out_text[0] = '\0';

    eng_arena_t ar;
    size_t jlen = strlen(resp_json);
    if (!eng_arena_init(&ar, jlen * 4u + 8192u)) return false;

    char jerr[128] = {0};
    eng_json_val_t *root = eng_json_parse(&ar, resp_json, jerr, sizeof(jerr));
    if (!root || root->type != ENG_JSON_OBJ) {
        eng_arena_destroy(&ar);
        return false;
    }

    const char *found = NULL;
    if (adapter == BAND_WIRE_OPENAI_COMPAT) {
        const eng_json_val_t *ch = eng_json_get(root, "choices");
        if (ch && ch->type == ENG_JSON_ARR && ch->u.arr.len > 0) {
            const eng_json_val_t *c0 = ch->u.arr.items[0];
            const eng_json_val_t *msg = eng_json_get(c0, "message");
            found = msg ? eng_json_get_str(msg, "content", "") : eng_json_get_str(c0, "text", "");
        }
    } else if (adapter == BAND_WIRE_ANTHROPIC) {
        const eng_json_val_t *arr = eng_json_get(root, "content");
        if (arr && arr->type == ENG_JSON_ARR) {
            for (size_t i = 0; i < arr->u.arr.len; i++) {
                const eng_json_val_t *blk = arr->u.arr.items[i];
                if (strcmp(eng_json_get_str(blk, "type", ""), "text") == 0) {
                    found = eng_json_get_str(blk, "text", "");
                    break;
                }
            }
        }
    } else {
        const eng_json_val_t *cands = eng_json_get(root, "candidates");
        if (cands && cands->type == ENG_JSON_ARR && cands->u.arr.len > 0) {
            const eng_json_val_t *cnt = eng_json_get(cands->u.arr.items[0], "content");
            const eng_json_val_t *parts = cnt ? eng_json_get(cnt, "parts") : NULL;
            if (parts && parts->type == ENG_JSON_ARR && parts->u.arr.len > 0) {
                found = eng_json_get_str(parts->u.arr.items[0], "text", "");
            }
        }
    }

    bool ok = (found && found[0]);
    if (ok) snprintf(out_text, out_cap, "%s", found);
    eng_arena_destroy(&ar);
    return ok;
}

bool band_ai_parse_language_reply(const char *llm_text, band_lang_reply_t *out) {
    if (!out) return false;
    memset(out, 0, sizeof(*out));
    out->emotion = BAND_EMO_DEFAULT;
    out->heeds_suggestion = true;
    if (!llm_text || !llm_text[0]) return false;

    const char *lbrace = strchr(llm_text, '{');
    const char *rbrace = strrchr(llm_text, '}');
    if (lbrace && rbrace && rbrace > lbrace && (size_t)(rbrace - lbrace + 1) < 4096u) {
        char jbuf[4096];
        size_t span = (size_t)(rbrace - lbrace + 1);
        memcpy(jbuf, lbrace, span);
        jbuf[span] = '\0';

        uint8_t arena_mem[16384];
        eng_arena_t ar;
        eng_arena_init_buffer(&ar, arena_mem, sizeof(arena_mem));
        char jerr[128] = {0};
        eng_json_val_t *root = eng_json_parse(&ar, jbuf, jerr, sizeof(jerr));
        if (root && root->type == ENG_JSON_OBJ) {
            const char *emo_s = eng_json_get_str(root, "emotion", "calmness");
            band_emotion_from_str(emo_s, &out->emotion);
            snprintf(out->thought, sizeof(out->thought), "%s", eng_json_get_str(root, "thought", ""));
            snprintf(out->speech, sizeof(out->speech), "%s", eng_json_get_str(root, "speech", ""));
            snprintf(out->memory_note, sizeof(out->memory_note), "%s", eng_json_get_str(root, "memory_note", ""));
            out->heeds_suggestion = eng_json_get_bool(root, "heeds_suggestion", true);
            out->parsed_ok = (out->thought[0] != '\0' || out->speech[0] != '\0');
            if (out->parsed_ok) return true;
        }
    }

    snprintf(out->speech, sizeof(out->speech), "%s", llm_text);
    return false;
}

void band_ai_offline_language_reply(const band_char_t *c, band_emo_event_t evt,
                                    band_comply_t comply, band_lang_reply_t *out) {
    if (!out) return;
    memset(out, 0, sizeof(*out));
    const char *name = (c && c->name[0]) ? c->name : "Companion";
    out->emotion = band_emotion_from_event(evt);
    out->heeds_suggestion = (comply != BAND_COMPLY_REFUSE);
    out->parsed_ok = true;

    if (comply == BAND_COMPLY_REFUSE) {
        out->emotion = BAND_EMO_DISGUST;
        snprintf(out->thought, sizeof(out->thought), "%s weighs morale (%d) and rejects the risky order.",
                 name, c ? c->morale : 50);
        snprintf(out->speech, sizeof(out->speech), "Not a chance—keep me fed and paid before asking me to die.");
        snprintf(out->memory_note, sizeof(out->memory_note), "Refused an order due to low morale.");
        return;
    }

    switch (evt) {
    case BAND_EMO_EVT_HUNGRY:
        snprintf(out->thought, sizeof(out->thought), "%s eyes the empty ration pack.", name);
        snprintf(out->speech, sizeof(out->speech), "My pack is dry. We need provisions soon.");
        snprintf(out->memory_note, sizeof(out->memory_note), "Went hungry on the road.");
        break;
    case BAND_EMO_EVT_UNPAID:
        snprintf(out->thought, sizeof(out->thought), "%s counts missing coin from the Band coffer.", name);
        snprintf(out->speech, sizeof(out->speech), "Payday slipped again. Don't forget our coin.");
        snprintf(out->memory_note, sizeof(out->memory_note), "Wages were delayed.");
        break;
    case BAND_EMO_EVT_HEAVY_DAMAGE:
        snprintf(out->thought, sizeof(out->thought), "%s braces against bleeding wounds.", name);
        snprintf(out->speech, sizeof(out->speech), "That hit rattled my bones—cover me!");
        snprintf(out->memory_note, sizeof(out->memory_note), "Took a heavy blow in battle.");
        break;
    case BAND_EMO_EVT_LOOT:
        snprintf(out->thought, sizeof(out->thought), "%s sizes up the newly claimed spoils.", name);
        snprintf(out->speech, sizeof(out->speech), "Now that's a haul worth marching for!");
        snprintf(out->memory_note, sizeof(out->memory_note), "Shared rich loot with the Band.");
        break;
    default:
        snprintf(out->thought, sizeof(out->thought), "%s watches the line ahead with steady focus.", name);
        snprintf(out->speech, sizeof(out->speech), "Formation holds. Ready on your signal.");
        snprintf(out->memory_note, sizeof(out->memory_note), "Kept watch with the Band.");
        break;
    }
}

void band_ai_estimate_portrait_cost(band_portrait_tier_t tier, const band_provider_cfg_t *prov,
                                    band_portrait_cost_t *out) {
    if (!out) return;
    memset(out, 0, sizeof(*out));
    out->tier = tier;
    if (tier == BAND_PTIER_STATIC) {
        out->api_calls = 0;
        out->est_tokens = 0;
        snprintf(out->summary, sizeof(out->summary), "Static upload: 0 image API calls (0 tokens).");
    } else if (tier == BAND_PTIER_VARIANTS_27) {
        bool batched = prov ? prov->supports_image_edit : true;
        out->api_calls = batched ? 3 : 27;
        out->est_tokens = batched ? 6000 : 40500;
        snprintf(out->summary, sizeof(out->summary),
                 "27 Emotion Variants: %d %s calls (~%d est. tokens).",
                 out->api_calls, batched ? "3x3 batched" : "individual", out->est_tokens);
    } else {
        out->api_calls = 27;
        out->est_tokens = 54000;
        snprintf(out->summary, sizeof(out->summary),
                 "Animated 27 Variants: %d 4-frame sheet calls (~%d est. tokens).",
                 out->api_calls, out->est_tokens);
    }
}

bool band_ai_build_image_req(const band_provider_cfg_t *prov, const char *model_override,
                             const char *prompt, band_http_req_t *out_req, char **out_body_heap) {
    if (!prov || !prov->supports_image || !out_req || !out_body_heap) return false;
    const char *model = (model_override && model_override[0]) ? model_override : prov->default_image_model;
    if (!model[0]) return false;

    memset(out_req, 0, sizeof(*out_req));
    snprintf(out_req->method, sizeof(out_req->method), "POST");
    out_req->timeout_ms = 45000;
    str_buf_t sb = {0};

    if (prov->adapter == BAND_WIRE_OPENAI_COMPAT) {
        build_url(prov, "/images/generations", out_req->url, sizeof(out_req->url));
        snprintf(out_req->headers[out_req->header_count++], sizeof(out_req->headers[0]), "Content-Type: application/json");
        if (prov->api_key[0]) {
            snprintf(out_req->headers[out_req->header_count++], sizeof(out_req->headers[0]), "Authorization: Bearer %s", prov->api_key);
        }
        sb_append(&sb, "{\"model\":");
        sb_append_json_str(&sb, model);
        sb_append(&sb, ",\"prompt\":");
        sb_append_json_str(&sb, prompt ? prompt : "Fantasy RPG portrait");
        sb_append(&sb, ",\"n\":1,\"size\":\"512x512\",\"response_format\":\"b64_json\"}");
    } else if (prov->adapter == BAND_WIRE_GEMINI) {
        char suffix[512];
        if (prov->api_key[0]) snprintf(suffix, sizeof(suffix), "/models/%s:generateContent?key=%s", model, prov->api_key);
        else snprintf(suffix, sizeof(suffix), "/models/%s:generateContent", model);
        build_url(prov, suffix, out_req->url, sizeof(out_req->url));
        snprintf(out_req->headers[out_req->header_count++], sizeof(out_req->headers[0]), "Content-Type: application/json");
        sb_append(&sb, "{\"contents\":[{\"parts\":[{\"text\":");
        sb_append_json_str(&sb, prompt ? prompt : "Fantasy RPG portrait");
        sb_append(&sb, "}]}],\"generationConfig\":{\"responseModalities\":[\"IMAGE\"]}}");
    } else {
        return false;
    }

    *out_body_heap = sb.buf;
    out_req->body = sb.buf;
    out_req->body_len = sb.len;
    return sb.buf != NULL;
}

static int b64_val(unsigned char c) {
    if (c >= 'A' && c <= 'Z') return (int)(c - 'A');
    if (c >= 'a' && c <= 'z') return 26 + (int)(c - 'a');
    if (c >= '0' && c <= '9') return 52 + (int)(c - '0');
    if (c == '+' || c == '-') return 62;
    if (c == '/' || c == '_') return 63;
    return -1;
}

size_t band_ai_base64_decode(const char *in, uint8_t *out, size_t out_cap) {
    if (!in || !out) return 0u;
    size_t n = 0u;
    uint32_t acc = 0u;
    int bits = 0;
    for (size_t i = 0; in[i]; i++) {
        unsigned char c = (unsigned char)in[i];
        if (c == '=') break;
        int v = b64_val(c);
        if (v < 0) continue;
        acc = (acc << 6) | (uint32_t)v;
        bits += 6;
        if (bits >= 8) {
            bits -= 8;
            if (n < out_cap) out[n++] = (uint8_t)((acc >> bits) & 0xFFu);
        }
    }
    return n;
}

bool band_ai_decode_image_b64(const char *resp_json, uint8_t **out_rgba, int *out_w, int *out_h) {
    if (!resp_json || !out_rgba || !out_w || !out_h) return false;
    *out_rgba = NULL;

    eng_arena_t ar;
    size_t rlen = strlen(resp_json);
    if (!eng_arena_init(&ar, rlen * 3u + 8192u)) return false;

    char jerr[128] = {0};
    eng_json_val_t *root = eng_json_parse(&ar, resp_json, jerr, sizeof(jerr));
    const char *b64 = NULL;
    if (root && root->type == ENG_JSON_OBJ) {
        const eng_json_val_t *data = eng_json_get(root, "data");
        if (data && data->type == ENG_JSON_ARR && data->u.arr.len > 0) {
            b64 = eng_json_get_str(data->u.arr.items[0], "b64_json", "");
        }
        if ((!b64 || !b64[0])) {
            const eng_json_val_t *cands = eng_json_get(root, "candidates");
            if (cands && cands->type == ENG_JSON_ARR && cands->u.arr.len > 0) {
                const eng_json_val_t *cnt = eng_json_get(cands->u.arr.items[0], "content");
                const eng_json_val_t *parts = cnt ? eng_json_get(cnt, "parts") : NULL;
                if (parts && parts->type == ENG_JSON_ARR) {
                    for (size_t i = 0; i < parts->u.arr.len; i++) {
                        const eng_json_val_t *inl = eng_json_get(parts->u.arr.items[i], "inlineData");
                        if (inl) {
                            b64 = eng_json_get_str(inl, "data", "");
                            if (b64[0]) break;
                        }
                    }
                }
            }
        }
    }

    if (!b64 || !b64[0]) {
        eng_arena_destroy(&ar);
        return false;
    }

    size_t b64_len = strlen(b64);
    uint8_t *raw = (uint8_t *)malloc(b64_len + 16u);
    if (!raw) { eng_arena_destroy(&ar); return false; }
    size_t raw_len = band_ai_base64_decode(b64, raw, b64_len + 16u);
    eng_arena_destroy(&ar);

    int ch = 0;
    uint8_t *rgba = stbi_load_from_memory(raw, (int)raw_len, out_w, out_h, &ch, 4);
    free(raw);
    if (!rgba) return false;
    *out_rgba = rgba;
    return true;
}

static void blit_scaled_subrect(const uint8_t *src, int src_w, int sx0, int sy0, int sw, int sh,
                                uint8_t *dst, int dst_w, int dx, int dy, int cw, int ch) {
    for (int y = 0; y < ch; y++) {
        int sy = sy0 + (y * sh) / ch;
        for (int x = 0; x < cw; x++) {
            int sx = sx0 + (x * sw) / cw;
            const uint8_t *sp = &src[((size_t)sy * (size_t)src_w + (size_t)sx) * 4u];
            uint8_t *dp = &dst[((size_t)(dy + y) * (size_t)dst_w + (size_t)(dx + x)) * 4u];
            memcpy(dp, sp, 4u);
        }
    }
}

static bool submit_next_portrait_step(band_portrait_job_t *job, band_http_client_t *cli) {
    char prompt[512];
    int step = job->completed_steps;
    if (job->tier == BAND_PTIER_VARIANTS_27 && job->provider.supports_image_edit) {
        int base = step * 9;
        snprintf(prompt, sizeof(prompt),
                 "3x3 portrait expression grid for %s showing emotions %s through %s",
                 job->char_desc,
                 band_emotion_label((band_emotion_t)base),
                 band_emotion_label((band_emotion_t)(base + 8)));
    } else if (job->tier == BAND_PTIER_VARIANTS_27) {
        snprintf(prompt, sizeof(prompt), "Fantasy portrait of %s showing emotion: %s",
                 job->char_desc, band_emotion_label((band_emotion_t)step));
    } else {
        snprintf(prompt, sizeof(prompt), "4-frame horizontal sprite sheet of %s showing animated %s",
                 job->char_desc, band_emotion_label((band_emotion_t)step));
    }

    band_http_req_t req;
    char *body = NULL;
    if (!band_ai_build_image_req(&job->provider, job->model, prompt, &req, &body)) {
        snprintf(job->error, sizeof(job->error), "Provider does not support image generation");
        return false;
    }
    job->inflight_req = band_http_submit(cli, &req);
    free(body);
    if (job->inflight_req == 0u) {
        snprintf(job->error, sizeof(job->error), "Failed to queue image request");
        return false;
    }
    return true;
}

bool band_portrait_job_start(band_portrait_job_t *job, band_http_client_t *cli,
                             const band_provider_cfg_t *prov, const char *model_override,
                             band_portrait_tier_t tier, const char *char_desc) {
    if (!job || !cli || !prov) return false;
    memset(job, 0, sizeof(*job));
    job->tier = tier;
    job->provider = *prov;
    snprintf(job->model, sizeof(job->model), "%s",
             (model_override && model_override[0]) ? model_override : prov->default_image_model);
    snprintf(job->char_desc, sizeof(job->char_desc), "%s",
             (char_desc && char_desc[0]) ? char_desc : "Adventurer portrait");

    if (tier == BAND_PTIER_STATIC) {
        job->done = true;
        job->ok = true;
        return true;
    }

    band_portrait_cost_t cost;
    band_ai_estimate_portrait_cost(tier, prov, &cost);
    job->total_steps = cost.api_calls;

    int cols = BAND_ATLAS_COLS * (tier == BAND_PTIER_ANIMATED_27 ? BAND_ANIM_FRAMES : 1);
    job->atlas_w = cols * BAND_PORTRAIT_CELL;
    job->atlas_h = BAND_ATLAS_ROWS * BAND_PORTRAIT_CELL;
    job->atlas_rgba = (uint8_t *)calloc((size_t)(job->atlas_w * job->atlas_h), 4u);
    if (!job->atlas_rgba) return false;

    job->active = true;
    if (!submit_next_portrait_step(job, cli)) {
        job->active = false;
        job->done = true;
        job->ok = false;
        return false;
    }
    return true;
}

bool band_portrait_job_poll(band_portrait_job_t *job, band_http_client_t *cli) {
    if (!job || job->done) return true;
    if (!cli || job->inflight_req == 0u) return false;

    band_http_resp_t resp;
    if (!band_http_poll(cli, job->inflight_req, &resp)) return false;
    job->inflight_req = 0u;

    if (resp.canceled || job->canceled) {
        band_http_resp_free(&resp);
        job->canceled = true;
        job->active = false;
        job->done = true;
        snprintf(job->error, sizeof(job->error), "Canceled");
        return true;
    }
    if (!resp.ok || !resp.body) {
        snprintf(job->error, sizeof(job->error), "%s", resp.error[0] ? resp.error : "HTTP error");
        band_http_resp_free(&resp);
        job->active = false;
        job->done = true;
        return true;
    }

    uint8_t *rgba = NULL;
    int iw = 0, ih = 0;
    bool dec_ok = band_ai_decode_image_b64(resp.body, &rgba, &iw, &ih);
    band_http_resp_free(&resp);
    if (!dec_ok) {
        snprintf(job->error, sizeof(job->error), "Failed to decode generated image");
        job->active = false;
        job->done = true;
        return true;
    }

    int step = job->completed_steps;
    if (job->tier == BAND_PTIER_VARIANTS_27 && job->provider.supports_image_edit) {
        int cw = iw >= 3 ? iw / 3 : iw;
        int ch = ih >= 3 ? ih / 3 : ih;
        for (int k = 0; k < 9; k++) {
            int emo = step * 9 + k;
            int col = emo % BAND_ATLAS_COLS;
            int row = emo / BAND_ATLAS_COLS;
            int gx = (k % 3) * cw;
            int gy = (k / 3) * ch;
            blit_scaled_subrect(rgba, iw, gx, gy, cw, ch, job->atlas_rgba, job->atlas_w,
                                col * BAND_PORTRAIT_CELL, row * BAND_PORTRAIT_CELL,
                                BAND_PORTRAIT_CELL, BAND_PORTRAIT_CELL);
        }
    } else if (job->tier == BAND_PTIER_VARIANTS_27) {
        int col = step % BAND_ATLAS_COLS;
        int row = step / BAND_ATLAS_COLS;
        blit_scaled_subrect(rgba, iw, 0, 0, iw, ih, job->atlas_rgba, job->atlas_w,
                            col * BAND_PORTRAIT_CELL, row * BAND_PORTRAIT_CELL,
                            BAND_PORTRAIT_CELL, BAND_PORTRAIT_CELL);
    } else {
        int col = step % BAND_ATLAS_COLS;
        int row = step / BAND_ATLAS_COLS;
        blit_scaled_subrect(rgba, iw, 0, 0, iw, ih, job->atlas_rgba, job->atlas_w,
                            col * BAND_ANIM_FRAMES * BAND_PORTRAIT_CELL, row * BAND_PORTRAIT_CELL,
                            BAND_ANIM_FRAMES * BAND_PORTRAIT_CELL, BAND_PORTRAIT_CELL);
    }
    stbi_image_free(rgba);

    job->completed_steps++;
    if (job->completed_steps >= job->total_steps) {
        job->active = false;
        job->done = true;
        job->ok = true;
        return true;
    }
    if (!submit_next_portrait_step(job, cli)) {
        job->active = false;
        job->done = true;
    }
    return job->done;
}

void band_portrait_job_cancel(band_portrait_job_t *job, band_http_client_t *cli) {
    if (!job || job->done) return;
    job->canceled = true;
    if (cli && job->inflight_req != 0u) band_http_cancel(cli, job->inflight_req);
    job->active = false;
    job->done = true;
}

void band_portrait_job_free(band_portrait_job_t *job) {
    if (!job) return;
    free(job->atlas_rgba);
    job->atlas_rgba = NULL;
}
