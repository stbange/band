#include "band_http.h"

#include <SDL3/SDL_mutex.h>
#include <SDL3/SDL_thread.h>
#include <SDL3/SDL_timer.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(__EMSCRIPTEN__)
#include <emscripten.h>
#elif defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <winhttp.h>
#else
#include <curl/curl.h>
#endif

#define BAND_HTTP_SLOTS 32

typedef enum {
    SLOT_EMPTY = 0,
    SLOT_QUEUED,
    SLOT_RUNNING,
    SLOT_DONE
} slot_state_t;

typedef struct {
    uint32_t req_id;
    slot_state_t state;
    bool canceled;
    band_http_req_t req;
    char *body_copy;
    band_http_resp_t resp;
} http_slot_t;

struct band_http_client_s {
    SDL_Mutex *mutex;
    SDL_Condition *cond;
    SDL_Thread *worker;
    bool stop;
    uint32_t next_id;
    http_slot_t slots[BAND_HTTP_SLOTS];
    band_http_mock_fn mock_fn;
    void *mock_ud;
};

#if !defined(__EMSCRIPTEN__) && !defined(_WIN32)
typedef struct {
    char *buf;
    size_t len;
    size_t cap;
} curl_buf_t;

static size_t curl_write_cb(void *ptr, size_t size, size_t nmemb, void *ud) {
    size_t n = size * nmemb;
    curl_buf_t *b = (curl_buf_t *)ud;
    if (b->len + n + 1u > b->cap) {
        size_t nc = b->cap ? b->cap * 2u : 4096u;
        while (nc < b->len + n + 1u) nc *= 2u;
        char *nb = (char *)realloc(b->buf, nc);
        if (!nb) return 0;
        b->buf = nb;
        b->cap = nc;
    }
    memcpy(b->buf + b->len, ptr, n);
    b->len += n;
    b->buf[b->len] = '\0';
    return n;
}

typedef struct {
    band_http_client_t *cli;
    uint32_t req_id;
} curl_xfer_ctx_t;

static int curl_xfer_cb(void *ud, curl_off_t dlt, curl_off_t dln, curl_off_t ult, curl_off_t uln) {
    (void)dlt; (void)dln; (void)ult; (void)uln;
    curl_xfer_ctx_t *ctx = (curl_xfer_ctx_t *)ud;
    if (!ctx || !ctx->cli) return 0;
    bool canceled = false;
    SDL_LockMutex(ctx->cli->mutex);
    for (int i = 0; i < BAND_HTTP_SLOTS; i++) {
        if (ctx->cli->slots[i].req_id == ctx->req_id) {
            canceled = ctx->cli->slots[i].canceled;
            break;
        }
    }
    SDL_UnlockMutex(ctx->cli->mutex);
    return canceled ? 1 : 0;
}

static bool transport_exec(band_http_client_t *cli, uint32_t req_id,
                           const band_http_req_t *req, band_http_resp_t *out) {
    CURL *c = curl_easy_init();
    if (!c) {
        snprintf(out->error, sizeof(out->error), "curl_easy_init failed");
        return false;
    }
    curl_buf_t body = {0};
    struct curl_slist *hdrs = NULL;
    for (int i = 0; i < req->header_count && i < BAND_HTTP_MAX_HEADERS; i++) {
        if (req->headers[i][0]) hdrs = curl_slist_append(hdrs, req->headers[i]);
    }
    long tout = req->timeout_ms > 0 ? (long)req->timeout_ms : 30000L;
    curl_easy_setopt(c, CURLOPT_URL, req->url);
    curl_easy_setopt(c, CURLOPT_TIMEOUT_MS, tout);
    curl_easy_setopt(c, CURLOPT_CONNECTTIMEOUT_MS, tout < 10000L ? tout : 10000L);
    curl_easy_setopt(c, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(c, CURLOPT_WRITEFUNCTION, curl_write_cb);
    curl_easy_setopt(c, CURLOPT_WRITEDATA, &body);
    if (hdrs) curl_easy_setopt(c, CURLOPT_HTTPHEADER, hdrs);

    const char *method = req->method[0] ? req->method : (req->body ? "POST" : "GET");
    if (strcmp(method, "POST") == 0) {
        curl_easy_setopt(c, CURLOPT_POST, 1L);
        curl_easy_setopt(c, CURLOPT_POSTFIELDS, req->body ? req->body : "");
        curl_easy_setopt(c, CURLOPT_POSTFIELDSIZE, (long)(req->body ? req->body_len : 0));
    }

    curl_xfer_ctx_t xctx = { cli, req_id };
    if (cli && req_id != 0u) {
        curl_easy_setopt(c, CURLOPT_NOPROGRESS, 0L);
        curl_easy_setopt(c, CURLOPT_XFERINFOFUNCTION, curl_xfer_cb);
        curl_easy_setopt(c, CURLOPT_XFERINFODATA, &xctx);
    }

    CURLcode rc = curl_easy_perform(c);
    long code = 0;
    curl_easy_getinfo(c, CURLINFO_RESPONSE_CODE, &code);
    out->status_code = (int)code;
    out->body = body.buf;
    out->body_len = body.len;

    if (rc == CURLE_ABORTED_BY_CALLBACK) {
        out->canceled = true;
        snprintf(out->error, sizeof(out->error), "Request canceled");
    } else if (rc != CURLE_OK) {
        snprintf(out->error, sizeof(out->error), "%s", curl_easy_strerror(rc));
    } else if (code >= 200 && code < 300) {
        out->ok = true;
    } else {
        snprintf(out->error, sizeof(out->error), "HTTP status %ld", code);
    }

    if (hdrs) curl_slist_free_all(hdrs);
    curl_easy_cleanup(c);
    return out->ok;
}
#elif defined(_WIN32)
static bool transport_exec(band_http_client_t *cli, uint32_t req_id,
                           const band_http_req_t *req, band_http_resp_t *out) {
    (void)cli; (void)req_id;
    wchar_t wurl[512];
    MultiByteToWideChar(CP_UTF8, 0, req->url, -1, wurl, 512);
    URL_COMPONENTS uc;
    memset(&uc, 0, sizeof(uc));
    uc.dwStructSize = sizeof(uc);
    wchar_t host[256] = {0}, path[512] = {0};
    uc.lpszHostName = host; uc.dwHostNameLength = 255;
    uc.lpszUrlPath = path; uc.dwUrlPathLength = 511;
    if (!WinHttpCrackUrl(wurl, 0, 0, &uc)) {
        snprintf(out->error, sizeof(out->error), "Invalid URL");
        return false;
    }
    HINTERNET ses = WinHttpOpen(L"Band/1.0", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, NULL, NULL, 0);
    if (!ses) { snprintf(out->error, sizeof(out->error), "WinHttpOpen failed"); return false; }
    int tout = req->timeout_ms > 0 ? req->timeout_ms : 30000;
    WinHttpSetTimeouts(ses, tout, tout, tout, tout);
    HINTERNET con = WinHttpConnect(ses, host, uc.nPort, 0);
    DWORD flags = (uc.nScheme == INTERNET_SCHEME_HTTPS) ? WINHTTP_FLAG_SECURE : 0;
    const char *meth = req->method[0] ? req->method : (req->body ? "POST" : "GET");
    const wchar_t *wmeth = (strcmp(meth, "GET") == 0) ? L"GET" : L"POST";
    HINTERNET hreq = con ? WinHttpOpenRequest(con, wmeth, path, NULL, NULL, NULL, flags) : NULL;
    for (int i = 0; hreq && i < req->header_count; i++) {
        wchar_t wh[256];
        MultiByteToWideChar(CP_UTF8, 0, req->headers[i], -1, wh, 256);
        WinHttpAddRequestHeaders(hreq, wh, (DWORD)-1, WINHTTP_ADDREQ_FLAG_ADD);
    }
    LPVOID wbody = (req->body && req->body_len > 0u) ? (LPVOID)req->body : WINHTTP_NO_REQUEST_DATA;
    BOOL sent = hreq && WinHttpSendRequest(hreq, WINHTTP_NO_ADDITIONAL_HEADERS, 0,
                                           wbody, (DWORD)req->body_len,
                                           (DWORD)req->body_len, 0) &&
                WinHttpReceiveResponse(hreq, NULL);
    if (sent) {
        DWORD st = 0, st_sz = sizeof(st);
        WinHttpQueryHeaders(hreq, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                            NULL, &st, &st_sz, NULL);
        out->status_code = (int)st;
        DWORD avail = 0;
        size_t cap = 0;
        while (WinHttpQueryDataAvailable(hreq, &avail) && avail > 0) {
            if (out->body_len + avail + 1 > cap) {
                cap = (out->body_len + avail + 1) * 2;
                out->body = (char *)realloc(out->body, cap);
            }
            DWORD rd = 0;
            WinHttpReadData(hreq, out->body + out->body_len, avail, &rd);
            out->body_len += rd;
        }
        if (out->body) out->body[out->body_len] = '\0';
        out->ok = (out->status_code >= 200 && out->status_code < 300);
        if (!out->ok) snprintf(out->error, sizeof(out->error), "HTTP status %d", out->status_code);
    } else {
        snprintf(out->error, sizeof(out->error), "WinHTTP request failed");
    }
    if (hreq) WinHttpCloseHandle(hreq);
    if (con) WinHttpCloseHandle(con);
    WinHttpCloseHandle(ses);
    return out->ok;
}
#else
EM_JS(void, band_em_fetch_async, (uintptr_t cli_ptr, uint32_t req_id, const char *url_s,
                                    const char *meth_s, const char *hdrs_json, const char *body_s,
                                    int timeout_ms), {
    const url = Module.UTF8ToString(url_s);
    const method = Module.UTF8ToString(meth_s);
    const headers = JSON.parse(Module.UTF8ToString(hdrs_json) || '{}');
    const body = body_s ? Module.UTF8ToString(body_s) : undefined;
    const ctrl = new AbortController();
    const tid = setTimeout(() => ctrl.abort(), timeout_ms > 0 ? timeout_ms : 30000);
    fetch(url, { method, headers, body: method === 'GET' ? undefined : body, signal: ctrl.signal })
      .then(async (r) => {
          clearTimeout(tid);
          const txt = await r.text();
          const len = Module.lengthBytesUTF8(txt) + 1;
          const ptr = Module._malloc(len);
          Module.stringToUTF8(txt, ptr, len);
          Module._band_http_em_done(cli_ptr, req_id, r.status, ptr, 0);
      })
      .catch((e) => {
          clearTimeout(tid);
          const msg = String(e && e.message ? e.message : e);
          const len = Module.lengthBytesUTF8(msg) + 1;
          const ptr = Module._malloc(len);
          Module.stringToUTF8(msg, ptr, len);
          Module._band_http_em_done(cli_ptr, req_id, 0, ptr, 1);
      });
});

EMSCRIPTEN_KEEPALIVE void band_http_em_done(uintptr_t cli_ptr, uint32_t req_id, int status,
                                            char *txt_ptr, int is_err) {
    band_http_client_t *cli = (band_http_client_t *)cli_ptr;
    if (!cli) { free(txt_ptr); return; }
    SDL_LockMutex(cli->mutex);
    for (int i = 0; i < BAND_HTTP_SLOTS; i++) {
        http_slot_t *s = &cli->slots[i];
        if (s->req_id == req_id && s->state == SLOT_RUNNING) {
            if (s->canceled) {
                s->resp.canceled = true;
                free(txt_ptr);
            } else if (is_err) {
                snprintf(s->resp.error, sizeof(s->resp.error), "%s", txt_ptr ? txt_ptr : "fetch error");
                free(txt_ptr);
            } else {
                s->resp.status_code = status;
                s->resp.body = txt_ptr;
                s->resp.body_len = txt_ptr ? strlen(txt_ptr) : 0;
                s->resp.ok = (status >= 200 && status < 300);
                if (!s->resp.ok) snprintf(s->resp.error, sizeof(s->resp.error), "HTTP status %d", status);
            }
            s->state = SLOT_DONE;
            break;
        }
    }
    SDL_UnlockMutex(cli->mutex);
}
#endif

#if !defined(__EMSCRIPTEN__)
static int SDLCALL http_worker_main(void *arg) {
    band_http_client_t *cli = (band_http_client_t *)arg;
    for (;;) {
        SDL_LockMutex(cli->mutex);
        int picked = -1;
        while (!cli->stop) {
            for (int i = 0; i < BAND_HTTP_SLOTS; i++) {
                if (cli->slots[i].state == SLOT_QUEUED) {
                    picked = i;
                    break;
                }
            }
            if (picked >= 0) break;
            SDL_WaitCondition(cli->cond, cli->mutex);
        }
        if (cli->stop && picked < 0) {
            SDL_UnlockMutex(cli->mutex);
            break;
        }

        http_slot_t *sl = &cli->slots[picked];
        sl->state = SLOT_RUNNING;
        band_http_req_t req = sl->req;
        req.body = sl->body_copy;
        uint32_t rid = sl->req_id;
        band_http_mock_fn mock = cli->mock_fn;
        void *mock_ud = cli->mock_ud;
        bool pre_canceled = sl->canceled;
        SDL_UnlockMutex(cli->mutex);

        band_http_resp_t resp;
        memset(&resp, 0, sizeof(resp));
        if (pre_canceled) {
            resp.canceled = true;
            snprintf(resp.error, sizeof(resp.error), "Request canceled");
        } else if (mock) {
            mock(&req, &resp, mock_ud);
        } else {
            transport_exec(cli, rid, &req, &resp);
        }

        SDL_LockMutex(cli->mutex);
        if (sl->canceled && !resp.canceled) {
            band_http_resp_free(&resp);
            resp.canceled = true;
            resp.ok = false;
            snprintf(resp.error, sizeof(resp.error), "Request canceled");
        }
        sl->resp = resp;
        free(sl->body_copy);
        sl->body_copy = NULL;
        sl->state = SLOT_DONE;
        SDL_UnlockMutex(cli->mutex);
    }
    return 0;
}
#endif

band_http_client_t *band_http_create(void) {
    band_http_client_t *cli = (band_http_client_t *)calloc(1, sizeof(band_http_client_t));
    if (!cli) return NULL;
#if !defined(__EMSCRIPTEN__) && !defined(_WIN32)
    curl_global_init(CURL_GLOBAL_DEFAULT);
#endif
    cli->mutex = SDL_CreateMutex();
    cli->cond = SDL_CreateCondition();
    cli->next_id = 1u;
#if !defined(__EMSCRIPTEN__)
    cli->worker = SDL_CreateThread(http_worker_main, "band_http", cli);
#endif
    return cli;
}

void band_http_destroy(band_http_client_t *cli) {
    if (!cli) return;
    SDL_LockMutex(cli->mutex);
    cli->stop = true;
    for (int i = 0; i < BAND_HTTP_SLOTS; i++) {
        cli->slots[i].canceled = true;
    }
    SDL_SignalCondition(cli->cond);
    SDL_UnlockMutex(cli->mutex);

    if (cli->worker) SDL_WaitThread(cli->worker, NULL);
    for (int i = 0; i < BAND_HTTP_SLOTS; i++) {
        free(cli->slots[i].body_copy);
        band_http_resp_free(&cli->slots[i].resp);
    }
    SDL_DestroyCondition(cli->cond);
    SDL_DestroyMutex(cli->mutex);
    free(cli);
}

void band_http_set_mock(band_http_client_t *cli, band_http_mock_fn fn, void *userdata) {
    if (!cli) return;
    SDL_LockMutex(cli->mutex);
    cli->mock_fn = fn;
    cli->mock_ud = userdata;
    SDL_UnlockMutex(cli->mutex);
}

uint32_t band_http_submit(band_http_client_t *cli, const band_http_req_t *req) {
    if (!cli || !req || !req->url[0]) return 0u;
    SDL_LockMutex(cli->mutex);
    int idx = -1;
    for (int i = 0; i < BAND_HTTP_SLOTS; i++) {
        if (cli->slots[i].state == SLOT_EMPTY) {
            idx = i;
            break;
        }
    }
    if (idx < 0) {
        SDL_UnlockMutex(cli->mutex);
        return 0u;
    }

    http_slot_t *sl = &cli->slots[idx];
    memset(sl, 0, sizeof(*sl));
    sl->req_id = cli->next_id++;
    if (sl->req_id == 0u) sl->req_id = cli->next_id++;
    sl->req = *req;
    sl->req.body = NULL;
    if (req->body && req->body_len > 0u) {
        sl->body_copy = (char *)malloc(req->body_len + 1u);
        if (!sl->body_copy) {
            memset(sl, 0, sizeof(*sl));
            SDL_UnlockMutex(cli->mutex);
            return 0u;
        }
        memcpy(sl->body_copy, req->body, req->body_len);
        sl->body_copy[req->body_len] = '\0';
    }
    sl->state = SLOT_QUEUED;

#if defined(__EMSCRIPTEN__)
    if (cli->mock_fn) {
        band_http_req_t mreq = sl->req;
        mreq.body = sl->body_copy;
        sl->state = SLOT_RUNNING;
        cli->mock_fn(&mreq, &sl->resp, cli->mock_ud);
        free(sl->body_copy);
        sl->body_copy = NULL;
        sl->state = SLOT_DONE;
    } else {
        char hdr_json[2048] = "{";
        size_t pos = 1;
        for (int i = 0; i < req->header_count && i < BAND_HTTP_MAX_HEADERS; i++) {
            const char *colon = strchr(req->headers[i], ':');
            if (!colon) continue;
            size_t kn = (size_t)(colon - req->headers[i]);
            const char *val = colon + 1;
            while (*val == ' ') val++;
            pos += (size_t)snprintf(hdr_json + pos, sizeof(hdr_json) - pos,
                                    "%s\"%.*s\":\"%s\"", pos > 1 ? "," : "", (int)kn, req->headers[i], val);
        }
        snprintf(hdr_json + pos, sizeof(hdr_json) - pos, "}");
        sl->state = SLOT_RUNNING;
        const char *meth = req->method[0] ? req->method : (req->body ? "POST" : "GET");
        band_em_fetch_async((uintptr_t)cli, sl->req_id, req->url, meth, hdr_json, sl->body_copy, req->timeout_ms);
    }
#else
    SDL_SignalCondition(cli->cond);
#endif

    uint32_t id = sl->req_id;
    SDL_UnlockMutex(cli->mutex);
    return id;
}

bool band_http_poll(band_http_client_t *cli, uint32_t req_id, band_http_resp_t *out_resp) {
    if (!cli || req_id == 0u) return false;
    bool finished = false;
    SDL_LockMutex(cli->mutex);
    for (int i = 0; i < BAND_HTTP_SLOTS; i++) {
        http_slot_t *sl = &cli->slots[i];
        if (sl->req_id == req_id && sl->state == SLOT_DONE) {
            if (out_resp) *out_resp = sl->resp;
            else band_http_resp_free(&sl->resp);
            memset(sl, 0, sizeof(*sl));
            finished = true;
            break;
        }
    }
    SDL_UnlockMutex(cli->mutex);
    return finished;
}

bool band_http_cancel(band_http_client_t *cli, uint32_t req_id) {
    if (!cli || req_id == 0u) return false;
    bool found = false;
    SDL_LockMutex(cli->mutex);
    for (int i = 0; i < BAND_HTTP_SLOTS; i++) {
        http_slot_t *sl = &cli->slots[i];
        if (sl->req_id == req_id && sl->state != SLOT_EMPTY) {
            sl->canceled = true;
            if (sl->state == SLOT_QUEUED) {
                free(sl->body_copy);
                sl->body_copy = NULL;
                sl->resp.canceled = true;
                snprintf(sl->resp.error, sizeof(sl->resp.error), "Request canceled");
                sl->state = SLOT_DONE;
            }
            found = true;
            break;
        }
    }
    SDL_UnlockMutex(cli->mutex);
    return found;
}

bool band_http_perform_sync(band_http_client_t *cli, const band_http_req_t *req, band_http_resp_t *out_resp) {
    if (!req || !out_resp) return false;
    memset(out_resp, 0, sizeof(*out_resp));
    if (cli && cli->mock_fn) {
        return cli->mock_fn(req, out_resp, cli->mock_ud);
    }
#if defined(__EMSCRIPTEN__)
    snprintf(out_resp->error, sizeof(out_resp->error), "Sync HTTP unsupported on Web; use submit+poll");
    return false;
#else
    if (!cli) return transport_exec(NULL, 0u, req, out_resp);
    uint32_t id = band_http_submit(cli, req);
    if (id == 0u) return false;
    while (!band_http_poll(cli, id, out_resp)) {
        SDL_Delay(2);
    }
    return out_resp->ok;
#endif
}

void band_http_resp_free(band_http_resp_t *resp) {
    if (!resp) return;
    free(resp->body);
    resp->body = NULL;
    resp->body_len = 0u;
}
