#pragma once
#include "balance.h"
#define JUMP(dest) (0x08000000u | ((dest) >> 2))
#define CALL(dest) (0x0C000000u | ((dest) >> 2))

// SLPS-25172 startup and shutdown status strings are passed to the empty
// logging function 14DB80. Leave the two formatted strings at FD38..FD77
// alone. Keep helpers in resident memory; never branch into another overlay.
enum { ENCOUNTER_FN=0x20FCA0, POWER_FN=0x20FD78, STUN_FN=0x20FDC0,
       RUN_FN=0x20FDF0, GAUGE_FN=0x20FE40, CANCEL_FN=0x20FEB0,
       DIALOGUE_FN=0x20FF00, MISS_FN=0x20FF30, TOTAL_FN=0x20FF60,
       HEAL_FN=0x20FF90 };

// 23C494 is player 1 held (10AFC8), 23C498 is newly pressed (10B048).
// Read the chord before the encounter-enable check so it works while still.
static const uint32_t encounter_code[]={
    0x3C080024, // lui t0,24
    0x9509C494, // lhu t1,held(t0)
    0x3929020C, // xori t1,t1,L1|R1|L3
    0x1520000A, // bnez t1,resume
    0x9509C498, // lhu t1,pressed(t0)
    0x11200008, // beqz t1,resume
    0x3C080021, // lui t0,21
    0x9109FD30, // lbu t1,rate(t0)
    0x25290001, // addiu t1,t1,1
    0x2D2A0003, // sltiu t2,t1,3
    0x000A480A, // movz t1,zero,t2
    0xA109FD30, // sb t1,rate(t0)
    0xA100FD31, // sb zero,remainder(t0)
    0,
    JUMP(0x11DAAC),0x26508278, // resume: s0 = game state
    // 20FCE0. Preserve stock bottle scaling and both suppression flags.
    0x3C080021,0x9109FD30, // load rate
    0x240A0002,0x152A0003, // bne t1,t2,enabled
    0x30420018,             // andi v0,v0,18
    JUMP(0x11DC58),0,       // off: no threshold check, including pending rolls
    0x11200007,0x910AFD31, // normal: keep increment; half: track odd steps
    0x14400005,0,           // skip fraction update on suppression
    0x022A8821,0x322A0001, // addu s1,s1,t2; andi t2,s1,1
    0xA10AFD31,0x00118843, // sb t2,remainder; sra s1,s1,1
    JUMP(0x11DB7C),0x0002880B, // movn s1,zero,v0: suppress increment when flagged
    0,0,0,0 // FD30: rate=normal, carry=0
};
static const Edit encounter_sites[]={
    {0x11DAA4,0x3C12001C,JUMP(ENCOUNTER_FN),"Read encounter chord"},
    {0x11DAA8,0x26508278,0x3C12001C,"Preserve game-state base"},
    {0x11DB74,0x30420018,JUMP(ENCOUNTER_FN+64),"Scale encounter distance"},
    {0x11DB78,0x14400004,0,"Delay slot"}
};

// Called only in the non-spell arm of 2C4BF8. Scale the attack input by
// 21/16. Apply 13/16 P.DEF on Normal and above, keeping the original floor.
static const uint32_t power_code[]={
    0x86A40188,0x92A2014C, // lh a0,ATK(s5); lbu v0,team(s5)
    0x1440000C,0x9242014C, // bnez v0,done; lbu v0,team(s2)
    0x1040000A,0x24020015, // beqz v0,done; li v0,21
    0x00822018,0x00042103, // mult a0,a0,v0; sra a0,a0,4
    0x3C02001C,0x9042E2E9, // config.difficulty
    0x10400004,0x2402000D, // beqz v0,done; li v0,13
    0x00621818,0x24630008,0x00031903, // rounded P.DEF
    0x03E00008,0x24020031  // jr ra; li v0,49
};
static const Edit power_sites[]={
    {0x2C4CA4,0x24020031,CALL(POWER_FN),"Physical attack scaling"},
    {0x2C4CA8,0x86A40188,0x8643018A,"Read original P.DEF"},
    {0x2C4CB0,0x8643018A,0,"Use scaled P.DEF"}
};
static const uint32_t stun_code[]={
    0x9283000D,0x9245014C, // lbu v1,reaction(s4); lbu a1,team(s2)
    0x14A00007,0x9225014C, // skip enemy attackers
    0x10A00005,0x9285000B, // skip party targets; read damage class
    0x38A50003,0x10A00002,0x00032882, // skip spell, compute quarter
    0x00651821,0x03E00008,0
};
static const Edit stun_sites[]={
    {0x2C6AD0,0x9283000D,CALL(STUN_FN),"Physical stagger input +25%"}
};

static const uint32_t run_code[]={
    0x8602019E,0x9201014C,0x14200004,0x24010013, // forward/back movement factor
    0x00411018,0x24420008,0x00021103,
    0x03E00008,0,
    0x8604019E,0x9201014C,0x14200004,0x24010013,
    0x00812018,0x24840008,0x00042103,
    0x03E00008,0
};
static const Edit run_sites[]={
    {0x2D0EA4,0x8602019E,CALL(RUN_FN),"Party movement factor 19/16, first direction"},
    {0x2D0F08,0x8604019E,CALL(RUN_FN+36),"Party movement factor 19/16, second direction"},
    {0x2D21F4,0x24080020,0x2408001C,"Backstep timer 32 -> 28"}
};

// Accumulate one extra point per four regular physical hits, per party ID.
// The final two words are volatile counters; they are never written to a save.
static const uint32_t gauge_code[]={
    0x9082014C,0x1440000C,0x90830149, // enemy: stock gain
    0x2C620008,0x10400009,0x3C020021, // reject index >= 8
    0x00431021,0x9043FEA8, // t = fractions[actor]
    0x24630001,0x30630003,0xA043FEA8,
    0x24020002,0x0043280A,0, // movz a1,v0,v1
    JUMP(0x2C95C8),0,
    // State 5 only. Cut four remaining frames without going below one.
    0x9082014C,0x14400005,0x84830152,
    0x28620005,0x14400002,0x2463FFFC,0xA4830152,
    JUMP(0x2C95C8),0,0,0,0
};
static const Edit gauge_sites[]={
    {0x2C51B0,0x0C0B2572,CALL(GAUGE_FN),"Physical SBM gain: +1 every fourth party hit"},
    {0x2C5198,0x24050005,0x24050006,"Critical SBM gain: 5 -> 6"},
    {0x2C5218,0x0C0B2572,CALL(GAUGE_FN+64),"Successful Press Guard: shorter party recovery"},
    {0x2C521C,0x24050002,0x24050004,"State 5 defense: 8+2 -> 8+4"}
};

// State 10 player input: permit the four preceding frames at the existing
// link test. Keep the zero sentinel, action legality and SP/TP checks.
static const uint32_t cancel_code[]={
    0x00621023,0x2C420005, // sltiu v0,cancelFrame-currentFrame,5
    0x10400003,0x0220202D,
    JUMP(0x2CFFEC),0,
    JUMP(0x2CFFCC),0
};
static const Edit cancel_sites[]={
    {0x2CFFC0,0x82220293,JUMP(CANCEL_FN),"Four extra input frames before the link point"},
    {0x2CFFC4,0x10430009,0x82220293,"Read current animation frame"}
};

// 151238 reads six-byte secondary enchant rows. Only reduce SP, preserving
// TP, rank discounts, trigger conditions, spell rows and 100-SP finishers.
static const Edit extension[]={
    {0x1F3CE4,0x18181E00,0x12181E00,"Effect 24: 24 -> 18 SP"},
    {0x1F3CEC,0x0004211A,0x00041A1A,"Effect 26: 33 -> 26 SP"},
    {0x1F3CF0,0x2A192800,0x20192800,"Effect 25: 42 -> 32 SP"},
    {0x1F3CF8,0x00010A1B,0x0001081B,"Effect 27: 10 -> 8 SP"},
    {0x1F3CFC,0x0A1C2800,0x081C2800,"Effect 28: 10 -> 8 SP"},
    {0x1F3D04,0x0002141D,0x0002101D,"Effect 29: 20 -> 16 SP"},
    {0x1F3D10,0x00031E1F,0x0003181F,"Effect 31: 30 -> 24 SP"}
};

// Subtracting an old title from an already clamped byte is lossy. Start with
// the immutable growth table at 1BE3F8 + 512*(id-1) on every title switch.
// Preserve earned stats, replace only future growth, saturate before sb.
static const Edit title_clamp[]={
    {0x1545B0,0x24475120,0x00121240,"sll v0,s2,9 - actor profile stride"},
    {0x1545BC,0x37A8000E,0x3C08001C,"lui t0,1C"},
    {0x1545C4,0,0x01024021,"addu t0,t0,v0"},
    {0x1545C8,0x85030000,0x9102E1F8,"Read original character growth"},
    {0x1545CC,0x80C20000,0,"Ignore drift in the previous growth byte"},
    {0x1545D4,0x00431023,0,"Apply only the new title modifier"},
    {0x1545D8,0x84E50002,0x2405007F,"Largest positive signed growth byte"},
    {0x1545DC,0x84E30004,0x0000182D,"Growth has no fixed-point shift here"},
    {0x1545F0,0x84E20000,0x0000102D,"Lower bound zero"},
    {0x15460C,0x24E70006,0,"No total-stat limits table"},
    {0x154614,0x25080004,0x25080001,"Next original growth byte"}
};

// A one-slot recipe fills a missing secondary candidate with the primary
// effect at rank minus one. Retain its rank. The duplicate filter and retail
// slot sorter at 155348..155374 remain in control of the final two slots.
static const Edit refine[]={
    {0x1552F0,0x2442FFFF,0,"Retain inherited synthesis slot rank instead of subtracting one"}
};

// Only the item 432 revival path calls 2E7E08. The stock remove-from-bag,
// unequip-to-bag sequence creates a spare when there was none and can fail
// at capacity. Consume the equipped six-byte record directly, then refresh
// the character with the same helper as level changes. 2B5D14 sets +4C to
// the party record +34, so +198 is equipment position seven at actor +1CC.
static const Edit doll[]={
    {0x2E7E2C,0x0000282D,0xA4800198,"Consume equipped Rebirth Doll"},
    {0x2E7E30,0x0C054994,0xA480019A,"Clear effects"},
    {0x2E7E34,0x24840198,0x10000006,"Skip inventory transfers"},
    {0x2E7E38,0x10400005,0xA480019C,"Clear effect ranks"},
    {0x2E7E5C,0x24060007,0x24060200,"Refresh flags"},
    {0x2E7E70,0x08055072,JUMP(0x154658),"Recalculate equipment stats"}
};

// Enemy tactics condition 0x80000 checks the target's X coordinate against
// the same zone boundary as SP/TP. Give that condition the front-side result.
static const Edit tactics[]={
    {0x2DADE4,0x0083380B,0,"Enemy AI: ignore target crossing the right-side boundary"}
};

// The message printer uses the raw held mask (10AFA8), not the field pad
// repeat mask. Keep the stock no-acceleration flag and all choice/confirm code.
static const uint32_t dialogue_code[]={
    0x8E010004,0x30210004, // message flags & 4
    0x14200005,0x24420001, // locked: normal tick
    0x3C010024,0x9421C45C, // raw P1 held
    0x30210002,0x00411021, // R2 contributes two extra ticks
    JUMP(0x111424),0xA6020100
};
static const Edit dialogue_sites[]={
    {0x11141C,0x24420001,JUMP(DIALOGUE_FN),"Accelerate automatic message waits while holding R2"},
    {0x111420,0xA6020100,0,"Delay slot"},
    {0x1118C4,0x30420040,0x30420042,"Accept R2 alongside Cross for fast glyph display"},
    {0x111A20,0x30420040,0x30420042,"Accept R2 for printing the rest of the page"}
};

// Optional PNACH only. State 14 + request 14 exits casting, clears the cast
// counter and enters recovery. Leave completed spell timing and cost alone.
static const Edit quick_cancel[]={
    {0x2D15D0,0x24020010,0x24020008,"Cancelled cast recovery 16 -> 8 frames"}
};

// State 10 exits through this debit only when the hit counter is zero. A
// normal swing has no technique pointer. Keep the original SP debit and Grade.
static const uint32_t miss_code[]={
    0x8E020224,0x10400007,0x9203014C, // no record
    0x14600005,0,                      // enemy
    0x94430006,0x2C61270E,0x00611821, // uses += uses < 9998
    0xA4430006,JUMP(0x2C9138),0
};
static const Edit miss_sites[]={
    {0x2D12C8,0x0C0B244E,CALL(MISS_FN),"Award one use on a missed party arte"}
};

// Victory renderer, immediately before GRADE %s%d.%02d. Change the display
// inputs only; do not replace the signed result or its animation counter.
static const uint32_t total_code[]={
    0x3C030024,0x9463C494,0x30630004, // P1 L1 held
    0x10600004,0x8E450034,           // normal sign from final battle result
    0x3C03001C,0x8C67ADE0,0x0000282D, // current balance, positive sign
    JUMP(0x2EA16C),0x24030064
};
static const Edit total_sites[]={
    {0x2EA160,0x86470038,JUMP(TOTAL_FN),"Hold L1 on results to view current total Grade"},
    {0x2EA164,0x24030064,0x86470038,"Retain animated battle result"}
};

// Use cross multiplication so the 75% healing boundary is inclusive, even
// for max HP not divisible by four. The existing target check still applies.
static const uint32_t heal_code[]={
    0x00452821,0x00031880,0x00A3182B, // a1=3*max, v1=4*current, above?
    0x14600003,0x0200202D,
    JUMP(0x2D1B14),0,
    JUMP(0x2D1B20),0
};
static const Edit heal_sites[]={
    {0x2D1B04,0x00021042,JUMP(HEAL_FN),"Healing spell credit through 75% HP"},
    {0x2D1B08,0x0062182B,0x00022840,"Double target max HP"}
};
static const Edit gear_delay[]={
    {0x2E4604,0x240800B4,0x24080001,"Activate equipment immediately; retain result-screen swap marker"}
};
static const Edit loni[]={
    {0x2CED44,0x24050002,0x384200D8,"Check deck brush weapon ID 216"},
    {0x2CED4C,0x384200D8,0x0002180B,"Only permit comedy finisher with the deck brush"},
    {0x2CED54,0x00A2A80A,0x24150002,"Retain the deck brush's one-in-two roll"}
};
static const Edit judas[]={
    {0x2CED98,0x24030005,0x24030002,"Judas hidden finisher: one in two"},
    {0x2CEDBC,0x2442FFFE,0x2442FFFF,"Require one previous clear"},
    {0x2CEDC0,0x2C420059,0x2C420063,"Allow clear counts 1 through 99; preserve story check"}
};

// Map by option, not position. PSP BOOT.BIN has 29 rows from file offset
// 26D2F8. No PSP-exclusive flags are introduced in the 24-row PS2 menu.
static const uint16_t portable_prices[]={100,500,3000,3000,2000,500,500,600,2,2,500,1000,
                                         50,500,200,500,10,10,10,500,1000,10,50,200};
static_assert(COUNT(portable_prices)==COUNT(shop_rows));

// PSP-style loss relief. Keep the original positive award and difficulty
// clipping. Signed shifts round odd negative hundredths down.
static const Edit portable_grade[]={
    {0x2E9098,0x3C040030,0x02403021,"Use the result structure"},
    {0x2E90A0,0x2486A000,0x8CC30034,"Read signed award"},
    {0x2E90A4,0x8CC30034,0x04620001,"Only negative awards"},
    {0x2E90A8,0x8CA22B68,0x00031843,"Halve the loss"},
    {0x2E90AC,0x00431021,0xACC30034,"Update displayed result"},
    {0x2E90B0,0x04410002,0x8CA22B68,"Current balance"},
    {0x2E90B4,0xACA22B68,0x00431021,"Apply award"},
    {0x2E90B8,0xACA02B68,0x0040402A,"Test underflow"},
    {0x2E90BC,0x8CA22B68,0x0008100B,"Minimum balance zero"},
    {0x2E90C8,0x0082102A,0x0082402A,"Test overflow"},
    {0x2E90CC,0x54400001,0x0088100B,"Clamp to original cap"},
    {0x2E90D0,0xACA42B68,0xACA22B68,"Store new balance"}
};
static const uint32_t penalty_code[]={0x00040843,JUMP(0x2E29B8),0x00411021};
static const Edit penalty_sites[]={
    {0x2E29B0,0x8E622B68,JUMP(0x20FFC0),"Halve non-victory Grade losses"},
    {0x2E29B4,0x00441021,0x8E622B68,"Load original balance"}
};

// A valid 0x3FD88 resume payload normally goes through states 283C/28A0
// (request removal, wait for the card), then reports success at 13FAB0.
// Route the existing CRC match straight to that success block. Leave the
// bad-CRC path, regular slot load and explicit deletion handler untouched.
static const Edit keep_resume[]={
    {0x13F9D8,0x10620009,0x10620035,"Keep a successfully loaded suspend save on the card"}
};

// FILE.FPB 1FFF, part 1, EN status record at +920. Adjust the copied
// template before difficulty scaling (151298), so current and maximum HP
// agree. Check level and adjacent stats too: another enemy has 200,000 HP.
static const uint32_t fortuna_code[]={
    0x8C820018,0x3C030003,0x34630D40, // base HP == 200000
    0x1443000A,0x90820017,           // level == 120
    0x24030078,0x14430007,0x8C82001C,
    0x3C030168,0x3463076C,0x14430003, // neighboring pair 1900,360
    0x3C020002,0x344249F0,0xAC820018, // base HP = 150000
    JUMP(0x151298),0
};
static const Edit fortuna_sites[]={
    {0x2E8574,0x0C0544A6,CALL(0x20FFD0),"Fortuna: 75 percent base HP before difficulty scaling"}
};
#undef JUMP
#undef CALL
