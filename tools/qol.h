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

// SCED 1938 loops over IDs 1..6 but passes Kyle to E0 1B on every pass.
// PSP passes variable 24 2A (halfword at 1CEE08 + 42A). Resolve it in
// the award handler instead of growing the two one-byte script operands.
// s0 = 1D0000 here. Only this map has text - script == FB2. Use the
// zero padding between .vutext and .data in the resident load segment.
static const Edit finance_titles[]={
    {0x1B6540,0,0x30A800FE,"andi t0,a1,0xFE - pair of finance titles"},
    {0x1B6544,0,0x39080064,"xori t0,t0,0x64"},
    {0x1B6548,0,0x38890001,"xori t1,a0,1 - require Kyle"},
    {0x1B654C,0,0x01094025,"or t0,t0,t1"},
    {0x1B6550,0,0x15000009,"bnez t0,award"},
    {0x1B6554,0,0x8E080490,"lw t0,0x490(s0) - SCED base"},
    {0x1B6558,0,0x8E090498,"lw t1,0x498(s0) - text base"},
    {0x1B655C,0,0x01284823,"subu t1,t1,t0"},
    {0x1B6560,0,0x39290FB2,"xori t1,t1,0xFB2 - finance minister map"},
    {0x1B6564,0,0x15200004,"bnez t1,award"},
    {0x1B6568,0,0x9608F232,"lhu t0,-0xDCE(s0) - current character"},
    {0x1B656C,0,0x2509FFFF,"addiu t1,t0,-1"},
    {0x1B6570,0,0x2D290006,"sltiu t1,t1,6"},
    {0x1B6574,0,0x0109200B,"movn a0,t0,t1 - use IDs 1 through 6"},
    {0x1B6578,0,JUMP(0x154CA0),"award: j original title routine"},
    {0x1B657C,0,0,"nop"},
    {0x127CF4,CALL(0x154CA0),CALL(0x1B6540),"Use the finance minister's loop variable for both awards"}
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

// The action enchant for Senkou Bappa (technique 22, battle ID 86h) is
// Final Prayer. 2CEF14 checks enchant 20, 2CF5AC records its active effect,
// and the effect's first word is the actor pointer set by 2CA10C. Only give
// that actor the same hit marker as the other mystic artes. Keep the normal
// hit calculation for the initiating arte, including its last hit.
static const uint32_t prayer_code[]={
    0x92A20149,0x38420002, // Loni, zero-based index 2
    0x1440000D,0x3C020030, // bnez v0,return
    0x8C42B748,0x1040000A, // no active finisher
    0x92A1014C,0x14200008, // enemy actor
    0x8C420000,0x14550006, // different owner
    0x8EA20224,0x10400004, // no active technique record
    0x24010016,0x90420000, // technique ID
    0x50410001,0x24030064, // beql v0,at,return; li v1,100
    0x03E00008,0x24020064  // original comparison operand
};
static const Edit prayer_sites[]={
    {0x2C4F6C,0x82E3000F,CALL(0x210010),"Final Prayer: use the retail mystic arte hit check"},
    {0x2C4F70,0x24020064,0x82E3000F,"Keep the move's own accuracy marker by default"}
};

// The restaurants are field SCED scripts, distinct from the SCFOM quiz.
// Intercept the shared map setup before initial execution or relocation.
// Match SCED plus both code/text offsets, which are unique across the disc.
// These are literal operands; branches, rewards and stored scores stay put.
static const uint32_t restaurant_code[]={
    0x1220001D,0x35294353, // null: return; finish building 'SCED'
    0x8E280000,0x1509001A, // magic
    0x8E280004,0x8E290008, // code and text offsets
    0x390A0070,0x1540000B, // try sushi if not the serving map
    0x392A2BE1,0x15400014, // require serving string table
    0x240A0083,0xA22A1120, // Harold can carry three dishes
    0xA22A10D8,             // Reala can carry three too
    0x240A0082,0xA22A11D2, // last stage: character index + 2 customers
    0x240A0032,0xA22A11A1, // patience bases: 45 and 40 -> 50 seconds
    0x1000000C,0xA22A11EE,
    0x390A003A,0x15400009, // sushi code offset
    0x392A1D2F,0x15400007, // sushi text offset
    0x240A002D,             // reduce the time penalty per character 60 -> 45
    0xA22A04BC,0xA22A050C,0xA22A055E,
    0x240A0084,0xA22A05AD,0xA22A05B7, // four input symbols instead of six
    JUMP(0x11BAE0),0        // original call; keep caller's return address
};
static const Edit restaurant_sites[]={
    {0x11E244,0x0C046EB8,CALL(0x210058),"PSP-style serving and sushi difficulty"},
    {0x11E248,0,0x3C094445,"Begin SCED signature check"}
};

// World scene only. Scale the forward and reverse throttle together. Keep
// the central terrain test, all 96 perimeter checks and obstacle rejection.
// The landing attempt and the warning reset must use the same thresholds.
static const Edit airship[]={
    {0x2D139C,0x3C01437F,0x3C01434C,"Flight throttle divisor 255 -> 204"},
    {0x2D17E4,0x3C014020,0x3C014000,"Landing inner radius 2.5 -> 2"},
    {0x2D1840,0x3C014060,0x3C014040,"Landing outer radius 3.5 -> 3"},
    {0x2D19C0,0x3C014160,0x3C0141A0,"Allow descent from 20 height units instead of 14"},
    {0x2D1B74,0x3C014020,0x3C014000,"Recheck inner radius"},
    {0x2D1BD0,0x3C014060,0x3C014040,"Recheck outer radius"},
    {0x2D1D5C,0x3C014160,0x3C0141A0,"Recheck altitude"}
};

// Third Barbatos encounter, EN member 2001:1. The copied template size and
// AI table offset identify the encounter independently of scaled stats. Only
// the two cast and three move-response rows have their weights changed. The
// retail selector falls back to action zero if the roll exceeds the row sum.
static const uint32_t counter_code[]={
    0x3A810B20,0x1420000E,0x8E010054, // s4 == 2848 and table at +910
    0x38210910,0x1420000B,0x3C01001C,
    0x9021E2E9,0x2C210002,0x10200007, // Easy and Normal only
    0x24010032,                        // 50 of 100 rolls
    0xA20109C8,0xA20109E4,0xA2010A00,0xA2010A1C,0xA2010A38,0,
    JUMP(0x2E8810),0
};
static const Edit counter_sites[]={
    {0x2E857C,0x100000A4,JUMP(0x213E08),"Barbatos III: reduce guaranteed response weights on Easy and Normal"}
};

// Poll the stock skit candidate list only while the script/input gates at
// 11C270..11C280 permit Select. Play the menu cue used at 1116D0 once on
// a change to a nonzero candidate. Never call the skit-start routine here.
enum { SKIT_FN=0x213D68, SKIT_POLL_RETURN=SKIT_FN+13*4, SKIT_RANDOM=SKIT_FN+28*4 };
static const uint32_t skit_code[]={
    0x10400003,0x3C08001C,           // 0: no Select -> consider a notification
    JUMP(0x11C298),0,                 // normal request, including special skits
    0x9108A14E,0x9269EF64,           // 4: no-chat flag and field frame counter
    0x31080080,0x3129003F,0x01094025,
    0x15000010,0,                     // busy, or not the 64th frame
    CALL(0x129510),0,                 // 11: returns here at SKIT_POLL_RETURN
    0x3C080021,0x95093E04,           // 13: previously noticed skit ID
    0x1122000A,0xA5023E04,           // same ID -> done; remember this ID
    0x10400008,0,                     // no eligible skit -> done
    CALL(0x139938),0x3404FFFF,        // allocate a retail sound channel
    0x304400FF,0x24050060,0x0000302D,
    CALL(0x1374C8),0x24070001,
    JUMP(0x11C370),0,                 // 26: resume ordinary field update
    0x8FA20080,0x3C010021,           // 28: saved caller of the skit picker
    0x34210000|(SKIT_POLL_RETURN&65535),
    0x14410003,0,                     // real request -> retail random selection
    0x03E00008,0x0000102D,            // preview only: use first without a roll
    JUMP(0x190540),0,0,0,0            // last word: ID and reserved zero terminator
};
static_assert(SKIT_FN+sizeof skit_code==0x213E08);
static const Edit skit_sites[]={
    // The five strings in this area normally pass through sprintf on their
    // way to the disabled logger. Point those format arguments at the empty
    // string after the ID, never at executable instructions.
    {0x13878C,0x24E53D80,0x24E53E07,"Redirect unused HD diagnostic"},
    {0x1387CC,0x25053D98,0x25053E07,"Redirect unused SQ diagnostic"},
    {0x138820,0x25253DB0,0x25253E07,"Redirect unused BD diagnostic"},
    {0x1388C4,0x24E53DC8,0x24E53E07,"Redirect unused sound diagnostic"},
    {0x138A98,0x24E53DF0,0x24E53E07,"Redirect unused sound bank diagnostic"},
    {0x1296FC,0x0C064150,CALL(SKIT_RANDOM),"Preserve normal skit RNG and skip preview rolls"},
    {0x11C290,0x30420100,JUMP(SKIT_FN),"Check for a newly available skit"},
    {0x11C294,0x10400036,0x30420100,"Retain Select input"}
};

// Local script intervals only. Script text offsets below are unique across
// all 461 retail SCED files. Keep the original play clock and save timestamps.
enum { TIME_FN=0x210108, SMITH_FN=0x20FED0, SEED_FN=0x210788, SEED_LATE=0x213E50 };
#define TO(op,pc,dest) ((op)|(uint16_t)(((int)(dest)-(int)(pc)-4)/4))
static const uint32_t time_code[]={
    0x1220000B,0x240920D7,           // no script; blacksmith's text offset
    0x8E280008,TO(0x11090000,TIME_FN+12,SMITH_FN),
    0x24094C2B,TO(0x11090000,TIME_FN+20,SEED_FN),
    0x2409215A,0x15090004,           // Hope Town only
    0x24092328,0xA2290FA7,0x00094A02,0xA2290FA8, // 18,000 -> 9,000 frames
    JUMP(0x126B10),0
};
static const uint32_t smith_code[]={
    0x24090091,0xA22913F5,0x240900F4,0xA22913F6, // elapsed / 1000 -> / 500
    0x24090090,0xA229186D,0x24090080,0xA229186E, // commission factor 256 -> 128
    JUMP(0x126B10),0
};
static const uint32_t seed_code[]={
    // Keep the inclusive/exclusive boundaries paired in all three branches.
    0x2409003D,0xA229151A,0xA2291875, // 31999 -> 15871
    0x2409003E,0xA2291533,0xA2291721,0xA22918A4, // 32000 -> 15872
    0x2409007C,0xA229153C,0xA229172A,0xA22918AD, // 63999 -> 31999
    0x2409007D,0xA2291555,0xA2291751,0xA22918DC, // 64000 -> 32000
    JUMP(SEED_LATE),0x240900A1
};
static const uint32_t seed_late_code[]={
    // 162000 -> 96464. The final 216000 deadline stays unchanged.
    0xA229155C,0xA2291575,0xA2291758,0xA229177F,0xA22918E3,
    JUMP(0x126B10),0xA2291912
};
#undef TO
#undef JUMP
#undef CALL
