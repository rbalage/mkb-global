/*
 * hid_desc.h — HID report-descriptor parser and report decoder
 *
 * Handles the common cases we need in practice:
 *   - boot-style keyboards (array field, usage page 0x07)
 *   - mice (variable fields, buttons on page 0x09, X/Y/wheel on page 0x01)
 *   - composite devices with report IDs
 *
 * Not a full HID stack: vendor pages, feature/output reports and nested
 * collections are parsed only far enough to keep offsets correct.
 *
 * License: GPL-3.0-or-later
 */
#ifndef MKB_HID_DESC_H
#define MKB_HID_DESC_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define HID_MAX_FIELDS   64
#define HID_MAX_USAGES    8
#define HID_MAX_REPORT_ID 32

typedef struct {
    uint8_t  report_id;      /* 0 = no report id */
    uint32_t bit_offset;     /* within the report payload (after the id byte) */
    uint8_t  bit_size;       /* per element, 1..32 */
    uint16_t count;          /* number of elements */
    uint16_t usage_page;
    uint16_t usage_min;
    uint16_t usage_max;
    uint16_t usages[HID_MAX_USAGES];
    uint8_t  usage_count;
    bool     is_constant;
    bool     is_variable;
    bool     is_relative;
} hid_field_t;

typedef struct {
    hid_field_t fields[HID_MAX_FIELDS];
    int         count;
    uint32_t    bits_used[HID_MAX_REPORT_ID]; /* per report id, for sanity checks */
} hid_desc_t;

typedef struct {
    bool     has_keys;
    uint8_t  keys[8];
    int      key_count;
    bool     has_mouse;
    int16_t  dx, dy;   /* 16-bit relative fields are common at high speed */
    int8_t   wheel;
    uint8_t  buttons; /* bit0 left, bit1 right, bit2 middle, … */
} hid_decoded_t;

/* Parses a report descriptor. Returns 0 on success, -1 on malformed input. */
int hid_desc_parse(const uint8_t *desc, size_t len, hid_desc_t *out);

/* Decodes one input report with the parsed descriptor. Returns 0 on success,
 * -1 if the report cannot be mapped (wrong length / unknown report id). */
int hid_desc_decode(const hid_desc_t *d, const uint8_t *report, size_t len,
                    hid_decoded_t *out);

#endif /* MKB_HID_DESC_H */
