/*
 * test_webui.c — routes, JSON shape, and the config API against a live server
 * License: GPL-3.0-or-later
 */
#include <arpa/inet.h>
#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <unistd.h>

#include "app/state.h"
#include "net/http.h"
#include "net/webui.h"

#define CHECK(cond) do { \
    if (!(cond)) { fprintf(stderr, "FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); return 1; } \
} while (0)

static const char *CFG = "/tmp/mkb-webui-test.ini";
static const char *BDIR = "/tmp/mkb-bindings-test";

static webui_ctx_t *g_small_ctx;
static int g_small_status;

static void *small_stack_handler(void *arg)
{
    (void)arg;
    http_request_t req;
    memset(&req, 0, sizeof(req));
    snprintf(req.method, sizeof(req.method), "GET");
    snprintf(req.path, sizeof(req.path), "/api/bindings");
    snprintf(req.token, sizeof(req.token), "t0k");
    http_response_t res;
    memset(&res, 0, sizeof(res));
    webui_handler(&req, &res, g_small_ctx);
    g_small_status = res.status;
    return NULL;
}

/* The payload's HTTP thread used to have a small stack; a 25 KB cfg_t plus the
 * handler locals overflowed it. Keep a 64 KB regression check. */
static int test_small_stack(webui_ctx_t *ctx)
{
    g_small_ctx = ctx;
    g_small_status = 0;
    pthread_attr_t at;
    pthread_attr_init(&at);
    if (pthread_attr_setstacksize(&at, 64 * 1024) != 0) { pthread_attr_destroy(&at); return 1; }
    pthread_t th;
    int rc = pthread_create(&th, &at, small_stack_handler, NULL);
    pthread_attr_destroy(&at);
    if (rc != 0) return 1;
    pthread_join(th, NULL);
    return g_small_status == 200 ? 0 : 1;
}

static int request_ex(uint16_t port, const char *method, const char *path,
                      const char *token, const char *body, int split,
                      char *out, size_t cap)
{
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) return -1;

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);
    inet_pton(AF_INET, "127.0.0.1", &addr.sin_addr);
    if (connect(fd, (struct sockaddr *)&addr, sizeof(addr)) != 0) { close(fd); return -1; }

    char head[512];
    int n = snprintf(head, sizeof(head),
                     "%s %s HTTP/1.1\r\nX-Mkb-Token: %s\r\nContent-Type: application/json\r\n"
                     "Content-Length: %zu\r\n\r\n",
                     method, path, token ? token : "",
                     body ? strlen(body) : 0);
    if (write(fd, head, (size_t)n) < 0) { close(fd); return -1; }
    if (split && body && *body) usleep(80000);   /* header and body in separate reads */
    if (body && *body && write(fd, body, strlen(body)) < 0) { close(fd); return -1; }

    size_t used = 0;
    ssize_t r;
    while ((r = read(fd, out + used, cap - 1 - used)) > 0) {
        used += (size_t)r;
        if (used >= cap - 1) break;
    }
    out[used] = '\0';
    close(fd);
    return (int)used;
}

static int request(uint16_t port, const char *method, const char *path,
                   const char *token, const char *body, char *out, size_t cap)
{
    return request_ex(port, method, path, token, body, 0, out, cap);
}

static int request_raw(uint16_t port, const char *raw, char *out, size_t cap)
{
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) return -1;
    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);
    inet_pton(AF_INET, "127.0.0.1", &addr.sin_addr);
    if (connect(fd, (struct sockaddr *)&addr, sizeof(addr)) != 0) { close(fd); return -1; }
    if (write(fd, raw, strlen(raw)) < 0) { close(fd); return -1; }

    size_t used = 0;
    ssize_t r;
    while ((r = read(fd, out + used, cap - 1 - used)) > 0) {
        used += (size_t)r;
        if (used >= cap - 1) break;
    }
    out[used] = '\0';
    close(fd);
    return (int)used;
}

static int write_cfg(const char *text)
{
    FILE *fp = fopen(CFG, "w");
    if (!fp) return -1;
    fputs(text, fp);
    fclose(fp);
    return 0;
}

int main(void)
{
    state_init();
    pad_input_t in = {
        .buttons = 0x4000,
        .left_x = 100, .left_y = 128,
        .right_x = 160, .right_y = 128,
        .l2 = 0, .r2 = 255,
    };
    state_set_pad(&in);
    state_set_devices(true, true, "1.2", "2.3");
    state_set_counters(600, 120, 0, 60.0f);

    CHECK(write_cfg("[mouse]\nsensitivity = 3.0\ncurve = 1.5\n[webui]\nallow_write = 1\n") == 0);

    mkdir(BDIR, 0777);
    webui_ctx_t ctx = { .config_path = CFG, .bindings_dir = BDIR, .allow_write = true };
    int port = http_server_start("127.0.0.1", 0, "t0k", webui_handler, &ctx);
    CHECK(port > 0);

    char buf[4096];

    CHECK(request((uint16_t)port, "GET", "/", "t0k", NULL, buf, sizeof(buf)) > 0);
    CHECK(strstr(buf, "HTTP/1.1 200") != NULL);
    CHECK(strstr(buf, "mkb-global") != NULL);

    CHECK(request((uint16_t)port, "GET", "/api/version", "t0k", NULL, buf, sizeof(buf)) > 0);
    CHECK(strstr(buf, "\"version\":\"") != NULL);

    CHECK(request((uint16_t)port, "GET", "/api/state", "t0k", NULL, buf, sizeof(buf)) > 0);
    CHECK(strstr(buf, "\"mode\":\"on_foot\"") != NULL);
    CHECK(strstr(buf, "\"buttons\":16384") != NULL);
    CHECK(strstr(buf, "\"lx\":100") != NULL);
    CHECK(strstr(buf, "\"keyboard\":true") != NULL);

    /* config read: file value wins over the default */
    CHECK(request((uint16_t)port, "GET", "/api/config", "t0k", NULL, buf, sizeof(buf)) > 0);
    CHECK(strstr(buf, "\"mouse.curve\":1.500") != NULL);

    /* config write */
    CHECK(request((uint16_t)port, "PUT", "/api/config", "t0k",
                  "{\"mouse.sensitivity\":4.5}", buf, sizeof(buf)) > 0);
    CHECK(strstr(buf, "HTTP/1.1 200") != NULL);
    CHECK(strstr(buf, "\"ok\":true") != NULL);

    CHECK(request((uint16_t)port, "GET", "/api/config", "t0k", NULL, buf, sizeof(buf)) > 0);
    CHECK(strstr(buf, "\"mouse.sensitivity\":4.500") != NULL);

    /* validation */
    CHECK(request((uint16_t)port, "PUT", "/api/config", "t0k",
                  "{\"mouse.sensitivity\":99}", buf, sizeof(buf)) > 0);
    CHECK(strstr(buf, "HTTP/1.1 400") != NULL);

    CHECK(request((uint16_t)port, "PUT", "/api/config", "t0k",
                  "{\"nope.key\":1}", buf, sizeof(buf)) > 0);
    CHECK(strstr(buf, "HTTP/1.1 400") != NULL);

    /* bindings: save, list, read, activate, delete */
    const char *prof =
        "{\"schema\":1,\"id\":\"web-test\",\"name\":\"Web test\","
        "\"keys\":[{\"key\":\"space\",\"button\":\"cross\"}]}";
    CHECK(request((uint16_t)port, "PUT", "/api/bindings/web-test", "t0k",
                  prof, buf, sizeof(buf)) > 0);
    CHECK(strstr(buf, "HTTP/1.1 200") != NULL);

    CHECK(request((uint16_t)port, "GET", "/api/bindings", "t0k", NULL, buf, sizeof(buf)) > 0);
    CHECK(strstr(buf, "\"web-test\"") != NULL);
    CHECK(strstr(buf, "\"profiles\":[") != NULL);

    CHECK(request((uint16_t)port, "GET", "/api/bindings/web-test", "t0k", NULL, buf, sizeof(buf)) > 0);
    CHECK(strstr(buf, "HTTP/1.1 200") != NULL);
    CHECK(strstr(buf, "\"id\":\"web-test\"") != NULL);
    CHECK(test_small_stack(&ctx) == 0);

    CHECK(request((uint16_t)port, "POST", "/api/bindings/web-test/activate", "t0k",
                  NULL, buf, sizeof(buf)) > 0);
    CHECK(strstr(buf, "\"ok\":true") != NULL);

    /* back to automatic title selection */
    CHECK(request((uint16_t)port, "POST", "/api/bindings/auto", "t0k",
                  NULL, buf, sizeof(buf)) > 0);
    CHECK(strstr(buf, "\"ok\":true") != NULL);

    /* invalid profile and id mismatch are rejected */
    CHECK(request((uint16_t)port, "PUT", "/api/bindings/web-test", "t0k",
                  "{\"schema\":1,\"id\":\"web-test\",\"name\":\"x\","
                  "\"keys\":[{\"key\":\"a\",\"button\":\"nope\"}]}", buf, sizeof(buf)) > 0);
    CHECK(strstr(buf, "HTTP/1.1 400") != NULL);

    CHECK(request((uint16_t)port, "PUT", "/api/bindings/other", "t0k",
                  prof, buf, sizeof(buf)) > 0);
    CHECK(strstr(buf, "HTTP/1.1 400") != NULL);

    CHECK(request((uint16_t)port, "DELETE", "/api/bindings/web-test", "t0k",
                  NULL, buf, sizeof(buf)) > 0);
    CHECK(strstr(buf, "\"ok\":true") != NULL);
    CHECK(request((uint16_t)port, "GET", "/api/bindings/web-test", "t0k", NULL, buf, sizeof(buf)) > 0);
    CHECK(strstr(buf, "HTTP/1.1 404") != NULL);

    /* a body sent in a second TCP segment must still arrive in full */
    const char *split_prof =
        "{\"schema\":1,\"id\":\"split-test\",\"name\":\"Split test\","
        "\"keys\":[{\"key\":\"space\",\"button\":\"cross\"}]}";
    CHECK(request_ex((uint16_t)port, "PUT", "/api/bindings/split-test", "t0k",
                     split_prof, 1, buf, sizeof(buf)) > 0);
    CHECK(strstr(buf, "HTTP/1.1 200") != NULL);
    CHECK(request((uint16_t)port, "DELETE", "/api/bindings/split-test", "t0k",
                  NULL, buf, sizeof(buf)) > 0);

    /* invalid ids are rejected before touching the filesystem */
    CHECK(request((uint16_t)port, "GET", "/api/bindings/Bad", "t0k", NULL, buf, sizeof(buf)) > 0);
    CHECK(strstr(buf, "HTTP/1.1 400") != NULL);

    /* oversized declared body → 413, not a truncated save */
    CHECK(request_raw((uint16_t)port,
                      "PUT /api/bindings/big HTTP/1.1\r\nX-Mkb-Token: t0k\r\n"
                      "Content-Length: 9000\r\n\r\n", buf, sizeof(buf)) > 0);
    CHECK(strstr(buf, "HTTP/1.1 413") != NULL);

    /* token check */
    /* the dashboard must load from a bare address; writes need the token */
    CHECK(request((uint16_t)port, "GET", "/", "", NULL, buf, sizeof(buf)) > 0);
    CHECK(strstr(buf, "HTTP/1.1 200") != NULL);
    CHECK(request((uint16_t)port, "GET", "/api/state", "", NULL, buf, sizeof(buf)) > 0);
    CHECK(strstr(buf, "HTTP/1.1 200") != NULL);
    CHECK(request((uint16_t)port, "PUT", "/api/config", "",
                  "{\"mouse.sensitivity\":2}", buf, sizeof(buf)) > 0);
    CHECK(strstr(buf, "HTTP/1.1 401") != NULL);

    http_server_stop();

    /* write-disabled server answers 403 */
    webui_ctx_t ro = { .config_path = CFG, .bindings_dir = BDIR, .allow_write = false };
    port = http_server_start("127.0.0.1", 0, "t0k", webui_handler, &ro);
    CHECK(port > 0);
    CHECK(request((uint16_t)port, "PUT", "/api/config", "t0k",
                  "{\"mouse.sensitivity\":2}", buf, sizeof(buf)) > 0);
    CHECK(strstr(buf, "HTTP/1.1 403") != NULL);
    CHECK(request((uint16_t)port, "PUT", "/api/bindings/ro", "t0k",
                  prof, buf, sizeof(buf)) > 0);
    CHECK(strstr(buf, "HTTP/1.1 403") != NULL);
    http_server_stop();

    unlink(CFG);
    rmdir(BDIR);
    printf("test_webui: OK\n");
    return 0;
}
