#include "pnach_test.h"

enum { PRICES, VICTORY, ECONOMY, CRITICAL, KILL, TP, BALANCED, OFF,
       POWER, STUN, RUN, GAUGE, CANCEL, RATE, DIALOGUE, EXTEND, REFINE, TACTICS,
       TEAMMATE_AI, OPPONENT_AI, MISS, TOTAL, INSTANT, LONI, PRAYER, SKIT, TITLE, FINANCE, DOLL, HEAL,
       JUDAS, PENALTY, RESUME, FORTUNA,
       RESTAURANTS, BARBATOS, INTERVALS, PSHOP, PGRADE, QUICK, AIRSHIP, GROUPS };
enum { ACTOR = 0x400000, STACK = 0x4FF000, STATE = 0x2FA000, GRADE = 0x1BADE0 };
static TestGroup groups[GROUPS];
static Overlays images;
static uint8_t other[OVERLAY_LIMIT];

static void load_patch(const char *dir) {
    static char expected[PATCH_LIMIT];
    size_t len = build_patch(&images, expected, sizeof expected);
    load_groups(dir, PATCH_NAME, expected, len, groups, GROUPS);
}

static unsigned apply(int g) {
    if(g==AIRSHIP)return apply_group(&groups[g],WORLD,WORLD_SIZE,4);
    if(g==PRICES || g==PSHOP)return apply_group(&groups[g], SHOP, SHOP_SIZE, 2);
    if(g>=POWER)return apply_group(&groups[g],0x100000,BATTLE+BATTLE_SIZE-0x100000,4);
    return apply_group(&groups[g], BATTLE, BATTLE_SIZE, 4);
}

static void reset(void) {
    memset(ram, 0, sizeof ram);
    memcpy(ram+ELF_BASE,images.elf,ELF_SIZE);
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
        if(g==AIRSHIP){CHECK(!apply(g));memcpy(ram+WORLD,images.world,WORLD_SIZE);}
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
        if((g>=POWER && g<=CANCEL)||g==MISS||g==TOTAL||g==HEAL||g==PENALTY||g==FORTUNA||g==PRAYER||g==BARBATOS){
            memcpy(ram+BATTLE,images.battle,BATTLE_SIZE);
            unsigned first=0;
            while((groups[g].cmd[first].code>>24)==0xE0)first++;
            while((groups[g].cmd[first].code>>24)!=0xE0)first++;
            for(unsigned k=first;k<groups[g].count;k++){
                Command c=groups[g].cmd[k];if((c.code>>24)!=0xE0)break;
                ram[c.data]^=1;CHECK(!apply(g));ram[c.data]^=1;
            }
            CHECK(apply(g)>0 && !apply(g));
        }
    }
    // Shorter overlays may leave a stale tail of the last overlay in RAM.
    for (unsigned i = 0x1A8E; i < 0x1AA0; i++) {
        reset();
        size_t n = read_member(i, other);
        memcpy(ram+SHOP, other, n);
        CHECK(!apply(PRICES) && !apply(PSHOP));
    }
    for (unsigned i = 1; i <= 2; i++) {
        reset();
        size_t n = read_scene(i, other, sizeof other);
        memcpy(ram+BATTLE, other, n);
        if(i==1)CHECK(!apply(AIRSHIP));
        for (int g = 1; g <= OFF; g++) CHECK(!apply(g));
        CHECK(!apply(DOLL) && !apply(TACTICS) && !apply(QUICK));
        CHECK(!apply(TEAMMATE_AI) && !apply(OPPONENT_AI));
        CHECK(!apply(JUDAS) && !apply(LONI) && !apply(PGRADE) && !apply(INSTANT));
        CHECK(apply(MISS) && apply(TOTAL) && apply(HEAL) && apply(PENALTY) && apply(FORTUNA) && apply(PRAYER) && apply(BARBATOS));
        for (int g=POWER;g<=CANCEL;g++) {CHECK(apply(g));CHECK(!memcmp(ram+BATTLE,other,n));}
    }
    reset();
    for (int g = 0; g < OFF; g++) CHECK(apply(g));
    CHECK(!apply(OFF));
    for(int g=POWER;g<=HEAL;g++)CHECK(apply(g));
    static Overlays target;
    const Preset modes[]={BALANCED_DISC,PLUS_DISC,PSP_QOL_DISC};
    for(unsigned k=0;k<COUNT(modes);k++){
        if(k==1)CHECK(apply(JUDAS)&&apply(PENALTY)&&apply(RESUME)&&apply(FORTUNA)&&apply(RESTAURANTS)&&apply(BARBATOS)&&apply(INTERVALS));
        if(k==2){
            reset();for(int g=TITLE;g<=PGRADE;g++)CHECK(apply(g));
            CHECK(!apply(VICTORY)&&!apply(PRICES));
        }else CHECK(!apply(PSHOP)&&!apply(PGRADE));
        patched_image(&images,&target,modes[k]);
        CHECK(!memcmp(target.elf,ram+ELF_BASE,ELF_SIZE));
        CHECK(!memcmp(target.shop,ram+SHOP,SHOP_SIZE));
        CHECK(!memcmp(target.battle,ram+BATTLE,BATTLE_SIZE));
        memcpy(ram+WORLD,images.world,WORLD_SIZE);
        if(modes[k]!=PSP_QOL_DISC)CHECK(apply(AIRSHIP)==7);
        CHECK(!memcmp(target.world,ram+WORLD,WORLD_SIZE));
        memcpy(ram+BATTLE,target.battle,BATTLE_SIZE);
    }
    printf("OK: %u groups, conflicts, reloads and 20 alternate overlays; PNACH matches all 3 disc presets\n",GROUPS);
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
    for (int active = 0; active <= 2; active++) {
        reset();
        if (active) CHECK(apply(active==1?VICTORY:PGRADE));
        for (int special = 0; special <= 1; special++) {
            for (unsigned i = 0; i < COUNT(inputs); i++) {
                int capped = special ? clamp(inputs[i],-1000,6000) : clamp(inputs[i],-200,600);
                for (unsigned c = 0; c < COUNT(clears); c++) {
                    int result = capped;
                    if (active==1 && !clears[c]) result = capped < 0 ? (capped-1)/2 : capped*3/2;
                    if(active==2 && capped<0)result=(capped-1)/2;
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

static void physical(void){
    reset();CHECK(apply(POWER)&&apply(STUN));
    const unsigned enemy=ACTOR+0x400,move=ACTOR+0x800;
    r[S5]=ACTOR;r[S2]=enemy;r[23]=move;
    for(int team=0;team<3;team++)for(int difficulty=0;difficulty<=5;difficulty++){
        ram[ACTOR+0x14C]=team==1;ram[enemy+0x14C]=team!=2;
        ram[0x1BE2E9]=difficulty;
        for(unsigned def=12;def<1000;def+=97){
            r[A3]=100;write16(ACTOR+0x188,320);write16(enemy+0x18A,def);
            execute(0x2C4CA4,0x2C4CF8);
            unsigned d=(!team && difficulty)?(13*def+8)/16:def;
            CHECK(r[A0]==(team?32000:42000)/(d<25?50:d*2));
        }
        ram[move+11]=3;execute(0x2C4BF0,0x2C4C00); // stock magic path
        r[S2]=ACTOR;r[S1]=enemy;r[20]=move;
        for(int cls=0;cls<=3;cls++){
            ram[move+11]=cls;ram[move+13]=24;r[S0]=2;r[V0]=1;r[S6]=1;
            execute(0x2C6AD0,0x2C6AF8);
            CHECK(u16(ram+enemy+0x152)==(!team && cls!=3?31:25));
        }
        r[S2]=enemy;
    }
    puts("OK: physical scaling across six difficulties, defense floor, teams, stagger and spell exclusions");
}

static void movement(void){
    reset();CHECK(apply(RUN)&&apply(CANCEL)&&apply(EXTEND));
    r[S0]=r[S1]=ACTOR;write32(ACTOR+0x21C,ACTOR+0x800);
    ram[ACTOR+0x83C]=ram[ACTOR+0x83D]=64;write16(ACTOR+0x19E,256);
    for(int enemy=0;enemy<2;enemy++)for(int direction=-1;direction<=1;direction+=2){
        ram[ACTOR+0x14C]=enemy;ram[ACTOR+0xF0]=direction;
        execute(0x2D0E8C,0x2D2E68);
        CHECK((int16_t)u16(ram+ACTOR+16)==-direction*(enemy?64:76));
        execute(0x2D0EF8,0x2D0F2C);
        CHECK((int16_t)u16(ram+ACTOR+16)==direction*(enemy?64:76));
    }
    execute(0x2D21E0,0x2D2220);CHECK(u16(ram+ACTOR+0x152)==28);
    for(unsigned target=0;target<32;target++)for(unsigned frame=0;frame<36;frame++){
        ram[ACTOR+0x110]=target;ram[ACTOR+0x293]=frame;
        bool allow=target && frame<=target && frame+4>=target;
        execute(0x2CFFB4,allow?0x2CFFEC:0x2CFFD0);
        if(allow)CHECK(r[A0]==ACTOR);
    }
    unsigned costs[]={18,100,50,20,10,18,32,26,8,8,16,80,24};
    for(unsigned id=19;id<=31;id++)for(unsigned rank=1;rank<=4;rank++){
        const uint8_t *p=images.elf+(0x1F3CC8-ELF_BASE);
        while(p[0]!=id && p[0]!=255)p+=6;
        CHECK(p[0]==id);r[A0]=ACTOR;r[A1]=id;r[A2]=rank;
        execute(0x151238,0x110000);
        CHECK(ram[ACTOR+1]==costs[id-19]-(rank-1)*p[2]);
        CHECK(ram[ACTOR+3]==p[3]-(rank-1)*p[4]);
    }
    puts("OK: signed movement in both directions, backstep, 1,152 link checks and 52 melee enchant costs");
    for(int quick=0;quick<=1;quick++){
        reset();if(quick)CHECK(apply(QUICK));
        r[S0]=ACTOR;r[S1]=14;r[S6]=0;
        write16(ACTOR+0xD4,14);write16(ACTOR+0x152,0);
        execute(0x2D15C8,0x2D1604);CHECK(u16(ram+ACTOR+0xD4)==14);
        r[S6]=14;execute(0x2D15C8,0x2D15E4);
        CHECK(u16(ram+ACTOR+0x152)==(quick?8:16) && u16(ram+ACTOR+0xD4)==11);
    }
    puts("OK: ordinary casting and optional 8-frame spell cancel recovery");
}

static void blaster(void){
    reset();CHECK(apply(GAUGE));
    unsigned enemy=ACTOR+0x400;r[S2]=enemy;r[S5]=ACTOR;
    write32(enemy+0x160,100);
    for(int i=1;i<=8;i++)for(int id=0;id<6;id++){
        r[A0]=ACTOR;ram[ACTOR+0x149]=id;
        write16(ACTOR+0x186,0);execute(0x2C51B0,0x2C51B8);
        CHECK(u16(ram+ACTOR+0x186)==1+(i%4==0));
        CHECK(!apply(GAUGE));
    }
    for(int press=0;press<=1;press++){
        write16(enemy+0xD4,press?5:3);write16(enemy+0x152,28);
        write16(enemy+0x186,0);write16(ACTOR+0x186,100);
        write_float(ACTOR+0x174,50);
        execute(0x2C51E0,0x2C5240);
        CHECK(u16(ram+enemy+0x186)==(press?12:8));
        CHECK(u16(ram+enemy+0x152)==(press?24:28));
        CHECK(u16(ram+ACTOR+0x186)==98);
    }
    puts("OK: fractional gauge gain for six actors, Press Guard recovery, ordinary defense and attacker debit");
}

static void encounters(void){
    reset();CHECK(apply(RATE));
    const unsigned base=0x1B8278,steps=base+0x1ECC;
    write32(base+0x1EC8,100000);write16(base+0x1EC0,1);
    write16(base+0x2C68,5);ram[base+0x2D6D]=2;
    for(unsigned mode=5;mode<=6;mode++)for(unsigned rate=0;rate<=2;rate++){
        for(unsigned flags=0;flags<=24;flags+=8)for(unsigned bottle=0;bottle<=2;bottle++){
            ram[base+0x1ED6]=flags;ram[base+0x1EB6]=bottle;write32(steps,0);
            for(unsigned tick=0;tick<4;tick++){
                write16(0x23C494,0x20C);write16(0x23C498,0);
                execute(0x11DA78,0x100BD0);
                r[V0]=mode;resume_execution(0x11DAC0,0x110000);
            }
            unsigned delta=mode==5?5:64;
            if(bottle==1)delta=(delta+1)/2;
            if(bottle==2)delta*=4;
            CHECK(u32(ram+steps)==(flags||rate==2?0:rate?2*delta:4*delta));
        }
        write16(0x23C498,0x200);execute(0x11DAA4,0x11DAAC);
        CHECK(ram[0x20FD30]==(rate+1)%3);
        CHECK(!apply(RATE));
    }
    puts("OK: field/world encounter cycle, held chord, half-step carry, bottles and suppression flags");
}

static void title_modifiers(unsigned title,unsigned output){
    memset(ram+output,0,13*4);
    for(unsigned j=0;j<4;j++){
        const uint8_t *p=ram+0x1C34E8+16*title+4+2*j;
        if(p[0]<13)write16(output+4*p[0],(int8_t)p[1]);
    }
}

// Reproduce both examples from the title-bug article at the retail loop.
// Attack and evasion use sixteenths. Run the second switch with the actual
// clamped result of the first one, without resetting the character record.
static void title_examples(bool patched){
    enum { NEUTRAL=1, CHEF=0x48, CHAMPION=0x6D, GROWTH=ACTOR+0x94 };
    const unsigned sequence[]={NEUTRAL,CHEF,NEUTRAL,CHAMPION};
    memcpy(ram+GROWTH,ram+0x1BE3F8,13);
    CHECK(ram[GROWTH+1]==64 && ram[GROWTH+5]==28);
    for(unsigned i=1;i<COUNT(sequence);i++){
        title_modifiers(sequence[i-1],STACK+0xE);
        title_modifiers(sequence[i],STACK+0xAE);
        r[S1]=ACTOR;r[S2]=1;r[19]=sequence[i];
        execute(0x1545A8,0x154624);
        if(i==1)CHECK(!ram[GROWTH+5]);
        if(i==2)CHECK(ram[GROWTH+5]==(patched?28:48));
        if(i==3)CHECK((int8_t)ram[GROWTH+1]==(patched?127:-96));
    }
}

static void fixes(void){
    for(unsigned active=0;active<=1;active++){
        reset();if(active)CHECK(apply(TITLE)&&apply(REFINE)&&apply(TACTICS));
        title_examples(active);
        for(unsigned i=0;i<13;i++){
            r[T0]=active?ACTOR+0x1E08:ACTOR;r[T1]=ACTOR+4;r[A2]=ACTOR+8;r[A3]=0x215120+6*i;
            write16(ACTOR,2);write16(ACTOR+4,14);ram[ACTOR+8]=120;
            if(active)ram[ACTOR]=120;
            execute(0x1545C8,0x15460C);CHECK(ram[ACTOR+8]==(active?127:132));
            write16(ACTOR,12);write16(ACTOR+4,active?-15:2);ram[ACTOR+8]=8;
            execute(0x1545C8,0x15460C);CHECK(!ram[ACTOR+8]);
        }
        if(active)for(unsigned id=1;id<=6;id++)for(unsigned t=1;t<160;t++){
            r[S1]=ACTOR;r[S2]=id;r[19]=t;memset(ram+ACTOR+0x94,0x80,13);
            title_modifiers(t,STACK+0xAE);
            execute(0x1545A8,0x154624);
            for(unsigned j=0;j<13;j++){
                int x=ram[0x1BE3F8+(id-1)*512+j]+(int16_t)u16(ram+STACK+0xAE + j*4);
                CHECK(ram[ACTOR+0x94+j]==clamp(x,0,127));
            }
        }
        for(unsigned rank=1;rank<=8;rank++){
            r[24]=STACK+1;write32(STACK,(rank<<8)|7);write32(STACK+4,0x04050203);
            execute(0x1552C0,0x155310);
            CHECK(ram[STACK+2]==7 && ram[STACK+3]==(active||rank==1?rank:rank-1));
            CHECK(u32(ram+STACK+4)==0x04050203);
        }
        for(int side=-1;side<=1;side++){
            r[12]=0x80000;r[A3]=0x102;r[S0]=ACTOR;r[20]=0x300000;
            write32(ACTOR,ACTOR+100);write16(ACTOR+108,side);write16(STATE+0xCE,0);
            execute(0x2DADC0,0x2DADE8);
            CHECK(r[A3]==((!active && side>0)?0x80102:0x102));
        }
    }
    CHECK(apply(DOLL));
    for(int full=0;full<=1;full++)for(unsigned id=0;id<6;id++){
        unsigned record=0x1B8278+564*id,slot=record+0x1CC;
        memset(ram+0x1B94A4,full?0xA5:0,3072);
        write32(ACTOR+0x4C,record+0x34);ram[ACTOR+0x149]=id;
        write16(slot,432);write32(slot+2,0x02010104);
        ram[slot-1]=ram[slot+6]=0x77;r[S0]=ACTOR;
        execute(0x2E7E28,0x154658);
        CHECK(!u16(ram+slot)&&!u32(ram+slot+2)&&ram[slot-1]==0x77&&ram[slot+6]==0x77);
        CHECK(r[A1]==id+1 && r[A2]==0x200);
        for(unsigned j=0;j<3072;j++)CHECK(ram[0x1B94A4+j]==(full?0xA5:0));
        r[S1]=ACTOR;execute(0x2C5F5C,0x2C6024); // second KO cannot reuse it
    }
    puts("OK: title growth overflow, synthesis ranks, zone AI condition and single-use doll across six actors");
}

static void practice(void){
    reset();CHECK(apply(HEAL)&&apply(MISS)&&apply(INSTANT));
    const unsigned record=ACTOR+0x400,target=ACTOR+0x800,data=ACTOR+0xC00;
    r[S0]=ACTOR;write32(ACTOR+0x224,record);write32(ACTOR+0x274,data);
    write16(ACTOR+0x194,100);write16(ACTOR+0x198,100);
    write32(ACTOR+0x48,target);write32(target+0x21C,data);
    for(unsigned max=97;max<=104;max++)for(unsigned hp=0;hp<=max;hp++){
        write32(target+0x160,hp);write32(data+0x18,max);write16(record+6,123);
        execute(0x2D1AF4,0x2D1B20);
        CHECK(u16(ram+record+6)==123+(4*hp<=3*max));
    }
    for(int team=0;team<2;team++)for(int hit=0;hit<2;hit++)for(int has=0;has<2;has++){
        ram[ACTOR+0x14C]=team;ram[ACTOR+0x106]=hit;
        write32(ACTOR+0x224,has?record:0);write16(record+6,9997);
        for(unsigned pass=0;pass<2;pass++){
            write_float(ACTOR+0x174,60);
            execute(0x2D12B0,hit?0x2D1348:0x2D12D0);
            CHECK(u16(ram+record+6)==9997+(!team && !hit && has));
            CHECK(read_float(ACTOR+0x174)==(hit?60:52));
        }
    }
    ram[ACTOR+0x14C]=0;r[S1]=ACTOR;r[V0]=1;
    execute(0x2E4600,0x2E4610);CHECK(u16(ram+ACTOR+0x156)==1);
    write16(record+0x198,432);write32(ACTOR+0x4C,record);
    execute(0x2C5F5C,0x2C5F80);
    write32(ACTOR+0x278,data);r[A0]=ACTOR;execute(0x2C8D88,0x2C8DB0);
    write16(ACTOR+0x156,180);execute(0x2C5F5C,0x2C6020);
    puts("OK: 812 healing thresholds, miss/hit separation, use cap, equipment and immediate Doll eligibility");
}

static void results(void){
    reset();CHECK(apply(TOTAL)&&apply(PENALTY));
    r[S2]=STATE;
    for(unsigned balance=0;balance<=9999900;balance+=3333300)for(int l1=0;l1<2;l1++){
        write16(0x23C494,l1?4:0);write32(GRADE,balance);
        write16(STATE+0x38,-129);write32(STATE+0x34,-253);
        execute(0x2EA160,0x190638);
        CHECK(r[A3]==(l1?balance/100:1) && r[T0]==(l1?balance%100:29));
        CHECK(r[A2]==(l1?0x301F08:0x301F00));
        CHECK(u32(ram+GRADE)==balance && (int16_t)u16(ram+STATE+0x38)==-129);
    }
    r[S1]=STATE;r[19]=0x1B8278;
    for(int loss=-500;loss<=20;loss++){
        write32(STATE+0x34,loss);write32(GRADE,150);
        execute(0x2E29A0,0x2E29C4);
        CHECK(u32(ram+GRADE)==(unsigned)clamp(150+(loss<0?(loss-1)/2:0),0,150));
    }
    CHECK(apply(PSHOP));
    const unsigned prices[]={100,500,3000,3000,2000,500,500,600,2,2,500,1000,50,500,
                             200,500,10,10,10,500,1000,10,50,200};
    for(unsigned k=0;k<COUNT(prices);k++){
        unsigned row=0x29C428+k*12;
        CHECK(u16(ram+row+8)==prices[k]);
        CHECK(u16(ram+row+10)==u16(images.shop+(row-SHOP)+10));
    }
    puts("OK: L1 Grade display, negative awards and all 24 mapped PSP prices with PS2 flags intact");
}

static void finishers(void){
    reset();CHECK(apply(LONI));
    r[S2]=ACTOR;r[S6]=0x300000;write32(ACTOR+0x4C,ACTOR+0x400);
    for(unsigned weapon=120;weapon<=262;weapon++)for(int kyle=0;kyle<=1;kyle++){
        write16(ACTOR+0x574,weapon);ram[STATE+0x1C5]=kyle;ram[0x1BA14D]=1;r[A1]=STATE;
        bool roll=kyle && weapon==216;
        execute(0x2CED34,roll?0x2CED68:0x2CED88);
        if(roll)CHECK(r[S5]==2);
    }
    for(int portable=0;portable<=1;portable++){
        if(portable)CHECK(apply(JUDAS));
        for(unsigned clears=0;clears<=99;clears++)for(int event=0;event<2;event++){
            ram[0x1BA14D]=clears;write32(0x1CEF30,80000+event*1000);
            unsigned wins=0;
            for(unsigned roll=0;roll<10;roll++){
                r[V0]=roll;
                bool eligible=portable?clears>=1:clears>=2 && clears<=90;
                bool win=event && eligible && !(roll%(portable?2:5));
                execute(0x2CED98,win?0x2CEE14:0x2CEDE8);
                wins+=win;
            }
            if(clears==2 && event)CHECK(wins==(portable?5:2));
        }
    }
    puts("OK: Loni comedy trigger confined to deck brush with Kyle; Judas clear, story and probability gates");
}

static void final_prayer(void){
    reset();
    const unsigned target=ACTOR+0x400,move=ACTOR+0x800,effect=ACTOR+0xC00;
    const unsigned record=0x1B834E + 2*564+7*10;
    ram[ACTOR+0x149]=2;ram[record]=22;ram[record+4]=20;
    r[A0]=ACTOR;r[A1]=0x86;r[RA]=0x110000;
    run_instructions(0x2D3E50,0x110000,10000);
    CHECK(r[V0]==record);
    write32(target+0x21C,target+0x290);
    for(int enabled=0;enabled<=1;enabled++){
        if(enabled)CHECK(apply(PRAYER));
        for(unsigned id=0;id<6;id++)for(unsigned flags=0;flags<64;flags++){
            bool native=flags&1,active=flags&2,owner=flags&4,enemy=flags&8,
                 present=flags&16,correct=flags&32;
            ram[ACTOR+0x149]=id;ram[ACTOR+0x14C]=enemy;
            ram[record]=correct?22:21;write32(ACTOR+0x224,present?record:0);
            write32(STATE+0x1748,active?effect:0);write32(effect,owner?ACTOR:target);
            ram[move+15]=native?100:0;
            r[23]=move;r[S5]=ACTOR;r[S2]=target;r[S1]=13;
            bool hit=native || (enabled && active && owner && !enemy && present && correct && id==2);
            execute(0x2C4F6C,hit?0x2C502C:0x2C4FA0);
            CHECK(r[S1]==(hit?100:13) && ram[move+15]==(native?100:0));
        }
    }
    puts("OK: Senkou Bappa record lookup and 768 Final Prayer, normal arte, other owner and enemy cases");
}

// The last entry of an SCPK holds the event script. Some map packs exceed
// OVERLAY_LIMIT, so read the directory and the final member separately.
static unsigned read_script(unsigned index){
    DiscFiles files;FILE *f=disc_stream(&files);
    uint64_t start=member_offset(index),limit=member_offset(index+1);
    if(start==limit)return 0;
    uint8_t dir[256];
    CHECK(limit>start+sizeof dir && limit<=2048ULL*files.archive.sector+files.archive.length);
    CHECK(!fseek(f,start,SEEK_SET) && fread(dir,1,sizeof dir,f)==sizeof dir);
    unsigned count=u32(dir+8);CHECK(!memcmp(dir,"SCPK",4) && count && count<=60);
    start+=16+count*4;
    for(unsigned j=1;j<count;j++)start+=u32(dir+12+4*j);
    unsigned n=u32(dir+12+4*count);
    enum { SRC=0x350000, DICT=0x430000 };
    CHECK(n>=9 && n<=65536 && start+n<=limit);
    CHECK(!fseek(f,start,SEEK_SET) && fread(ram+SRC,1,n,f)==n);
    unsigned len=u32(ram+SRC+5),size=u32(ram+SRC+1);
    CHECK(len>=16 && len<=65536 && size+9==n);
    if(ram[SRC]==0){CHECK(size==len);memcpy(ram+ACTOR,ram+SRC+9,len);}
    else if(ram[SRC]==3)CHECK(unpack_type3(ram+SRC,n,ram+ACTOR,65536)==len);
    else{
        CHECK(ram[SRC]==1);r[A0]=ACTOR;r[A1]=SRC+9;r[A2]=SRC+n;r[A3]=DICT;r[RA]=0x110000;
        run_instructions(0x10A1B0,0x110000,3000000);
    }
    CHECK(!memcmp(ram+ACTOR,"SCED",4) && u32(ram+ACTOR+8)<len);
    return len;
}

// Follow the E0 1B handler up to the retail award call. Check the original
// caller's return address too, since this is a tail jump from the helper.
static void award_recipient(unsigned actor,unsigned title,unsigned expected){
    write32(0x1D030C,actor);write32(0x1D0310,title);
    r[SP]=STACK;execute(0x127CB8,0x154CA0);
    CHECK(r[A0]==expected && r[A1]==title && r[RA]==0x127CFC);
    resume_execution(0x154CA0,0x110000);
    CHECK(r[SP]==STACK && r[V0]==1);
}

// Start the retail SCED interpreter just after the event reads the Gald
// balance into FE. Stop at the first dialogue string or the event return
// (Kyle already owns both), after any award loop.
static void finance_event(void){
    enum { PARTY=0x1B8278, STRIDE=0x234, LOOP=0x1CF232 };
    const unsigned gald[]={0,1000,1001,8999999,9000000,9999999};
    const unsigned owned[]={0,0x10,0x20,0x30}; // Kyle: neither, high, low, both
    for(unsigned patched=0;patched<2;patched++){
        reset();if(patched)CHECK(apply(FINANCE));
        CHECK(read_script(0x1938)==6419);
        CHECK(u32(ram+ACTOR+0x215)==0xE0659081 && u32(ram+ACTOR+0x2D2)==0xE0649081);
        for(unsigned g=0;g<COUNT(gald);g++)for(unsigned k=0;k<COUNT(owned);k++){
            unsigned title=gald[g]<=1000?0x65:gald[g]>=9000000?0x64:0;
            unsigned bit=title?1u<<(title&7):0;
            bool earn=bit && !(owned[k]&bit);
            memset(other,0xCF,6*STRIDE); // both finance title bits clear
            other[0x2C]|=owned[k];
            memcpy(ram+PARTY,other,6*STRIDE);
            if(earn)for(unsigned i=0;i<(patched?6u:1u);i++)other[i*STRIDE+0x2C]|=bit;
            r[SP]=STACK;r[A0]=ACTOR;execute(0x11E5A8,0x110000); // set script, code, text and stack pointers
            write32(0x1D0308,gald[g]);write32(0x1D049C,ACTOR+0x1EF);
            run_instructions(0x11EB00,owned[k]==0x30?0x11EC60:0x121A30,50000);
            CHECK(u16(ram+LOOP)==(earn?7:0));
            CHECK(!memcmp(other,ram+PARTY,6*STRIDE));
        }
    }
    puts("OK: finance minister SCED, 48 Gald and ownership cases; both awards: retail Kyle only, patched all six");
    // The last case still has the minister's map loaded. Verify the handler
    // leaves other awards, explicit recipients and stale counters alone.
    write16(LOOP,6);
    for(unsigned title=1;title<160;title++)for(unsigned actor=1;actor<=6;actor++)
        award_recipient(actor,title,actor==1 && (title==0x64 || title==0x65)?6:actor);
    const unsigned invalid[]={0,7,257,65535};
    for(unsigned i=0;i<COUNT(invalid);i++){
        write16(LOOP,invalid[i]);
        award_recipient(1,0x64,1);award_recipient(1,0x65,1);
    }
    puts("OK: 159 script title awards x 6 recipients and invalid finance counters");
}

// Check all three script branches that compare elapsed time against garden
// boundaries. Recover the 20-bit SCED integer at each comparison.
static void seed_limits(uint8_t *p,bool fast){
    const unsigned sites[]={0x1518,0x1531,0x153A,0x1553,0x155C,0x1575,0x157E,
        0x171F,0x1728,0x174F,0x1758,0x177F,0x1788,0x17AA,
        0x1873,0x18A2,0x18AB,0x18DA,0x18E3,0x1912,0x191B};
    const unsigned retail[]={31999,32000,63999,64000,161999,162000,215999,216000};
    const unsigned tuned[]={15871,15872,31999,32000,96463,96464,215999,216000};
    for(unsigned i=0;i<COUNT(sites);i++){
        uint8_t *q=p+sites[i];unsigned j=i<7?i:i<14?i-6:i-14;
        unsigned n=(unsigned)(q[0]&15)*65536+u16(q+1);
        CHECK((q[0]&240)==160 && n==(fast?tuned[j]:retail[j]));
        CHECK(q[3]==(j%2?0xCE:0xCF));
        if(!fast){q[0]=160+(tuned[j]>>16);q[1]=tuned[j];q[2]=tuned[j]>>8;}
    }
}

static void field_scripts(void){
    reset();CHECK(apply(RESTAURANTS)&&apply(INTERVALS)&&apply(FINANCE));unsigned loaded=0,changed=0;
    for(unsigned i=0x18A1;i<=0x1A86;i++){
        unsigned n=read_script(i);if(!n)continue;
        loaded++;memcpy(other,ram+ACTOR,n);
        write32(0x1D0490,ACTOR);write32(0x1D0498,ACTOR+u32(other+8));
        write16(0x1CF232,5);
        award_recipient(1,0x64,i==0x1938?5:1);
        award_recipient(1,0x65,i==0x1938?5:1);
        if(i==0x18DC){
            CHECK(other[0x10D8]==0x81 && other[0x1120]==0x81 && other[0x11D2]==0x84);
            CHECK(other[0x11A1]==45 && other[0x11EE]==40);
            other[0x10D8]=other[0x1120]=0x83;other[0x11D2]=0x82;
            other[0x11A1]=other[0x11EE]=50;
        }
        if(i==0x1964){
            CHECK(other[0x4BC]==60 && other[0x50C]==60 && other[0x55E]==60);
            CHECK(other[0x5AD]==0x86 && other[0x5B7]==0x86);
            other[0x4BC]=other[0x50C]=other[0x55E]=45;
            other[0x5AD]=other[0x5B7]=0x84;
        }
        if(i==0x18D1){
            CHECK(u16(other+0x13F5)==0xE893 && u16(other+0x186D)==0x0091);
            other[0x13F5]=0x91;other[0x13F6]=0xF4;
            other[0x186D]=0x90;other[0x186E]=0x80;
        }
        if(i==0x1903)seed_limits(other,false);
        if(i==0x1961){
            CHECK(other[0xFA6]==0xA0 && u16(other+0xFA7)==18000);
            other[0xFA7]=9000&255;other[0xFA8]=9000>>8;
        }
        changed+=memcmp(other,ram+ACTOR,n)!=0;
        for(int pass=0;pass<2;pass++){
            r[S1]=ACTOR;execute(0x11E23C,0x126B10);
            CHECK(r[RA]==0x11E244);
            execute(0x11E244,0x11BAE0);
            CHECK(r[RA]==0x11E24C && !memcmp(other,ram+ACTOR,n));
            if(i==0x1903)seed_limits(ram+ACTOR,true);
        }
    }
    CHECK(loaded==461 && changed==5);
    puts("OK: 461 SCED scripts; only serving, sushi, smith, seed and Hope Town operands changed on load and reload");
}

static void skit_chime(void){
    reset();CHECK(apply(SKIT));r[19]=0x1D0000;
    // Select, chat-locked and non-poll frames cannot start a scan.
    for(unsigned frame=0;frame<128;frame++){
        ram[0x1CEF64]=frame;r[V0]=0x100;execute(0x11C290,0x11C29C);
        ram[0x1BA14E]=128;r[V0]=0;execute(0x11C290,0x11C370);
        ram[0x1BA14E]=0;
        if(frame%64){r[V0]=0;execute(0x11C290,0x11C370);}
    }
    ram[0x1CEF64]=64;
    const unsigned ids[]={0,12,12,20,20,0,20,20,0};
    unsigned alerts=0;
    for(unsigned i=0;i<COUNT(ids);i++){
        unsigned id=ids[i];bool notify=id && (!i||ids[i-1]!=id);
        r[V0]=0;execute(0x11C290,0x100BD0); // selector prologue, stop at mode lookup
        // Supply an eligible list as produced by the game's condition scan.
        write16(0x24A878,id);write16(0x24A87A,77);write16(0x24A888,id?2:0);
        r[S1]=r[S6]=0x250000;
        resume_execution(0x1296F0,notify?0x139938:0x11C370);
        if(notify){
            CHECK(r[A0]==65535);r[V0]=7;resume_execution(r[RA],0x1374C8);
            CHECK(r[A0]==7 && r[A1]==0x60 && !r[A2] && r[A3]==1);
            resume_execution(r[RA],0x11C370);alerts++;
        }
        CHECK(r[SP]==STACK && u16(ram+0x213E04)==id && !ram[0x213E07]);
    }
    CHECK(alerts==3);
    write32(STACK+0x80,0x11C334);execute(0x1296FC,0x190540); // genuine Select still rolls
    puts("OK: skit notification gates, changed candidate, repeats, sound arguments and retained Select RNG");
}

// Run the complete auto-heal decision, including the retail technique lookup,
// enable bits and character-dependent TP cost. Negative HP denotes a KO.
static unsigned support(int hp0,int hp1,int hp2,int hp3,unsigned enabled,unsigned tp){
    const int hp[]={hp0,hp1,hp2,hp3};
    const unsigned strategy=0x410000,stats=0x411000,reala=0x1B8078+2*0x234;
    ram[STATE+0x195]=4;write32(STATE+0x160,ACTOR);
    write32(ACTOR+0x278,strategy);ram[strategy+0x15]=60;
    ram[ACTOR+0x149]=1;write_float(ACTOR+0x178,tp);
    write16(reala+0x36,100);write32(ACTOR+0x4C,reala);
    write32(stats+0x18,1000);
    for(unsigned i=0;i<4;i++){
        unsigned ally=ACTOR+i*0x2A8,spell=reala+0xA2+10*i;
        ram[ally+0x14B]=hp[i]<0?2:1;
        write32(ally+0x21C,stats);write32(ally+0x160,hp[i]<0?0:hp[i]);
        ram[spell]=42+i;ram[spell+1]=(enabled&(1u<<i))?3:1;
    }
    r[A0]=ACTOR;r[RA]=0x110000;
    run_instructions(0x2D8E28,0x110000,10000);
    CHECK(r[SP]==STACK && read_float(ACTOR+0x178)==(float)tp);
    return r[V0];
}

static void teammate_decisions(void){
    enum {HEAL_ID=0x6D,CURE_ID=0x6E,GROUP_ID=15,RAISE_ID=17};
    for(unsigned patched=0;patched<2;patched++){
        reset();if(patched)CHECK(apply(TEAMMATE_AI));
        CHECK(!support(600,600,600,600,15,100));
        CHECK(support(599,600,600,600,15,100)==HEAL_ID);
        CHECK(support(399,600,600,600,15,100)==CURE_ID);
        CHECK(support(400,600,600,600,15,100)==HEAL_ID);
        CHECK(support(500,500,600,600,15,100)==GROUP_ID);
        CHECK(support(500,500,500,600,15,100)==(patched?GROUP_ID:HEAL_ID));
        CHECK(support(500,500,500,390,15,100)==(patched?GROUP_ID:CURE_ID));
        CHECK(support(500,500,500,600,15,31)==HEAL_ID); // 32 TP required
        CHECK(support(500,500,500,600,7,32)==(patched?GROUP_ID:HEAL_ID));
        CHECK(support(390,500,500,600,3,100)==CURE_ID); // group spell disabled
        CHECK(support(500,600,600,600,4,100)==GROUP_ID);
        CHECK(support(600,600,600,-1,15,100)==RAISE_ID);
        CHECK(support(500,600,600,-1,15,100)==HEAL_ID);
        CHECK(support(500,600,600,-1,8,50)==(patched?RAISE_ID:0));
        CHECK(!support(500,600,600,-1,8,49));
        CHECK(!support(500,600,600,600,8,100));
        CHECK(!support(500,500,500,-1,0,100));
        const float sp[]={20,79.99f,80,81,100};
        for(unsigned i=0;i<COUNT(sp);i++)for(int timer=7;timer<=10;timer++){
            r[S0]=ACTOR;write16(ACTOR+0x258,timer);write_float(ACTOR+0x174,sp[i]);
            execute(0x2D5358,0x2D5448);
            bool tick=timer>=9 && (patched?sp[i]>=80:sp[i]==100);
            CHECK(u16(ram+ACTOR+0x258)==timer-tick && read_float(ACTOR+0x174)==sp[i]);
        }
    }
    puts("OK: teammate healing thresholds, 1-4 wounded, disabled spells, TP, revival fallback and decision timer");
}

// Inject the RNG result and run from its delay slot to the common epilogue.
// Both versions leave the ID/pointer pair set even when mode 3 vetoes a move.
static unsigned choose_action(unsigned row,unsigned actions,unsigned roll){
    r[S0]=ACTOR;r[S2]=row;r[S6]=actions;r[V0]=roll;
    ram[ACTOR+0x240]=1;ram[ACTOR+0x245]=255;write32(ACTOR+0x264,0);
    execute(0x2DB19C,0x2DB330);
    unsigned id=ram[ACTOR+0x245];
    CHECK(u32(ram+ACTOR+0x268)==actions+20*id && r[SP]==STACK);
    return id;
}

static bool ranged_action(unsigned action){
    return u16(ram+action+2) && !(u32(ram+action+8)&0x606);
}

static bool in_reach(unsigned action,unsigned distance){
    return distance>=u16(ram+action+4) && distance<=u16(ram+action+2);
}

static void action_boundaries(void){
    enum { ROW=0x350000, ACTIONS=0x350100, TARGET=0x410000, RNG=0x420000 };
    reset();CHECK(apply(OPPONENT_AI));
    write32(ACTOR,TARGET);write32(TARGET+0x27C,TARGET+0x300);
    // The second entry is a short attack. The first needs 12 TP and has
    // both a minimum and a maximum reach. The retry must wrap back to it.
    ram[ROW+9]=1;ram[ROW+16]=80;ram[ROW+17]=20;
    write16(ACTIONS+2,90);write16(ACTIONS+4,60);ram[ACTIONS+19]=12;
    write16(ACTIONS+20+2,50);
    for(unsigned distance=49;distance<=91;distance++)for(unsigned tp=11;tp<=12;tp++){
        write16(TARGET+8,distance*16);write_float(ACTOR+0x178,tp);
        bool swap=tp==12 && distance>=60 && distance<=90;
        CHECK(choose_action(ROW,ACTIONS,90)==(swap?0:1));
        CHECK(choose_action(ROW,ACTIONS,91)==1);
    }
    write16(TARGET+8,70*16);
    write32(ROW+4,0x20000000);CHECK(choose_action(ROW,ACTIONS,90)==1);
    write32(ROW+4,0);write32(ACTOR,0);CHECK(choose_action(ROW,ACTIONS,90)==1);
    write32(ACTOR,TARGET);ram[ROW+24]=3;write16(TARGET+8,100*16);
    CHECK(choose_action(ROW,ACTIONS,90)==1 && ram[ACTOR+0x240]==1);
    ram[ACTOR+0x102]=1;
    CHECK(choose_action(ROW,ACTIONS,90)==1 && ram[ACTOR+0x240]==3);
    // Now include the actual RNG call. Seed 1 gives roll 90 on the first draw.
    ram[ROW+24]=0;write16(TARGET+8,70*16);
    write32(0x1FD1E4,RNG);write32(RNG+0x58,1);
    r[S0]=ACTOR;r[S2]=ROW;r[S6]=ACTIONS;
    execute(0x2DB198,0x2DB330);
    CHECK(u32(ram+RNG+0x58)==1103527590 && ram[ACTOR+0x245]==0);
    CHECK(u32(ram+ACTOR+0x268)==ACTIONS && u32(ram+ACTOR+0x264)==ROW);
}

enum { SELECTOR=0x2DB19C, SELECTOR_SIZE=0x2DB29C-SELECTOR };

// Hold the rule and roll fixed while swapping just the selector instructions.
static unsigned compare_rule(unsigned row,unsigned actions,unsigned num,const uint8_t *patched,
                             unsigned distance,unsigned tp){
    uint8_t stock_id[100],stock_state[100];
    unsigned changes=0;
    bool regular=!u16(ram+row) && !ram[row+7] && !ram[row+24];
    write_float(ACTOR+0x178,tp);
    memcpy(ram+SELECTOR,images.battle+(SELECTOR-BATTLE),SELECTOR_SIZE);
    for(unsigned roll=0;roll<100;roll++){
        stock_id[roll]=choose_action(row,actions,roll);
        stock_state[roll]=ram[ACTOR+0x240];
    }
    memcpy(ram+SELECTOR,patched,SELECTOR_SIZE);
    for(unsigned roll=0;roll<100;roll++){
        unsigned id=choose_action(row,actions,roll),old=actions+20*stock_id[roll];
        CHECK(id<num && ram[ACTOR+0x240]==stock_state[roll]);
        CHECK(u32(ram+ACTOR+0x264)==(stock_state[roll]==1?0:row));
        if(id==stock_id[roll])continue;
        unsigned action=actions+20*id;
        CHECK(regular && !(roll&1) && ranged_action(old) && !in_reach(old,distance));
        CHECK(ranged_action(action) && in_reach(action,distance) && ram[action+19]<=tp);
        bool weighted=false;
        for(unsigned slot=0;slot<8;slot++)
            if(ram[row+8+slot]==id && ram[row+16+slot])weighted=true;
        CHECK(weighted);
        changes++;
    }
    return changes;
}

static void opponent_decisions(void){
    enum { EN=0x350000, TARGET=0x410000, BOX=0x411000 };
    uint8_t patched[SELECTOR_SIZE];
    unsigned templates=0,rows=0,changes=0,ordinary=0,fortuna=0,barbatos=0;
    reset();CHECK(apply(OPPONENT_AI));memcpy(patched,ram+SELECTOR,sizeof patched);
    write32(ACTOR,TARGET);write32(TARGET+0x27C,BOX);
    ram[BOX+8]=3;ram[BOX+10]=7;
    // Exercise both sides of the target, both hitbox paths and low TP.
    static const struct {unsigned distance,tp,state;} cases[]={
        {45,20,0},{75,100,12},{145,100,0}
    };
    // All EN templates in the encounter packs, including secondary enemies.
    for(unsigned pack=0x1FF2;pack<=0x2217;pack++){
        size_t size=read_member(pack,other);
        unsigned parts=u32(other);
        CHECK(size>=12 && parts<=20 && 4+parts*8<=size);
        for(unsigned j=0;j<parts;j++){
            unsigned off=u32(other+4+j*8),len=u32(other+8+j*8);
            CHECK(off<=size && len<=size-off);
            const uint8_t *src=other+off;
            if(len<9 || src[0]!=3 || u32(src+1)!=len-9 || u32(src+5)>4096)continue;
            unsigned n=unpack_type3(src,len,ram+EN,4096);
            if(n<0x64 || u16(ram+EN)!=0x4E45)continue;
            unsigned rules=u32(ram+EN+0x54),count=u32(ram+EN+0x58);
            unsigned moves=u32(ram+EN+0x5C),num=u32(ram+EN+0x60);
            CHECK(rules<=n && count<=(n-rules)/28 && moves<=n && num<=(n-moves)/20);
            templates++;rows+=count;
            for(unsigned k=0;k<count;k++){
                unsigned row=EN+rules+28*k,actions=EN+moves;
                for(unsigned slot=0;slot<8;slot++)CHECK(ram[row+8+slot]<num);
                for(unsigned d=0;d<COUNT(cases);d++){
                    bool alternate=cases[d].state==12;
                    write16(TARGET+0xD4,cases[d].state);
                    int x=16*(int)(cases[d].distance-ram[BOX+(alternate?10:8)]);
                    write16(TARGET+8,alternate?-x:x);
                    unsigned changed=compare_rule(row,actions,num,patched,cases[d].distance,cases[d].tp);
                    changes+=changed;
                    if(pack==0x200A)ordinary+=changed;
                    if(pack==0x1FFF)fortuna+=changed;
                    if(pack==0x2001)barbatos+=changed;
                }
            }
        }
    }
    CHECK(templates==933 && rows==2818 && ordinary && fortuna && barbatos);
    printf("OK: %u enemy templates, %u stock/patched roll pairs; %u in-range substitutions including Fortuna and Barbatos III\n",
           templates,rows*100*(unsigned)COUNT(cases),changes);
}

static void boss_hp(void){
    const unsigned packs[]={0x1FF4,0x1FFD,0x1FFF,0x2004};
    for(unsigned i=0;i<COUNT(packs);i++){
        reset();CHECK(apply(FORTUNA));
        size_t size=read_member(packs[i],other);
        unsigned off=u32(other+12),len=u32(other+16);
        CHECK(size>=20 && u32(other)>=2 && off<size && len<=size-off);
        unsigned decoded=unpack_type3(other+off,len,ram+ACTOR,OVERLAY_LIMIT);
        CHECK(decoded>=0x90 && u16(ram+ACTOR)==0x4E45);
        unsigned status=u32(ram+ACTOR+0x44);
        CHECK(status<decoded-0x70);
        unsigned hp=ACTOR+status+0x18,before=u32(ram+hp);
        bool final=packs[i]==0x1FFF;
        if(final)CHECK(before==200000 && status==0x920 && ram[hp-1]==120);
        r[S0]=ACTOR;r[A0]=status;execute(0x2E8574,0x151298);
        CHECK(r[A0]==ACTOR+status && r[RA]==0x2E857C);
        CHECK(u32(ram+hp)==(final?150000:before));
        r[A0]=status;execute(0x2E8574,0x151298);CHECK(u32(ram+hp)==(final?150000:before));
    }
    puts("OK: Fortuna 200000 -> 150000 base HP; three retail controls including a second 200000-HP enemy");
}

static void counters(void){
    static uint8_t original[4096];
    const unsigned packs[]={0x1FFC,0x2000,0x2001};
    const unsigned en=0x350000;
    for(unsigned ai=0;ai<2;ai++)for(unsigned i=0;i<COUNT(packs);i++){
        reset();CHECK(apply(BARBATOS));if(ai)CHECK(apply(OPPONENT_AI));
        size_t size=read_member(packs[i],other);
        unsigned off=u32(other+12),len=u32(other+16);
        CHECK(size>=20 && off<size && len<=size-off);
        unsigned n=unpack_type3(other+off,len,original,sizeof original);
        unsigned table=u32(original+0x54),actions=u32(original+0x5C);
        for(unsigned level=0;level<6;level++){
            memcpy(ram+en,original,n);r[S0]=en;r[20]=n;ram[0x1BE2E9]=level;
            write32(STACK+8,ACTOR);execute(0x2E857C,0x2E8810);
            CHECK(r[A0]==ACTOR);
            bool reduce=i==2 && level<2;
            if(!reduce)CHECK(!memcmp(ram+en,original,n));
            if(i!=2)continue;
            CHECK(n==2848 && table==0x910 && u32(original+0x58)==11);
            CHECK(!memcmp(ram+en+table,original+table,28*6));
            for(unsigned j=6;j<11;j++){
                unsigned row=en+table+j*28,move=ram[row+8];
                CHECK(move>=8 && move<=10 && u16(ram+row)==(j<8?1:10));
                for(int funded=0;funded<=1;funded++){
                    unsigned chosen=0;
                    write_float(ACTOR+0x178,funded?100:0);
                    for(unsigned roll=0;roll<100;roll++){
                        unsigned action=choose_action(row,en+actions,roll);
                        CHECK(!action || action==move);
                        chosen+=action==move;
                    }
                    CHECK(chosen==(funded?(reduce?50:100):0));
                }
            }
        }
    }
    puts("OK: 3 Barbatos templates; 6000 counter rolls each with and without the range change");
}

static void flight(void){
    CHECK(read_member(0x2324,other)==WORLD_SIZE && !memcmp(other,images.world,WORLD_SIZE));
    for(unsigned patched=0;patched<=1;patched++){
        reset();memcpy(ram+WORLD,images.world,WORLD_SIZE);
        if(patched)CHECK(apply(AIRSHIP)==7);
        for(unsigned input=0;input<256;input++){
            ram[0x1F584C]=input;
            execute(0x2D1398,0x2D13D4);
            float speed=input/(patched?204.f:255.f);
            CHECK(fp[2].f==(speed<.12f?.12f:speed));
        }
        for(int dist=0;dist<=26;dist++){
            bool allowed=dist<=(patched?20:14);
            fp[22].f=100;fp[1].f=100-dist;r[S0]=ACTOR;
            execute(0x2D19C0,allowed?0x2D19F4:0x2D19E0);
            execute(0x2D1D5C,allowed?0x2D1D48:0x2D1D8C);
        }
        for(unsigned phase=0;phase<2;phase++){
            unsigned pc=phase?0x2D1B74:0x2D17E4;
            execute(pc,pc+8);CHECK(fp[21].f==(patched?2.f:2.5f));
            pc=phase?0x2D1BD0:0x2D1840;
            execute(pc,pc+8);CHECK(fp[0].f==(patched?3.f:3.5f));
        }
        r[30]=0;execute(0x2D19B0,0x2D19E4);CHECK(ram[ACTOR+0x2FB]==1);
    }
    puts("OK: 256 airship throttle values, landing and warning thresholds, radii and terrain lockout");
}

static void portable_table(const char *path){
    static uint8_t boot[3466076];
    FILE *f=fopen(path,"rb");
    CHECK(f && fread(boot,1,sizeof boot,f)==sizeof boot && fgetc(f)==EOF);
    fclose(f);
    const unsigned map[]={0,1,2,3,4,5,7,8,9,10,6,12,14,15,18,19,20,21,22,24,25,23,26,27};
    // Japanese PSP BOOT.BIN file offsets. Check the wider load/store and
    // title operands independently of the PS2 mod's signed-byte cap.
    CHECK(u32(boot+0xECBC8)==0x86450000 && u32(boot+0xECC30)==0xA6490000);
    CHECK(u16(boot+0x21AF30+2)==64 && u16(boot+0x274C24+4)==0x6001);
    CHECK(u16(boot+0x21AF30+10)==28 && u16(boot+0x2749D4+6)==0xF005);
    CHECK(u16(boot+0x21B348+10)==8);
    puts("OK: PSP 16-bit title growth, Grand Champion attack and Grand Chef evasion data");
    reset();CHECK(apply(PSHOP));
    for(unsigned i=0;i<COUNT(map);i++){
        const uint8_t *p=boot+0x26D2F8+12*map[i],*q=ram+0x29C428+12*i;
        unsigned label=u32(p)+0xC0;
        CHECK(label<sizeof boot-128 && u32(q)>=SHOP && u32(q)<SHOP+SHOP_SIZE-64);
        const uint8_t *src=boot+label,*dst=ram+u32(q);
        // PS2 embeds ASCII HP/160 while PSP uses the game's full-width glyphs.
        for(unsigned n=0;n<64 && *dst;n++,dst++){
            unsigned glyph=0;
            if((i==7 || i==8) && n>=4 && n<(i==7?6:9))
                glyph=*dst=='H'?0x5F:*dst=='P'?0x67:0x4D+*dst-'0';
            if(glyph){CHECK(src[0]==0x99 && src[1]==glyph);src+=2;}
            else if(*src++!=*dst)fail("PSP label mismatch in shop row %u",i);
        }
        CHECK(!*src && !*dst);
        CHECK(u16(p+8)==u16(q+8) && u16(p+10)==u16(q+10));
    }
    puts("OK: 24 PS2 options matched to PSP BOOT.BIN by label, price and exclusion flag");
}

static void suspend_test(const char *path){
    enum { BUFFER=0x350000, LENGTH=0x3FD88, CRC=LENGTH-8 };
    static uint8_t slot[LENGTH];
    if(path){
        FILE *f=fopen(path,"rb");
        CHECK(f && fread(slot,1,LENGTH,f)==LENGTH && fgetc(f)==EOF);
        fclose(f);CHECK(!memcmp(slot,"ToD2resm",8));
    }else memcpy(slot,"ToD2resm",8);
    reset();
    r[RA]=0x110000;run_instructions(0x143A38,0x110000,100000);
    memcpy(ram+BUFFER,slot,LENGTH);write32(BUFFER+CRC,0);
    r[A0]=BUFFER;r[A1]=LENGTH;r[RA]=0x110000;
    run_instructions(0x143978,0x110000,12000000);
    uint32_t crc=r[V0];
    if(path)CHECK(crc==u32(slot+CRC));else memcpy(slot+CRC,&crc,4);
    write32(0x26A8C8,BUFFER);write32(0x1EBE94,ACTOR);
    for(int patched=0;patched<=1;patched++){
        if(patched)CHECK(apply(RESUME));
        for(int corrupt=0;corrupt<=1;corrupt++){
            memcpy(ram+BUFFER,slot,LENGTH);ram[BUFFER+0x400]^=corrupt;
            r[30]=STACK;memset(ram+STACK,0,32);write32(ACTOR,0x27D8);
            ram[ACTOR+13]=1;ram[ACTOR+14]=0;
            run_instructions(0x13F990,0x13FAE0,12000000);
            if(corrupt)CHECK(ram[ACTOR+14]==4 && u32(ram+STACK+8)==1);
            else if(patched)CHECK(!u32(ram+ACTOR) && !ram[ACTOR+13] && ram[ACTOR+14]==1);
            else CHECK(u32(ram+ACTOR)==0x283C && u32(ram+STACK+4)==1);
        }
    }
    printf("OK: %s 261,512-byte suspend slot, retail CRC, retention and corrupt-slot rejection\n",path?"supplied":"synthetic");
}

static void messages(void){
    reset();CHECK(apply(DIALOGUE));r[S0]=ACTOR;
    for(int flags=0;flags<=4;flags+=4)for(unsigned pad=0;pad<=0xFF;pad++){
        write32(ACTOR+4,flags);write16(0x23C45C,pad);
        write16(ACTOR+0x100,7);write16(ACTOR+0x106,30);
        execute(0x111414,0x111434);
        CHECK(u16(ram+ACTOR+0x100)==(!flags && (pad&2)?10:8));
        write16(ACTOR+0x100,7);write16(ACTOR+0x102,4);
        bool fast=!flags && (pad&0x42);
        execute(0x1119FC,fast?0x111898:0x111A50);
        CHECK(u16(ram+ACTOR+0x102)==(fast?4:3));
    }
    puts("OK: dialogue reveal, automatic wait timer and locked text with 256 button masks");
}

int main(int argc, char **argv) {
    read_disc(argc > 1 ? argv[1] : DEFAULT_INPUT, &images);
    load_patch(argc > 2 ? argv[2] : DEFAULT_OUTPUT);
    guards();
    teammate_decisions();action_boundaries();opponent_decisions();
    boss_hp();
    field_scripts();finance_event();skit_chime();
    counters();flight();
    close_disc();
    shop();
    counter();
    victory();
    zones();
    rewards();
    actions();
    physical();movement();blaster();encounters();fixes();messages();
    practice();results();finishers();
    final_prayer();
    if(argc>=4)portable_table(argv[3]);
    suspend_test(argc>=5?argv[4]:NULL);
    return 0;
}
