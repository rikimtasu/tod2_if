#pragma once
#include "balance.h"

// Party AI, state 0. The extra countdown tick at +258 already stops below
// nine. Permit it at the Balanced Zone ceiling too. Keep the initial delay,
// strategy modifiers, actual SP requirement and queued orders intact.
static const Edit teammate_ai[]={
    {0x2D5428,0x3C0142C8,0x3C0142A0,"Decision timer: 80 SP instead of 100"},
    {0x2D5434,0x46000832,0x46010036,"Apply the extra tick at or above the threshold"},

    // 2D8E28 counts wounded allies (a3) using the healer's HP setting,
    // fallen allies (a2), and the lowest HP percentage (s1). 2D8FA8 still
    // checks learned/enabled techniques and TP. Save a2 in the unused stack
    // slot between saved s0 and s1; the technique checks clobber it.
    {0x2D8EF0,0x24020002,0x28E20002,"Fewer than two wounded allies?"},
    {0x2D8EF4,0x14E20007,0x14400006,"Try Resurrection first for two or more; otherwise keep the 40% Cure test"},
    {0x2D8EF8,0x2A220028,0xAFA60008,"Remember fallen allies while checking healing spells"},
    {0x2D8F60,0x1040000A,0x10400003,"If all heals fail, try the existing Raise Dead path"},
    {0x2D8F64,0x2402000F,0x8FA60008,"Restore fallen ally count"},
    {0x2D8F68,0x1000000A,0x10000009,"Return through the regular epilogue"},
    {0x2D8F6C,0xDFBF0020,0x2402000F,"Return Resurrection when it is the only usable heal"}
};

// Enemy and boss selector, in place between the RNG call and action setup.
// s0 = actor, s2 = chosen 28-byte rule, s6 = base of 20-byte actions.
// The rule/phase selector above this block and movement below it stay stock.
// Pass one subtracts weights from roll % 100: once negative, take the first
// affordable action (including the game's normal fallback to action zero).
// Only ordinary even rolls can retry. On a range miss, s1 is already negative:
// scan the same eight slots once more and keep the original if none qualify.
// t5 > 0: stock only; t5 == 0: may retry; t5 == -1: looking for a substitute.
static const Edit opponent_ai[]={
    {0x2DB19C,0x0000882D,0x92540018,"Save rule response mode in s4 across the stock RNG call"},
    // 2DB1A0..A8 still set divisor 100, stride 20 and divide the roll.
    {0x2DB1AC,0x50600001,0xC6000178,"Read TP once"},
    {0x2DB1B0,0x000001CD,0x8E050000,"Current target"},
    {0x2DB1B4,0x0000402D,0x46000064,"Convert TP to integer"},
    {0x2DB1B8,0x26460008,0x00008810,"s1 = roll modulo 100"},
    {0x2DB1BC,0x26470010,0x96420000,"Rule type"},
    {0x2DB1C0,0x00004810,0x322D0001,"Keep odd rolls for repositioning and variety"},
    {0x2DB1C4,0x00000000,0x01A26825,"Keep non-default triggers"},
    {0x2DB1C8,0x80E20000,0x92420007,"High condition byte"},
    {0x2DB1CC,0x01024021,0x01A26825,"Keep one-shot actions"},
    {0x2DB1D0,0x0128182A,0x0145A00A,"Missing target: disable distance checks"},
    {0x2DB1D4,0x50600013,0x10A00004,"Skip distance call for null target"},
    {0x2DB1D8,0x26310001,0x01B46825,"Keep response modes"},
    // Same distance as 2DB4F4. 2C8F88 and its leaf 2C8F68 preserve f1,
    // t2 and t5; the enclosing selector has already saved ra and s1..s7.
    {0x2DB1DC,0x51000011,0x0C0B23E2,"Measure distance with target posture and hitbox offset"},
    {0x2DB1E0,0x26310001,0x0200202D,"Pass actor"},
    {0x2DB1E4,0x80C50000,0x00024103,"t0 = adjusted distance in action units"},
    {0x2DB1E8,0xC6000178,0x44090800,"t1 = available TP"},
    {0x2DB1EC,0x00AA1018,0xAE160268,"Default to action zero"},
    {0x2DB1F0,0x00562821,0xA2000245,"Default action ID"},
    {0x2DB1F4,0xAE050268,0x264C0007,"Last slot = 7"},
    {0x2DB1F8,0x46000064,0x2647FFFF,"Start before the first slot"},
    {0x2DB1FC,0x44020800,0x10EC001C,"Stop after eight slots"},
    {0x2DB200,0x90C30000,0x24E70001,"Advance slot"},
    {0x2DB204,0x00021600,0x80E30010,"Read weight"},
    {0x2DB208,0xA2030245,0x90E60008,"Read action ID"},
    {0x2DB20C,0x00021603,0x02238823,"Subtract weight"},
    {0x2DB210,0x80A40013,0x0621FFFA,"Continue until the roll is covered"},
    {0x2DB214,0x0044102A,0x00CA2018,"Multiply ID by 20"},
    {0x2DB218,0x10400007,0x00962021,"Locate action"},
    {0x2DB21C,0x24020008,0x80820013,"Read TP requirement"},
    {0x2DB220,0x26310001,0x0122102A,"Check affordability"},
    {0x2DB224,0x24C60001,0x1440FFF5,"Skip unaffordable actions"},
    {0x2DB228,0x2A220008,0x84820002,"Maximum distance"},
    {0x2DB22C,0x1440FFE6,0x84850004,"Minimum distance"},
    {0x2DB230,0x24E70001,0x0048702A,"Too far"},
    {0x2DB234,0x24020008,0x0105282A,"Too close"},
    {0x2DB238,0x56220004,0x948F0008,"Action flags"},
    {0x2DB23C,0x82430018,0x01C52825,"Outside the inclusive range"},
    {0x2DB240,0xAE160268,0x31EF0606,"Exclude special movement and relative positioning"},
    {0x2DB244,0xA2000245,0x05A10004,"First pass: keep the original choice as fallback"},
    {0x2DB248,0x82430018,0x0142780A,"Zero maximum: preserve unrestricted action"},
    {0x2DB24C,0x24020003,0x1060FFEB,"Never substitute a zero-weight entry"},
    {0x2DB250,0x14620012,0x00AF2825,"Combine position exclusions and range check"},
    {0x2DB254,0x24020003,0x14A0FFE9,"Retry pass: skip unsuitable actions"},
    {0x2DB258,0x8E050000,0x000F280B,"Keep special movement on the first pass"},
    {0x2DB25C,0x0C0B23E2,0xAE040268,"Commit action pointer"},
    {0x2DB260,0x0200202D,0x15A00003,"Stop for protected rules or after one retry"},
    {0x2DB264,0x00021903,0xA2060245,"Commit matching action ID"},
    {0x2DB268,0x86C20002,0x14A0FFE3,"Search the same rule only on a range miss"},
    {0x2DB26C,0x1040000A,0x240DFFFF,"Mark retry pass"},
    // Preserve the separate mode-3 gate, which tests action ZERO even when
    // the selected move is different. 2DB32C reloads ra before returning.
    {0x2DB270,0x0043102A,0x24020003,"Next AI state"},
    {0x2DB274,0x54400006,0x16820009,"Only mode 3 checks base reach"},
    {0x2DB278,0x82020102,0x86C40002,"Base maximum"},
    {0x2DB27C,0x86C20004,0x10800007,"Unrestricted base"},
    {0x2DB280,0x0062102A,0x86C50004,"Base minimum"},
    {0x2DB284,0x10400005,0x0088202A,"Above maximum"},
    {0x2DB288,0x24020003,0x0105282A,"Below minimum"},
    {0x2DB28C,0x82020102,0x00852025,"Outside base reach"},
    {0x2DB290,0x10400027,0x10800002,"In reach: proceed"},
    {0x2DB294,0xDFBF00A0,0x82040102,"Read original exception flag"},
    {0x2DB298,0x24020003,0x10800024,"Out of reach without exception: return"}
};
