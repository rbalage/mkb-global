/*
 * http.c — minimal HTTP/1.1 server (see http.h)
 *
 * License: GPL-3.0-or-later
 */
#include "http.h"

#include <arpa/inet.h>
#include <ctype.h>
#include <errno.h>
#include <netinet/in.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>

static int  g_listen_fd = -1;
static volatile int g_stop;
static pthread_t g_thread;
static http_handler_fn g_handler;
static void *g_ctx;
static char g_token[HTTP_MAX_TOKEN];
static bool g_protect_writes = true;

static const char *status_text(int status)
{
    switch (status) {
    case 200: return "OK";
    case 400: return "Bad Request";
    case 401: return "Unauthorized";
    case 403: return "Forbidden";
    case 404: return "Not Found";
    case 405: return "Method Not Allowed";
    case 413: return "Payload Too Large";
    default:  return "Internal Server Error";
    }
}

size_t http_json_escape(char *out, size_t cap, const char *in)
{
    size_t o = 0;
    if (!out || cap == 0) return 0;

    for (const unsigned char *p = (const unsigned char *)in; p && *p; p++) {
        const char *rep = NULL;
        char buf[8];
        switch (*p) {
        case '"':  rep = "\\\""; break;
        case '\\': rep = "\\\\"; break;
        case '\n': rep = "\\n"; break;
        case '\r': rep = "\\r"; break;
        case '\t': rep = "\\t"; break;
        default:
            if (*p < 0x20) { snprintf(buf, sizeof(buf), "\\u%04x", *p); rep = buf; }
            break;
        }
        size_t need = rep ? strlen(rep) : 1;
        if (o + need + 1 >= cap) break;
        if (rep) { memcpy(out + o, rep, need); o += need; }
        else out[o++] = (char)*p;
    }
    out[o] = '\0';
    return o;
}

/* Header lookup limited to the request head: body bytes must never be
 * interpreted as headers. */
static const char *find_header(const char *head, size_t head_len, const char *name,
                               char *out, size_t cap)
{
    size_t nlen = strlen(name);
    size_t pos = 0;
    const char *end = head + head_len;

    while (pos < head_len) {
        const char *line = head + pos;
        const char *eol = NULL;
        for (const char *q = line; q + 1 < end; q++) {
            if (q[0] == '\r' && q[1] == '\n') { eol = q; break; }
        }
        size_t len = eol ? (size_t)(eol - line) : (size_t)(end - line);

        if (len > nlen && strncasecmp(line, name, nlen) == 0 && line[nlen] == ':') {
            const char *v = line + nlen + 1;
            while (v < line + len && (*v == ' ' || *v == '\t')) v++;
            size_t vlen = len - (size_t)(v - line);
            if (vlen >= cap) vlen = cap - 1;
            memcpy(out, v, vlen);
            out[vlen] = '\0';
            return out;
        }
        if (!eol) break;
        pos = (size_t)(eol - head) + 2;
    }
    return NULL;
}

/* Compares the API token without leaking the length through timing. */
static int token_eq(const char *a, const char *b)
{
    size_t la = strlen(a), lb = strlen(b);
    unsigned char d = (unsigned char)((la ^ lb) & 0xff);
    for (size_t i = 0; i < la; i++)
        d |= (unsigned char)(a[i] ^ (i < lb ? b[i] : 0));
    return d == 0;
}

int http_parse_request(const char *buf, size_t len, http_request_t *out)
{
    if (!buf || !out || len < 16) return -1;
    memset(out, 0, sizeof(*out));

    const char *head_end = strstr(buf, "\r\n\r\n");
    if (!head_end) return -1;
    size_t head_len = (size_t)(head_end - buf) + 4;

    const char *sp1 = memchr(buf, ' ', head_len);
    if (!sp1) return -1;
    size_t mlen = (size_t)(sp1 - buf);
    if (mlen == 0 || mlen >= sizeof(out->method)) return -1;
    memcpy(out->method, buf, mlen);

    const char *path = sp1 + 1;
    const char *sp2 = memchr(path, ' ', head_len - (size_t)(path - buf));
    if (!sp2) return -1;
    size_t plen = (size_t)(sp2 - path);
    if (plen == 0 || plen >= HTTP_MAX_PATH) return -1;

    const char *q = memchr(path, '?', plen);
    size_t path_only = q ? (size_t)(q - path) : plen;
    memcpy(out->path, path, path_only);
    out->path[path_only] = '\0';

    if (q) {
        size_t qlen = plen - path_only - 1;
        if (qlen >= HTTP_MAX_QUERY) return -1;
        memcpy(out->query, q + 1, qlen);
        out->query[qlen] = '\0';
    }

    char tmp[32];
    if (find_header(buf, head_len, "X-Mkb-Token", out->token, sizeof(out->token)) == NULL) {
        /* allow ?token=… as a fallback */
        const char *t = strstr(out->query, "token=");
        if (t) {
            t += 6;
            size_t i = 0;
            while (t[i] && t[i] != '&' && i + 1 < sizeof(out->token)) {
                out->token[i] = t[i];
                i++;
            }
            out->token[i] = '\0';
        }
    }

    if (find_header(buf, head_len, "Content-Length", tmp, sizeof(tmp))) {
        long n = strtol(tmp, NULL, 10);
        if (n < 0) return -1;
        size_t available = len - head_len;
        out->body = buf + head_len;
        out->body_len = (size_t)n < available ? (size_t)n : available;
    }

    return 0;
}

static void write_all(int fd, const void *buf, size_t len)
{
    const char *p = buf;
    while (len > 0) {
        ssize_t n = write(fd, p, len);
        if (n < 0) {
            if (errno == EINTR) continue;
            break;
        }
        p += (size_t)n;
        len -= (size_t)n;
    }
}

static void send_response(int fd, const http_response_t *res)
{
    char head[512];
    const char *ct = res->content_type ? res->content_type : "application/json";
    int n = snprintf(head, sizeof(head),
                     "HTTP/1.1 %d %s\r\n"
                     "Content-Type: %s\r\n"
                     "Content-Length: %zu\r\n"
                     "Cache-Control: no-store\r\n"
                     "Connection: close\r\n"
                     "\r\n",
                     res->status, status_text(res->status), ct, res->body_len);
    if (n > 0) write_all(fd, head, (size_t)n);
    if (res->body && res->body_len) write_all(fd, res->body, res->body_len);
}

static void handle_client(int fd)
{
    struct timeval tv = { .tv_sec = 2, .tv_usec = 0 };
    setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
    setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));

    char *buf = malloc(HTTP_MAX_REQUEST);
    if (!buf) { close(fd); return; }

    size_t used = 0, head_len = 0, want = 0;
    bool head_done = false, too_large = false;

    while (used < HTTP_MAX_REQUEST - 1) {
        ssize_t n = read(fd, buf + used, HTTP_MAX_REQUEST - 1 - used);
        if (n <= 0) break;
        used += (size_t)n;
        buf[used] = '\0';

        if (!head_done) {
            const char *he = strstr(buf, "\r\n\r\n");
            if (he) {
                head_len = (size_t)(he - buf) + 4;
                head_done = true;

                char cl[32];
                if (find_header(buf, head_len, "Content-Length", cl, sizeof(cl))) {
                    char *end = NULL;
                    unsigned long long v = strtoull(cl, &end, 10);
                    if (end == cl || (end && *end != '\0')) want = (size_t)-1;
                    else want = (size_t)v;
                }
                if (want > HTTP_MAX_REQUEST - 1 - head_len) { too_large = true; break; }
            }
        }
        if (head_done && used >= head_len + want) break;
    }
    buf[used] = '\0';

    if (too_large) {
        static const char k_large[] = "{\"error\":\"payload too large\"}";
        http_response_t err = { .status = 413, .content_type = "application/json",
                                .body = k_large, .body_len = sizeof(k_large) - 1 };
        send_response(fd, &err);
        free(buf);
        close(fd);
        return;
    }
    if (head_done && want && used < head_len + want) {
        static const char k_incomplete[] = "{\"error\":\"bad request\"}";
        http_response_t err = { .status = 400, .content_type = "application/json",
                                .body = k_incomplete, .body_len = sizeof(k_incomplete) - 1 };
        send_response(fd, &err);
        free(buf);
        close(fd);
        return;
    }

    http_request_t req;
    static const char k_bad[] = "{\"error\":\"bad request\"}";
    http_response_t res = { .status = 400, .content_type = "application/json",
                            .body = k_bad, .body_len = sizeof(k_bad) - 1 };

    char body[4096];
    if (used >= 16 && http_parse_request(buf, used, &req) == 0) {
        /* Reads are open on the LAN (the dashboard must load from a bare URL);
         * anything that mutates state requires the token. */
        if (g_protect_writes && g_token[0] && strcmp(req.method, "GET") != 0) {
            const char *given = req.token;
            if (!token_eq(given, g_token)) {
                const char *msg = "{\"error\":\"token required for writes\"}";
                res.status = 401;
                res.content_type = "application/json";
                res.body = msg;
                res.body_len = strlen(msg);
                send_response(fd, &res);
                free(buf);
                close(fd);
                return;
            }
        }

        if (g_handler) {
            memset(&res, 0, sizeof(res));
            res.status = 200;
            g_handler(&req, &res, g_ctx);
            if (res.status == 0) res.status = 200;
            if (!res.content_type) res.content_type = "application/json";
            if (!res.body) { res.body = body; res.body_len = 0; }
        }
        send_response(fd, &res);
    } else {
        send_response(fd, &res);
    }

    free(buf);
    close(fd);
}

static void *server_thread(void *arg)
{
    (void)arg;

    while (!g_stop) {
        struct sockaddr_in peer;
        socklen_t plen = sizeof(peer);
        int fd = accept(g_listen_fd, (struct sockaddr *)&peer, &plen);
        if (fd < 0) {
            if (errno == EINTR || errno == ECONNABORTED) continue;
            break;
        }
        handle_client(fd);
    }
    return NULL;
}

int http_server_start(const char *bind_addr, uint16_t port,
                      const char *token, http_handler_fn handler, void *ctx)
{
    if (g_listen_fd >= 0) return -1;

    snprintf(g_token, sizeof(g_token), "%s", token ? token : "");
    g_handler = handler;
    g_ctx = ctx;
    g_stop = 0;

    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) return -errno;

    int one = 1;
    setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &one, sizeof(one));

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);
    if (!bind_addr || !*bind_addr) bind_addr = "127.0.0.1";
    if (inet_pton(AF_INET, bind_addr, &addr.sin_addr) != 1) {
        close(fd);
        return -EINVAL;
    }

    if (bind(fd, (struct sockaddr *)&addr, sizeof(addr)) != 0) {
        int e = errno;
        close(fd);
        return -e;
    }
    if (listen(fd, 8) != 0) {
        int e = errno;
        close(fd);
        return -e;
    }

    socklen_t alen = sizeof(addr);
    if (getsockname(fd, (struct sockaddr *)&addr, &alen) != 0) {
        int e = errno;
        close(fd);
        return -e;
    }

    g_listen_fd = fd;
    pthread_attr_t attr;
    pthread_attr_init(&attr);
    /* Handlers use a few KB of locals; 256 KB keeps them far from the default
     * small payload thread stack (a 25 KB cfg_t + list was enough to overflow). */
    pthread_attr_setstacksize(&attr, 256 * 1024);
    int trc = pthread_create(&g_thread, &attr, server_thread, NULL);
    pthread_attr_destroy(&attr);
    if (trc != 0) {
        close(fd);
        g_listen_fd = -1;
        return -1;
    }

    return (int)ntohs(addr.sin_port);
}

void http_set_write_protection(bool on)
{
    g_protect_writes = on;
}

void http_server_stop(void)
{
    if (g_listen_fd < 0) return;

    g_stop = 1;
    shutdown(g_listen_fd, SHUT_RDWR);   /* wakes a blocked accept() */
    close(g_listen_fd);
    g_listen_fd = -1;
    pthread_join(g_thread, NULL);
}
