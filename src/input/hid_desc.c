/*
 * hid_desc.c — compact HID report-descriptor parser + report decoder
 *
 * License: GPL-3.0-or-later
 */
#include "hid_desc.h"

#include <string.h>

/* ---- item parsing ------------------------------------------------------- */

#define TAG_INPUT        0x8
#define TAG_OUTPUT       0x9
#define TAG_FEATURE      0xB
#define TAG_COLLECTION   0xA
#define TAG_END_COLL     0xC
#define TAG_USAGE_PAGE   0x0
#define TAG_LOGICAL_MIN  0x1
#define TAG_LOGICAL_MAX  0x2
#define TAG_REPORT_SIZE  0x7
#define TAG_REPORT_ID    0x8
#define TAG_REPORT_COUNT 0x9
#define TAG_USAGE        0x0
#define TAG_USAGE_MIN    0x1
#define TAG_USAGE_MAX    0x2

typedef struct {
    uint16_t usage_page;
    uint32_t report_size;
    uint32_t report_count;
    uint8_t  report_id;

    uint16_t usages[HID_MAX_USAGES];
    uint8_t  usage_count;
    uint16_t usage_min;
    uint16_t usage_max;
    bool     have_min, have_max;
} parse_state_t;

static void reset_local(parse_state_t *st)
{
    st->usage_count = 0;
    st->usage_min = st->usage_max = 0;
    st->have_min = st->have_max = false;
}

static uint32_t get_unsigned(const uint8_t *p, unsigned size)
{
    uint32_t v = 0;
    for (unsigned i = 0; i < size; i++) v |= (uint32_t)p[i] << (8 * i);
    return v;
}

static int32_t get_signed(const uint8_t *p, unsigned size)
{
    uint32_t v = get_unsigned(p, size);
    if (size == 0) return 0;
    unsigned bits = size * 8;
    if (bits < 32 && (v & (1u << (bits - 1))))
        v |= ~((1u << bits) - 1u);
    return (int32_t)v;
}

int hid_desc_parse(const uint8_t *desc, size_t len, hid_desc_t *out)
{
    if (!desc || !out || len == 0) return -1;

    memset(out, 0, sizeof(*out));

    parse_state_t st;
    memset(&st, 0, sizeof(st));

    size_t i = 0;
    while (i < len) {
        uint8_t prefix = desc[i++];
        if (prefix == 0xFE) { /* long item: skip */
            if (i + 2 > len) return -1;
            uint8_t size = desc[i];
            i += 2;
            if (i + size > len) return -1;
            i += size;
            continue;
        }

        unsigned bsize = prefix & 0x3;
        if (bsize == 3) bsize = 4;
        unsigned btype = (prefix >> 2) & 0x3;
        unsigned btag  = (prefix >> 4) & 0xF;

        if (i + bsize > len) return -1;
        const uint8_t *data = desc + i;
        i += bsize;

        if (btype == 1) { /* global */
            switch (btag) {
            case TAG_USAGE_PAGE:   st.usage_page = (uint16_t)get_unsigned(data, bsize); break;
            case TAG_REPORT_SIZE:  st.report_size = get_unsigned(data, bsize); break;
            case TAG_REPORT_COUNT: st.report_count = get_unsigned(data, bsize); break;
            case TAG_REPORT_ID:    st.report_id = (uint8_t)get_unsigned(data, bsize); break;
            case TAG_LOGICAL_MIN:  (void)get_signed(data, bsize); break;
            case TAG_LOGICAL_MAX:  (void)get_signed(data, bsize); break;
            default: break;
            }
            continue;
        }

        if (btype == 2) { /* local */
            switch (btag) {
            case TAG_USAGE:
                if (st.usage_count < HID_MAX_USAGES)
                    st.usages[st.usage_count++] = (uint16_t)get_unsigned(data, bsize);
                break;
            case TAG_USAGE_MIN:
                st.usage_min = (uint16_t)get_unsigned(data, bsize);
                st.have_min = true;
                break;
            case TAG_USAGE_MAX:
                st.usage_max = (uint16_t)get_unsigned(data, bsize);
                st.have_max = true;
                break;
            default: break;
            }
            continue;
        }

        if (btype != 0) continue; /* main items handled below */

        if (btag == TAG_COLLECTION || btag == TAG_END_COLL) {
            reset_local(&st);
            continue;
        }

        if (btag != TAG_INPUT && btag != TAG_FEATURE) {
            reset_local(&st);
            continue;
        }

        if (btag == TAG_FEATURE) { /* output/feature still consume bits? no: separate report */
            reset_local(&st);
            continue;
        }

        uint32_t flags = get_unsigned(data, bsize);
        if (out->count >= HID_MAX_FIELDS) return -1;

        hid_field_t *f = &out->fields[out->count++];
        memset(f, 0, sizeof(*f));
        f->report_id = st.report_id;
        f->usage_page = st.usage_page;
        f->bit_size = (uint8_t)(st.report_size > 32 ? 32 : st.report_size);
        f->count = (uint16_t)(st.report_count > 0xFFFF ? 0xFFFF : st.report_count);
        f->is_constant = (flags & 0x01) != 0;
        f->is_variable = (flags & 0x02) != 0;
        f->is_relative = (flags & 0x04) != 0;

        f->usage_min = st.have_min ? st.usage_min : (st.usage_count ? st.usages[0] : 0);
        f->usage_max = st.have_max ? st.usage_max : f->usage_min;
        f->usage_count = st.usage_count;
        for (unsigned u = 0; u < st.usage_count; u++) f->usages[u] = st.usages[u];

        unsigned rid = f->report_id;
        if (rid >= HID_MAX_REPORT_ID) rid = HID_MAX_REPORT_ID - 1;
        f->bit_offset = out->bits_used[rid];
        out->bits_used[rid] += (uint32_t)f->bit_size * f->count;

        reset_local(&st);
    }

    return out->count > 0 ? 0 : -1;
}

/* ---- bit reading -------------------------------------------------------- */

static uint32_t read_bits(const uint8_t *buf, size_t len, uint32_t bit_off, unsigned bits)
{
    uint32_t v = 0;
    for (unsigned i = 0; i < bits; i++) {
        uint32_t bit = bit_off + i;
        size_t byte = bit / 8;
        if (byte >= len) return v; /* silently truncate; caller validated length */
        if (buf[byte] & (1u << (bit % 8))) v |= (1u << i);
    }
    return v;
}

static int32_t sign_extend(uint32_t v, unsigned bits)
{
    if (bits == 0 || bits >= 32) return (int32_t)v;
    if (v & (1u << (bits - 1))) v |= ~((1u << bits) - 1u);
    return (int32_t)v;
}

/* ---- report decoding ---------------------------------------------------- */

int hid_desc_decode(const hid_desc_t *d, const uint8_t *report, size_t len,
                    hid_decoded_t *out)
{
    if (!d || !report || !out || len == 0) return -1;

    memset(out, 0, sizeof(*out));

    uint8_t report_id = 0;
    const uint8_t *payload = report;
    size_t payload_len = len;

    bool needs_id = false;
    for (int i = 0; i < d->count; i++)
        if (d->fields[i].report_id != 0) { needs_id = true; break; }

    if (needs_id) {
        report_id = report[0];
        payload = report + 1;
        payload_len = len - 1;
    }

    for (int i = 0; i < d->count; i++) {
        const hid_field_t *f = &d->fields[i];
        if (f->report_id != report_id) continue;
        if (f->is_constant) continue;

        if (f->usage_page == 0x07 && !f->is_variable) {
            /* keyboard array field */
            for (uint16_t k = 0; k < f->count && out->key_count < (int)(sizeof(out->keys)); k++) {
                uint32_t off = f->bit_offset + (uint32_t)k * f->bit_size;
                if ((off + f->bit_size) > payload_len * 8) break;
                uint32_t code = read_bits(payload, payload_len, off, f->bit_size);
                if (code == 0) continue;
                out->keys[out->key_count++] = (uint8_t)code;
                out->has_keys = true;
            }
            continue;
        }

        if (!f->is_variable) continue;

        for (uint16_t k = 0; k < f->count; k++) {
            uint32_t off = f->bit_offset + (uint32_t)k * f->bit_size;
            if ((off + f->bit_size) > payload_len * 8) break;

            uint16_t usage = f->usage_count > k ? f->usages[k] : (uint16_t)(f->usage_min + k);
            uint32_t raw = read_bits(payload, payload_len, off, f->bit_size);
            int32_t sval = f->is_relative ? sign_extend(raw, f->bit_size) : (int32_t)raw;

            if (f->usage_page == 0x09 && usage >= 1 && usage <= 8) {
                out->has_mouse = true;
                if (raw) out->buttons |= (uint8_t)(1u << (usage - 1));
                continue;
            }

            if (f->usage_page == 0x01) {
                switch (usage) {
                case 0x30:
                    out->dx = (int16_t)(sval > 32767 ? 32767 : (sval < -32768 ? -32768 : sval));
                    out->has_mouse = true;
                    break;
                case 0x31:
                    out->dy = (int16_t)(sval > 32767 ? 32767 : (sval < -32768 ? -32768 : sval));
                    out->has_mouse = true;
                    break;
                case 0x38:
                    out->wheel = (int8_t)(sval > 127 ? 127 : (sval < -128 ? -128 : sval));
                    out->has_mouse = true;
                    break;
                default: break;
                }
            }
        }
    }

    return 0;
}
