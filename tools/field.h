#pragma once
#include "balance.h"

// Developer patch only. Every instruction lives in the 2D field overlay. The
// original activation and exit logic stays in place at 2DAD00 and 2DAEB8.
#define JUMP(dest) (0x08000000u | ((dest) >> 2))
#define CALL(dest) (0x0C000000u | ((dest) >> 2))
#define BRANCH(op, from, to) ((op) | (uint16_t)(((to) - (from) - 4) / 4))

static const Edit field_edits[] = {
    // The field loader for party IDs 1..6 uses the cache initialized at 1029E8.
    // Use the unused return stubs immediately before the debug menu to reject a
    // missing cache entry via the viewer's existing load-failure path.
    {0x2DACE0, 0x27BDFFC0, 0x00061880, "sll v1,a2,2 - party ID"},
    {0x2DACE4, 0x03E00008, 0x3C020027, "lui v0,0x27"},
    {0x2DACE8, 0x27BD0040, 0x00431821, "addu v1,v0,v1"},
    {0x2DACEC, 0x00000000, 0x8C62D3BC, "lw v0,-0x2C44(v1) - cache[ID-1]"},
    {0x2DACF0, 0x03E00008, BRANCH(0x10400000,0x2DACF0,0x2DB2D4), "beqz v0,load_failed"},
    {0x2DACF8, 0x03E00008, JUMP(0x1519B8), "j retail party loader"},
    {0x2DACFC, 0x0000102D, 0x00000000, "nop"},

    // The stock menu uses a newly pressed mask for all actions. Use the game's
    // repeat mask for horizontal movement only. Hold L1 or R1 to step by 10.
    {0x2DAF60, 0x30C22000, 0x3C04002E, "lui a0,0x2E"},
    {0x2DAF64, 0x1040000A, 0x948306D6, "lhu v1,0x6D6(a0) - repeat"},
    {0x2DAF68, 0x3C02002E, 0x3063A000, "andi v1,v1,0xA000 - left/right"},
    {0x2DAF6C, 0x3C04002E, BRANCH(0x10600000,0x2DAF6C,0x2DAFC4), "beqz v1,confirm_check"},
    {0x2DAF70, 0x24450898, 0x948506D4, "lhu a1,0x6D4(a0) - held"},
    {0x2DAF74, 0x8C83EAD0, 0x30A5000C, "andi a1,a1,12 - L1/R1"},
    {0x2DAF78, 0x8CA20004, 0x2402000A, "li v0,10"},
    {0x2DAF7C, 0x24420001, 0x24080001, "li t0,1"},
    {0x2DAF80, 0x0043182B, 0x0045400B, "movn t0,v0,a1"},
    {0x2DAF84, 0x14600002, 0x30632000, "andi v1,v1,0x2000"},
    {0x2DAF88, 0xACA20004, 0x00081023, "negu v0,t0"},
    {0x2DAF8C, 0xACA00004, 0x0043400A, "movz t0,v0,v1 - negative for left"},
    {0x2DAF90, 0x30C28000, 0x8C83089C, "lw v1,0x89C(a0)"},
    {0x2DAF94, 0x1040000B, 0x00681821, "addu v1,v1,t0"},
    {0x2DAF98, 0x3C03002E, 0x8C85EAD0, "lw a1,-0x1530(a0) - map count"},
    {0x2DAF9C, 0x3C02002E, 0x28620000, "slti v0,v1,0"},
    {0x2DAFA0, 0x24440898, 0x00654021, "addu t0,v1,a1"},
    {0x2DAFA4, 0x8C65EAD0, 0x0102180B, "movn v1,t0,v0 - wrap left"},
    {0x2DAFA8, 0x8C820004, 0x0065102B, "sltu v0,v1,a1"},
    {0x2DAFAC, 0x2442FFFF, 0x00654023, "subu t0,v1,a1"},
    {0x2DAFB0, 0x0045182B, 0x0102180A, "movz v1,t0,v0 - wrap right"},
    {0x2DAFB4, 0x14600003, BRANCH(0x10000000,0x2DAFB4,0x2DAFC4), "b confirm_check"},
    {0x2DAFB8, 0xAC820004, 0xAC83089C, "sw v1,0x89C(a0)"},

    // Replace the viewer's 500-entry workstation file picker with six retail
    // party slots. Original dispatch at 2DB1DC has already tested left/right.
    {0x2DB1E8, 0x1040000A, 0x8E030000, "lw v1,0(s0) - current party ID"},
    {0x2DB1EC, 0x30C28000, 0x24050001, "li a1,1"},
    {0x2DB1F0, 0x95220000, 0x2464FFFF, "addiu a0,v1,-1"},
    {0x2DB1F4, 0x30420020, 0x24630001, "addiu v1,v1,1"},
    {0x2DB1F8, 0x10400003, 0x0082180A, "movz v1,a0,v0"},
    {0x2DB1FC, 0x8E020000, 0x28620001, "slti v0,v1,1"},
    {0x2DB200, 0x10000002, 0x24040006, "li a0,6"},
    {0x2DB204, 0x2442000A, 0x0082180B, "movn v1,a0,v0"},
    {0x2DB208, 0x24420001, 0x2C620007, "sltiu v0,v1,7"},
    {0x2DB20C, 0xAE020000, 0x00A2180A, "movz v1,a1,v0"},
    {0x2DB210, 0x30C28000, BRANCH(0x10000000,0x2DB210,0x2DB270), "b viewer_load - skip field hook"},
    {0x2DB214, 0x1040000A, 0xAE030000, "sw v1,0(s0)"},

    // Reuse the space freed by the smaller picker, after the field frame is
    // presented. s3 = 1CEE08, s4 = 2E0000, s5 = 1BAEC8 in the caller. The pad
    // edge mask is (old XOR held) AND held, so an exact chord plus a nonzero
    // edge opens once. No extra persistent state or reserved RAM is needed.
    {0x2DB218, 0x3C04002E, 0x38630600, "xori v1,v1,0x600 - L3 + R3 only"},
    {0x2DB21C, 0x95220000, BRANCH(0x14600000,0x2DB21C,0x2DB264), "bnez v1,resume"},
    {0x2DB220, 0x30420020, 0x968306D8, "lhu v1,0x6D8(s4) - new press"},
    {0x2DB224, 0x10400003, BRANCH(0x10600000,0x2DB224,0x2DB264), "beqz v1,resume"},
    {0x2DB228, 0x8E020000, 0x86A30000, "lh v1,0(s5) - pending request"},
    {0x2DB22C, 0x10000002, BRANCH(0x14600000,0x2DB22C,0x2DB264), "bnez v1,resume"},
    {0x2DB230, 0x2442FFF6, 0x8E831AC0, "lw v1,0x1AC0(s4) - field actor"},
    {0x2DB234, 0x2442FFFF, BRANCH(0x10600000,0x2DB234,0x2DB264), "beqz v1,resume"},
    {0x2DB238, 0xAE020000, 0x8E631548, "lw v1,0x1548(s3) - field input lock"},
    {0x2DB23C, 0x3C04002E, BRANCH(0x14600000,0x2DB23C,0x2DB264), "bnez v1,resume"},
    {0x2DB240, 0x8E030000, 0x968306EC, "lhu v1,0x6EC(s4) - field flags"},
    {0x2DB244, 0x8C82FE00, 0x30630044, "andi v1,v1,0x44"},
    {0x2DB248, 0x0062102A, BRANCH(0x14600000,0x2DB248,0x2DB264), "bnez v1,resume"},
    {0x2DB24C, 0x14400003, 0x8E83089C, "lw v1,0x89C(s4) - current map"},
    {0x2DB250, 0x00000000, 0x2C6301E6, "sltiu v1,v1,486"},
    {0x2DB254, 0xAE000000, BRANCH(0x10600000,0x2DB254,0x2DB264), "beqz v1,resume"},
    {0x2DB258, 0x0000182D, 0x00000000, "nop"},
    {0x2DB25C, 0x04610005, CALL(0x2DAD00), "jal original field menu"},
    {0x2DB260, 0x3C02002E, 0x00000000, "nop"},
    {0x2DB264, 0x8C82FE00, 0x86A20000, "resume: lh v0,0(s5) - replay after menu"},
    {0x2DB268, 0x2442FFFF, JUMP(0x2AF340), "j field loop branch"},
    {0x2DB26C, 0xAE020000, 0x28420002, "slti v0,v0,2 - displaced instruction"},

    // The cached loader needs 0x28 bytes of scratch. Grow the caller's 0x60
    // frame by 0x30 so the new scratch space cannot overlap its saved registers.
    {0x2DB118, 0x27BDFFA0, 0x27BDFF70, "addiu sp,sp,-0x90"},
    {0x2DB538, 0x27BD0060, 0x27BD0090, "addiu sp,sp,0x90"},
    {0x2DB2AC, 0x8E040000, 0x8E060000, "lw a2,0(s0) - existing buffer path"},
    {0x2DB2BC, 0x8E040000, 0x8E060000, "lw a2,0(s0) - fresh buffer path"},
    {0x2DB2C0, 0x0000282D, 0x3C02002E, "lui v0,0x2E"},
    {0x2DB2C4, 0x0000302D, 0x8C4406E4, "lw a0,0x6E4(v0) - field work buffer"},
    {0x2DB2C8, 0x03A0382D, 0x3C057000, "lui a1,0x7000 - scratchpad"},
    {0x2DB2CC, 0x0C0B6438, CALL(0x2DACE0), "jal checked party loader"},
    {0x2DB2D0, 0x24080101, 0x27A70060, "addiu a3,sp,0x60"},
    {0x2DB5B8, 0x8C460004, 0x02003021, "move a2,s0 - show party slot"},
    {0x2E81D8, 0x454C4946, 0x74726150, "Party %d/6"},
    {0x2E81DC, 0x73253A20, 0x64252079, "party label"},
    {0x2E81E0, 0x00000000, 0x0000362F, "party label end"},
    {0x2E816C, 0x25282064, 0x38342F64, "Change Map %d/485"},
    {0x2E8170, 0x00002973, 0x00000035, "map label end"},

    // Install the jump last, after the complete destination has been written.
    {0x2AF33C, 0x28420002, 0x968306D4, "lhu v1,0x6D4(s4) - held pad 1 buttons"},
    {0x2AF338, 0x86A20000, JUMP(0x2DB218), "j field hotkey check"},
};

#undef JUMP
#undef CALL
#undef BRANCH
