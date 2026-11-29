/*
 * test_webui.c — routes and JSON shape against a live local server
 * License: GPL-3.0-or-later
 */
#include <arpa/inet.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#include "app/state.h"
#include "net/http.h"
#include "net/webui.h"

#define CHECK(cond) do { \
    if (!(cond)) { fprintf(stderr, "FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); return 1; } \
} while (0)

static int get(uint16_t port, const char *path, const char *token, char *out, size_t cap)
{
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) return -1;

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);
    inet_pton(AF_INET, "127.0.0.1", &addr.sin_addr);
    if (connect(fd, (struct sockaddr *)&addr, sizeof(addr)) != 0) { close(fd); return -1; }

    char req[256];
    int n = snprintf(req, sizeof(req),
                     "GET %s HTTP/1.1\r\nX-Mkb-Token: %s\r\n\r\n", path, token ? token : "");
    if (write(fd, req, (size_t)n) < 0) { close(fd); return -1; }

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

    int port = http_server_start("127.0.0.1", 0, "t0k", webui_handler, NULL);
    CHECK(port > 0);

    char buf[4096];

    CHECK(get((uint16_t)port, "/", "t0k", buf, sizeof(buf)) > 0);
    CHECK(strstr(buf, "HTTP/1.1 200") != NULL);
    CHECK(strstr(buf, "mkb-global") != NULL);

    CHECK(get((uint16_t)port, "/api/version", "t0k", buf, sizeof(buf)) > 0);
    CHECK(strstr(buf, "\"version\":\"") != NULL);

    CHECK(get((uint16_t)port, "/api/state", "t0k", buf, sizeof(buf)) > 0);
    CHECK(strstr(buf, "\"mode\":\"on_foot\"") != NULL);
    CHECK(strstr(buf, "\"buttons\":16384") != NULL);
    CHECK(strstr(buf, "\"lx\":100") != NULL);
    CHECK(strstr(buf, "\"rx\":160") != NULL);
    CHECK(strstr(buf, "\"keyboard\":true") != NULL);
    CHECK(strstr(buf, "\"frames\":600") != NULL);

    CHECK(get((uint16_t)port, "/api/state", "wrong", buf, sizeof(buf)) > 0);
    CHECK(strstr(buf, "HTTP/1.1 401") != NULL);

    CHECK(get((uint16_t)port, "/nope", "t0k", buf, sizeof(buf)) > 0);
    CHECK(strstr(buf, "HTTP/1.1 404") != NULL);

    http_server_stop();
    printf("test_webui: OK\n");
    return 0;
}
