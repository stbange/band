#ifndef BAND_HTTP_H
#define BAND_HTTP_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define BAND_HTTP_MAX_HEADERS 8

typedef struct {
    char url[1024];
    char method[12]; /* "GET" or "POST" (default "POST" if body != NULL, else "GET") */
    char headers[BAND_HTTP_MAX_HEADERS][384];
    int header_count;
    const char *body;
    size_t body_len;
    int timeout_ms; /* <= 0 defaults to 30000 ms */
} band_http_req_t;

typedef struct {
    bool ok;
    bool canceled;
    int status_code;
    char *body;
    size_t body_len;
    char error[192];
} band_http_resp_t;

typedef bool (*band_http_mock_fn)(const band_http_req_t *req, band_http_resp_t *out_resp, void *userdata);
typedef struct band_http_client_s band_http_client_t;

band_http_client_t *band_http_create(void);
void band_http_destroy(band_http_client_t *cli);
void band_http_set_mock(band_http_client_t *cli, band_http_mock_fn fn, void *userdata);

/* Non-blocking async queue: returns non-zero req_id on success, 0 on failure/full. */
uint32_t band_http_submit(band_http_client_t *cli, const band_http_req_t *req);
/* Poll once without blocking. Returns true when req_id finished (caller owns out_resp->body). */
bool band_http_poll(band_http_client_t *cli, uint32_t req_id, band_http_resp_t *out_resp);
bool band_http_cancel(band_http_client_t *cli, uint32_t req_id);

/* Blocking convenience wrapper for CLI/tests (also respects mock handler). */
bool band_http_perform_sync(band_http_client_t *cli, const band_http_req_t *req, band_http_resp_t *out_resp);
void band_http_resp_free(band_http_resp_t *resp);

#ifdef __cplusplus
}
#endif

#endif /* BAND_HTTP_H */
