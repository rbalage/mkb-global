/*
 * json_tree.h — small bounded JSON parser (objects, arrays, primitives)
 *
 * The flat parser in net/json.h is deliberately single-level for the config
 * API. Binding profiles are nested, so this one builds a small tree in a
 * fixed-size arena: no malloc, no recursion limits beyond JT_MAX_DEPTH, and
 * deterministic failure on malformed input.
 *
 * License: GPL-3.0-or-later
 */
#ifndef MKB_JSON_TREE_H
#define MKB_JSON_TREE_H

#include <stdbool.h>
#include <stddef.h>

#define JT_MAX_NODES 512
#define JT_MAX_STR   8192
#define JT_MAX_DEPTH 8

typedef enum { JT_NULL, JT_BOOL, JT_NUM, JT_STR, JT_ARR, JT_OBJ } jt_type_t;

typedef struct {
    jt_type_t   type;
    bool        boolean;
    double      num;
    const char *str;    /* JT_STR, or the member key when inside an object */
    const char *key;    /* member key (JT_OBJ children only) */
    int         first;  /* first child index, -1 = none */
    int         next;   /* next sibling index, -1 = none */
} jt_node_t;

typedef struct {
    jt_node_t node[JT_MAX_NODES];
    int       count;
    char      pool[JT_MAX_STR];
    size_t    used;
    int       root;
    const char *error;
} jt_doc_t;

/* Returns 0 on success, -1 on error (doc->error explains). */
int jt_parse(jt_doc_t *doc, const char *text);

/* Object member lookup; returns the node index or -1. Last duplicate wins. */
int  jt_get(const jt_doc_t *doc, int obj, const char *key);

/* Array helpers. */
size_t jt_len(const jt_doc_t *doc, int arr);
int    jt_at(const jt_doc_t *doc, int arr, size_t index);

jt_type_t   jt_type(const jt_doc_t *doc, int node);
const char *jt_str(const jt_doc_t *doc, int node);
double      jt_num(const jt_doc_t *doc, int node);
bool        jt_bool(const jt_doc_t *doc, int node);
const char *jt_key(const jt_doc_t *doc, int node);

#endif /* MKB_JSON_TREE_H */
