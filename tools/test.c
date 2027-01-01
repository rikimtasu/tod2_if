#include "ee_test.h"

#define CHECK(expr) do { if (!(expr)) fail("Line %d: %s", __LINE__, #expr); } while (0)

enum { PRICES, VICTORY, ECONOMY, CRITICAL, KILL, TP, BALANCED, OFF, GROUPS };
enum { ACTOR = 0x400000, STACK = 0x4FF000, STATE = 0x2FA000, GRADE = 0x1BADE0 };
typedef struct { unsigned code, data; } Command;
static struct { Command cmd[256]; unsigned count; } groups[GROUPS];
static Overlays images;
static uint8_t other[OVERLAY_LIMIT];

static void load_patch(const char *dir) {
    static char text[32768], expected[32768];
    size_t len = build_patch(&images, expected, sizeof expected);
    char *path = join_path(dir, PATCH_NAME);
    FILE *f = fopen(path, "rb");
    if (!f) fail("Run tod2 first to build %s", path);
    free(path);
    CHECK(fread(text, 1, sizeof text, f) == len && !ferror(f));
    fclose(f);
    CHECK(!memcmp(text, expected, len));
    int g = -1;
    for (char *line = strtok(text, "\r\n"); line; line = strtok(NULL, "\r\n")) {
        if (*line == '[') {
            CHECK(++g < GROUPS);
        } else if (!strncmp(line, "patch=", 6)) {
            CHECK(g >= 0 && groups[g].count < 256);
            Command *c = &groups[g].cmd[groups[g].count++];
            CHECK(sscanf(line, "patch=1,EE,%8x,extended,%8x", &c->code, &c->data) == 2);
        }
    }
    CHECK(g == GROUPS-1);
}

// PCSX2 extended commands emitted by the builder: E0 equality/skip, 1 and 2.
static unsigned apply(int g) {
    unsigned writes = 0, i = 0;
    while (i < groups[g].count) {
        Command c = groups[g].cmd[i++];
        if ((c.code >> 24) == 0xE0) {
            CHECK(c.data <= sizeof ram - 2);
            if (u16(ram+c.data) != (uint16_t)c.code) i += (c.code >> 16) & 255;
        } else {
            unsigned addr = c.code & 0x0FFFFFFF;
            if (g == PRICES) {
                CHECK(c.code >> 28 == 1 && addr >= SHOP && addr <= SHOP+SHOP_SIZE-2);
                write16(addr, c.data);
            } else {
                CHECK(c.code >> 28 == 2 && addr >= BATTLE && addr <= BATTLE+BATTLE_SIZE-4);
                write32(addr, c.data);
            }
            writes++;
        }
    }
    CHECK(i == groups[g].count);
    return writes;
}

static void reset(void) {
    memset(ram, 0, sizeof ram);
    memcpy(ram+SHOP, images.shop, SHOP_SIZE);
    memcpy(ram+BATTLE, images.battle, BATTLE_SIZE);
    memset(r, 0, sizeof r);
    memset(fp, 0, sizeof fp);
    r[SP] = STACK;
    write32(ACTOR+0x160, 100); // alive
}

static void guards(void) {
    CHECK(read_member(0x1F77, other) == BATTLE_SIZE);
    CHECK(!memcmp(other, images.battle, BATTLE_SIZE));
    for (int g = 0; g < GROUPS; g++) {
        reset();
        // Simulate a conflicting edit at each guard, including the final one.
        for (unsigned i = 0; i < groups[g].count; i++) {
            Command c = groups[g].cmd[i];
            if ((c.code >> 24) != 0xE0) break;
            CHECK(c.data < sizeof ram);
            ram[c.data] ^= 1;
            CHECK(!apply(g));
            ram[c.data] ^= 1;
        }
        CHECK(apply(g) > 0);
        CHECK(!apply(g));
    }
    // Shorter overlays may leave a stale tail of the last overlay in RAM.
    for (unsigned i = 0x1A8E; i < 0x1AA0; i++) {
        reset();
        size_t n = read_member(i, other);
        memcpy(ram+SHOP, other, n);
        CHECK(!apply(PRICES));
    }
    for (unsigned i = 1; i <= 2; i++) {
        reset();
        size_t n = read_scene(i, other, sizeof other);
        memcpy(ram+BATTLE, other, n);
        for (int g = 1; g < GROUPS; g++) CHECK(!apply(g));
    }
    reset();
    for (int g = 0; g < OFF; g++) CHECK(apply(g));
    CHECK(!apply(OFF));
    puts("OK: disc data, 8 groups, conditional skips, reloads and 20 alternate overlays");
}

static void shop(void) {
    static const unsigned prices[] = {50,200,1200,1200,800,200,1000,1200,2,2500,200,400,
                                     50,1500,100,200,10,10,10,200,400,10,50,100};
    reset();
    CHECK(apply(PRICES) == 13);
    memcpy(other, images.shop, SHOP_SIZE);
    const unsigned menu = 0x29D5B0;
    for (unsigned i = 0; i < COUNT(prices); i++) {
        unsigned price = prices[i], row = 0x29C428+12*i;
        uint16_t p = price;
        memcpy(other+(row+8-SHOP), &p, 2);
        write32(menu+4, GRADE);
        write32(menu+8, 5000);
        write32(GRADE, 500099);
        for (int selected = 1; selected >= 0; selected--) {
            r[A1] = menu;
            r[T1] = menu+0x14+i;
            r[T2] = row;
            execute(0x29C354, selected ? 0x29C3A4 : 0x29C400);
            CHECK(ram[menu+0x14+i] == selected);
            CHECK(u32(ram+menu+8) == 5000 - price*selected);
            CHECK(u32(ram+menu+12) == price*selected);
            if (selected) {
                execute(0x29BD18, 0x29BD4C);
                CHECK(u32(ram+GRADE) == 500099 - price*100);
            }
        }
    }
    // Ignore menu state mutated during execution, but check all data and code.
    CHECK(!memcmp(other, ram+SHOP, menu-SHOP));
    puts("OK: 24 shop rows, prices, flags, selection, refund and checkout");
}

static void counter(void) {
    const unsigned counts[] = {9999,10000,65535,99999,7654320,7654321};
    reset();
    for (unsigned i = 0; i < COUNT(counts); i++) {
        write32(0x1BA118, counts[i]);
        r[SP] = STACK;
        execute(0x2B6490, 0x2B654C);
        CHECK(u32(ram+0x1BA118) == counts[i]+(counts[i]<7654321));
    }
    puts("OK: vanilla battle counter increments past 10,000 and caps at 7,654,321");
}

static int clamp(int x, int min, int max) { return x < min ? min : x > max ? max : x; }

static void victory(void) {
    const int inputs[] = {-5000,-201,-200,-101,-1,0,1,101,599,600,601,10000};
    const int balances[] = {0,48000,9999899};
    const int clears[] = {0,1,99};
    for (int active = 0; active <= 1; active++) {
        reset();
        if (active) CHECK(apply(VICTORY));
        for (int special = 0; special <= 1; special++) {
            for (unsigned i = 0; i < COUNT(inputs); i++) {
                int capped = special ? clamp(inputs[i],-1000,6000) : clamp(inputs[i],-200,600);
                for (unsigned c = 0; c < COUNT(clears); c++) {
                    int result = capped;
                    if (active && !clears[c]) result = capped < 0 ? (capped-1)/2 : capped*3/2;
                    for (unsigned j = 0; j < COUNT(balances); j++) {
                        ram[0x1BA14D] = clears[c];
                        write32(GRADE, balances[j]);
                        write32(GRADE+4, 99);
                        write32(STATE+0x34, inputs[i]);
                        r[S2] = STATE;
                        r[A3] = 2; // difficulty index
                        r[V0] = r[A1] = (uint32_t)inputs[i];
                        execute(special ? 0x2E9028 : 0x2E9064, 0x2E90E4);
                        CHECK((int32_t)u32(ram+STATE+0x34) == result);
                        CHECK((int)u32(ram+GRADE) == clamp(balances[j]+result, 0, 9999900));
                        CHECK((int)u32(ram+GRADE+4) == (result > 99 ? result : 99));
                        CHECK(r[A2] == STATE);
                    }
                }
            }
        }
    }
    puts("OK: signed victory Grade, difficulty caps, record, balance and clear count");
}

static void zones(void) {
    const float inputs[][2] = {{20,8},{49,8},{79,8},{97,8},{45,-4}};
    for (int mode = 0; mode < 3; mode++) {
        reset();
        if (mode) CHECK(apply(mode == 1 ? BALANCED : OFF));
        float factor = mode == 0 ? .5f : mode == 1 ? .80078125f : 1;
        float cap = mode == 0 ? 50 : mode == 1 ? 80 : 100;
        for (int tp = 0; tp <= 1; tp++) {
            unsigned field = ACTOR + (tp ? 0x178 : 0x174);
            for (int side = 0; side < 3; side++) {
                write16(ACTOR+8, side != 0);
                ram[ACTOR+0x14C] = side == 2; // enemy
                for (unsigned i = 0; i < COUNT(inputs); i++) {
                    float start = inputs[i][0], delta = inputs[i][1];
                    write_float(field, start);
                    r[A0] = ACTOR;
                    r[A1] = 0;
                    fp[12].f = delta;
                    execute(tp ? 0x2C93E0 : 0x2C9138, 0x110000);
                    float expected = start+delta;
                    if (expected > 100) expected = 100;
                    if (side == 1 && delta > 0) {
                        expected = start + delta*factor;
                        if (expected > cap) expected = start > cap ? start : cap;
                    }
                    CHECK(read_float(field) == expected);
                }
            }
        }
    }
    puts("OK: vanilla, Balanced and Off SP/TP gains, drains, sides and ceilings");
}

static void rewards(void) {
    reset();
    CHECK(apply(CRITICAL));
    write32(STACK+0x20, 123);
    for (int critical = 0; critical <= 1; critical++) {
        r[A0] = critical ? 9999 : 12;
        r[S5] = ACTOR;
        r[S6] = 8;
        execute(0x2C5B34, 0x2C5B84);
        CHECK(read_float(ACTOR+0x174) == (critical ? 8 : 0));
        CHECK(read_float(ACTOR+0x178) == (critical ? 5 : 0));
        CHECK(r[A2] == 123 && r[S6] == (critical ? 16 : 8));
    }
    const unsigned bases[] = {0,1,49,50,149,65535};
    const float inputs[][2] = {{12.5f,19},{20,15},{98,98},{100,90}};
    for (int active = 0; active <= 1; active++) {
        reset();
        if (active) CHECK(apply(KILL));
        write32(ACTOR+0x400+0x21C, ACTOR+0x800);
        for (unsigned i = 0; i < COUNT(inputs); i++) {
            float current = inputs[i][0], prior = inputs[i][1];
            float expected = (current > prior ? current : prior) + 4*active;
            for (unsigned j = 0; j < COUNT(bases); j++) {
                for (unsigned effect = 0; effect <= 8; effect++) {
                    write16(ACTOR+0x800+0x56, bases[j]);
                    write32(STATE+0xB4, 1000);
                    write_float(ACTOR+0x174, current);
                    write_float(ACTOR+0x178, 42);
                    write_float(ACTOR+0x17C, prior);
                    r[S0] = STATE;
                    r[S1] = ACTOR+0x400;
                    r[S2] = ACTOR;
                    r[V0] = effect;
                    execute(0x2C6338, 0x2C6388);
                    CHECK(u32(ram+STATE+0xB4) == 1000 + 2*bases[j]*effect/100);
                    CHECK(read_float(ACTOR+0x174) == (expected > 100 ? 100 : expected));
                    CHECK(read_float(ACTOR+0x178) == 42);
                }
            }
        }
    }
    puts("OK: critical/ordinary hit, enemy defeat refund, SP cap and Gald adjustment");
}

static void actions(void) {
    reset();
    CHECK(apply(ECONOMY) && apply(TP));
    const struct { unsigned start, allow; float required; } thresholds[] = {
        {0x2D2050,0x2D2070,2}, {0x2D2194,0x2D21B4,2}, {0x2D2244,0x2D2264,12}
    };
    r[S0] = r[S2] = ACTOR;
    for (unsigned i = 0; i < COUNT(thresholds); i++) {
        write_float(ACTOR+0x174, thresholds[i].required-0.25f);
        execute(thresholds[i].start, 0x2D2284);
        write_float(ACTOR+0x174, thresholds[i].required);
        execute(thresholds[i].start, thresholds[i].allow);
    }
    const struct { unsigned start, end; float delta; } costs[] = {
        {0x2D2078,0x2D2088,-2}, {0x2D21B4,0x2D21BC,-2}, {0x2D243C,0x2D244C,-.298828125f},
        {0x2D12BC,0x2D12C8,-4}, {0x2C6D28,0x2C6D34,1.25f}
    };
    for (unsigned i = 0; i < COUNT(costs); i++) {
        execute(costs[i].start, costs[i].end);
        CHECK(fp[12].f == costs[i].delta);
    }
    for (int hits = 0; hits < 2; hits++) {
        ram[ACTOR+0x10F] = hits;
        execute(0x2C5884, 0x2C58A0);
        CHECK(fp[12].f == (hits ? 6 : 12));
    }
    for (int burst = 0; burst <= 1; burst++) {
        write32(ACTOR+0x118, burst ? 0x4000 : 0);
        write_float(ACTOR+0x178, 0);
        write16(ACTOR+0x196, 100);
        r[A0] = ACTOR;
        execute(0x2D0A3C, 0x2D0A80);
        CHECK(read_float(ACTOR+0x178) == (burst ? .1f : .025f));
    }
    r[V0] = 11;
    execute(0x2D1294, 0x2D1344);
    CHECK(ram[ACTOR+0x111] == 45);
    puts("OK: action costs, guard gains, recovery timer, passive and normal-hit TP");
}

int main(int argc, char **argv) {
    read_disc(argc > 1 ? argv[1] : DEFAULT_INPUT, &images);
    load_patch(argc > 2 ? argv[2] : DEFAULT_OUTPUT);
    guards();
    close_disc();
    shop();
    counter();
    victory();
    zones();
    rewards();
    actions();
    return 0;
}
