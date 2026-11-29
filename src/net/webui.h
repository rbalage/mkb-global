/*
 * webui.h — routes for the local configuration UI
 * License: GPL-3.0-or-later
 */
#ifndef MKB_WEBUI_H
#define MKB_WEBUI_H

#include "net/http.h"

/* HTTP handler for the UI and JSON API. Pass to http_server_start(). */
void webui_handler(const http_request_t *req, http_response_t *res, void *ctx);

#endif /* MKB_WEBUI_H */
