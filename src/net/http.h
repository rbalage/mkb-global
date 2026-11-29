/*
 * http.h — tiny single-threaded HTTP/1.1 server for the local config UI
 *
 * Scope: one request per connection, fixed-size buffers, no chunked bodies,
 * no keep-alive. Built for a trusted LAN and a handful of clients.
 *
 * License: GPL-3.0-or-later
 */
#ifndef MKB_HTTP_H
#define MKB_HTTP_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define HTTP_MAX_REQUEST 8192
#define HTTP_MAX_PATH    256
#define HTTP_MAX_QUERY   256
#define HTTP_MAX_TOKEN   96

typedef struct {
    char        method[8];
    char        path[HTTP_MAX_PATH];
    char        query[HTTP_MAX_QUERY];
    char        token[HTTP_MAX_TOKEN];
    const char *body;
    size_t      body_len;
} http_request_t;

typedef struct {
    int         status;      /* 200, 400, 401, 404, 500 */
    const char *content_type;
    const char *body;
    size_t      body_len;
} http_response_t;

/* handler returns a response; it must point at storage valid until return */
typedef void (*http_handler_fn)(const http_request_t *req, http_response_t *res, void *ctx);

/* Parses the request head (and body length). Returns 0 on success. */
int http_parse_request(const char *buf, size_t len, http_request_t *out);

/* Starts the listener on the given address/port. port 0 = ephemeral.
 * Returns the bound port (>0) or -errno. */
int http_server_start(const char *bind_addr, uint16_t port,
                      const char *token, http_handler_fn handler, void *ctx);

void http_server_stop(void);

/* When off, mutating requests do not need the token (explicit trusted-LAN
 * opt-out, webui.protect_writes = 0). Reads are always tokenless. */
void http_set_write_protection(bool on);

/* JSON string escaping into out (always NUL-terminated). Returns bytes written. */
size_t http_json_escape(char *out, size_t cap, const char *in);

#endif /* MKB_HTTP_H */
