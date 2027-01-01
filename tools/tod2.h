#pragma once

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define DEFAULT_INPUT "PS2"
#define DEFAULT_OUTPUT "cheats"
#define PATCH_NAME "SLPS-25172_A86BA5E4.pnach"
#define FIELD_OUTPUT "developer"
#define FIELD_PATCH_NAME "SLPS-25172_A86BA5E4-FieldDebug.pnach"
#define COUNT(a) (sizeof(a) / sizeof((a)[0]))

enum {
    SHOP = 0x29BB00, SHOP_SIZE = 0x1B08,
    BATTLE = 0x2AEA80, BATTLE_SIZE = 0x5368C,
    WORLD = 0x2AEA80, WORLD_SIZE = 0x43B80,
    FIELD = 0x2AEA80, FIELD_SIZE = 0x3A850,
    OVERLAY_LIMIT = 0x80000, ELF_BASE = 0xFF000, ELF_SIZE = 1275360,
    PATCH_LIMIT = 131072
};

typedef struct {
    uint8_t shop[SHOP_SIZE];
    uint8_t battle[BATTLE_SIZE];
    uint8_t world[WORLD_SIZE];
    uint8_t elf[ELF_SIZE];
} Overlays;

typedef struct { unsigned sector, length; } DiscFile;
typedef struct { DiscFile exe, archive, table; } DiscFiles;

static inline uint16_t u16(const uint8_t *p) {
    return (uint16_t)(p[0] | p[1] << 8);
}

static inline uint32_t u32(const uint8_t *p) {
    return u16(p) | (uint32_t)u16(p + 2) << 16;
}

// Input is opened read-only. These functions exit on a mismatched revision or
// malformed member, before the builder opens its output file.
void fail(const char *format, ...);
char *join_path(const char *dir, const char *name);
FILE *open_image(const char *input, const char *boot, uint32_t crc, uint8_t *elf,
                 size_t capacity, DiscFiles *files);
void read_disc(const char *path, Overlays *images);
size_t read_member(unsigned index, uint8_t *out);
size_t read_scene(unsigned index, uint8_t *out, size_t capacity);
size_t unpack_type3(const uint8_t *data, size_t len, uint8_t *out, size_t cap);
void close_disc(void);
uint64_t member_offset(unsigned index);
FILE *disc_stream(DiscFiles *layout);
size_t build_patch(const Overlays *images, char *text, size_t capacity);
typedef enum { BALANCED_DISC, PSP_QOL_DISC, PLUS_DISC } Preset;
void patched_image(const Overlays *images, Overlays *out, Preset preset);
size_t build_field_patch(const uint8_t *field, char *text, size_t capacity);
