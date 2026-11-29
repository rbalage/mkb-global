/*
 * test_http.c — request parser, JSON escaping and a live server round trip
 * License: GPL-3.0-or-later
 */
#include <arpa/inet.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#include "net/http.h"

#define CHECK(cond) do { \
    if (!(cond)) { fprintf(stderr, "FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); return 1; } \
} while (0)

static int test_parse(void)
{
    const char *req =
        "GET /api/state?token=abc HTTP/1.1\r\n"
        "Host: ps5\r\n"
        "X-Mkb-Token: secret\r\n"
        "\r\n";
    http_request_t r;
    CHECK(http_parse_request(req, strlen(req), &r) == 0);
    CHECK(strcmp(r.method, "GET") == 0);
    CHECK(strcmp(r.path, "/api/state") == 0);
    CHECK(strcmp(r.query, "token=abc") == 0);
    CHECK(strcmp(r.token, "secret") == 0);
    CHECK(r.body_len == 0);

    const char *put =
        "PUT /api/config HTTP/1.1\r\n"
        "Content-Length: 7\r\n"
        "\r\n"
        "{\"a\":1}";
    CHECK(http_parse_request(put, strlen(put), &r) == 0);
    CHECK(strcmp(r.method, "PUT") == 0);
    CHECK(r.body_len == 7);
    CHECK(strncmp(r.body, "{\"a\":1}", 7) == 0);

    /* query token fallback */
    const char *q = "GET /api/state?token=xyz HTTP/1.1\r\n\r\n";
    CHECK(http_parse_request(q, strlen(q), &r) == 0);
    CHECK(strcmp(r.token, "xyz") == 0);

    /* body bytes must never be treated as headers */
    const char *header_in_body =
        "POST /api/bindings/x HTTP/1.1\r\n"
        "Content-Length: 38\r\n"
        "\r\n"
        "X-Mkb-Token: fake\r\nContent-Length: 0\r\n";
    CHECK(http_parse_request(header_in_body, strlen(header_in_body), &r) == 0);
    CHECK(r.token[0] == '\0');
    CHECK(r.body_len == 38);

    /* malformed */
    const char *bad = "NONSENSE\r\n\r\n";
    CHECK(http_parse_request(bad, strlen(bad), &r) != 0);
    CHECK(http_parse_request("", 0, &r) != 0);
    return 0;
}

static int test_escape(void)
{
    char out[64];
    CHECK(http_json_escape(out, sizeof(out), "a\"b\\c\n") > 0);
    CHECK(strcmp(out, "a\\\"b\\\\c\\n") == 0);
    CHECK(http_json_escape(out, sizeof(out), "") == 0);
    CHECK(strcmp(out, "") == 0);
    return 0;
}

static void handler(const http_request_t *req, http_response_t *res, void *ctx)
{
    (void)ctx;
    if (!strcmp(req->path, "/api/version")) {
        static const char body[] = "{\"ok\":true}";
        res->status = 200;
        res->content_type = "application/json";
        res->body = body;
        res->body_len = sizeof(body) - 1;
        return;
    }
    static const char nf[] = "{\"error\":\"not found\"}";
    res->status = 404;
    res->content_type = "application/json";
    res->body = nf;
    res->body_len = sizeof(nf) - 1;
}

static int http_get(uint16_t port, const char *request, char *out, size_t cap)
{
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) return -1;

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);
    inet_pton(AF_INET, "127.0.0.1", &addr.sin_addr);

    if (connect(fd, (struct sockaddr *)&addr, sizeof(addr)) != 0) { close(fd); return -1; }
    if (write(fd, request, strlen(request)) < 0) { close(fd); return -1; }

    size_t used = 0;
    ssize_t n;
    while ((n = read(fd, out + used, cap - 1 - used)) > 0) {
        used += (size_t)n;
        if (used >= cap - 1) break;
    }
    out[used] = '\0';
    close(fd);
    return (int)used;
}

static int test_server(void)
{
    int port = http_server_start("127.0.0.1", 0, "tok", handler, NULL);
    CHECK(port > 0);

    char buf[1024];
    int n = http_get((uint16_t)port,
                     "GET /api/version HTTP/1.1\r\nX-Mkb-Token: tok\r\n\r\n", buf, sizeof(buf));
    CHECK(n > 0);
    CHECK(strstr(buf, "HTTP/1.1 200") != NULL);
    CHECK(strstr(buf, "{\"ok\":true}") != NULL);

    /* reads are open (the dashboard loads from a bare URL) */
    n = http_get((uint16_t)port, "GET /api/version HTTP/1.1\r\n\r\n", buf, sizeof(buf));
    CHECK(n > 0);
    CHECK(strstr(buf, "HTTP/1.1 200") != NULL);

    /* writes still require the token */
    n = http_get((uint16_t)port, "PUT /x HTTP/1.1\r\nContent-Length: 0\r\n\r\n", buf, sizeof(buf));
    CHECK(n > 0);
    CHECK(strstr(buf, "HTTP/1.1 401") != NULL);

    n = http_get((uint16_t)port,
                 "GET /nope HTTP/1.1\r\nX-Mkb-Token: tok\r\n\r\n", buf, sizeof(buf));
    CHECK(n > 0);
    CHECK(strstr(buf, "HTTP/1.1 404") != NULL);

    http_server_stop();

    /* explicit trusted-LAN opt-out: writes no longer need the token */
    http_set_write_protection(false);
    port = http_server_start("127.0.0.1", 0, "tok", handler, NULL);
    CHECK(port > 0);
    n = http_get((uint16_t)port, "PUT /api/version HTTP/1.1\r\nContent-Length: 0\r\n\r\n",
                 buf, sizeof(buf));
    CHECK(n > 0);
    CHECK(strstr(buf, "HTTP/1.1 200") != NULL);
    http_server_stop();
    http_set_write_protection(true);
    return 0;
}

int main(void)
{
    if (test_parse()) return 1;
    if (test_escape()) return 1;
    if (test_server()) return 1;
    printf("test_http: OK\n");
    return 0;
}
