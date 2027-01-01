// Read-only disc checks followed by execution of the generated PNACH in test RAM.
#include "pnach_test.h"

enum {
    MENU = 0x2DAD00, INPUT = 0x2E06D8, HELD = INPUT-4, REPEAT = INPUT-2,
    S3 = 19, S4 = 20, FP = 30,
    FRAME = 0x2AF338, NEXT_FRAME = 0x2AF2A0, TRANSITION = 0x2AF348,
    CHORD = 0x600, PLAYER = 0x2E1AC0, LOCK = 0x1D0350, FLAGS = 0x2E06EC,
    STATE = 0x2E0898, MAP = STATE + 4, MAP_COUNT = 0x2DEAD0,
    REQUEST = 0x1BAEC8, DEST = 0x1BA148, STACK = 0x4FF000,
    UP = 0x1000, RIGHT = 0x2000, DOWN = 0x4000, LEFT = 0x8000,
    CONFIRM = 0x20, CANCEL = 0x40
};

static TestGroup group;
static uint8_t original[FIELD_SIZE];

static void references(const char *name, const uint8_t *image, size_t size, unsigned base) {
    unsigned jumps = 0, pointers = 0, branches = 0;
    for (size_t i = 0; i+4 <= size; i += 4) {
        unsigned word = u32(image+i), pc = base+i, op = word >> 26;
        if (word == MENU) pointers++;
        if ((op == 2 || op == 3) && ((word & 0x03FFFFFF) << 2) == MENU) jumps++;
        if ((op == 1 || (op >= 4 && op <= 7) || (op >= 20 && op <= 23) ||
             (word >> 21) == 0x228) && pc + 4 + 4*(int16_t)word == MENU) branches++;
    }
    printf("%s references to %08X: %u direct jumps/calls, %u branches, %u literal pointers\n",
           name, MENU, jumps, branches, pointers);
}

static void inspect_menu(bool patched) {
    unsigned map = u32(ram+MAP);
    // Stop at UI initialization and resume after it. The field engine would
    // normally supply the pad state, render frames and format the two labels.
    resume_execution(MENU, 0x2DAA28);
    execute(0x2DAD60, 0x2AF468);
    CHECK(r[FP] == r[SP]+0x40 && u32(ram+r[FP]) == 0);
    execute(0x2DADA8, 0x190638);
    CHECK(r[A1] == 0x2E8160 && r[A2] == map);
    CHECK(!strcmp((char *)ram+r[A1], patched ? "Change Map %d/485" : "Change Map %d (%s)"));
    execute(0x2DADD4, 0x190638);
    CHECK(r[A1] == 0x2E8150 && !strcmp((char *)ram+r[A1], "Char Test"));
}

static void start_menu(unsigned map) {
    memset(r, 0, sizeof r);
    r[SP] = STACK;
    r[RA] = 0x110000;
    write32(MAP, map);
    inspect_menu(false);
}

static void press(unsigned buttons, unsigned stop) {
    write16(INPUT, buttons);
    execute(0x2DAE0C, stop);
}

static void navigation(void) {
    CHECK(u32(ram+MAP_COUNT) == 486);
    start_menu(0);
    press(LEFT, 0x2DAE9C);
    CHECK(u32(ram+MAP) == 485);
    press(RIGHT, 0x2DAE9C);
    CHECK(u32(ram+MAP) == 0);
    press(DOWN, 0x2DAE9C);
    CHECK(u32(ram+r[FP]) == 1);
    press(RIGHT, 0x2DAE9C);
    CHECK(u32(ram+MAP) == 0);
    press(UP, 0x2DAE9C);
    CHECK(u32(ram+r[FP]) == 0);
    press(RIGHT, 0x2DAE9C);
    CHECK(u32(ram+MAP) == 1);
    press(CANCEL, 0x2DAE9C);
    execute(0x2DAEA4, 0x2DAEC4); // skip frame presentation
    CHECK(u32(ram+MAP) == 0);
    puts("Change Map: 486 indices; direction, wrap, cursor and cancel checks passed");

    for (unsigned index = 0; index < 486; index++) {
        start_menu(index);
        write16(REQUEST, 0);
        write16(DEST, 0);
        press(CONFIRM, 0x2DAE94); // return from 2B49E8, before actual map loading
        CHECK(u16(ram+REQUEST) == 2 && u16(ram+DEST) == index+6);
        CHECK(u32(ram+REQUEST+8) == 200 && u32(ram+REQUEST+12) == 300);
    }
    puts("Change Map: all 486 selection requests produced IDs 6..491 at (200,300)");
}

static void character_test(void) {
    start_menu(15);
    press(DOWN, 0x2DAE9C);
    press(CONFIRM, 0x2DAFD0);
    CHECK(u32(ram+0x2DFE00) == 500);
    // Follow file selection for slot 1 to the open call. No file is opened.
    r[S0] = STACK;
    write32(STACK, 1);
    execute(0x2DB2BC, 0x177F78);
    CHECK(r[A0] == 0x2E8120 && !memcmp(ram+r[A0], "host0:", 6));
    CHECK(strstr((char *)ram+r[A0], "kyle.slz"));
    puts("Char Test: confirmed dispatch; slot 1 asks for kyle.slz on the development host");
}

static unsigned apply_debug(void) {
    return apply_group(&group, FIELD, FIELD_SIZE, 4);
}

static void patch_checks(const Overlays *images, const char *dir) {
    static char expected[32768];
    size_t len = build_field_patch(original, expected, sizeof expected);
    load_groups(dir, FIELD_PATCH_NAME, expected, len, &group, 1);
    memcpy(ram+FIELD, original, FIELD_SIZE);
    for (unsigned i=0; i<group.count && group.cmd[i].code>>24 == 0xE0; i++) {
        unsigned address = group.cmd[i].data;
        CHECK(address >= FIELD && address < FIELD+FIELD_SIZE);
        ram[address] ^= 1;
        CHECK(!apply_debug());
        ram[address] ^= 1;
    }
    CHECK(apply_debug() == 81);
    CHECK(!apply_debug());
    memcpy(ram+FIELD, images->battle, BATTLE_SIZE);
    CHECK(!apply_debug());
    CHECK(read_scene(2, ram+FIELD, OVERLAY_LIMIT) > 0);
    CHECK(!apply_debug());
    memcpy(ram+FIELD, original, FIELD_SIZE);
    CHECK(apply_debug() == 81);
    CHECK(u32(ram+0x2DACF4) == 0); // delay slot of the missing-cache branch
    CHECK(!strcmp((char *)ram+0x2E81D8, "Party %d/6"));
    puts("OK: field-only patch, every conflict guard, repeat application and overlay reload");
}

static void frame(unsigned held, unsigned edge, unsigned request, unsigned map) {
    memset(r, 0, sizeof r);
    r[SP] = STACK;
    r[S3] = 0x1CEE08;
    r[S4] = 0x2E0000;
    r[S5] = REQUEST;
    write32(PLAYER, 0x400000);
    write32(LOCK, 0);
    write16(FLAGS, 0x8000);
    write16(REQUEST, request);
    write32(MAP, map);
    write16(HELD, held);
    write16(INPUT, edge);
    write16(REPEAT, edge);
}

static void trigger_checks(void) {
    for (unsigned held=0; held<=0xFFFF; held++) {
        frame(held,held,0,17);
        execute(FRAME, held == CHORD ? MENU : NEXT_FRAME);
    }
    for (unsigned request=0; request<=5; request++) {
        frame(CHORD,0,request,17);
        execute(FRAME, request<2 ? NEXT_FRAME : TRANSITION);
        CHECK(r[V0] == (request<2) && r[V1] == request);
        if (!request) continue;
        frame(CHORD,CHORD,request,17);
        execute(FRAME, request<2 ? NEXT_FRAME : TRANSITION);
        CHECK(u16(ram+REQUEST) == request);
    }
    for (int i=0; i<5; i++) {
        frame(CHORD,0x200,0,i==4 ? 486 : 17);
        if (i==0) write32(PLAYER,0);
        if (i==1) write32(LOCK,1);
        if (i==2) write16(FLAGS,4);
        if (i==3) write16(FLAGS,0x40);
        execute(FRAME,NEXT_FRAME);
    }
    // Simulate a full round trip from the new jump through the retail menu
    // prologue/epilogue. Only UI, frame presentation and polling are skipped.
    for (unsigned edge=0x200; edge<=CHORD; edge+=0x200) {
        frame(CHORD,edge,0,17);
        execute(FRAME,MENU);
        CHECK(r[RA] == 0x2DB264);
        inspect_menu(true);
        write16(HELD,RIGHT|4);
        write16(REPEAT,RIGHT);
        press(RIGHT,0x2DAE9C);
        CHECK(u32(ram+MAP) == 27);
        write16(REPEAT,0);
        press(CANCEL,0x2DAE9C);
        execute(0x2DAEA4,NEXT_FRAME);
        CHECK(u32(ram+MAP) == 17 && u16(ram+REQUEST) == 0);
        CHECK(r[SP] == STACK && r[S3] == 0x1CEE08 && r[S4] == 0x2E0000 && r[S5] == REQUEST);
    }
    puts("OK: 65536 pad combinations, either stick first, held chord, field locks and cancel return");
}

static void travel_checks(void) {
    for (unsigned index=0; index<486; index++) {
        frame(CHORD,0x400,0,index);
        execute(FRAME,MENU);
        inspect_menu(true);
        for (unsigned shoulder=0; shoulder<=8; shoulder+=4) {
            unsigned stride = shoulder ? 10 : 1;
            write16(HELD, RIGHT|shoulder);
            write16(REPEAT, RIGHT);
            press(0,0x2DAE9C); // held direction repeating without another edge
            CHECK(u32(ram+MAP) == (index+stride)%486);
            write16(HELD, LEFT|shoulder);
            write16(REPEAT, LEFT);
            press(LEFT,0x2DAE9C);
            CHECK(u32(ram+MAP) == index);
        }
        write16(REPEAT,CONFIRM);
        press(CONFIRM,TRANSITION);
        CHECK(u16(ram+REQUEST)==2 && u16(ram+DEST)==index+6);
        CHECK(u32(ram+REQUEST+8)==200 && u32(ram+REQUEST+12)==300);
        CHECK(r[SP]==STACK && r[V1]==2);
    }
    frame(CHORD,CHORD,0,38);
    execute(FRAME,MENU);
    inspect_menu(true);
    press(DOWN,0x2DAE9C);
    press(CONFIRM,0x2DAFD0);
    // Resume after the stock viewer returns, without running its renderer.
    execute(0x2DAE60,TRANSITION);
    CHECK(u16(ram+DEST)==44 && u16(ram+REQUEST)==2 && r[SP]==STACK);
    puts("OK: 486 patched destinations, repeat, 10-step wrap and Char Test map reload request");
}

static void viewer_checks(void) {
    static uint8_t party[OVERLAY_LIMIT];
    const unsigned cache=0x26D3C0, buffer=0x400000, cursor=0x420000, slot=cursor+4;
    write32(0x2E06E4,buffer);
    for (unsigned id=1; id<=6; id++) {
        size_t n = read_member(0x1A87+id,party);
        CHECK(unpack_type3(party,n,ram+buffer,OVERLAY_LIMIT) > 16);
        CHECK(!memcmp(ram+buffer,"MCD\0",4));
        write32(cache+4*(id-1),0x350000+id*0x10000);
    }
    for (unsigned start=0; start<=6; start++) {
        for (unsigned dir=RIGHT; dir<=LEFT; dir*=4) {
            unsigned id = dir==RIGHT ? (start==6 ? 1 : start+1) : (start<=1 ? 6 : start-1);
            for (unsigned reuse=0; reuse<=1; reuse++) {
                r[SP]=STACK;
                r[A0]=cursor;
                r[A1]=slot;
                r[A2]=0x450000;
                r[A3]=6;
                write32(cursor,1);
                write32(slot,start);
                write16(INPUT,dir);
                write32(0x2E0A74+0x14,reuse);
                write32(0x2E0A74+0xFF0,reuse);
                write32(0x2E0A74+0x28,0);
                execute(0x2DB118,0x1519B8);
                CHECK(u32(ram+slot)==id && r[A2]==id && r[A0]==buffer && r[A1]==0x70000000);
                CHECK(r[SP]==STACK-0x90 && r[A3]==STACK-0x30 && r[RA]==0x2DB2D4);
                resume_execution(0x1519B8,0x18F9A8);
                CHECK(r[A0]==STACK-0x30 && r[A2]==0x28);
                // Bypass memset; stop at the real decompression call.
                execute(0x1519F4,0x10A588);
                CHECK(r[A0]==buffer && r[A1]==0x350000+id*0x10000 && r[A2]==0x70000000);
            }
        }
    }
    write32(cache,0);
    r[SP]=STACK;
    r[A0]=cursor;
    r[A1]=slot;
    r[A2]=0x450000;
    r[A3]=6;
    write32(slot,0);
    write16(INPUT,RIGHT);
    execute(0x2DB118,0x110000);
    CHECK(r[SP]==STACK && u16(ram+0x45000A)==0xFFFF);
    puts("OK: six retail MCDs, slot cycling, both buffer paths, cache lookup, null handling and stack");
}

int main(int argc, char **argv) {
    if (argc > 3 || (argc == 2 && !strcmp(argv[1], "--help"))) {
        printf("Usage: field_test [ISO-or-directory] [patch-directory]\n");
        return argc > 3;
    }
    static Overlays images;
    static uint8_t data[0x200000];
    const char *input = argc > 1 ? argv[1] : DEFAULT_INPUT;
    DiscFiles files;
    FILE *disc = open_image(input, "SLPS_251.72", 0xA86BA5E4, data, sizeof data, &files);
    fclose(disc);
    references("ELF", data, files.exe.length, 0xFF000);
    memcpy(ram+0x100000, data+0x1000, files.exe.length-0x1000);
    read_disc(input, &images);
    size_t len = read_scene(1, ram+FIELD, OVERLAY_LIMIT);
    CHECK(len == FIELD_SIZE && read_member(0x18A0, data) == len);
    CHECK(!memcmp(ram+FIELD, data, len));
    CHECK(u32(ram+0x2DE838) == 0x2E4050 && !strcmp((char *)ram+0x2E4050, "debug.spk"));
    CHECK(u32(ram+0x2DC248) == 0x18A1);
    references("Field overlay", ram+FIELD, len, FIELD);
    memcpy(original, ram+FIELD, len);
    navigation();
    character_test();
    patch_checks(&images, argc > 2 ? argv[2] : FIELD_OUTPUT);
    trigger_checks();
    travel_checks();
    viewer_checks();
    close_disc();
    return 0;
}
