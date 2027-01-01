#pragma once
#include "ee_test.h"

#define CHECK(expr) do { if (!(expr)) fail("Line %d: %s", __LINE__, #expr); } while (0)

typedef struct { unsigned code, data; } Command;
typedef struct { Command cmd[256]; unsigned count; } TestGroup;

static void load_groups(const char *dir, const char *file, const char *expected, size_t len,
                        TestGroup *groups, int count) {
    static char text[PATCH_LIMIT];
    char *path = join_path(dir, file);
    FILE *f = fopen(path, "rb");
    if (!f) fail("Run tod2 first to build %s", path);
    free(path);
    CHECK(len < sizeof text && fread(text, 1, sizeof text, f) == len && !ferror(f));
    fclose(f);
    CHECK(!memcmp(text, expected, len));
    text[len] = 0;
    int g = -1;
    for (char *line = strtok(text, "\r\n"); line; line = strtok(NULL, "\r\n")) {
        if (*line == '[') {
            CHECK(++g < count);
            groups[g].count = 0;
        } else if (!strncmp(line, "patch=", 6)) {
            CHECK(g >= 0 && groups[g].count < 256);
            Command *c = &groups[g].cmd[groups[g].count++];
            CHECK(sscanf(line, "patch=1,EE,%8x,extended,%8x", &c->code, &c->data) == 2);
        }
    }
    CHECK(g == count-1);
}

// PCSX2 extended commands emitted by the builder: E0 equality/skip, 1 and 2.
static unsigned apply_group(const TestGroup *group, unsigned base, unsigned size, unsigned width) {
    unsigned writes = 0, i = 0;
    CHECK(base+size <= sizeof ram);
    while (i < group->count) {
        Command c = group->cmd[i++];
        if ((c.code >> 24) == 0xE0) {
            CHECK(c.data >= base && c.data <= base+size-2);
            if (u16(ram+c.data) != (uint16_t)c.code) i += (c.code >> 16) & 255;
        } else {
            unsigned addr = c.code & 0x0FFFFFFF;
            CHECK(addr >= base && addr <= base+size-width && addr % width == 0);
            CHECK(c.code >> 28 == width/2);
            if (width == 2) write16(addr, c.data);
            else write32(addr, c.data);
            writes++;
        }
    }
    CHECK(i == group->count);
    return writes;
}
