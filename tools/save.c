#include "save.h"
#include <errno.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

const char *const character[MEMBERS + 1] = {"Empty", "Kyle",   "Reala", "Loni",
                                            "Judas", "Nanaly", "Harold"};

// CRC-32/BZIP2: non-reflected, init and final XOR both all ones. The game
// includes four zero bytes for the checksum being calculated (EE 0x143978).
static uint32_t slot_crc(const Save *s, unsigned start, unsigned field) {
    uint32_t crc = UINT32_MAX;
    for (unsigned i = start; i < field + 4; i++) {
        if (i < field) crc ^= (uint32_t)s->bytes[i] << 24;
        for (int k = 0; k < 8; k++)
            crc = (crc << 1) ^ ((crc >> 31) ? 0x04C11DB7u : 0);
    }
    return ~crc;
}

static void put32(uint8_t *p, uint32_t n) {
    for (int i = 0; i < 4; i++)
        p[i] = (uint8_t)(n >> (8 * i));
}

static void update_crc(Save *s) {
    put32(s->bytes + PREVIEW_CRC, slot_crc(s, PREVIEW, PREVIEW_CRC));
    put32(s->bytes + FILE_CRC, slot_crc(s, 0, FILE_CRC));
}

static int roster_mask(const uint8_t *ids) {
    int mask = 0;
    for (unsigned i = 0; i < MEMBERS; i++) {
        unsigned id = ids[i];
        if (!id) continue;
        if (id > MEMBERS || (mask & (1 << id)) || (i && !ids[i - 1])) return -1;
        mask |= 1 << id;
    }
    return mask;
}

const char *check_save(const Save *s) {
    const uint8_t *b = s->bytes;
    if (memcmp(b, "ToD2save", 8) || u32(b + 8) != 9) return "Expected a ToD2save version 9 slot.";
    if (u32(b + PREVIEW_CRC) != slot_crc(s, PREVIEW, PREVIEW_CRC)) return "Save preview CRC mismatch.";
    if (u32(b + FILE_CRC) != slot_crc(s, 0, FILE_CRC)) return "Full save CRC mismatch.";
    if (b[CLEARS] != b[0x10] || b[CLEARS] != b[0x33E] || u32(b + GALD) != u32(b + 0x340) ||
        u32(b + LENS) != u32(b + 0x344) || memcmp(b + PARTY, b + 0x300, MEMBERS))
        return "Preview and game data disagree. Editing disabled.";
    if (b[CLEARS] > 99 || (clear_save(s) && !b[CLEARS]) || u32(b + GRADE) > MAX_GRADE ||
        u32(b + GALD) > 9999999 || u32(b + LENS) > 100)
        return "Unsupported values in this save.";
    int roster = roster_mask(b + PARTY);
    if (roster <= 0) return "Unsupported party layout.";
    for (unsigned i = 0; i < MEMBERS; i++) {
        const uint8_t *a = actor(s, i), *preview = b + PREVIEW + i * PREVIEW_ACTOR_SIZE;
        if (a[0] != preview[0] || a[0x3C] != preview[14] || (a[0] && a[0] != i + 1) ||
            ((roster & (1 << (i + 1))) && !a[0]))
            return "Unexpected character record or preview.";
    }
    return NULL;
}

// In a PCSX2 folder card, the payload and its parent directory share a name.
const char *read_save(const char *path, Save *s) {
    struct stat st;
    if (!path || !*path || stat(path, &st)) return "Cannot find the save file or slot folder.";
    char *payload = NULL;
    if (S_ISDIR(st.st_mode)) {
        size_t end = strlen(path);
        while (end && (path[end - 1] == '/' || path[end - 1] == '\\'))
            end--;
        size_t base = end;
        while (base && path[base - 1] != '/' && path[base - 1] != '\\')
            base--;
        if (base == end) return "Select a slot folder or its payload file.";
        payload = malloc(end + 1 + (end - base) + 1);
        if (!payload) return "Cannot allocate file path.";
        memcpy(payload, path, end);
        payload[end] = '/';
        memcpy(payload + end + 1, path + base, end - base);
        payload[end + 1 + end - base] = 0;
        path = payload;
    }
    FILE *f = fopen(path, "rb");
    free(payload);
    if (!f) return "Cannot open the payload. Choose the file inside the slot folder.";
    bool ok = fread(s->bytes, 1, SAVE_BYTES, f) == SAVE_BYTES && fgetc(f) == EOF && !ferror(f);
    fclose(f);
    if (!ok)
        return "Expected one 29,824-byte slot file. Whole cards, icons and save states are unsupported.";
    return check_save(s);
}

// Exclusive creation protects both the original and any earlier export even if
// the new path aliases an existing file. Never open an existing slot for writing.
const char *export_save(const char *path, const Save *s) {
    const char *err = check_save(s);
    if (err) return err;
    int fd = open(path, O_WRONLY | O_CREAT | O_EXCL, 0600);
    if (fd < 0) return "Cannot create the copy. Choose a new filename in a writable directory.";
    size_t done = 0;
    while (done < SAVE_BYTES) {
        ssize_t n = write(fd, s->bytes + done, SAVE_BYTES - done);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) break;
        done += (size_t)n;
    }
    int result = close(fd);
    Save verify;
    if (result || done != SAVE_BYTES || read_save(path, &verify) || memcmp(&verify, s, sizeof verify)) {
        remove(path);
        return "The exported copy failed verification.";
    }
    return NULL;
}

Values save_values(const Save *s) {
    const uint8_t *b = s->bytes;
    Values v = {
        .grade = u32(b + GRADE), .clears = b[CLEARS], .gald = u32(b + GALD), .lens = u32(b + LENS)};
    memcpy(v.party, b + PARTY, MEMBERS);
    return v;
}

const char *edit_save(const Save *src, const Values *v, Save *out) {
    const char *err = check_save(src);
    if (err) return err;
    Values old = save_values(src);
    if (v->grade > MAX_GRADE || v->gald > 9999999 || v->lens > 100 || v->clears > 99)
        return "One of the requested values exceeds the game limit.";
    if ((old.clears == 0) != (v->clears == 0))
        return "Cannot switch between a first run and a cleared game.";
    if (clear_save(src) &&
        (v->gald != old.gald || v->lens != old.lens || memcmp(v->party, old.party, MEMBERS)))
        return "New Game+ rebuilds the party and wallet. Edit those on a regular save.";
    if (roster_mask(v->party) != roster_mask(old.party))
        return "Use every current party member exactly once. Recruitment changes are disabled.";
    *out = *src;
    uint8_t *b = out->bytes;
    put32(b + GRADE, v->grade);
    b[CLEARS] = b[0x10] = b[0x33E] = (uint8_t)v->clears;
    put32(b + GALD, v->gald);
    put32(b + 0x340, v->gald);
    put32(b + LENS, v->lens);
    put32(b + 0x344, v->lens);
    memcpy(b + PARTY, v->party, MEMBERS);
    memcpy(b + 0x300, v->party, MEMBERS);
    update_crc(out);
    return check_save(out);
}

// Parse decimal text directly into hundredths without rounding floating point.
static bool number(const char *s, bool grade, unsigned max, unsigned *out) {
    unsigned value = 0;
    if (*s < '0' || *s > '9') return false;
    while (*s >= '0' && *s <= '9') {
        value = value * 10 + (*s++ - '0');
        if (value > max) return false;
    }
    if (grade) {
        value *= 100;
        if (*s == '.') {
            s++;
            if (*s < '0' || *s > '9') return false;
            value += 10 * (*s++ - '0');
            if (*s >= '0' && *s <= '9') value += *s++ - '0';
        }
    }
    if (*s || value > max) return false;
    *out = value;
    return true;
}

const char *set_value(Values *v, const char *field, const char *text) {
    if (!strcmp(field, "grade"))
        return number(text, true, MAX_GRADE, &v->grade)
                   ? NULL
                   : "Grade: use 0 to 99999.00, with at most two decimal places.";
    if (!strcmp(field, "clears"))
        return number(text, false, 99, &v->clears)
                   ? NULL
                   : "Clears: use a whole number from 1 to 99 on a cleared game.";
    if (!strcmp(field, "gald"))
        return number(text, false, 9999999, &v->gald) ? NULL : "Gald: use 0 to 9999999.";
    if (!strcmp(field, "lens")) return number(text, false, 100, &v->lens) ? NULL : "Lens: use 0 to 100.";
    if (!strcmp(field, "party")) {
        uint8_t ids[MEMBERS] = {0};
        for (unsigned i = 0;; i++) {
            if (i >= MEMBERS || *text < '1' || *text > '6')
                return "Party: enter character IDs separated by commas, e.g. 3,1.";
            ids[i] = *text++ - '0';
            if (!*text) break;
            if (*text++ != ',') return "Separate party IDs with commas.";
        }
        memcpy(v->party, ids, MEMBERS);
        return NULL;
    }
    return "Unknown field. Use grade, clears, gald, lens or party.";
}

void format_party(char *buf, size_t size, const uint8_t *ids, bool names) {
    size_t used = 0;
    if (!size) return;
    *buf = 0;
    for (unsigned i = 0; i < MEMBERS && ids[i] && ids[i] <= MEMBERS; i++) {
        int n = names ? snprintf(buf + used, size - used, "%s%s", i ? ", " : "", character[ids[i]])
                      : snprintf(buf + used, size - used, "%s%u", i ? "," : "", (unsigned)ids[i]);
        if (n < 0 || (size_t)n >= size - used) return;
        used += (size_t)n;
    }
}
