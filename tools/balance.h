#pragma once
#include "tod2.h"

typedef struct {
    uint32_t addr, old, value;
    const char *note;
} Edit;

// FILE.FPB member 0x1AA0 order. The PSP has different prices AND different rows.
static const struct {
    const char *name;
    uint16_t old, price;
} shop_rows[] = {
    {"Difficulty and titles", 100, 50},
    {"Usage counts", 1000, 200},
    {"Artes", 5000, 1200},
    {"Spells", 5000, 1200},
    {"Enchants", 5000, 800},
    {"Equipment slots", 900, 200},
    {"Instant extensions", 1000, 1000},
    {"Max HP up", 1200, 1200},
    {"Start at 160 HP", 2, 2},
    {"No encounters", 2500, 2500},
    {"Special items", 2000, 200},
    {"Double EXP", 4000, 400},
    {"Half EXP", 50, 50},
    {"Combo EXP", 1500, 1500},
    {"Recipes", 200, 100},
    {"Cooking skill", 800, 200},
    {"Monster book", 10, 10},
    {"Collector book", 10, 10},
    {"World map", 10, 10},
    {"Max items 20", 2500, 200},
    {"Max items 30", 5000, 400},
    {"Playtime", 10, 10},
    {"Battle records", 50, 50},
    {"Chain proc", 700, 100},
};

// Clip to the original difficulty limits in s1 before scaling the signed result
// in hundredths. Both paths join at 2E9088. Keep the existing cap on the balance.
static const Edit grade[] = {
    {0x2E9050, 0x0222102A, 0x0222182A, "slt v1,s1,v0"},
    {0x2E9054, 0x5440000F, 0x1000000C, "b 2E9088"},
    {0x2E9058, 0xAE510034, 0x0223100B, "movn v0,s1,v1"},
    {0x2E9078, 0x54600001, 0x0223280B, "movn a1,s1,v1"},
    {0x2E907C, 0xAE510034, 0x28A3FF38, "slti v1,a1,-200"},
    {0x2E9080, 0x8E420034, 0x2402FF38, "li v0,-200"},
    {0x2E9084, 0x2842FF38, 0x00A3100A, "movz v0,a1,v1"},
    {0x2E9088, 0x10400002, 0x3C05001C, "lui a1,0x1C"},
    {0x2E908C, 0x2402FF38, 0x24A58278, "addiu a1,a1,-0x7D88"},
    {0x2E9090, 0xAE420034, 0x90A81ED5, "lbu t0,0x1ED5(a1) - clears"},
    {0x2E9094, 0x3C02001C, 0x02403021, "move a2,s2"},
    {0x2E9098, 0x3C040030, 0x15000004, "bnez t0,2E90AC"},
    {0x2E909C, 0x24458278, 0x00401821, "move v1,v0"},
    {0x2E90A0, 0x2486A000, 0x00021843, "sra v1,v0,1"},
    {0x2E90A4, 0x8CC30034, 0x04430001, "bgezl v0,2E90AC"},
    {0x2E90A8, 0x8CA22B68, 0x00621821, "addu v1,v1,v0 - nonnegative only"},
    {0x2E90AC, 0x00431021, 0xACC30034, "sw v1,0x34(a2) - result"},
    {0x2E90B0, 0x04410002, 0x8CA22B68, "lw v0,0x2B68(a1)"},
    {0x2E90B4, 0xACA22B68, 0x00431021, "addu v0,v0,v1"},
    {0x2E90B8, 0xACA02B68, 0x0040402A, "slt t0,v0,zero"},
    {0x2E90BC, 0x8CA22B68, 0x0008100B, "movn v0,zero,t0"},
    {0x2E90C8, 0x0082102A, 0x0082402A, "slt t0,a0,v0"},
    {0x2E90CC, 0x54400001, 0x0088100B, "movn v0,a0,t0"},
    {0x2E90D0, 0xACA42B68, 0xACA22B68, "sw v0,0x2B68(a1) - balance"},
};

static const Edit sp[] = {
    {0x2D2198, 0x3C0140A0, 0x3C014000, "Backstep threshold"},
    {0x2D21B4, 0x3C01C0A0, 0x3C01C000, "Backstep debit"},
    {0x2D2054, 0x3C0140C0, 0x3C014000, "Press Guard threshold (PS2: 6)"},
    {0x2D2078, 0x3C01C0C0, 0x3C01C000, "Press Guard debit"},
    {0x2D2248, 0x3C0141A0, 0x3C014140, "Magic Guard threshold"},
    {0x2D243C, 0x3C01BF00, 0x3C01BE99, "Magic Guard drain per tick"},
    {0x2D12BC, 0x3C01C100, 0x3C01C080, "Missed attack"},
    {0x2D1298, 0x2404001E, 0x2404002D, "Double recovery timer: 30 -> 45"},
    {0x2C5888, 0x3C014080, 0x3C0140C0, "Guard recovery with nonzero hit counter"},
    {0x2C5898, 0x3C014100, 0x3C014140, "Guard recovery with zero hit counter"},
};

// Reuse the existing stack reload at 2C5B80 for non-critical hits so that the
// critical path has room to load separate SP and TP constants.
static const Edit critical[] = {
    {0x2C5B38, 0x14820012, 0x14820011, "bne a0,v0,2C5B80"},
    {0x2C5B3C, 0x8FA60020, 0x3C0140A0, "lui at,0x40A0 - 5 TP"},
    {0x2C5B40, 0x3C0140A0, 0x4481A000, "mtc1 at,f20"},
    {0x2C5B44, 0x4481A000, 0x3C014100, "lui at,0x4100 - 8 SP"},
    {0x2C5B54, 0x4600A306, 0x44816000, "mtc1 at,f12"},
};

// Enemy defeat only (2C5F38). Gald = (2 * base * effect) / 100, where base
// is u16 and effect is 0..8 (2C8E4C). Dividing the product by 50 is equivalent
// and frees a slot for the SP call. SP and its snapshot are nonnegative floats,
// so comparing their bit patterns preserves the original restore-to-higher rule.
static const Edit kill_sp[] = {
    {0x2C6338, 0x0040302D, 0x3C014080, "lui at,0x4080 - 4 SP"},
    {0x2C633C, 0x10C0000C, 0x44816000, "mtc1 at,f12"},
    {0x2C6340, 0x24040064, 0x0240202D, "move a0,s2 - attacker"},
    {0x2C6344, 0x8E25021C, 0x1040000A, "beqz v0,2C6370 - no Gald modifier"},
    {0x2C6348, 0x50800001, 0x0000282D, "move a1,zero"},
    {0x2C634C, 0x000001CD, 0x8E28021C, "lw t0,0x21C(s1)"},
    {0x2C6350, 0x94A20056, 0x24090032, "li t1,50"},
    {0x2C6354, 0x8E0300B4, 0x95080056, "lhu t0,0x56(t0)"},
    {0x2C6358, 0x00021040, 0x8E0300B4, "lw v1,0xB4(s0)"},
    {0x2C635C, 0x00461018, 0x01021018, "mult v0,t0,v0"},
    {0x2C6360, 0x7044001A, 0x7049001A, "div1 v0,t1"},
    {0x2C6370, 0xC6400174, 0x8E480174, "lw t0,0x174(s2)"},
    {0x2C6374, 0xC641017C, 0x8E49017C, "lw t1,0x17C(s2)"},
    {0x2C6378, 0x46010034, 0x0109102A, "slt v0,t0,t1"},
    {0x2C637C, 0x00000000, 0x0122400B, "movn t0,t1,v0"},
    {0x2C6380, 0x45030001, 0x0C0B244E, "jal 2C9138 - apply SP rules"},
    {0x2C6384, 0xE6410174, 0xAE480174, "sw t0,0x174(s2) - restore before bonus"},
};

static const Edit tp[] = {
    {0x2D0A54, 0x3C013CA3, 0x3C013CCC, "Passive base: 0.020 -> 0.025"},
    {0x2D0A58, 0x3421D70A, 0x3421CCCD, "Passive base, low half"},
    {0x2D0A40, 0x3C013D75, 0x3C013D99, "Burst bonus: 0.060 -> 0.075"},
    {0x2D0A44, 0x3421C28F, 0x3421999A, "Burst bonus, low half"},
    {0x2C6D28, 0x3C013F80, 0x3C013FA0, "Eligible normal hits"},
};

// Match the existing single-instruction float loads: 0x3F4D0000 = 0.80078125.
static const Edit zone_balanced[] = {
    {0x2C91E4, 0x3C013F00, 0x3C013F4D, "SP positive gain"},
    {0x2C937C, 0x3C014248, 0x3C0142A0, "SP recovery ceiling"},
    {0x2C9454, 0x3C013F00, 0x3C013F4D, "TP positive gain"},
    {0x2C9578, 0x3C014248, 0x3C0142A0, "TP recovery ceiling"},
};

static const Edit zone_off[] = {
    {0x2C91E4, 0x3C013F00, 0x3C013F80, "SP positive gain"},
    {0x2C937C, 0x3C014248, 0x3C0142C8, "SP recovery ceiling"},
    {0x2C9454, 0x3C013F00, 0x3C013F80, "TP positive gain"},
    {0x2C9578, 0x3C014248, 0x3C0142C8, "TP recovery ceiling"},
};
