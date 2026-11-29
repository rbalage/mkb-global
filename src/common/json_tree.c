/*
 * json_tree.c — bounded JSON parser (see json_tree.h)
 * License: GPL-3.0-or-later
 */
#include "json_tree.h"

#include <stdlib.h>
#include <string.h>

typedef struct {
    jt_doc_t   *doc;
    const char *p;
    const char *end;
} parser_t;

static void set_err(parser_t *ps, const char *msg)
{
    if (!ps->doc->error) ps->doc->error = msg;
}

static void skip_ws(parser_t *ps)
{
    while (ps->p < ps->end) {
        char c = *ps->p;
        if (c == ' ' || c == '\t' || c == '\n' || c == '\r') ps->p++;
        else break;
    }
}

static int node_new(parser_t *ps, jt_type_t type)
{
    jt_doc_t *d = ps->doc;
    if (d->count >= JT_MAX_NODES) { set_err(ps, "too many JSON nodes"); return -1; }
    int i = d->count++;
    memset(&d->node[i], 0, sizeof(d->node[i]));
    d->node[i].type = type;
    d->node[i].first = -1;
    d->node[i].next = -1;
    return i;
}

static int hex4(parser_t *ps, unsigned *out)
{
    unsigned v = 0;
    for (int i = 0; i < 4; i++) {
        if (ps->p >= ps->end) { set_err(ps, "truncated \\u escape"); return -1; }
        char c = *ps->p++;
        v <<= 4;
        if (c >= '0' && c <= '9') v |= (unsigned)(c - '0');
        else if (c >= 'a' && c <= 'f') v |= (unsigned)(c - 'a' + 10);
        else if (c >= 'A' && c <= 'F') v |= (unsigned)(c - 'A' + 10);
        else { set_err(ps, "bad \\u escape"); return -1; }
    }
    *out = v;
    return 0;
}

/* Decodes a quoted string straight into the document pool. */
static const char *parse_string(parser_t *ps)
{
    if (ps->p >= ps->end || *ps->p != '"') { set_err(ps, "expected string"); return NULL; }
    ps->p++;

    jt_doc_t *d = ps->doc;
    size_t start = d->used;
    char *out = d->pool + start;
    size_t o = 0;
    size_t cap = sizeof(d->pool) - start;

    while (ps->p < ps->end && *ps->p != '"') {
        unsigned char c = (unsigned char)*ps->p++;
        if (c < 0x20) { set_err(ps, "control character in string"); return NULL; }

        if (c == '\\') {
            if (ps->p >= ps->end) { set_err(ps, "truncated escape"); return NULL; }
            char e = *ps->p++;
            switch (e) {
            case '"':  c = '"';  break;
            case '\\': c = '\\'; break;
            case '/':  c = '/';  break;
            case 'b':  c = '\b'; break;
            case 'f':  c = '\f'; break;
            case 'n':  c = '\n'; break;
            case 'r':  c = '\r'; break;
            case 't':  c = '\t'; break;
            case 'u': {
                unsigned cp = 0;
                if (hex4(ps, &cp) != 0) return NULL;
                if (cp >= 0xD800 && cp <= 0xDFFF) cp = '?';   /* no surrogate pairs */
                if (cp < 0x80) {
                    c = (unsigned char)cp;
                } else if (cp < 0x800) {
                    if (o + 2 >= cap) { set_err(ps, "string too long"); return NULL; }
                    out[o++] = (char)(0xC0 | (cp >> 6));
                    out[o++] = (char)(0x80 | (cp & 0x3F));
                    continue;
                } else {
                    if (o + 3 >= cap) { set_err(ps, "string too long"); return NULL; }
                    out[o++] = (char)(0xE0 | (cp >> 12));
                    out[o++] = (char)(0x80 | ((cp >> 6) & 0x3F));
                    out[o++] = (char)(0x80 | (cp & 0x3F));
                    continue;
                }
                break;
            }
            default:
                set_err(ps, "bad escape");
                return NULL;
            }
        }

        if (o + 1 >= cap) { set_err(ps, "string too long"); return NULL; }
        out[o++] = (char)c;
    }

    if (ps->p >= ps->end || *ps->p != '"') { set_err(ps, "unterminated string"); return NULL; }
    ps->p++;
    out[o] = '\0';
    d->used += o + 1;
    return out;
}

static int parse_value(parser_t *ps, int depth);

static int parse_number(parser_t *ps, int idx)
{
    char *end = NULL;
    const char *s = ps->p;
    double v = strtod(s, &end);
    if (end == s) { set_err(ps, "bad number"); return -1; }
    /* strtod may accept hex/inf/nan; JSON allows only -0-9 . e E */
    for (const char *q = s; q < end; q++) {
        char c = *q;
        if (!(c == '-' || c == '+' || c == '.' || c == 'e' || c == 'E' ||
              (c >= '0' && c <= '9'))) {
            set_err(ps, "bad number");
            return -1;
        }
    }
    ps->doc->node[idx].num = v;
    ps->p = end;
    return 0;
}

static int parse_object(parser_t *ps, int idx, int depth)
{
    ps->p++;  /* { */
    skip_ws(ps);
    if (ps->p < ps->end && *ps->p == '}') { ps->p++; return 0; }

    int last = -1;
    for (;;) {
        skip_ws(ps);
        const char *key = parse_string(ps);
        if (!key) return -1;
        skip_ws(ps);
        if (ps->p >= ps->end || *ps->p != ':') { set_err(ps, "expected ':'"); return -1; }
        ps->p++;
        skip_ws(ps);

        int child = parse_value(ps, depth + 1);
        if (child < 0) return -1;
        ps->doc->node[child].key = key;

        if (last < 0) ps->doc->node[idx].first = child;
        else ps->doc->node[last].next = child;
        last = child;

        skip_ws(ps);
        if (ps->p < ps->end && *ps->p == ',') { ps->p++; continue; }
        if (ps->p < ps->end && *ps->p == '}') { ps->p++; return 0; }
        set_err(ps, "expected ',' or '}'");
        return -1;
    }
}

static int parse_array(parser_t *ps, int idx, int depth)
{
    ps->p++;  /* [ */
    skip_ws(ps);
    if (ps->p < ps->end && *ps->p == ']') { ps->p++; return 0; }

    int last = -1;
    for (;;) {
        skip_ws(ps);
        int child = parse_value(ps, depth + 1);
        if (child < 0) return -1;

        if (last < 0) ps->doc->node[idx].first = child;
        else ps->doc->node[last].next = child;
        last = child;

        skip_ws(ps);
        if (ps->p < ps->end && *ps->p == ',') { ps->p++; continue; }
        if (ps->p < ps->end && *ps->p == ']') { ps->p++; return 0; }
        set_err(ps, "expected ',' or ']'");
        return -1;
    }
}

static int parse_value(parser_t *ps, int depth)
{
    if (depth > JT_MAX_DEPTH) { set_err(ps, "nesting too deep"); return -1; }
    if (ps->p >= ps->end) { set_err(ps, "unexpected end of input"); return -1; }

    char c = *ps->p;
    if (c == '{') {
        int idx = node_new(ps, JT_OBJ);
        if (idx < 0) return -1;
        if (parse_object(ps, idx, depth) != 0) return -1;
        return idx;
    }
    if (c == '[') {
        int idx = node_new(ps, JT_ARR);
        if (idx < 0) return -1;
        if (parse_array(ps, idx, depth) != 0) return -1;
        return idx;
    }
    if (c == '"') {
        const char *s = parse_string(ps);
        if (!s) return -1;
        int idx = node_new(ps, JT_STR);
        if (idx < 0) return -1;
        ps->doc->node[idx].str = s;
        return idx;
    }
    if (c == 't' && ps->end - ps->p >= 4 && !memcmp(ps->p, "true", 4)) {
        ps->p += 4;
        int idx = node_new(ps, JT_BOOL);
        if (idx < 0) return -1;
        ps->doc->node[idx].boolean = true;
        return idx;
    }
    if (c == 'f' && ps->end - ps->p >= 5 && !memcmp(ps->p, "false", 5)) {
        ps->p += 5;
        int idx = node_new(ps, JT_BOOL);
        if (idx < 0) return -1;
        ps->doc->node[idx].boolean = false;
        return idx;
    }
    if (c == 'n' && ps->end - ps->p >= 4 && !memcmp(ps->p, "null", 4)) {
        ps->p += 4;
        return node_new(ps, JT_NULL);
    }

    int idx = node_new(ps, JT_NUM);
    if (idx < 0) return -1;
    if (parse_number(ps, idx) != 0) return -1;
    return idx;
}

int jt_parse(jt_doc_t *doc, const char *text)
{
    if (!doc || !text) return -1;
    doc->count = 0;
    doc->used = 0;
    doc->root = -1;
    doc->error = NULL;

    parser_t ps = { doc, text, text + strlen(text) };
    skip_ws(&ps);
    if (ps.p >= ps.end) { doc->error = "empty input"; return -1; }

    int root = parse_value(&ps, 0);
    if (root < 0) return -1;
    skip_ws(&ps);
    if (ps.p != ps.end) {
        doc->error = "trailing characters";
        return -1;
    }
    doc->root = root;
    return 0;
}

int jt_get(const jt_doc_t *doc, int obj, const char *key)
{
    if (!doc || obj < 0 || obj >= doc->count || !key) return -1;
    if (doc->node[obj].type != JT_OBJ) return -1;
    int found = -1;
    for (int i = doc->node[obj].first; i >= 0; i = doc->node[i].next) {
        const char *k = doc->node[i].key;
        if (k && !strcmp(k, key)) found = i;   /* last duplicate wins */
    }
    return found;
}

size_t jt_len(const jt_doc_t *doc, int arr)
{
    if (!doc || arr < 0 || arr >= doc->count) return 0;
    if (doc->node[arr].type != JT_ARR && doc->node[arr].type != JT_OBJ) return 0;
    size_t n = 0;
    for (int i = doc->node[arr].first; i >= 0; i = doc->node[i].next) n++;
    return n;
}

int jt_at(const jt_doc_t *doc, int arr, size_t index)
{
    if (!doc || arr < 0 || arr >= doc->count) return -1;
    int i = doc->node[arr].first;
    while (i >= 0 && index > 0) { i = doc->node[i].next; index--; }
    return (index == 0) ? i : -1;
}

jt_type_t jt_type(const jt_doc_t *doc, int node)
{
    if (!doc || node < 0 || node >= doc->count) return JT_NULL;
    return doc->node[node].type;
}

const char *jt_str(const jt_doc_t *doc, int node)
{
    if (!doc || node < 0 || node >= doc->count) return NULL;
    if (doc->node[node].type != JT_STR) return NULL;
    return doc->node[node].str;
}

double jt_num(const jt_doc_t *doc, int node)
{
    if (!doc || node < 0 || node >= doc->count) return 0.0;
    return doc->node[node].num;
}

bool jt_bool(const jt_doc_t *doc, int node)
{
    if (!doc || node < 0 || node >= doc->count) return false;
    return doc->node[node].boolean;
}

const char *jt_key(const jt_doc_t *doc, int node)
{
    if (!doc || node < 0 || node >= doc->count) return NULL;
    return doc->node[node].key;
}
