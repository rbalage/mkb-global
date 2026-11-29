/*
 * webui.h — routes for the local configuration UI
 * License: GPL-3.0-or-later
 */
#ifndef MKB_WEBUI_H
#define MKB_WEBUI_H

#include <stdatomic.h>
#include <stdbool.h>

#include "net/http.h"

typedef struct {
    const char *config_path;  /* INI file to read and write */
    const char *bindings_dir; /* directory of <id>.json profiles */
    _Atomic bool allow_write; /* false → PUT/POST/DELETE endpoints answer 403 */
} webui_ctx_t;

/* HTTP handler for the UI and JSON API. Pass to http_server_start(). */
void webui_handler(const http_request_t *req, http_response_t *res, void *ctx);

#endif /* MKB_WEBUI_H */
