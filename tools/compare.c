// Read-only revision comparison. No executable or game assets are exported.
#include "balance.h"
#include "ee_test.h"

typedef struct {
    FILE *iso;
    DiscFile exe, archive, table;
    const char *boot;
    unsigned crc, count, index, battle_size, shop_size, shop_table, text_size, shop_end, battle_base;
    uint8_t elf[0x200000], battle[OVERLAY_LIMIT], shop[OVERLAY_LIMIT];
} Game;

static const struct {
    const char *boot;
    uint32_t crc;
} revisions[] = {
    {.boot = "SLPS_251.72", .crc = 0xA86BA5E4},
    {.boot = "SLPS_725.02", .crc = 0x9350609D},
    {.boot = "SCAJ_200.28", .crc = 0xE5AB2284},
    {.boot = "SCKA_200.08", .crc = 0xD010FCF9},
    {.boot = "SLPS_258.42", .crc = 0x8409FD51},
};
static Game game[COUNT(revisions)];
static uint8_t temp[OVERLAY_LIMIT];

static void read_bytes(Game *g, unsigned sector, unsigned off, void *dest, size_t len) {
    if (fseek(g->iso, 2048L * sector + off, SEEK_SET) || fread(dest, 1, len, g->iso) != len)
        fail("Read failed: %s at %u:%X", g->boot, sector, off);
}

static void identify(Game *g, const char *input) {
    DiscFiles files;
    g->iso = open_image(input, g->boot, g->crc, g->elf, sizeof g->elf, &files);
    g->exe = files.exe;
    g->archive = files.archive;
    g->table = files.table;
    const uint8_t *e = g->elf;
    printf("%s %08X ELF=%u archive=%u@%u\n", g->boot, g->crc, g->exe.length, g->archive.length,
           g->archive.sector);
    unsigned headers = u32(e + 32), n = u16(e + 48), names = u16(e + 50);
    if (headers > g->exe.length || n > (g->exe.length - headers) / 40 || names >= n)
        fail("Bad ELF headers");
    unsigned strings = u32(e + headers + 40 * names + 16);
    for (unsigned i = 0; i < n; i++) {
        const uint8_t *h = e + headers + 40 * i;
        if (strings >= g->exe.length || u32(h) >= g->exe.length - strings) fail("Bad ELF name");
        const char *name = (const char *)e + strings + u32(h);
        if (!memchr(name, 0, g->exe.length - strings - u32(h))) fail("Bad ELF name");
        if (!strcmp(name, ".text")) g->text_size = u32(h + 20);
        if (!strcmp(name, ".mnu_grade_end")) g->shop_end = u32(h + 12);
    }
    if (!g->text_size || g->text_size > g->exe.length - 0x1000) fail("Bad .text size");
}

static unsigned entry(Game *g, unsigned i) {
    if (i > g->count) fail("Invalid file index: %X", i);
    return u32(g->elf + g->index + 4 * i);
}

static unsigned member(Game *g, unsigned i, uint8_t *buf) {
    unsigned loc = entry(g, i), start = loc & ~63u, end = entry(g, i + 1) & ~63u;
    if (end <= loc || end > g->archive.length || end - loc > OVERLAY_LIMIT) fail("Bad member %X", i);
    read_bytes(g, g->archive.sector, start, buf, end - loc);
    return end - loc;
}

static void tod2(Game *g) {
    for (unsigned i = 0; i + 4 <= g->exe.length; i += 4) {
        if (u32(g->elf + i) != g->archive.length) continue;
        // Empty archive entries can have the same offset as the next one.
        unsigned start = i;
        while (start >= 4 && u32(g->elf + start - 4) &&
               (u32(g->elf + start - 4) & ~63u) <= (u32(g->elf + start) & ~63u))
            start -= 4;
        g->index = start;
        g->count = (i - start) / 4;
        break;
    }
    printf("  index=%X members=%u\n", g->index, g->count);
    if (g->count < 0x1AE0) fail("Missing ToD2 archive directory");
    for (unsigned i = 10; i < 40; i++) {
        if ((entry(g, i + 1) & ~63u) - entry(g, i) > OVERLAY_LIMIT) continue;
        unsigned len = member(g, i, temp);
        if (len < 16 || u32(temp) != 3 || u32(temp + 4) != 16 || u32(temp + 8) > len ||
            u32(temp + 8) < 25 || temp[16] != 3)
            continue;
        g->battle_size = unpack_type3(temp + 16, u32(temp + 8) - 16, g->battle, sizeof g->battle);
        printf("  scene=%X battle=%X\n", i, g->battle_size);
        break;
    }
    for (unsigned i = 0x1A80; i < 0x1AE0 && i < g->count; i++) {
        unsigned len = (entry(g, i + 1) & ~63u) - entry(g, i);
        if (len < 0x1500 || len > 0x2800) continue;
        member(g, i, temp);
        if (u16(temp + 2) != 0x27BD) continue;
        for (unsigned j = 0; j + 12 * COUNT(shop_rows) <= len; j += 4) {
            unsigned matches = 0;
            for (unsigned k = 0; k < COUNT(shop_rows); k++) {
                unsigned ptr = u32(temp + j + 12 * k);
                if (ptr < 0x200000 || ptr >= 0x400000) break;
                if (u16(temp + j + 12 * k + 8) == shop_rows[k].old) matches++;
            }
            if (matches < 16) continue;
            memcpy(g->shop, temp, len);
            g->shop_size = len;
            g->shop_table = j;
            printf("  shop=%X len=%X table=+%X identical prices=%u/24\n", i, g->shop_size, g->shop_table,
                   matches);
            unsigned layout = 0;
            for (unsigned k = 0; k < COUNT(shop_rows); k++) {
                const uint8_t *p = temp + j + 12 * k;
                unsigned base = g->shop_end - len;
                if (u32(p) >= base && u32(p) < g->shop_end && u32(p + 4) >= base &&
                    u32(p + 4) < g->shop_end &&
                    u16(p + 10) == u16(game[0].shop + game[0].shop_table + 12 * k + 10))
                    layout++;
            }
            printf("  valid string pointers and matching option flags=%u/24\n", layout);
            return;
        }
    }
}

// DC uses a custom two-byte glyph code. Each page has 187 characters, with
// 0x5C and 0x7F skipped. DAT.BIN member E maps glyphs to little-endian SJIS.
static unsigned glyph(const uint8_t *font, const uint8_t *s) {
    int page = s[0] >= 0xE0 ? s[0] - 0xE0 + 7 : s[0] - 0x99;
    int idx = page * 187 + s[1] - 64 - (s[1] > 92) - (s[1] > 127);
    if (idx < 0 || idx >= 0xE00) fail("Invalid DC glyph index");
    return u16(font + 2 * idx);
}

static void dc_effect(Game *g, const uint8_t *font, unsigned row, const char *trigger,
                      const uint16_t *prefix, size_t length, const char *name) {
    // The table at file offset 0x1851D0 contains 20-byte records. Pointers
    // reference ELF .rodata loaded at 0x298900 from file offset 0x199900.
    unsigned offset = u32(g->elf + row) - 0xFF000;
    if (offset >= g->exe.length || length * 2 > g->exe.length - offset)
        fail("Invalid DC description pointer");
    for (size_t i = 0; i < length; i++) {
        if (glyph(font, g->elf + offset + i * 2) != prefix[i]) fail("Unexpected DC trigger at %X", row);
    }
    unsigned label = u32(g->elf + row + 4);
    if (label) {
        unsigned pos = label - 0xFF000;
        if (pos >= g->exe.length || !memchr(g->elf + pos, 0, g->exe.length - pos))
            fail("Invalid DC label");
        name = (const char *)g->elf + pos;
    }
    printf("  ELF +%06X -> +%06X: %s / %s\n", row, offset, trigger, name);
}

static void dc(Game *g) {
    if (g->table.length < 0x90 || g->table.length > sizeof temp || g->table.length % 8)
        fail("Bad DAT.TBL length");
    read_bytes(g, g->table.sector, 0, temp, g->table.length);
    g->count = g->table.length / 8 - 1;
    if (u32(temp + 8 * g->count) != g->archive.length) fail("DAT.TBL end differs from DAT.BIN length");
    unsigned pack = u32(temp + 8 * 0x10) & ~63u;
    unsigned charset = u32(temp + 8 * 0xE) & ~63u;
    uint8_t font[0x1C00], head[20];
    read_bytes(g, g->archive.sector, charset, head, 9);
    if (head[0] || u32(head + 5) != sizeof font) fail("Unknown DC font table");
    read_bytes(g, g->archive.sector, charset + 9, font, sizeof font);
    read_bytes(g, g->archive.sector, pack, head, sizeof head);
    unsigned start = u32(head + 4), end = u32(head + 8);
    if (u32(head) != 4 || start != 20 || end <= start || end - start > sizeof temp)
        fail("Bad DC scene pack");
    read_bytes(g, g->archive.sector, pack + start, temp, end - start);
    g->battle_size = unpack_type3(temp, end - start, g->battle, sizeof g->battle);
    g->battle_base = (u32(g->elf + 0x2608) << 16) + (int16_t)u16(g->elf + 0x260C);
    printf("  DAT.TBL slots=%u, DAT.BIN 10.0 base=%X length=%X\n", g->count, g->battle_base,
           g->battle_size);
    const unsigned msgs[] = {0x3C0B0, 0x3C0C8, 0x3C438, 0x3C4C0, 0x3C5D8, 0x3C638};
    for (unsigned i = 0; i < COUNT(msgs); i++) {
        unsigned off = msgs[i], hits = 0;
        if (off >= g->battle_size || !memchr(g->battle + off, 0, g->battle_size - off))
            fail("Invalid DC label");
        for (unsigned j = 0; j + 4 <= g->battle_size; j += 4)
            hits += u32(g->battle + j) == g->battle_base + off;
        printf("  scene +%06X: %s (%u pointers)\n", off, g->battle + off, hits);
    }
    const uint16_t guard[] = {0x8374, 0x8389, 0x8362, 0x8356, 0x8385, 0x834B, 0x815B, 0x8368, 0x82C5};
    const uint16_t charge[] = {0x8360, 0x8383, 0x815B, 0x8357, 0x8146};
    const uint16_t kill[] = {0x9347, 0x82F0, 0x937C, 0x82B5, 0x82BD, 0x82C6, 0x82AB, 0x82C9};
    const uint16_t crit[] = {0x834E, 0x838A, 0x8365, 0x8342, 0x834A, 0x838B, 0x8E9E};
    const uint16_t heavy[] = {0x93C1, 0x8B5A, 0x8145, 0x8F70, 0x8B5A, 0x82C9, 0x82E6, 0x82E9, 0x9347,
                              0x8D64, 0x89BB, 0x8E9E, 0x8AD4, 0x82F0, 0x8984, 0x82CE, 0x82B7};
    for (unsigned i = 0; i < 2; i++)
        dc_effect(g, font, 0x1851D0 + i * 20, "Flash Guard", guard, COUNT(guard), "");
    for (unsigned i = 0; i < 4; i++)
        dc_effect(g, font, 0x18525C + i * 20, "charge", charge, COUNT(charge), "");
    for (unsigned i = 0; i < 3; i++)
        dc_effect(g, font, 0x185324 + i * 20, "kill", kill, COUNT(kill), "");
    dc_effect(g, font, 0x1853D8, "critical", crit, COUNT(crit), "");
    dc_effect(g, font, 0x185400, "critical", crit, COUNT(crit), "");
    dc_effect(g, font, 0x185428, "arte hit", heavy, COUNT(heavy), "Heavy: extend enemy hitstun");
}

// Compare code shape across relinked executables. Addresses in loads, calls and
// branch displacements move between builds; always compare the actual patch word
// separately before reporting an exact match.
static unsigned shape(unsigned word) {
    unsigned op = word >> 26;
    if (op == 2 || op == 3) return op << 26;
    if (op == 1 || (op >= 4 && op <= 7) || (op >= 20 && op <= 23) || (word >> 21) == 0x228)
        return word & 0xffff0000;
    if (op == 15 && (uint16_t)word >= 0x10 && (uint16_t)word < 0x50) return word & 0xffff0000;
    if ((op >= 32 || op == 9 || op == 13) && (uint16_t)word >= 0x300 && (uint16_t)word < 0xff00)
        return word & 0xffff0000;
    return word;
}

static bool same(const uint8_t *a, const uint8_t *b, unsigned n) {
    for (unsigned i = 0; i < n; i += 4)
        if (shape(u32(a + i)) != shape(u32(b + i))) return false;
    return true;
}

// Use a unique local window around each JP instruction. A match is a research
// lead only: replacement words can themselves contain addresses and JAL targets.
static unsigned locate(Game *g, unsigned addr, unsigned before, unsigned after) {
    unsigned off = addr - BATTLE, found = 0;
    if (off < before || off >= game[0].battle_size - after) fail("Bad JP reference");
    unsigned first = off - before > 0x400 ? off - 0x400 : before;
    for (unsigned i = first; i <= off + 0x400 && i + after <= g->battle_size; i += 4) {
        if (!same(game[0].battle + off - before, g->battle + i - before, before + after)) continue;
        if (found) return 0;
        found = i;
    }
    return found;
}

static void compare_edits(Game *g, const char *name, const Edit *edits, unsigned n) {
    unsigned exact = 0, first = 0, missing = 0;
    for (unsigned i = 0; i < n; i++) {
        unsigned pos = locate(g, edits[i].addr, 40, 44);
        if (!pos) {
            missing++;
            continue;
        }
        if (!i) first = pos + g->battle_base;
        if (u32(g->battle + pos) == edits[i].old)
            exact++;
        else
            printf("  %s relocated word %X -> %X: %08X -> %08X\n", name, edits[i].addr,
                   pos + g->battle_base, edits[i].old, u32(g->battle + pos));
    }
    printf("  %-12s first=%06X stock words=%u/%u unresolved=%u\n", name, first, exact, n, missing);
}

// Run the actual activation preconditions, stopping at the first effect call
// or at the caller. The state inputs are synthetic, not captured gameplay.
static void check_sbm(Game *g, unsigned sbm, unsigned gate, bool extra) {
    const uint8_t *code = g->battle + sbm;
    unsigned state = (u32(code + 12) << 16) + (int16_t)u16(code + 20);
    unsigned entry_pc = g->battle_base + sbm;
    unsigned effect_pc = entry_pc + (extra ? 0x88 : 0x54);
    unsigned gate_pc = g->battle_base + gate;
    unsigned next_call = gate_pc + (extra ? 0x1C : 0x10);
    if (state < 0x2E0000 || state > 0x320000 ||
        u32(g->battle + (effect_pc - g->battle_base)) >> 26 != 3 ||
        u32(g->battle + (next_call - g->battle_base)) >> 26 != 3)
        fail("Unexpected activation code");
    memset(ram, 0, sizeof ram);
    memcpy(ram + g->battle_base, g->battle, g->battle_size);
    for (unsigned mask = 0; mask < 16; mask++) {
        unsigned flags = ((mask & 3) << 16) | ((mask & 4) << 28);
        write32(state + 0x3190, flags);
        ram[state + 0x198] = mask >> 3;
        memset(r, 0, sizeof r);
        r[A0] = 0x400000;
        r[SP] = 0x4FF000;
        bool veto = (mask & 4) || (extra && (mask & 11));
        execute(entry_pc, veto ? 0x110000 : effect_pc);
        if (!veto && r[A0] != 0x400000) fail("Lost actor pointer");

        ram[state + 0x1AA] = 0;
        execute(gate_pc, next_call);
        if (ram[state + 0x1AA] != (extra && (mask & 8) ? 0 : 1)) fail("Secondary guard mismatch");
    }
    // Follow the state-5 bonus and the later common defender reward. Other
    // callers can change this gauge too; these values are inputs to the helper.
    unsigned bonus = locate(g, 0x2C521C, 24, 32), kill = locate(g, 0x2C682C, 24, 32);
    if (!bonus || !kill) fail("Missing gauge call");
    unsigned helper = u32(g->battle + bonus - 4);
    if (helper >> 26 != 3 || helper != u32(g->battle + kill - 4) ||
        helper != u32(g->battle + bonus + 28))
        fail("Inconsistent gauge helper targets");
    printf("  16 flag combinations passed; gauge=%06X guard=%u+%u kill=s4+%u\n",
           (helper & 0x3FFFFFF) * 4, u16(g->battle + bonus + 20), u16(g->battle + bonus),
           u16(g->battle + kill));

    // Isolate the state-5 reward below the activation threshold. Try +4 in
    // place of +2 in the test VM only, and compare the other defensive path.
    unsigned pc = g->battle_base + bonus, actor = 0x400000, attacker = 0x400400;
    if (u32(ram + pc) != 0x24050002) fail("Unexpected state-5 reward");
    for (unsigned reward = 2; reward <= 4; reward += 2) {
        write32(pc, 0x24050000 | reward);
        for (unsigned active = 0; active <= 1; active++) {
            memset(r, 0, sizeof r);
            memset(ram + state, 0, 0x3200);
            r[SP] = 0x4FF000;
            r[S2] = actor;
            r[S5] = attacker;
            write16(actor + 0xD4, active ? 5 : 0);
            write16(actor + 0x186, 500);
            write16(attacker + 0x186, 500);
            write32(attacker + 0x160, 100);
            write_float(attacker + 0x174, 60);
            execute(pc - 0x3C, pc + 0x24);
            if (u16(ram + actor + 0x186) != 508 + active * reward || u16(ram + attacker + 0x186) != 498)
                fail("Unexpected guard gauge deltas on %s", g->boot);
        }
    }
    printf("  VM trial at %06X: state 5 +10 -> +12, control +8 -> +8, attacker -2 -> -2\n", pc);
}

static void donor_checks(Game *g) {
    compare_edits(g, "SP", sp, COUNT(sp));
    compare_edits(g, "TP", tp, COUNT(tp));
    compare_edits(g, "Critical", critical, COUNT(critical));
    compare_edits(g, "Kill", kill_sp, COUNT(kill_sp));
    compare_edits(g, "Zone", zone_balanced, COUNT(zone_balanced)); // Off uses the same sites
    compare_edits(g, "Grade", grade, COUNT(grade));

    unsigned cook = 0, title = 0;
    for (unsigned i = 0x1000; i + 0x48 <= 0x1000 + g->text_size; i += 4) {
        const uint8_t *p = g->elf + i;
        if (u32(p + 12) == 0x24A70960 && u32(p + 16) == 0x90A221A0 && u32(p + 32) == 0x90A221A1)
            cook = i + 0xFF000;
    }
    if (!cook) fail("Missing recipe counter");
    for (unsigned i = 0x1000; i + 0x44 <= 0x1000 + g->text_size; i += 4) {
        const uint8_t *p = g->elf + i;
        if (u32(p) == 0x0C000000 + cook / 4 && u32(p + 4) == 0x24040002 && u32(p + 8) == 0x2842001E &&
            u32(p + 28) == 0x24110005 && u32(p + 32) == 0x245011A0 && u32(p + 40) == 0x10400003 &&
            u32(p + 48) >> 26 == 3 && u32(p + 52) == 0x24050047 && u32(p + 60) == 0x0621FFF9)
            title = i + 0xFF000;
    }
    printf("  recipe counter=%06X; six-slot title 47 check=%06X (0 = absent)\n", cook, title);

    // The start of the activation routine is unchanged. Check the extra vetoes
    // in the three later releases and the second use of the same state byte.
    unsigned sbm = locate(g, 0x2C9690, 0, 0x40);
    unsigned gate = locate(g, 0x2E4130, 0x40, 4);
    if (!sbm || !gate) fail("Missing battle state routines");
    const uint8_t *s = g->battle + sbm;
    bool extra = u32(s + 0x54) == 0x00041C7A && u32(s + 0x58) == 0x0004143A &&
                 u32(s + 0x6C) == 0x00431025 && u32(s + 0x70) >> 16 == 0x5440 &&
                 u32(s + 0x78) == 0x92220198 && u32(s + 0x7C) >> 16 == 0x5440;
    printf("  Spirit Blaster entry=%06X; flags 16/17 and +198 guard=%s; paired gate=%06X (%s)\n",
           g->battle_base + sbm, extra ? "yes" : "no", g->battle_base + gate,
           u32(g->battle + gate + 8) == 0x90620198 ? "checks +198" : "original");
    if (extra != (g != &game[0])) fail("Unexpected activation guard on %s", g->boot);
    check_sbm(g, sbm, gate, extra);
    unsigned doll = locate(g, 0x2C5F60, 0, 0x68);
    unsigned consume = locate(g, 0x2E7E08, 0, 0x70);
    if (!doll || !consume || u32(g->battle + doll + 40) != 0x0C000000 + (g->battle_base + consume) / 4)
        fail("Different revive/consume path on %s", g->boot);
    printf("  01B0 revive=%06X -> consume helper=%06X (same instruction pattern)\n",
           g->battle_base + doll, g->battle_base + consume);
    unsigned alloc = locate(g, 0x2E811C, 24, 0);
    if (alloc)
        printf("  battle allocation at %X: %u KiB\n", g->battle_base + alloc,
               u16(g->battle + alloc) * 64);
}

static void battle_info(Game *g) {
    if (!g->battle_size || !g->shop_size) fail("Missing ToD2 overlay");
    // Confirm the ELF's loader destination with hundreds of internal JALs.
    for (unsigned i = 0x1000; i + 16 < 0x1000 + g->text_size; i += 4) {
        const uint8_t *p = g->elf + i;
        if (u16(p + 2) != 0x3C04 || u32(p + 4) != 0x282D || u32(p + 8) >> 26 != 3 ||
            u16(p + 14) != 0x2484)
            continue;
        unsigned addr = (u32(p) << 16) + (int16_t)u16(p + 12);
        if (addr < 0x290000 || addr > 0x2F0000) continue;
        unsigned calls = 0;
        for (unsigned j = 0; j + 4 <= g->battle_size; j += 4) {
            unsigned v = u32(g->battle + j), off = (v & 0x3ffffff) * 4 - addr;
            if (v >> 26 == 3 && off < g->battle_size - 4 && u16(g->battle + off + 2) == 0x27bd) calls++;
        }
        if (calls > 500) {
            g->battle_base = addr;
            break;
        }
    }
    if (!g->battle_base) fail("Cannot identify battle base for %s", g->boot);
    printf("  shop=%X battle=%X\n", g->shop_end - g->shop_size, g->battle_base);
    donor_checks(g);
}

int main(int argc, char **argv) {
    if (argc > 2 || (argc == 2 && !strcmp(argv[1], "--help"))) {
        printf("Usage: compare [directory-with-five-ISOs]\nDefault: %s\n", DEFAULT_INPUT);
        return argc > 2;
    }
    for (unsigned i = 0; i < COUNT(game); i++) {
        Game *g = &game[i];
        g->boot = revisions[i].boot;
        g->crc = revisions[i].crc;
        identify(g, argc > 1 ? argv[1] : DEFAULT_INPUT);
        if (g->table.length)
            dc(g);
        else {
            tod2(g);
            battle_info(g);
        }
        fclose(g->iso);
    }
    return 0;
}
