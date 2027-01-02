#include "balance.h"
#include "ai.h"
#include "qol.h"
#include "field.h"
#include <stdarg.h>

typedef struct {
    char *text;
    size_t used, capacity;
    Overlays *image;
} Output;

static void emit(Output *out, const char *format, ...) {
    if (!out->text) return;
    va_list args;
    va_start(args, format);
    size_t free_space = out->capacity - out->used;
    int n = vsnprintf(out->text + out->used, free_space, format, args);
    va_end(args);
    if (n < 0 || (size_t)n >= free_space) fail("Patch output too large");
    out->used += (size_t)n;
}

typedef struct { uint32_t addr, word; } Signature;
static const Signature shop_id[] = {
    {0x29C354, 0x85430008}, {0x29C428, 0x0029D290}, {0x29C548, 0x0029CB28}
};
static const Signature battle_id[] = {
    {0x2AEA84, 0x00042400}, {0x2E90D4, 0x8CA22B6C}
};
static const Signature world_id[] = {
    {0x2AEA84,0x0100182D},{0x2D2C70,0x24A5AC80}
};
static const Signature boot_id[] = {
    {0x14DB80,0x03E00008},{0x14DB84,0},{0x102748,0x0C0536E0}
};
static const Signature field_id[] = {
    {0x2AEA84, 0x240400A0}, {0x2AF340, 0x1440FFD7}, {0x2DAD00, 0x27BDFF10},
    {0x2DEAD0, 486}, {0x2DFE0C, 0x002E8150}
};

typedef struct {
    const uint8_t *data;
    unsigned base, size;
    const Signature *id;
    size_t ids;
} Region;

// The overlays reuse addresses. Test both their identity and every original
// value before the first write. Each failed E0 skips the rest of this group.
static void section(Output *out, Region region, const char *title,
                    const char *description, const Edit *edits, size_t n) {
    unsigned base = region.base, size = region.size;
    bool shop = base == SHOP;
    const Signature *id = region.id;
    size_t ids = region.ids;
    unsigned remaining = 2*ids + (shop ? 2 : 3)*n;
    if (!n || remaining > 256) fail("Invalid group size: %s", title);
    if (description) emit(out, "\n[ToD2 - %s]\ndescription=%s\n", title, description);
    emit(out, "// Require the matching overlay and all original values before writing.\n");
    for (size_t i = 0; i < ids+n; i++) {
        unsigned addr = i < ids ? id[i].addr : edits[i-ids].addr;
        unsigned old = i < ids ? id[i].word : edits[i-ids].old;
        unsigned width = shop && i >= ids ? 2 : 4;
        if (addr < base || addr-base > size-width || addr % width)
            fail("%s: invalid EE address %08X", title, addr);
        const uint8_t *p = region.data + (addr-base);
        unsigned actual = width == 2 ? u16(p) : u32(p);
        if (actual != old)
            fail("%s at %08X: expected %08X, found %08X", title, addr, old, actual);
        for (unsigned j = 0; j < width; j += 2)
            emit(out, "patch=1,EE,E0%02X%04X,extended,%08X\n", --remaining,
                 (unsigned)u16(p+j), addr+j);
    }
    for (size_t i = 0; i < n; i++) {
        Edit e = edits[i];
        if (out->image) {
            uint8_t *data = shop ? out->image->shop : base == ELF_BASE ? out->image->elf :
                            id==world_id ? out->image->world : out->image->battle;
            uint8_t *p = data + (e.addr-base);
            if ((shop ? u16(p) : u32(p)) != e.old) fail("Overlapping edits at %08X",e.addr);
            memcpy(p,&e.value,shop ? 2 : 4);
        }
        emit(out, "// %s", e.note);
        if (shop) emit(out, ": %u -> %u", e.old, e.value);
        unsigned code = (shop ? 0x10000000u : 0x20000000u) | e.addr;
        emit(out, "\npatch=1,EE,%08X,extended,%08X\n", code, e.value);
    }
}

// Install the resident routine once. Before each battle overlay reload, require
// the complete installed routine (except volatile state) AND the stock overlay.
// Each E0 skip stays inside its own named PNACH group.
static void hook(Output *out, Region boot, Region battle, const char *title,const char *desc,
                 unsigned addr,const uint32_t *words,unsigned len,unsigned state_words,
                 const Edit *sites,unsigned n){
    Edit code[64];
    if (len+n>COUNT(code) || state_words>=len ||
        !((addr>=0x20FCA0 && addr+4*len<=0x20FD38) || (addr>=0x20FD78 && addr+4*len<=0x2100D8)
          || (addr>=0x213D68 && addr+4*len<=0x213E50)))
        fail("Bad resident routine: %s",title);
    for(unsigned i=0;i<len;i++){
        unsigned a=addr+4*i;
        code[i]=(Edit){a,u32(boot.data+(a-ELF_BASE)),words[i],"Resident helper"};
    }
    if(sites[0].addr<BATTLE){
        memcpy(code+len,sites,n*sizeof *sites);
        section(out,boot,title,desc,code,len+n);
        return;
    }
    section(out,boot,title,desc,code,len);
    unsigned remain=2*(len-state_words+battle.ids)+3*n;
    if(remain>256)fail("Hook too large: %s",title);
    for(unsigned i=0;i<len-state_words;i++)for(unsigned j=0;j<4;j+=2)
        emit(out,"patch=1,EE,E0%02X%04X,extended,%08X\n",--remain,
             (words[i]>>(8*j))&65535,addr+i*4+j);
    section(out,battle,title,NULL,sites,n);
}

static void timed_events(Output *out,Region boot){
    // The four small routines occupy disjoint inactive diagnostics. Install
    // all of them as one conditional group, then redirect the map setup call.
    static const struct {unsigned addr;unsigned count;const uint32_t *code;} parts[]={
        {TIME_FN,COUNT(time_code),time_code},{SMITH_FN,COUNT(smith_code),smith_code},
        {SEED_FN,COUNT(seed_code),seed_code},{SEED_LATE,COUNT(seed_late_code),seed_late_code}
    };
    static_assert(TIME_FN+sizeof time_code<=0x210140 && SMITH_FN+sizeof smith_code<=DIALOGUE_FN &&
                  SEED_FN+sizeof seed_code<=0x2107D0 && SEED_LATE+sizeof seed_late_code<=0x213E70);
    Edit code[64];size_t n=0;
    for(unsigned i=0;i<COUNT(parts);i++)for(unsigned j=0;j<parts[i].count;j++){
        unsigned a=parts[i].addr+4*j;
        code[n++]=(Edit){a,u32(boot.data+(a-ELF_BASE)),parts[i].code[j],"Side event timing"};
    }
    code[n++]=(Edit){0x11E23C,0x0C049AC4,0x0C000000u|(TIME_FN>>2),"Apply shorter local wait intervals"};
    section(out,boot,"PSP - Timed events","Shorter blacksmith, seed and Hope Town waits. Keep the play clock.",code,n);
}

static size_t generate(const Overlays *images, char *text, size_t capacity, Overlays *target,Preset preset) {
    Output out = {text, 0, capacity, target};
    bool balanced=!target || preset!=PSP_QOL_DISC;
    bool psp_only=!target || preset==PSP_QOL_DISC;
    bool extras=!target || preset!=BALANCED_DISC;
    emit(&out, "gametitle=Tales of Destiny 2 (Japan, Asia) [SLPS-25172]\n"
               "// Choose one Zone, one Grade Shop and one Victory Grade option. Enable before boot.\n");
    Edit prices[COUNT(shop_rows)],portable[COUNT(shop_rows)];
    size_t n = 0,np=0;
    for (size_t i = 0; i < COUNT(shop_rows); i++) {
        unsigned row = 0x29C428 + 12*i;
        const uint8_t *p = images->shop + (row-SHOP);
        unsigned label = u32(p), desc = u32(p+4), old = u16(p+8);
        if (desc < 0x29CB00 || desc >= label || label > 0x29D290 || old != shop_rows[i].old)
            fail("Unexpected Grade Shop row: %s", shop_rows[i].name);
        if (old != shop_rows[i].price)
            prices[n++] = (Edit){row+8, old, shop_rows[i].price, shop_rows[i].name};
        if(old!=portable_prices[i])portable[np++]=(Edit){row+8,old,portable_prices[i],shop_rows[i].name};
    }
    Region shop = {images->shop, SHOP, SHOP_SIZE, shop_id, COUNT(shop_id)};
    Region battle = {images->battle, BATTLE, BATTLE_SIZE, battle_id, COUNT(battle_id)};
    Region world = {images->world,WORLD,WORLD_SIZE,world_id,COUNT(world_id)};
    Region boot = {images->elf,ELF_BASE,ELF_SIZE,boot_id,COUNT(boot_id)};
    if(balanced){
    section(&out, shop, "Grade Shop", "Balanced prices for 13 PS2 options.", prices, n);
    static const struct {
        const char *title, *description;
        const Edit *edits;
        size_t count;
    } groups[] = {
        {"Victory Grade", "First playthrough: 1.5x positive and 0.5x negative victory Grade.", grade, COUNT(grade)},
        {"SP economy", "Lower action costs, stronger guard recovery and 45-frame recovery window.", sp, COUNT(sp)},
        {"Critical SP", "Critical reward: 8 SP, unchanged 5 TP.", critical, COUNT(critical)},
        {"Kill SP", "Add 4 base SP after the normal enemy defeat refund.", kill_sp, COUNT(kill_sp)},
        {"TP recovery", "25% more passive and eligible normal-hit TP.", tp, COUNT(tp)},
        {"Zone - Balanced", "Right side: about 80% SP/TP gains, ceiling 80. Choose one Zone option.", zone_balanced, COUNT(zone_balanced)},
        {"Zone - Off", "Right side: full SP/TP gains, ceiling 100. Choose one Zone option.", zone_off, COUNT(zone_off)},
    };
    for (size_t i = 0; i < COUNT(groups); i++) {
        if (target && groups[i].edits == zone_off) continue;
        section(&out, battle, groups[i].title, groups[i].description,
                groups[i].edits, groups[i].count);
    }
#define HOOK(title,desc,base,name,state) hook(&out,boot,battle,title,desc,base,name##_code,COUNT(name##_code),state,name##_sites,COUNT(name##_sites))
    HOOK("Physical damage","Party physical ATK x1.3125; enemy P.DEF x0.8125 on Normal and above.",POWER_FN,power,0);
    HOOK("Physical stagger","Raise party physical hit reaction power by one quarter.",STUN_FN,stun,0);
    HOOK("Mobility","Faster party movement, four fewer frames on the backstep timer.",RUN_FN,run,0);
    HOOK("Spirit Blaster and Press Guard","Extra melee gauge and faster recovery on successful Press Guard.",GAUGE_FN,gauge,2);
    HOOK("Cancel timing","Accept attack links up to four animation frames earlier.",CANCEL_FN,cancel,0);
    HOOK("Encounter rate","L1 + R1 + L3: cycle normal, half and off. Resets at boot.",ENCOUNTER_FN,encounter,1);
    HOOK("Dialogue speed","Hold R2 to speed up message printing and automatic waits.",DIALOGUE_FN,dialogue,0);
    section(&out,boot,"Melee enchant costs","Lower the SP cost of seven melee extension effects.",extension,COUNT(extension));
    section(&out,boot,"Refining","Keep the inherited rank when synthesis supplies a missing secondary candidate.",refine,COUNT(refine));
    section(&out,battle,"Zone tactics","Use the front-side result for enemy AI target-position condition 0x80000.",tactics,COUNT(tactics));
    section(&out,battle,"Teammate AI","Prioritize group healing for two or more wounded allies, try revival if healing fails, and react sooner at 80+ SP.",teammate_ai,COUNT(teammate_ai));
    section(&out,battle,"Enemy and boss AI","On even rolls, prefer an affordable attack in reach from the same rule. Preserve reactions and one-shot moves.",opponent_ai,COUNT(opponent_ai));
    HOOK("Missed arte credit","Earn one use on the missed arte recovery path.",MISS_FN,miss,0);
    HOOK("Grade balance","Hold L1 on the victory results page to see total Grade.",TOTAL_FN,total,0);
    section(&out,battle,"Immediate equipment","Apply equipment slot effects and Rebirth Doll as soon as the battle menu closes.",gear_delay,COUNT(gear_delay));
    section(&out,battle,"Loni finisher","Only roll for the comedy version with the deck brush equipped.",loni,COUNT(loni));
    HOOK("Final Prayer","Give Loni's active Final Prayer the mystic arte accuracy marker.",0x210010,prayer,0);
    HOOK("Skit chime","Play a menu cue when a new skit is available. Select still opens it.",SKIT_FN,skit,1);
    }
    section(&out,boot,"Title growth","Rebuild future growth from each character's original profile when switching titles.",title_clamp,COUNT(title_clamp));
    section(&out,boot,"PSP - Finance minister titles","Award the low and high Gald titles to all six characters when earned.",finance_titles,COUNT(finance_titles));
    section(&out,battle,"Rebirth Doll","Consume the equipped doll without touching spare items.",doll,COUNT(doll));
    HOOK("Healing practice","Earn healing spell uses at up to 75 percent of target HP.",HEAL_FN,heal,0);
    if(extras){
        section(&out,battle,"PSP - Judas","Hidden finisher from the second run, 50 percent roll. Story condition retained.",judas,COUNT(judas));
        HOOK("PSP - Non-victory Grade","Halve non-victory Grade losses.",0x20FFC0,penalty,0);
        section(&out,boot,"PSP - Keep suspend save","Retain the suspend slot after a successful load. Back up your card before testing.",keep_resume,COUNT(keep_resume));
        HOOK("PSP - Fortuna","Reduce the final boss's base HP from 200000 to 150000.",0x20FFD0,fortuna,0);
        HOOK("PSP - Restaurants","Ease serving and sushi orders, especially for Harold.",0x210058,restaurant,0);
        HOOK("PSP - Barbatos III","Easy and Normal: halve five guaranteed AI response weights in the third fight.",0x213E08,counter,0);
        timed_events(&out,boot);
    }
    if(psp_only){
        section(&out,shop,"PSP - Grade Shop","PSP prices for the matching PS2 rows. Choose one Grade Shop.",portable,np);
        section(&out,battle,"PSP - Victory Grade","Halve losses on all runs, keep positive gains. Choose one Victory Grade.",portable_grade,COUNT(portable_grade));
    }
#undef HOOK
    if(!target)section(&out,battle,"Quick spell cancel - Optional","Eight recovery frames after cancelling a cast. Outside Balanced.",quick_cancel,COUNT(quick_cancel));
    if(balanced)section(&out,world,"Airship","Raise flight speed and ease landing altitude and clearance limits.",airship,COUNT(airship));
    return out.used;
}

size_t build_patch(const Overlays *images, char *text, size_t capacity) {
    return generate(images,text,capacity,NULL,BALANCED_DISC);
}

void patched_image(const Overlays *images, Overlays *out,Preset preset) {
    *out=*images;
    generate(images,NULL,0,out,preset);
}

size_t build_field_patch(const uint8_t *field, char *text, size_t capacity) {
    Output out = {text, 0, capacity, NULL};
    Region scene = {field, FIELD, FIELD_SIZE, field_id, COUNT(field_id)};
    emit(&out, "gametitle=Tales of Destiny 2 (Japan, Asia) [SLPS-25172]\n"
               "// Experimental. Use a disposable save. Both actions can reload the map at (200,300).\n"
               "// Click both sticks in a 2D field. Circle accepts, Cross cancels. L1/R1 + left/right: 10.\n");
    section(&out, scene, "Developer - Field Debug",
            "L3 + R3: Change Map or Char Test. Use a test save; warps can break events.",
            field_edits, COUNT(field_edits));
    return out.used;
}
