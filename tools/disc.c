#include "tod2.h"
#include <stdarg.h>

// SLPS-25172, Japan/Asia.
enum {
    FPB_INDEX = 0xDD320,  // ELF file offset of EE 0x1DC320
    MEMBER_COUNT = 9203
};

static FILE *iso;
static DiscFiles files;
static const uint8_t *elf;
static uint8_t member[OVERLAY_LIMIT];

void fail(const char *format, ...) {
    va_list args;
    va_start(args, format);
    vfprintf(stderr, format, args);
    va_end(args);
    fputc('\n', stderr);
    exit(EXIT_FAILURE);
}

static void read_at(uint64_t offset, uint8_t *dst, size_t size) {
    // FTLC uses an eight-byte long on x64 Windows. Some members start past 2 GiB.
    static_assert(sizeof(long) >= 8, "This build needs 64-bit file offsets");
    if (fseek(iso, (long)offset, SEEK_SET) || fread(dst, 1, size, iso) != size)
        fail("Cannot read ISO at 0x%lX (%zu bytes)", (unsigned long)offset, size);
}

FILE *disc_stream(DiscFiles *layout) { *layout=files; return iso; }

uint64_t member_offset(unsigned index) {
    if (index >= MEMBER_COUNT) fail("Invalid FILE.FPB index %X", index);
    return (uint64_t)files.archive.sector * 2048 + (u32(elf+FPB_INDEX+4*index) & ~63u);
}

size_t read_member(unsigned index, uint8_t *out) {
    if (index >= MEMBER_COUNT) fail("Invalid FILE.FPB index %X", index);
    const uint8_t *entry = elf + FPB_INDEX + 4 * index;
    uint32_t loc = u32(entry), next = u32(entry + 4);
    // Low six bits give the padding up to the next 64-byte boundary.
    uint32_t start = loc & ~63u, end = next & ~63u;
    if (end <= start + (loc & 63) || end - start > OVERLAY_LIMIT)
        fail("Unexpected length for FILE.FPB member %X", index);
    size_t size = end - start - (loc & 63);
    if (end > files.archive.length) fail("Member %X exceeds FILE.FPB bounds", index);
    read_at(member_offset(index), out, size);
    return size;
}

static uint8_t take(const uint8_t **src, const uint8_t *end) {
    if (*src == end) fail("Truncated type-3 overlay");
    return *(*src)++;
}

// Type-3 decompressor, as at EE 0x10A368. The dictionary is preloaded with
// alternating byte patterns. Reference length code 15 denotes a repeated byte.
size_t unpack_type3(const uint8_t *data, size_t len, uint8_t *out, size_t cap) {
    if (len < 9 || data[0] != 3 || u32(data + 1) > len - 9)
        fail("Invalid compressed overlay header");
    size_t size = u32(data + 5);
    if (!size || size > cap) fail("Unexpected overlay size %zu", size);
    const uint8_t *src = data + 9, *end = src + u32(data + 1);
    uint8_t window[4096] = {0};
    for (int i = 0; i < 256; i++) {
        for (int j = 0; j < 4; j++) {
            window[8*i + 2*j] = (uint8_t)i;
            window[2048 + 7*i + 2*j] = (uint8_t)i;
            if (j < 3) window[2048 + 7*i + 2*j + 1] = 255;
        }
    }
    size_t produced = 0;
    unsigned pos = 0xFEF;
    for (unsigned flags = 0; produced < size; flags >>= 1) {
        if (flags < 2) flags = 0x100 | take(&src, end);
        uint8_t value = take(&src, end);
        unsigned count = 1;
        int ref = -1;
        if (!(flags & 1)) {
            int hi = take(&src, end);
            if ((hi & 15) != 15) {
                ref = value | ((hi & 0xF0) << 4);
                count = (hi & 15) + 3;
            } else if (hi == 15) {
                count = value + 19;
                value = take(&src, end);
            } else {
                count = (hi >> 4) + 3;
            }
        }
        if (count > size - produced) fail("Token exceeds declared overlay size");
        for (unsigned n = 0; n < count; n++) {
            // Overlapping references read bytes written by this same token.
            if (ref >= 0) value = window[(ref + n) & 4095];
            out[produced++] = window[pos] = value;
            pos = (pos + 1) & 4095;
        }
    }
    if (src != end) fail("Trailing compressed overlay data");
    return produced;
}

// The game loads pack 0x11 at 0x101B5C and selects scene 0 at 0x1012B0.
size_t read_scene(unsigned index, uint8_t *out, size_t capacity) {
    size_t len = read_member(0x11, member);
    if (index >= 3 || len < 16 || u32(member) != 3) fail("Invalid scene directory");
    size_t start = u32(member + 4 + 4*index);
    size_t end = index == 2 ? len : u32(member + 8 + 4*index);
    if (start < 16 || end > len || end <= start) fail("Invalid scene bounds");
    return unpack_type3(member + start, end - start, out, capacity);
}

void read_disc(const char *path, Overlays *images) {
    iso = open_image(path, "SLPS_251.72", 0xA86BA5E4u, images->elf, ELF_SIZE, &files);
    elf=images->elf;
    if (files.exe.length != ELF_SIZE) fail("Unexpected SLPS_251.72 size");
    if (read_member(0x1AA0, member) != SHOP_SIZE) fail("Unexpected Grade Shop size");
    memcpy(images->shop, member, SHOP_SIZE);
    if (read_scene(0, images->battle, BATTLE_SIZE) != BATTLE_SIZE)
        fail("Unexpected battle overlay size");
    if (read_scene(2, images->world, WORLD_SIZE) != WORLD_SIZE)
        fail("Unexpected world overlay size");
}

void close_disc(void) {
    fclose(iso);
    iso = NULL;
}
