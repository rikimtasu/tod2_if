// Locate a supported revision by its ISO9660 directory and PCSX2 ELF CRC.
#include "tod2.h"
#include <dirent.h>
#include <strings.h>
#include <sys/stat.h>

char *join_path(const char *dir, const char *name) {
    size_t len = strlen(dir);
    if (!len) fail("Expected a nonempty directory");
    char *path = malloc(len + strlen(name) + 2);
    if (!path) fail("Cannot allocate path");
    memcpy(path, dir, len);
    if (dir[len-1] != '/' && dir[len-1] != '\\') path[len++] = '/';
    strcpy(path+len, name);
    return path;
}

static bool read_sector(FILE *f, unsigned sector, void *dest, size_t size) {
    static_assert(sizeof(long) >= 8, "Use FTLC with 64-bit file offsets");
    return !fseek(f, 2048L * sector, SEEK_SET) && fread(dest, 1, size, f) == size;
}

// Each supported image has a single-sector root. Skip unrelated images when
// scanning a directory, including translated discs with a different ELF CRC.
static bool matches(FILE *f, const char *boot, uint32_t expected, uint8_t *elf,
                    size_t capacity, DiscFiles *files) {
    uint8_t root[2048];
    if (!read_sector(f, 16, root, sizeof root) || memcmp(root+1, "CD001", 5) ||
        u32(root+166) > sizeof root) return false;
    if (!read_sector(f, u32(root+158), root, sizeof root)) return false;
    DiscFiles result = {0};
    for (size_t pos = 0; pos < sizeof root && root[pos]; pos += root[pos]) {
        const uint8_t *r = root+pos;
        if (r[0] < 34 || pos+r[0] > sizeof root || 33+r[32] > r[0]) return false;
        DiscFile entry = {u32(r+2), u32(r+10)};
        char name[256] = {0};
        memcpy(name, r+33, r[32]);
        name[strcspn(name, ";")] = 0;
        if (!strcmp(name, boot)) result.exe = entry;
        if (!strcmp(name, "FILE.FPB") || !strcmp(name, "DAT.BIN")) result.archive = entry;
        if (!strcmp(name, "DAT.TBL")) result.table = entry;
    }
    unsigned len = result.exe.length;
    if (!result.archive.length || len < 0x1000 || len > capacity ||
        !read_sector(f, result.exe.sector, elf, len) || memcmp(elf, "\177ELF\1\1", 6))
        return false;
    uint32_t crc = 0;
    for (unsigned i = 0; i+4 <= len; i += 4) crc ^= u32(elf+i);
    if (crc != expected) return false;
    *files = result;
    return true;
}

FILE *open_image(const char *input, const char *boot, uint32_t crc, uint8_t *elf,
                 size_t capacity, DiscFiles *files) {
    struct stat info;
    if (stat(input, &info)) fail("Cannot access input: %s", input);
    if (S_ISREG(info.st_mode)) {
        FILE *f = fopen(input, "rb");
        if (!f) fail("Cannot open image: %s", input);
        if (!matches(f, boot, crc, elf, capacity, files))
            fail("Expected %s (%08X) in %s", boot, crc, input);
        return f;
    }
    DIR *dir = opendir(input);
    if (!dir) fail("Cannot open disc directory: %s", input);
    struct dirent *item;
    while ((item = readdir(dir))) {
        const char *ext = strrchr(item->d_name, '.');
        if (!ext || strcasecmp(ext, ".iso")) continue;
        char *path = join_path(input, item->d_name);
        FILE *f = fopen(path, "rb");
        free(path);
        if (!f) continue;
        if (matches(f, boot, crc, elf, capacity, files)) {
            closedir(dir);
            return f;
        }
        fclose(f);
    }
    closedir(dir);
    fail("No ISO with %s (%08X) found in %s", boot, crc, input);
    return NULL;
}
