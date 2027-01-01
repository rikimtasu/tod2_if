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
    MEMBERS = 6,
    ACTIVE = 4,
    HP_OFFSET = 0x3E,
    MAX_HP_OFFSET = 0x42,
    GAUGE_OFFSET = 0x8C,
    TP_OFFSET = 0x220,
    ARTE_OFFSET = 0xD6,
    ARTES = 21,
    EQUIPMENT = 7,
    EQUIP_OFFSET = 0x1A8,
    MAX_USES = 9998,
    STAT_COUNT = 13, ENCHANTS = 26, CONSUMABLES = 37, BAG_SLOTS = 512,
    INVENTORY = BODY + 0x11AC, BAG = BODY + 0x122C,
    DIFFICULTY = 0x381, ITEM_LIMIT = 0x38A
};

typedef struct {
    uint8_t bytes[SAVE_BYTES];
} Save;
typedef struct {
    float tp;
    uint32_t exp;
    uint16_t hp, gauge;
    uint16_t uses[ARTES];
    uint16_t level, base[STAT_COUNT];
    uint8_t title, learned[ARTES], enchants[ENCHANTS], assigned[ARTES][4];
    bool restore_growth;
    uint8_t gear[EQUIPMENT][6];
} Combat;
typedef struct {
    unsigned grade, clears, gald, lens;
    uint8_t party[MEMBERS];
    Combat members[MEMBERS];
    uint8_t difficulty, inventory[CONSUMABLES+1];
    uint8_t bag[BAG_SLOTS][6];
} Values;

extern const char *const stat_names[STAT_COUNT];
unsigned required_exp(unsigned level);
unsigned base_limit(unsigned stat);
const char *advanced_edit(const Save *src, Values *v, const char *field, const char *text);
const char *write_advanced(const Save *src, const Values *v, Save *out);
void read_advanced(const Save *s, Values *v);
void update_preview(Save *out, unsigned i);
bool has_catalog(void);

static inline bool clear_save(const Save *s) { return (s->bytes[FLAGS] & 8) != 0; }
static inline const uint8_t *actor(const Save *s, unsigned i) {
    return s->bytes + BODY + i * ACTOR_SIZE;
}
static inline const uint8_t *arte_record(const Save *s, unsigned i, unsigned slot) {
    return actor(s, i) + ARTE_OFFSET + slot * 10;
}
static inline const uint8_t *equipped_item(const Save *s, unsigned i, unsigned slot) {
    return actor(s, i) + EQUIP_OFFSET + slot * 6;
}

extern const char *const character[MEMBERS + 1];
const char *read_save(const char *path, Save *s);
const char *check_save(const Save *s);
const char *export_save(const char *path, const Save *s);
Values save_values(const Save *s);
const char *edit_save(const Save *src, const Values *v, Save *out);
const char *set_value(Values *v, const char *field, const char *text);
const char *set_combat(const Save *s, Values *v, const char *field, const char *text);
const char *apply_preset(const Save *s, Values *v, const char *name);
const char *technique_name(unsigned id);
bool recruited(const Save *s, unsigned i);
void stat_summary(const Save *s, unsigned i, char *buf, size_t size);
void gear_summary(const Save *s, unsigned i, unsigned slot, char *buf, size_t size);
void format_party(char *buf, size_t size, const uint8_t *ids, bool names);
int save_gui(const char *path, bool self_test);
