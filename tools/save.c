#include "save.h"
#include <errno.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

const char *const character[MEMBERS + 1] = {"Empty", "Kyle",   "Reala", "Loni",
                                            "Judas", "Nanaly", "Harold"};

// Save IDs index the 28-byte technique table at EE 0x1B6590. These short
// English labels follow its readings; byte 15 in each row is a different ID.
const char *technique_name(unsigned id) {
    static const char *const names[] = {"Empty",
                                        "Souhajin",
                                        "Chirihajin",
                                        "Kuushouzan",
                                        "Bakuenken",
                                        "Senkoushou",
                                        "Garensouhajin",
                                        "Kuuha Zeppuugeki",
                                        "Toryuu Rengekiha",
                                        "Shikkuu Rensatsuken",
                                        "Ganzan Messaijin",
                                        "Tenshoudan",
                                        "Fuujinshou",
                                        "Gohouren",
                                        "Ryuuren-dan",
                                        "Soudashou",
                                        "Raijinshou",
                                        "Houtsuishou",
                                        "Muhyoushou",
                                        "Bakkaishou",
                                        "Kappa Bakusougeki",
                                        "Kuuha Tokkoudan",
                                        "Senkou Bappa",
                                        "Shinkuu Kassaijin",
                                        "Hirenzan",
                                        "Sourengeki",
                                        "Gen'eijin",
                                        "Gessenkou",
                                        "Senretsu Kokousen",
                                        "Funjin Reppashou",
                                        "Houryuu Zankouken",
                                        "Majin Messatsuen",
                                        "Rekkasen",
                                        "Garensen",
                                        "Senhyousen",
                                        "Tsuiyousen",
                                        "Kokuusen",
                                        "Ryuuensen",
                                        "Raigashou",
                                        "Karengeki",
                                        "Eisenken",
                                        "Kyoueisou",
                                        "Heal",
                                        "Cure",
                                        "Resurrection",
                                        "Raise Dead",
                                        "Stone Zapper",
                                        "Aqua Spike",
                                        "Flame Drive",
                                        "Wind Slash",
                                        "Delta Ray",
                                        "Shadow Edge",
                                        "Sting Grave",
                                        "Freeze Hunter",
                                        "Photon Blaze",
                                        "Cross Blade",
                                        "Trinity Spark",
                                        "Bloody Cross",
                                        "Air Pressure",
                                        "Splash",
                                        "Burn Strike",
                                        "Thrust Fang",
                                        "Prism Flasher",
                                        "Negative Gate",
                                        "Chilling Fall",
                                        "Crush Gust",
                                        "Volcanic Ray",
                                        "Voltec Heat",
                                        "Shining Spear",
                                        "Evil Sphere",
                                        "Grand Vanish",
                                        "Embrace End",
                                        "Ancient Nova",
                                        "Fearful Storm",
                                        "Divine Saber",
                                        "Execution",
                                        "Earth Taper",
                                        "Aqua Rimms",
                                        "Flam Brave",
                                        "Sylphystia",
                                        "Sol Bright",
                                        "Luna Shade",
                                        "Indignate Judgment",
                                        "Last Vanisher",
                                        "Crazy Comet",
                                        "Twinkle Star",
                                        "Princess of Mermaid",
                                        "Mix Master"};
    static_assert(COUNT(names) == 88, "Technique table length");
    return id < COUNT(names) ? names[id] : "Unknown";
}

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

static void put16(uint8_t *p, unsigned value) {
    p[0] = (uint8_t)value;
    p[1] = (uint8_t)(value >> 8);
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
    read_advanced(s,&v);
    for (unsigned i = 0; i < MEMBERS; i++) {
        const uint8_t *a = actor(s, i);
        Combat *c = &v.members[i];
        c->hp = u16(a + HP_OFFSET);
        c->gauge = u16(a + GAUGE_OFFSET);
        memcpy(&c->tp, a + TP_OFFSET, sizeof c->tp);
        for (unsigned j = 0; j < ARTES; j++)
            c->uses[j] = u16(arte_record(s, i, j) + 6);
    }
    return v;
}

bool recruited(const Save *s, unsigned i) {
    return i < MEMBERS && actor(s, i)[0] == i + 1 && memchr(s->bytes + PARTY, i + 1, MEMBERS) != NULL;
}

// Only write requested changes. In particular, fractional TP must survive a
// formation edit and character records must never move with the roster IDs.
static const char *write_combat(const Save *s, unsigned i, const Combat *old, const Combat *c,
                                Save *out) {
    bool tp_changed = memcmp(&old->tp, &c->tp, sizeof c->tp) != 0;
    if (c->hp == old->hp && c->gauge == old->gauge && !tp_changed &&
        !memcmp(c->uses, old->uses, sizeof c->uses))
        return NULL;
    if (clear_save(s) || !recruited(s, i))
        return "Combat edits require a recruited character in a regular save.";
    uint8_t *a = out->bytes + BODY + i * ACTOR_SIZE;
    uint8_t *preview = out->bytes + PREVIEW + i * PREVIEW_ACTOR_SIZE;
    if (c->hp != old->hp) {
        if (!old->hp || !c->hp || c->hp > 9999)
            return "Use 1 through the character's maximum HP. KO changes are disabled.";
        put16(a + HP_OFFSET, c->hp);
        put16(preview + 0x18, c->hp);
    }
    if (tp_changed) {
        if (!(c->tp >= 0 && c->tp <= 100) || (unsigned)c->tp != c->tp)
            return "Use whole TP from 0 to 100.";
        memcpy(a + TP_OFFSET, &c->tp, sizeof c->tp);
        put16(preview + 0x1C, (unsigned)c->tp);
    }
    if (c->gauge != old->gauge) {
        if (c->gauge > 999) return "Spirit Blaster gauge must be between 0 and 999.";
        put16(a + GAUGE_OFFSET, c->gauge);
    }
    for (unsigned j = 0; j < ARTES; j++) {
        if (c->uses[j] == old->uses[j]) continue;
        const uint8_t *record = arte_record(s, i, j);
        if (!record[0] || !c->learned[j]) return "Usage changes require a learned arte or spell.";
        if (c->uses[j] > MAX_USES) return "Use counts must be between 0 and 9998.";
        put16(a + ARTE_OFFSET + 10 * j + 6, c->uses[j]);
    }
    return NULL;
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
    err=write_advanced(src,v,out);
    if (err) return err;
    for (unsigned i = 0; i < MEMBERS; i++) {
        err = write_combat(src, i, &old.members[i], &v->members[i], out);
        if (err) return err;
        if (v->members[i].hp!=old.members[i].hp && v->members[i].hp>u16(actor(out,i)+MAX_HP_OFFSET))
            return "HP exceeds the new maximum.";
    }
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
    return "Unknown field. See tod2-save --help for available options.";
}

const char *apply_preset(const Save *s, Values *v, const char *name) {
    if (clear_save(s)) return "Presets require a regular save.";
    if (roster_mask(s->bytes + PARTY) != roster_mask(v->party)) return "Invalid party order.";
    if (!strcmp(name, "melee") || !strcmp(name, "casters")) {
        const uint8_t melee[MEMBERS] = {1, 3, 4, 5, 2, 6}, casters[MEMBERS] = {2, 6, 5, 4, 1, 3};
        if (!v->party[MEMBERS - 1]) return "Formation presets require all six party members.";
        memcpy(v->party, !strcmp(name, "melee") ? melee : casters, MEMBERS);
        return NULL;
    }
    bool guard = !strcmp(name, "guard");
    if (!guard && strcmp(name, "low-tp")) return "Use melee, casters, guard or low-tp.";
    for (unsigned pos = 0; pos < ACTIVE && v->party[pos]; pos++) {
        Combat *c = &v->members[v->party[pos] - 1];
        // With no other changes, +8 from 991 stays below the >1000 trigger;
        // the state-5 +10 path crosses it.
        if (guard)
            c->gauge = 991;
        else
            c->tp = 10;
    }
    return NULL;
}

const char *set_combat(const Save *s, Values *v, const char *field, const char *text) {
    if (!strcmp(field, "preset")) return apply_preset(s, v, text);
    if (strcmp(field, "hp") && strcmp(field, "tp") && strcmp(field, "sbm") && strcmp(field, "uses"))
        return advanced_edit(s,v,field,text);
    if (text[0] < '1' || text[0] > '6' || text[1] != ':')
        return "Use character ID:value, for example 1:100.";
    unsigned i = text[0] - '1', value;
    if (clear_save(s) || !recruited(s, i)) return "Select a recruited member in a regular save.";
    Combat *c = &v->members[i];
    text += 2;
    if (!strcmp(field, "hp")) {
        if (!number(text, false, 9999, &value) || !value)
            return "HP must be between 1 and this character's maximum.";
        c->hp = value;
    } else if (!strcmp(field, "tp")) {
        if (!number(text, false, 100, &value)) return "Use whole TP from 0 to 100.";
        c->tp = (float)value;
    } else if (!strcmp(field, "sbm")) {
        if (!number(text, false, 999, &value)) return "Use a gauge value from 0 to 999.";
        c->gauge = value;
    } else {
        const char *sep = strchr(text, ':');
        char id[4] = {0};
        if (!sep || sep - text > 3) return "Use character ID:arte ID:count, for example 1:2:100.";
        memcpy(id, text, sep - text);
        unsigned arte;
        if (!number(id, false, 255, &arte) || !arte || !number(sep + 1, false, MAX_USES, &value))
            return "Specify an existing arte ID and a use count of 0 to 9998.";
        for (unsigned j = 0; j < ARTES; j++) {
            const uint8_t *record = arte_record(s, i, j);
            if (record[0] == arte && c->learned[j]) {
                c->uses[j] = value;
                return NULL;
            }
        }
        return "This character has not learned that arte or spell.";
    }
    return NULL;
}

void stat_summary(const Save *s, unsigned i, char *buf, size_t size) {
    const uint8_t *a = actor(s, i);
    snprintf(buf, size,
             "ATK %u    DEF %u    INT %u\r\nHit %u    Evade %u    Luck %u\r\n"
             "SP recovery %u    TP recovery %u\r\nSP reduction %u    TP reduction %u\r\nCast speed %u   "
             " Critical %u",
             u16(a + 0x46), u16(a + 0x4A), u16(a + 0x4E), u16(a + 0x52), u16(a + 0x56), u16(a + 0x5A),
             u16(a + 0x5E), u16(a + 0x66), u16(a + 0x62), u16(a + 0x6A), u16(a + 0x6E), u16(a + 0x72));
}

void gear_summary(const Save *s, unsigned i, unsigned slot, char *buf, size_t size) {
    const uint8_t *g = equipped_item(s, i, slot);
    snprintf(buf, size, "%u    Item %u       %u:%u   %u:%u", slot + 1, u16(g), g[2], g[4], g[3], g[5]);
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
