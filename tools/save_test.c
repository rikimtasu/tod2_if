// Exercise the v9 editor against the retail game's own CRC implementation.
// The supplied file and disc are read only. All edits below stay in memory.
#include "save.h"
#include "ee_test.h"
#include "balance.h"

#define CHECK(expr)                                                                                     \
    do {                                                                                                \
        if (!(expr)) fail("Line %d: %s", __LINE__, #expr);                                              \
    } while (0)
enum { PAYLOAD = 0x300000, RETURN_PC = 0x110000 };

static uint32_t game_crc(unsigned start, unsigned size) {
    r[A0] = PAYLOAD + start;
    r[A1] = size;
    r[RA] = RETURN_PC;
    run_instructions(0x143978, RETURN_PC, 1500000);
    return (uint32_t)r[V0];
}

static void game_seal(Save *s) {
    memcpy(ram + PAYLOAD, s->bytes, SAVE_BYTES);
    write32(PAYLOAD + PREVIEW_CRC, 0);
    write32(PAYLOAD + FILE_CRC, 0);
    write32(PAYLOAD + PREVIEW_CRC, game_crc(PREVIEW, 0x300));
    write32(PAYLOAD + FILE_CRC, game_crc(0, SAVE_BYTES));
    memcpy(s->bytes, ram + PAYLOAD, SAVE_BYTES);
}

static void game_verify(const Save *s) {
    Save expected = *s;
    game_seal(&expected);
    CHECK(!memcmp(s, &expected, SAVE_BYTES));
}

// The new-game handler keeps a copy of the just-loaded party block at 1BB2B0.
// Run its original transfer of Grade and clear count, followed by the retail
// Grade Shop's integer conversion and the three carryover purchases.
static void shop_test(const Save *s, const char *disc) {
    if (!clear_save(s)) return;
    static Overlays images;
    read_disc(disc, &images);
    close_disc();
    const unsigned balance = 0x1BADE0, menu = 0x29D5B0;
    for (int balanced = 0; balanced < 2; balanced++) {
        Save copy;
        Values v = save_values(s);
        v.grade = (balanced ? 320000 : 1500000) + 80;
        v.clears = 2;
        CHECK(!edit_save(s, &v, &copy));
        memcpy(ram + 0x1BB2B0, copy.bytes + BODY, 0x3038);
        r[S0] = 0x1B8278;
        r[S5] = 0x1C0000;
        execute(0x14C994, 0x14C9A8);
        CHECK(u32(ram + balance) == v.grade && ram[0x1BA14D] == 2);
        memcpy(ram + SHOP, images.shop, SHOP_SIZE);
        r[S2] = 0x2A0000;
        r[19] = 0x410000;
        write32(0x410004, balance);
        execute(0x29BBEC, 0x18F9A8);
        CHECK(u32(ram + menu + 8) == v.grade / 100);
        for (unsigned i = 2; i <= 4; i++) {
            unsigned row = 0x29C428 + 12 * i;
            CHECK(u16(ram + row + 8) == shop_rows[i].old);
            if (balanced) write16(row + 8, shop_rows[i].price);
            r[A1] = menu;
            r[T1] = menu + 0x14 + i;
            r[T2] = row;
            execute(0x29C354, 0x29C3A4);
        }
        CHECK(u32(ram + menu + 8) == 0);
        execute(0x29BD18, 0x29BD4C);
        CHECK(u32(ram + balance) == 80);
    }
    puts("OK: New Game+ transfer, original and Balanced carryover prices, fractional Grade retained");
}

static void grade_test(const Save *s) {
    Values v = save_values(s);
    Save out;
    CHECK(!edit_save(s, &v, &out));
    CHECK(!memcmp(s, &out, SAVE_BYTES));
    const unsigned values[] = {0, 1, 319999, 320000, 320099, 1500000, MAX_GRADE};
    for (size_t j = 0; j < COUNT(values); j++) {
        v.grade = values[j];
        CHECK(!edit_save(s, &v, &out));
        CHECK(save_values(&out).grade == v.grade);
        for (unsigned i = 0; i < FILE_CRC; i++) {
            if (i < GRADE || i >= GRADE + 4) CHECK(s->bytes[i] == out.bytes[i]);
        }
        game_verify(&out);
    }
    Values changed = save_values(s);
    if (changed.clears) {
        changed.clears = changed.clears == 99 ? 1 : 99;
        CHECK(!edit_save(s, &changed, &out));
        game_verify(&out);
        CHECK(out.bytes[0x10] == changed.clears && out.bytes[0x33E] == changed.clears &&
              out.bytes[CLEARS] == changed.clears && out.bytes[FLAGS] == s->bytes[FLAGS]);
    }
    changed.clears = !s->bytes[CLEARS];
    CHECK(edit_save(s, &changed, &out));
    CHECK(!set_value(&v, "grade", "0.01") && v.grade == 1);
    CHECK(!set_value(&v, "grade", "99999.00") && v.grade == MAX_GRADE);
    CHECK(!set_value(&v, "grade", "3.2") && v.grade == 320);
    const char *bad[] = {"", "-1", "0.", "1.003", "1.2a", "1e2", "99999.01", "100000", "999999999999"};
    for (size_t i = 0; i < COUNT(bad); i++)
        CHECK(set_value(&v, "grade", bad[i]));
    puts("OK: byte-identical round trip, Grade limits, clear mirrors and both retail CRCs");
}

static void regular_test(const Save *s) {
    Save fixture = *s, out;
    Values v = save_values(s);
    if (clear_save(s)) {
        v.gald ^= 1;
        CHECK(edit_save(s, &v, &out));
        v = save_values(s);
        v.party[0] = 2;
        CHECK(edit_save(s, &v, &out));
    }
    if (clear_save(s)) {
        // Retain synthetic coverage for people who have only a clear save.
        fixture.bytes[FLAGS] &= ~8u;
        unsigned count = 0;
        memset(fixture.bytes + PARTY, 0, MEMBERS);
        for (int i = 0; i < MEMBERS; i++) {
            if (actor(s, i)[0]) fixture.bytes[PARTY + count++] = i + 1;
        }
        memcpy(fixture.bytes + 0x300, fixture.bytes + PARTY, MEMBERS);
        game_seal(&fixture);
    }
    CHECK(!check_save(&fixture));
    v = save_values(&fixture);
    unsigned n = 0;
    while (n < MEMBERS && v.party[n])
        n++;
    for (unsigned i = 0; i < n; i++)
        v.party[i] = fixture.bytes[PARTY + n - 1 - i];
    v.gald = 9999999;
    v.lens = 42;
    CHECK(!edit_save(&fixture, &v, &out));
    CHECK(!memcmp(out.bytes + PARTY, v.party, MEMBERS) && !memcmp(out.bytes + 0x300, v.party, MEMBERS));
    CHECK(u32(out.bytes + 0x340) == 9999999 && u32(out.bytes + GALD) == 9999999);
    CHECK(u32(out.bytes + 0x344) == 42 && u32(out.bytes + LENS) == 42);
    CHECK(!memcmp(out.bytes + BODY, s->bytes + BODY, ACTOR_SIZE * MEMBERS));
    game_verify(&out);
    v.party[1] = v.party[0];
    CHECK(edit_save(&fixture, &v, &out));
    v = save_values(&fixture);
    v.party[n - 1] = 0;
    CHECK(edit_save(&fixture, &v, &out));
    CHECK(set_value(&v, "party", "1,0,2"));
    CHECK(set_value(&v, "party", "1,2,3,4,5,6,7"));
    CHECK(set_value(&v, "lens", "101"));
    CHECK(set_value(&v, "gald", "10000000"));
    printf("OK: %s regular slot, party permutation, wallet mirrors and rejected edits\n",
           clear_save(s) ? "synthetic" : "supplied");
}

enum { PLAYER_DATA = 0x1B8278, BATTLE_PARTY = 0x2FD18E, FIGHTER = 0x420000, ATTRIBUTES = 0x430000 };

// Run the retail four-byte roster copy, including the unaligned destination.
static void load_party(const Save *out, const Values *v) {
    memcpy(ram + PLAYER_DATA, out->bytes + BODY, 0x3038);
    memset(ram + BATTLE_PARTY - 1, 0xA5, ACTIVE + 2);
    execute(0x2B5BBC, 0x18F9A8);
    CHECK(!memcmp(ram + BATTLE_PARTY, v->party, ACTIVE));
    CHECK(ram[BATTLE_PARTY - 1] == 0xA5 && ram[BATTLE_PARTY + ACTIVE] == 0xA5);
}

static void battle_inputs(const Save *out, const Values *v, unsigned i) {
    const unsigned base = PLAYER_DATA + i * ACTOR_SIZE;
    const Combat *c = &v->members[i];
    // Resolve actor +0x4C, then execute the HP, TP, stat and gauge transfers.
    memset(ram + FIGHTER, 0, 0x300);
    ram[FIGHTER + 0x149] = i;
    r[S1] = FIGHTER;
    execute(0x2B5CF0, 0x2AF758);
    CHECK(u32(ram + FIGHTER + 0x4C) == base + 0x34);
    r[S1] = u32(ram + FIGHTER + 0x4C);
    r[S2] = FIGHTER;
    r[S0] = ATTRIBUTES;
    execute(0x2E6994, 0x2E6A18);
    execute(0x2E6B10, 0x2E6B1C);
    CHECK(u32(ram + FIGHTER + 0x160) == c->hp);
    CHECK(read_float(FIGHTER + 0x178) == c->tp);
    CHECK(u16(ram + FIGHTER + 0x186) == c->gauge);
    const unsigned fields[] = {0x1C, 0x1E, 0x20, 0x22, 0x24, 0x26, 0x28, 0x2C, 0x2A, 0x2E, 0x30, 0x34};
    for (unsigned k = 0; k < COUNT(fields); k++)
        CHECK(u16(ram + ATTRIBUTES + fields[k]) == u16(actor(out, i) + 0x46 + 4 * k));
    // Recreate the slot preview directly from the writer in the ELF.
    r[30] = 0x440000;
    write32(r[30] + 12, 0x440100);
    write32(r[30] + 16, base);
    r[V0] = 0x440100;
    r[V1] = base;
    execute(0x142D78, 0x142DA8);
    CHECK(!memcmp(ram + 0x440118, out->bytes + PREVIEW + i * PREVIEW_ACTOR_SIZE + 0x18, 6));
}

static void technique_test(const Save *s, unsigned i, unsigned j) {
    const uint8_t *a = arte_record(s, i, j);
    unsigned id = a[0];
    CHECK(id > 0 && id < 88);
    char spec[32];
    snprintf(spec, sizeof spec, "%u:%u:9997", i + 1, id);
    Values v = save_values(s);
    const char *err = set_combat(s, &v, "uses", spec);
    if (!(a[1] & 1)) {
        CHECK(err);
        return;
    }
    CHECK(!err);
    Save edited;
    CHECK(!edit_save(s, &v, &edited));
    unsigned offset = BODY + i * ACTOR_SIZE + ARTE_OFFSET + j * 10;
    for (unsigned k = 0; k < FILE_CRC; k++)
        if (k != offset + 6 && k != offset + 7) CHECK(edited.bytes[k] == s->bytes[k]);
    // Use the game's lookup by battle ID, followed by its usage counter and
    // first enchant reader. Both increments together must saturate at 9998.
    memcpy(ram + PLAYER_DATA, edited.bytes + BODY, 0x3038);
    ram[FIGHTER + 0x149] = i;
    r[A0] = FIGHTER;
    r[A1] = ram[0x1B6590 + 28 * id + 15];
    r[RA] = RETURN_PC;
    run_instructions(0x2D3E50, RETURN_PC, 20000);
    unsigned ptr = PLAYER_DATA + offset - BODY;
    CHECK(r[V0] == ptr && u16(ram + ptr + 6) == 9997);
    write32(FIGHTER + 0x224, ptr);
    for (int k = 0; k < 2; k++) {
        r[A0] = FIGHTER;
        execute(0x2C9D28, RETURN_PC);
        CHECK(u16(ram + ptr + 6) == MAX_USES);
    }
    r[A0] = FIGHTER;
    r[A1] = a[2];
    execute(0x2D4B60, RETURN_PC);
    CHECK(r[V0] == (a[3] < 5 ? a[3] : 0));
}

static void combat_test(const Save *s, const char *disc) {
    Values v = save_values(s);
    if (clear_save(s)) {
        CHECK(set_combat(s, &v, "hp", "1:1"));
        CHECK(set_combat(s, &v, "preset", "melee"));
        return;
    }
    static Overlays images;
    read_disc(disc, &images);
    close_disc();
    memcpy(ram + BATTLE, images.battle, BATTLE_SIZE);
    Save out;
    const char *orders[] = {"melee", "casters"};
    const uint8_t parties[][MEMBERS] = {{1, 3, 4, 5, 2, 6}, {2, 6, 5, 4, 1, 3}};
    for (unsigned k = 0; k < COUNT(orders); k++) {
        v = save_values(s);
        const char *err = apply_preset(s, &v, orders[k]);
        if (!s->bytes[PARTY + 5]) {
            CHECK(err);
            continue;
        }
        CHECK(!err && !memcmp(v.party, parties[k], MEMBERS));
        CHECK(!edit_save(s, &v, &out));
        CHECK(!memcmp(out.bytes + BODY, s->bytes + BODY, MEMBERS * ACTOR_SIZE));
        load_party(&out, &v);
        game_verify(&out);
        CHECK(!apply_preset(s, &v, "guard") && !apply_preset(s, &v, "low-tp"));
        CHECK(!edit_save(s, &v, &out));
        game_verify(&out);
        load_party(&out, &v);
        for (unsigned pos = 0; pos < MEMBERS; pos++) {
            unsigned i = v.party[pos] - 1;
            if (pos < ACTIVE)
                CHECK(v.members[i].tp == 10 && v.members[i].gauge == 991);
            else
                CHECK(!memcmp(actor(s, i), actor(&out, i), ACTOR_SIZE));
            battle_inputs(&out, &v, i);
        }
    }
    v = save_values(s);
    unsigned techs = 0, count = 0;
    for (unsigned i = 0; i < MEMBERS; i++) {
        if (!recruited(s, i)) continue;
        count++;
        if (v.members[i].hp) v.members[i].hp = 1;
        v.members[i].gauge = 990 + i;
        v.members[i].tp = 10 + i;
        for (unsigned j = 0; j < ARTES; j++)
            if (arte_record(s, i, j)[0]) {
                technique_test(s, i, j);
                techs++;
            }
    }
    CHECK(!edit_save(s, &v, &out));
    game_verify(&out);
    load_party(&out, &v);
    for (unsigned i = 0; i < MEMBERS; i++)
        if (recruited(s, i)) battle_inputs(&out, &v, i);
    CHECK(set_combat(s, &v, "tp", "1:101") && set_combat(s, &v, "sbm", "1:1000"));
    CHECK(set_combat(s, &v, "hp", "1:0") && set_combat(s, &v, "hp", "1:65536"));
    CHECK(set_combat(s, &v, "uses", "1:1:9999") && set_combat(s, &v, "uses", "1:255:9"));
    CHECK(set_combat(s, &v, "uses", "7:1:1") && set_combat(s, &v, "preset", "unknown"));
    // A saved character can have fractional TP. A roster-only edit must not round it.
    Save fractional = *s;
    unsigned member = v.party[0] - 1;
    float tp = 37.25f;
    memcpy(fractional.bytes + BODY + member * ACTOR_SIZE + TP_OFFSET, &tp, sizeof tp);
    fractional.bytes[PREVIEW + member * PREVIEW_ACTOR_SIZE + 0x1C] = 37;
    fractional.bytes[PREVIEW + member * PREVIEW_ACTOR_SIZE + 0x1D] = 0;
    game_seal(&fractional);
    v = save_values(&fractional);
    if (v.party[1]) {
        uint8_t first = v.party[0];
        v.party[0] = v.party[1];
        v.party[1] = first;
    }
    CHECK(!edit_save(&fractional, &v, &out));
    CHECK(!memcmp(actor(&out, member), actor(&fractional, member), ACTOR_SIZE));
    Save cleared = *s;
    cleared.bytes[FLAGS] |= 8;
    cleared.bytes[CLEARS] = cleared.bytes[0x10] = cleared.bytes[0x33E] = 1;
    game_seal(&cleared);
    CHECK(!check_save(&cleared));
    Values locked = save_values(&cleared);
    CHECK(apply_preset(&cleared, &locked, "guard"));
    locked.members[member].gauge ^= 1;
    CHECK(edit_save(&cleared, &locked, &out));
    printf("OK: %u recruited members, %u techniques, battle roster and HP/TP/gauge transfers\n", count,
           techs);
}

int main(int argc, char **argv) {
    if (argc < 2 || argc > 3) fail("Usage: save_test <slot> [ISO-or-directory]");
    Save original;
    const char *err = read_save(argv[1], &original);
    if (err) fail("%s", err);
    DiscFiles files;
    FILE *disc = open_image(argc == 3 ? argv[2] : DEFAULT_INPUT, "SLPS_251.72", 0xA86BA5E4,
                            ram + 0xFF000, 0x200000, &files);
    fclose(disc);
    r[SP] = 0x4FF000;
    r[RA] = RETURN_PC;
    run_instructions(0x143A38, RETURN_PC, 100000); // retail CRC table initialization
    game_verify(&original);
    grade_test(&original);
    shop_test(&original, argc == 3 ? argv[2] : DEFAULT_INPUT);
    regular_test(&original);
    combat_test(&original, argc == 3 ? argv[2] : DEFAULT_INPUT);
    const unsigned damage[] = {0, 8, PREVIEW, PREVIEW_CRC, PARTY, GRADE, FILE_CRC};
    for (size_t i = 0; i < COUNT(damage); i++) {
        Save copy = original;
        copy.bytes[damage[i]] ^= 1;
        CHECK(check_save(&copy));
    }
    Save copy = original;
    copy.bytes[0x33E] ^= 1;
    game_seal(&copy);
    CHECK(check_save(&copy));
    puts("OK: header, corruption and inconsistent preview rejection");
    return 0;
}
