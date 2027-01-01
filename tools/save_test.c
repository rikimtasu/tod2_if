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
    // Simulate a regular save in memory only. This does not create a playable
    // normal slot from cleared data. Use only initialized records for the test.
    fixture.bytes[FLAGS] &= ~8u;
    unsigned n = 0;
    memset(fixture.bytes + PARTY, 0, MEMBERS);
    for (int i = 0; i < MEMBERS; i++) {
        if (actor(s, i)[0]) fixture.bytes[PARTY + n++] = i + 1;
    }
    memcpy(fixture.bytes + 0x300, fixture.bytes + PARTY, MEMBERS);
    game_seal(&fixture);
    CHECK(!check_save(&fixture));
    v = save_values(&fixture);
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
    puts("OK: synthetic regular slot, party permutation, wallet mirrors and rejected edits");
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
