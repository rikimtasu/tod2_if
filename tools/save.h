#pragma once
#include "tod2.h"

// Retail SLPS-25172 normal slot, format version 9. File offsets, never EE pointers.
enum {
    SAVE_BYTES = 0x7480,
    PREVIEW = 0x80,
    PREVIEW_CRC = 0x37C,
    FILE_CRC = 0x747C,
    PARTY = 0x1620,
    BODY = 0x480,
    ACTOR_SIZE = 0x234,
    PREVIEW_ACTOR_SIZE = 0x50,
    GALD = 0x230C,
    LENS = 0x2310,
    BATTLES = 0x2320,
    CLEARS = 0x2355,
    FLAGS = 0x2356,
    GRADE = 0x2FE8,
    MAX_GRADE = 9999900,
    MEMBERS = 6
};

typedef struct {
    uint8_t bytes[SAVE_BYTES];
} Save;
typedef struct {
    unsigned grade, clears, gald, lens;
    uint8_t party[MEMBERS];
} Values;

static inline bool clear_save(const Save *s) { return (s->bytes[FLAGS] & 8) != 0; }
static inline const uint8_t *actor(const Save *s, unsigned i) {
    return s->bytes + BODY + i * ACTOR_SIZE;
}

extern const char *const character[MEMBERS + 1];
const char *read_save(const char *path, Save *s);
const char *check_save(const Save *s);
const char *export_save(const char *path, const Save *s);
Values save_values(const Save *s);
const char *edit_save(const Save *src, const Values *v, Save *out);
const char *set_value(Values *v, const char *field, const char *text);
void format_party(char *buf, size_t size, const uint8_t *ids, bool names);
int save_gui(const char *path, bool self_test);
