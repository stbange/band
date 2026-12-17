#define _POSIX_C_SOURCE 200809L
#include "band_ai.h"
#include "stb_image_write.h"

#ifndef _WIN32
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
#endif
#undef NDEBUG
#include <assert.h>
#include <SDL3/SDL_timer.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    int calls;
    bool fail_next;
    char *tiny_png_b64;
} mock_ctx_t;

static void b64_encode(const uint8_t *in, size_t len, char *out, size_t cap) {
    static const char T[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    size_t j = 0u;
    for (size_t i = 0u; i < len && j + 5u < cap; i += 3u) {
        uint32_t v = ((uint32_t)in[i] << 16) |
                     ((i + 1u < len ? (uint32_t)in[i + 1u] : 0u) << 8) |
                     (i + 2u < len ? (uint32_t)in[i + 2u] : 0u);
        out[j++] = T[(v >> 18) & 63u];
        out[j++] = T[(v >> 12) & 63u];
        out[j++] = (i + 1u < len) ? T[(v >> 6) & 63u] : '=';
        out[j++] = (i + 2u < len) ? T[v & 63u] : '=';
    }
    out[j] = '\0';
}

typedef struct {
    uint8_t *buf;
    size_t len;
} mem_png_t;

static void png_cb(void *ctx, void *data, int size) {
    mem_png_t *m = (mem_png_t *)ctx;
    m->buf = (uint8_t *)realloc(m->buf, m->len + (size_t)size);
    memcpy(m->buf + m->len, data, (size_t)size);
    m->len += (size_t)size;
}

static bool mock_http_handler(const band_http_req_t *req, band_http_resp_t *out, void *ud) {
    mock_ctx_t *mc = (mock_ctx_t *)ud;
    mc->calls++;
    memset(out, 0, sizeof(*out));
    if (mc->fail_next) {
        mc->fail_next = false;
        out->status_code = 500;
        snprintf(out->error, sizeof(out->error), "Mock error");
        return false;
    }

    const char *json = NULL;
    char *heap = NULL;
    if (strstr(req->url, "/images/generations")) {
        size_t bl = strlen(mc->tiny_png_b64) + 128u;
        heap = (char *)malloc(bl);
        snprintf(heap, bl, "{\"data\":[{\"b64_json\":\"%s\"}]}", mc->tiny_png_b64);
        json = heap;
    } else if (strstr(req->url, "/messages")) {
        json = "{\"content\":[{\"type\":\"text\",\"text\":\"{\\\"emotion\\\":\\\"awe\\\",\\\"thought\\\":\\\"Stars align\\\",\\\"speech\\\":\\\"Onward!\\\"}\"}]}";
    } else if (strstr(req->url, ":generateContent")) {
        json = "{\"candidates\":[{\"content\":{\"parts\":[{\"text\":\"{\\\"emotion\\\":\\\"joy\\\",\\\"thought\\\":\\\"Gold!\\\",\\\"speech\\\":\\\"Cheers!\\\"}\"}]}}]}";
    } else {
        json = "{\"choices\":[{\"message\":{\"content\":\"{\\\"emotion\\\":\\\"anger\\\",\\\"thought\\\":\\\"Ready\\\",\\\"speech\\\":\\\"Attack!\\\"}\"}}]}";
    }

    size_t n = strlen(json);
    out->body = (char *)malloc(n + 1u);
    memcpy(out->body, json, n + 1u);
    out->body_len = n;
    out->status_code = 200;
    out->ok = true;
    free(heap);
    return true;
}

#ifndef _WIN32
static void test_local_curl_loopback(band_http_client_t *cli) {
    int srv = socket(AF_INET, SOCK_STREAM, 0);
    assert(srv >= 0);
    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    addr.sin_port = 0;
    assert(bind(srv, (struct sockaddr *)&addr, sizeof(addr)) == 0);
    socklen_t alen = sizeof(addr);
    assert(getsockname(srv, (struct sockaddr *)&addr, &alen) == 0);
    assert(listen(srv, 4) == 0);

    band_http_req_t req;
    memset(&req, 0, sizeof(req));
    snprintf(req.url, sizeof(req.url), "http://127.0.0.1:%d/v1/chat/completions", (int)ntohs(addr.sin_port));
    snprintf(req.method, sizeof(req.method), "POST");
    snprintf(req.headers[0], 256, "Content-Type: application/json");
    req.header_count = 1;
    req.body = "{\"ping\":1}";
    req.body_len = strlen(req.body);
    req.timeout_ms = 3000;

    uint32_t rid = band_http_submit(cli, &req);
    assert(rid != 0u);

    int cfd = accept(srv, NULL, NULL);
    assert(cfd >= 0);
    char rbuf[1024];
    ssize_t rr = recv(cfd, rbuf, sizeof(rbuf), 0);
    (void)rr;
    const char *http_res =
        "HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nContent-Length: 14\r\nConnection: close\r\n\r\n{\"pong\":true}\n";
    ssize_t sr = send(cfd, http_res, strlen(http_res), 0);
    (void)sr;
    close(cfd);

    band_http_resp_t resp;
    while (!band_http_poll(cli, rid, &resp)) SDL_Delay(2);
    assert(resp.ok && resp.status_code == 200 && strstr(resp.body, "pong") != NULL);
    band_http_resp_free(&resp);

    /* Test sync curl GET/POST via loopback */
    uint32_t rid2 = band_http_submit(cli, &req);
    int cfd2 = accept(srv, NULL, NULL);
    if (cfd2 >= 0) {
        ssize_t r2 = recv(cfd2, rbuf, sizeof(rbuf), 0);
        (void)r2;
        const char *h404 = "HTTP/1.1 404 Not Found\r\nContent-Length: 3\r\nConnection: close\r\n\r\nerr";
        ssize_t s2 = send(cfd2, h404, strlen(h404), 0);
        (void)s2;
        close(cfd2);
    }
    band_http_resp_t resp2;
    while (!band_http_poll(cli, rid2, &resp2)) SDL_Delay(2);
    assert(!resp2.ok && resp2.status_code == 404);
    band_http_resp_free(&resp2);

    /* Unreachable port tests curl error path via band_http_perform_sync */
    band_http_req_t bad_req = req;
    snprintf(bad_req.url, sizeof(bad_req.url), "http://127.0.0.1:1/unreachable");
    bad_req.timeout_ms = 500;
    band_http_resp_t bad_resp;
    assert(!band_http_perform_sync(cli, &bad_req, &bad_resp));
    assert(!bad_resp.ok && bad_resp.error[0] != '\0');
    band_http_resp_free(&bad_resp);

    close(srv);
}
#endif

int main(void) {
    char err[128] = {0};
    band_ai_registry_t reg;
    band_ai_registry_init_builtin(&reg);
    assert(reg.count >= 7);

    char ppath[512];
    snprintf(ppath, sizeof(ppath), "%s/game/data/providers.json", BAND_SOURCE_DIR);
    assert(band_ai_registry_load_file(&reg, ppath, err, sizeof(err)));
    assert(band_ai_registry_find(&reg, "claude") != NULL);
    assert(band_ai_registry_find_const(&reg, "openai") != NULL);
    assert(band_ai_registry_find(&reg, "gemini") != NULL);
    assert(band_ai_registry_find(&reg, "openrouter") != NULL);
    assert(band_ai_registry_find(&reg, "venice") != NULL);
    assert(band_ai_registry_find(&reg, "openuncensored") != NULL);
    assert(band_ai_registry_find(&reg, "ollama") != NULL);
    assert(band_ai_registry_find(&reg, "does_not_exist") == NULL);
    assert(!band_ai_registry_load_json(&reg, "{}", err, sizeof(err)));
    assert(!band_ai_registry_load_file(&reg, "/nonexistent/providers.json", err, sizeof(err)));

    band_ai_config_t cfg;
    band_ai_config_default(&cfg);
    assert(cfg.offline_mode && !cfg.use_decision_llm);

    /* Build requests for all 3 wire adapters including proxy URL & JSON escaping */
    band_provider_cfg_t *p_oai = band_ai_registry_find(&reg, "venice");
    snprintf(p_oai->api_key, sizeof(p_oai->api_key), "sk-test");
    snprintf(p_oai->proxy_url, sizeof(p_oai->proxy_url), "https://proxy.example/");
    band_provider_cfg_t *p_ant = band_ai_registry_find(&reg, "claude");
    snprintf(p_ant->api_key, sizeof(p_ant->api_key), "ant-test");
    band_provider_cfg_t *p_gem = band_ai_registry_find(&reg, "gemini");
    snprintf(p_gem->api_key, sizeof(p_gem->api_key), "gem-test");

    band_http_req_t req;
    char *body = NULL;
    assert(band_ai_build_chat_req(p_oai, NULL, "Sys\"quote\"\nline", "User\\slash\t\x05", 0.7f, 256, &req, &body));
    assert(strstr(req.url, "https://proxy.example/https://api.venice.ai/api/v1/chat/completions") != NULL);
    free(body);
    assert(band_ai_build_chat_req(p_ant, NULL, "Sys", "User", 0.5f, 200, &req, &body));
    assert(strstr(req.url, "/messages") != NULL);
    free(body);
    assert(band_ai_build_chat_req(p_gem, NULL, "Sys", "User", 0.5f, 200, &req, &body));
    assert(strstr(req.url, ":generateContent?key=gem-test") != NULL);
    free(body);
    p_gem->api_key[0] = '\0';
    assert(band_ai_build_chat_req(p_gem, NULL, "Sys", "User", 0.5f, 200, &req, &body));
    free(body);
    p_gem->api_key[0] = 'g';

    /* Test real libcurl + SDL_Thread loopback */
    band_http_client_t *cli = band_http_create();
    assert(cli != NULL);
#ifndef _WIN32
    test_local_curl_loopback(cli);
#endif

    /* Prepare tiny 6x6 PNG base64 for image tests */
    uint8_t px[6 * 6 * 4];
    memset(px, 200, sizeof(px));
    mem_png_t mpng = {0};
    stbi_write_png_to_func(png_cb, &mpng, 6, 6, 4, px, 6 * 4);
    char b64_buf[2048];
    b64_encode(mpng.buf, mpng.len, b64_buf, sizeof(b64_buf));
    free(mpng.buf);

    mock_ctx_t mc = { 0, false, b64_buf };
    band_http_set_mock(cli, mock_http_handler, &mc);

    /* Execute mocked sync chat across OpenAI-compat, Anthropic, Gemini */
    band_provider_cfg_t *provs[3] = { p_oai, p_ant, p_gem };
    band_emotion_t exp_emo[3] = { BAND_EMO_ANGER, BAND_EMO_AWE, BAND_EMO_JOY };
    for (int i = 0; i < 3; i++) {
        assert(band_ai_build_chat_req(provs[i], NULL, "Role", "React", 0.6f, 256, &req, &body));
        band_http_resp_t resp;
        assert(band_http_perform_sync(cli, &req, &resp));
        free(body);
        char txt[512];
        assert(band_ai_parse_chat_resp(provs[i]->adapter, resp.body, txt, sizeof(txt)));
        band_lang_reply_t lr;
        assert(band_ai_parse_language_reply(txt, &lr));
        assert(lr.emotion == exp_emo[i]);
        band_http_resp_free(&resp);
    }

    band_lang_reply_t lr_bad;
    assert(!band_ai_parse_language_reply("Plain prose line", &lr_bad));
    assert(!band_ai_parse_language_reply("", &lr_bad));
    assert(!band_ai_parse_chat_resp(BAND_WIRE_OPENAI_COMPAT, "bad json", err, sizeof(err)));

    /* Offline language fallbacks */
    band_char_t dummy_c;
    memset(&dummy_c, 0, sizeof(dummy_c));
    snprintf(dummy_c.name, sizeof(dummy_c.name), "Garrick");
    dummy_c.morale = 15;
    band_ai_offline_language_reply(&dummy_c, BAND_EMO_EVT_HUNGRY, BAND_COMPLY_REFUSE, &lr_bad);
    assert(!lr_bad.heeds_suggestion);
    band_ai_offline_language_reply(&dummy_c, BAND_EMO_EVT_HUNGRY, BAND_COMPLY_HEED, &lr_bad);
    band_ai_offline_language_reply(&dummy_c, BAND_EMO_EVT_UNPAID, BAND_COMPLY_HEED, &lr_bad);
    band_ai_offline_language_reply(&dummy_c, BAND_EMO_EVT_HEAVY_DAMAGE, BAND_COMPLY_HEED, &lr_bad);
    band_ai_offline_language_reply(&dummy_c, BAND_EMO_EVT_LOOT, BAND_COMPLY_HEED, &lr_bad);
    band_ai_offline_language_reply(&dummy_c, BAND_EMO_EVT_CAMP_REST, BAND_COMPLY_HEED, &lr_bad);

    /* 3-tier portrait cost estimates + Gemini image req + async jobs + cancel */
    band_portrait_cost_t cost;
    band_ai_estimate_portrait_cost(BAND_PTIER_STATIC, p_oai, &cost);
    assert(cost.api_calls == 0 && cost.est_tokens == 0);
    band_ai_estimate_portrait_cost(BAND_PTIER_VARIANTS_27, p_oai, &cost);
    assert(cost.api_calls == 3);
    band_ai_estimate_portrait_cost(BAND_PTIER_ANIMATED_27, p_oai, &cost);
    assert(cost.api_calls == 27);

    assert(band_ai_build_image_req(p_gem, NULL, "Hero portrait", &req, &body));
    free(body);
    assert(!band_ai_build_image_req(p_ant, NULL, "Hero portrait", &req, &body));

    const char *gem_img_json = "{\"candidates\":[{\"content\":{\"parts\":[{\"inlineData\":{\"data\":\"\"}}]}}]}";
    uint8_t *dec_rgba = NULL;
    int dw = 0, dh = 0;
    assert(!band_ai_decode_image_b64(gem_img_json, &dec_rgba, &dw, &dh));

    /* Static job + unsupported provider start */
    band_portrait_job_t job;
    assert(!band_portrait_job_start(&job, cli, p_ant, NULL, BAND_PTIER_VARIANTS_27, "Mage"));
    band_portrait_job_free(&job);
    assert(band_portrait_job_start(&job, cli, p_oai, NULL, BAND_PTIER_STATIC, "Knight"));
    assert(job.done && job.ok);
    band_portrait_job_free(&job);

    /* 27 Variants batched 3-step job */
    p_oai->proxy_url[0] = '\0';
    assert(band_portrait_job_start(&job, cli, p_oai, NULL, BAND_PTIER_VARIANTS_27, "Knight"));
    while (!band_portrait_job_poll(&job, cli)) SDL_Delay(1);
    assert(job.done && job.ok && job.completed_steps == 3);
    assert(job.atlas_w == 6 * 96 && job.atlas_h == 5 * 96);
    band_portrait_job_free(&job);

    /* 27 Variants individual (non-edit) full run + Animated 27 full run */
    band_provider_cfg_t p_ou = *band_ai_registry_find(&reg, "openuncensored");
    assert(band_portrait_job_start(&job, cli, &p_ou, NULL, BAND_PTIER_VARIANTS_27, "Rogue"));
    while (!band_portrait_job_poll(&job, cli)) SDL_Delay(1);
    assert(job.done && job.ok && job.completed_steps == 27);
    band_portrait_job_free(&job);

    assert(band_portrait_job_start(&job, cli, &p_ou, NULL, BAND_PTIER_ANIMATED_27, "Rogue"));
    while (!band_portrait_job_poll(&job, cli)) SDL_Delay(1);
    assert(job.done && job.ok && job.completed_steps == 27);
    assert(job.atlas_w == 6 * 4 * 96 && job.atlas_h == 5 * 96);
    band_portrait_job_free(&job);

    /* Cancel & error */
    assert(band_portrait_job_start(&job, cli, &p_ou, NULL, BAND_PTIER_ANIMATED_27, "Rogue"));
    band_portrait_job_cancel(&job, cli);
    assert(job.canceled && job.done);
    band_portrait_job_free(&job);

    mc.fail_next = true;
    assert(band_portrait_job_start(&job, cli, &p_ou, NULL, BAND_PTIER_VARIANTS_27, "Rogue"));
    while (!band_portrait_job_poll(&job, cli)) SDL_Delay(1);
    assert(job.done && !job.ok);
    band_portrait_job_free(&job);

    /* Submit & cancel + poll with NULL out_resp */
    uint32_t qid = band_http_submit(cli, &req);
    assert(qid != 0u);
    assert(band_http_cancel(cli, qid));
    while (!band_http_poll(cli, qid, NULL)) SDL_Delay(1);

    band_http_destroy(cli);
    printf("test_http_ai passed (all 3 adapters, loopback curl, 3-tier portrait pipeline verified)\n");
    return 0;
}
