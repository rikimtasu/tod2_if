#include "save.h"

const char *const stat_names[STAT_COUNT]={"maxhp","atk","def","int","hit","evade","luck","spregen","spcost","tpregen","tpcost","cast","crit"};
// 14FA18 applies the narrower growth caps, before display bonuses.
static const unsigned limits[]={9999,800,600,300,300,300,300,300,300,300,300,300,300};
#ifdef TOD_CATALOG
static const unsigned caps[]={9999,2000,2000,400,300,300,1024,500,500,500,500,500,1024};
#endif
static const char catalog_error[]="Level changes, equipment, titles and base stats require an editor built with the original ISO.";
static const char regular_error[]="This change requires a recruited member on a regular save.";
static void half(uint8_t *p,unsigned value){p[0]=value;p[1]=value>>8;}
static void full(uint8_t *p,unsigned value){half(p,value);half(p+2,value>>16);}
static int bound(int x,int lo,int hi){return x<lo?lo:x>hi?hi:x;}
unsigned base_limit(unsigned k){return k<STAT_COUNT?limits[k]:0;}

// EE 14F6F0 and 14F750: the big jump for the last level is intentional.
unsigned required_exp(unsigned level){
    unsigned total=0;
    for(unsigned i=1;i<level && i<200;i++){
        unsigned cost=i*i*(i+40)/10+3*(i+1);
        if(cost>=100000)cost=100000+i;
        if(i==199)cost+=0x156901;
        total+=cost;
    }
    return total;
}

void read_advanced(const Save *s, Values *v){
    v->difficulty=s->bytes[DIFFICULTY];
    memcpy(v->inventory,s->bytes+INVENTORY,sizeof v->inventory);
    memcpy(v->bag,s->bytes+BAG,sizeof v->bag);
    for(unsigned i=0;i<MEMBERS;i++){
        Combat *c=&v->members[i];const uint8_t *a=actor(s,i);
        c->level=a[0x3C];c->exp=u32(a+0x34);c->title=a[0x210];
        for(unsigned k=0;k<STAT_COUNT;k++)c->base[k]=u16(a+0x40+4*k);
        for(unsigned j=0;j<ARTES;j++){
            const uint8_t *r=arte_record(s,i,j);
            c->learned[j]=r[1]&1;
            memcpy(c->assigned[j],r+2,4);
        }
        for(unsigned j=0;j<ENCHANTS;j++)c->enchants[j]=a[0xA3+2*j];
        memcpy(c->gear,a+EQUIP_OFFSET,sizeof c->gear);
    }
}

static bool slots_ok(const uint8_t *g){
    for(int j=2;j<=3;j++) if(g[j]>88 || g[j+2]>8 || (!g[j])!=(!g[j+2])) return false;
    return !g[3] || g[2]!=g[3];
}

// Same ordering as the game's slot normalizer at 154BE8: rank, then effect ID.
static void normalize(uint8_t *g){
    if(g[4]<g[5] || (g[4]==g[5] && g[2]<g[3])){
        uint8_t a=g[2],b=g[4];g[2]=g[3];g[4]=g[5];g[3]=a;g[5]=b;
    }
}

#ifdef TOD_CATALOG
typedef struct {uint8_t mask,kind;int16_t attr[4];} Item;
#include "retail.inc"
bool has_catalog(void){return true;}

static bool fits(unsigned id,unsigned i,unsigned pos){
    const unsigned low[]={120,263,313,361,437,453,407}, high[]={262,312,360,406,452,468,436};
    return pos<EQUIPMENT && id>=low[pos] && id<=high[pos] && (items[id-120].mask&(1u<<i));
}

// Derive only the difference in equipment contributions. Preserve unrelated
// character-specific modifiers. Indices 13..18 are signed element resistances.
static void bonus(const Combat *c,int *stats){
    for(unsigned pos=0;pos<EQUIPMENT;pos++){
        const uint8_t *g=c->gear[pos];unsigned id=u16(g);
        if(id<120 || id>468)continue;
        const Item *it=&items[id-120];
        static const unsigned target[][4]={{0},{1,4,12,11},{2,5,9},{3,2,10},{0,0,1,4},{5,0,7}};
        if(it->kind<COUNT(target))for(int j=0;j<4;j++){
            unsigned k=target[it->kind][j];
            if(k)stats[k]+=it->attr[j];
        }
        if(it->kind==6){
            const unsigned pairs[][2]={{15,14},{16,13},{17,18}};
            for(int j=0;j<3;j++){
                int flags=(it->attr[0]>>(2*j))&3;
                if(flags!=2)stats[pairs[j][0]]+=it->attr[1+j];
                if(flags!=1)stats[pairs[j][1]]+=(flags==3?-1:1)*it->attr[1+j];
            }
        }
        for(int j=0;j<2;j++){
            unsigned effect=g[2+j];if(!effect || effect>=COUNT(effects))continue;
            int rank=g[4+j];
            if(g[3-j]==21)rank=bound(rank+(g[5-j]+1)/2,0,8);
            for(int n=0;n<6;n+=3){
                const int8_t *p=effects[effect]+n;
                int value=p[1]+rank*p[2];
                if(effect==55 && n==0)value=bound(50-c->level,1,50)*rank;
                stats[(unsigned)p[0]]+=value;
            }
        }
    }
}

static int title_mod(unsigned title,unsigned stat){
    int mod=0;
    if (title && title<COUNT(title_bonus)) for(int j=0;j<8;j+=2)
        if(title_bonus[title][j]==(int)stat)mod+=title_bonus[title][j+1];
    return mod;
}

static const char *stats(const Combat *c,const Combat *old,uint8_t *a,unsigned i){
    int prev[19]={0},next[19]={0};bonus(old,prev);bonus(c,next);
    for(unsigned k=0;k<19;k++){
        uint8_t *p=a+0x40+k*4;
        int scale=k==0?1:16;
        int value=(int16_t)u16(p+2)+next[k]-prev[k];
        if(k<STAT_COUNT){
            if(c->base[k]!=old->base[k] && (c->base[k]<160 || c->base[k]>limits[k]*scale))
                return "Base stat outside the game's growth range.";
            int delta=title_mod(c->title,k)-title_mod(old->title,k);
            if(c->title!=old->title || c->restore_growth)
                a[0x94+k]=bound(original_growth[i][k]+title_mod(c->title,k),0,127);
            value+=(c->base[k]+title_mod(c->title,k))/scale-(old->base[k]+title_mod(old->title,k))/scale;
            half(p,c->base[k]);
            // A capped displayed value can hide excess equipment points.
            // Recover those points when changing out of a capped loadout.
            if(u16(p+2)==caps[k] && (c->base[k]!=old->base[k] || delta || next[k]!=prev[k]))
                value=(c->base[k]+title_mod(c->title,k))/scale+next[k];
            value=bound(value,k?0:1,caps[k]);
        }else value=bound(value,-400,400);
        half(p+2,value);
    }
    for(unsigned j=0;j<EQUIPMENT;j++){
        const uint8_t *g=c->gear[j];
        if(memcmp(old->gear[j],g,6) && (!fits(u16(g),i,j)||!slots_ok(g)))return "Incompatible item or slots.";
    }
    memcpy(a+EQUIP_OFFSET,c->gear,sizeof c->gear);
    return NULL;
}
#else
bool has_catalog(void){return false;}
static bool fits(unsigned id,unsigned i,unsigned pos){(void)id;(void)i;(void)pos;return false;}
static const char *stats(const Combat *c,const Combat *old,uint8_t *a,unsigned i){
    (void)c;(void)old;(void)a;(void)i;return catalog_error;
}
#endif

static int enchant_index(const uint8_t *a,unsigned id){
    if(id)for(int j=0;j<ENCHANTS;j++)if(a[0xA2+j*2]==id)return j;
    return -1;
}

static bool valid_assignment(const uint8_t *a,const Combat *c,unsigned j,unsigned side){
    const uint8_t *row=a+ARTE_OFFSET+j*10;
    unsigned id=c->assigned[j][side*2],rank=c->assigned[j][side*2+1];
    if(!id)return rank==0;
    if(!row[0] || !c->learned[j] || (!(row[1]&(2<<side)) && !row[2+2*side]))return false;
    int k=enchant_index(a,id);
    if(k<0 || !rank || rank>4 || rank>c->enchants[k])return false;
    if(row[1]&8)return side ? id>=51 && id<=63 : id>=32 && id<=50;
    return side ? id>=19 && id<=31 : id<=18;
}

void update_preview(Save *out,unsigned i){
    const uint8_t *a=actor(out,i);uint8_t *p=out->bytes+PREVIEW+i*PREVIEW_ACTOR_SIZE;
    p[14]=a[0x3C];memcpy(p+16,a+0x34,8);memcpy(p+24,a+HP_OFFSET,2);memcpy(p+26,a+MAX_HP_OFFSET,2);
}

const char *write_advanced(const Save *src,const Values *v,Save *out){
    const uint8_t *b=src->bytes;
    if(clear_save(src)){
        if(v->difficulty!=b[DIFFICULTY] || memcmp(v->inventory,b+INVENTORY,sizeof v->inventory) ||
           memcmp(v->bag,b+BAG,sizeof v->bag))return regular_error;
    }
    if(v->difficulty!=b[DIFFICULTY] && v->difficulty>5)return "Difficulty must be 0..5.";
    out->bytes[DIFFICULTY]=v->difficulty;
    for(unsigned j=1;j<=CONSUMABLES;j++){
        if(v->inventory[j]!=b[INVENTORY+j] && v->inventory[j]>b[ITEM_LIMIT])return "Quantity exceeds this slot's item limit.";
        out->bytes[INVENTORY+j]=v->inventory[j];
    }
    for(unsigned k=0;k<BAG_SLOTS;k++){
        const uint8_t *g=v->bag[k];
        if(!memcmp(g,b+BAG+6*k,6))continue;
        if ((u16(g) && (u16(g)<120 || u16(g)>468)) || (!u16(g) && u32(g+2)) || !slots_ok(g))return "Invalid inventory equipment.";
        memcpy(out->bytes+BAG+6*k,g,6);
    }
    Values orig=save_values(src);
    for(unsigned i=0;i<MEMBERS;i++){
        const Combat *c=&v->members[i],*old=&orig.members[i];
        uint8_t *a=out->bytes+BODY+i*ACTOR_SIZE;
        if(clear_save(src)||!recruited(src,i)){
            if(memcmp(c,old,sizeof *c))return regular_error;
            continue;
        }
        if(c->level!=old->level || c->exp!=old->exp){
            if(!c->level || c->level>200 || c->exp<required_exp(c->level) || c->exp>20000000 ||
               (c->level<200 && c->exp>=required_exp(c->level+1)))return "Inconsistent level and experience.";
            a[0x3C]=c->level;full(a+0x34,c->exp);full(a+0x38,c->level==200?0:required_exp(c->level+1)-c->exp);
        }
        if(c->title!=old->title){
            if(!c->title||c->title>=160 || !(a[0x20+c->title/8]&(1<<(c->title%8))))return "Choose an owned title.";
            a[0x210]=c->title;
        }
        if(c->restore_growth || c->title!=old->title || c->level!=old->level || memcmp(c->base,old->base,sizeof c->base)||memcmp(c->gear,old->gear,sizeof c->gear)){
            const char *err=stats(c,old,a,i);if(err)return err;
            if(u16(a+HP_OFFSET)>u16(a+MAX_HP_OFFSET))half(a+HP_OFFSET,u16(a+MAX_HP_OFFSET));
        }
        if(c->level!=old->level||c->exp!=old->exp||u16(a+MAX_HP_OFFSET)!=u16(actor(src,i)+MAX_HP_OFFSET))update_preview(out,i);
        for(unsigned k=0;k<ENCHANTS;k++){
            if(c->enchants[k]==old->enchants[k])continue;
            if(!a[0xA2+k*2]||c->enchants[k]<1||c->enchants[k]>4)return "Invalid enchant rank.";
            a[0xA3+k*2]=c->enchants[k];
        }
        for(unsigned j=0;j<ARTES;j++){
            uint8_t *row=a+ARTE_OFFSET+j*10;
            if(c->learned[j]!=old->learned[j]){
                if(!row[0]||row[0]>=88||c->learned[j]!=1)return "Only existing technique records can be learned.";
                row[1]|=1;
            }
            for(unsigned k=0;k<2;k++){
                const uint8_t *pair=c->assigned[j]+k*2;
                int index=enchant_index(a,pair[0]);
                if(!memcmp(row+2+2*k,pair,2) && (index<0||old->enchants[index]==c->enchants[index]))continue;
                if(!valid_assignment(a,c,j,k))return "Enchant must match the technique, slot and learned rank.";
                memcpy(row+2+2*k,pair,2);
            }
        }
    }
    return NULL;
}

// Parse fixed-arity decimal tuples. No partial values, signs or trailing tokens.
static bool tuple(const char *text,unsigned *out,unsigned count){
    for(unsigned i=0;i<count;i++){
        unsigned n=0;
        if(*text<'0'||*text>'9')return false;
        while(*text>='0'&&*text<='9'){
            n=n*10+(*text++-'0');
            if(n>20000000)return false;
        }
        out[i]=n;
        if(i+1<count && *text++!=':')return false;
    }
    return !*text;
}

static unsigned technique(const Save *s,unsigned i,unsigned id){
    if(id && id<88)for(unsigned j=0;j<ARTES;j++)if(arte_record(s,i,j)[0]==id)return j;
    return ARTES;
}

static const char *level_edit(Combat *c,const uint8_t *a,unsigned target){
    if (!target || target>200)return "Level must be 1..200.";
    if(target==c->level)return NULL;
    if(!has_catalog())return catalog_error;
    if(!c->level || c->level>200)return "Uninitialized level.";
    // Project with the current growth profile, using the same signed division
    // and level brackets as 14F888. No event, title or skill unlocks are implied.
    while(c->level!=target){
        int step=c->level<target?1:-1;
        int from=c->level-(step<0);
        int divisor=from<=60?1:from<=100?2:4;
        for(unsigned k=0;k<STAT_COUNT;k++){
            int max=k?limits[k]*16:9999;
            int growth=(int8_t)a[0x94+k];
#ifdef TOD_CATALOG
            if(c->restore_growth || c->title!=a[0x210])
                growth=bound(original_growth[a[0]-1][k]+title_mod(c->title,k),0,127);
#endif
            c->base[k]=bound(c->base[k]+step*growth/divisor,160,max);
        }
        c->level+=step;
    }
    c->exp=required_exp(c->level);
    return NULL;
}

static const char *slot_edit(uint8_t *g,const unsigned *p){
    if (!u16(g))return "Select an occupied gear position.";
    if(p[0]>88||p[1]>8||p[2]>88||p[3]>8)return "Slot effect ID must be 0..88 and rank 0..8.";
    uint8_t next[6]={g[0],g[1],p[0],p[2],p[1],p[3]};
    if(!slots_ok(next))return "Use different effects. For an empty slot set ID and rank to 0.";
    normalize(next);memcpy(g,next,6);return NULL;
}

const char *advanced_edit(const Save *s,Values *v,const char *field,const char *text){
    if(!strcmp(field,"grade")||!strcmp(field,"clears")||!strcmp(field,"gald")||!strcmp(field,"lens")||!strcmp(field,"party"))return set_value(v,field,text);
    if(clear_save(s))return regular_error;
    unsigned p[6]={0};
    if(!strcmp(field,"difficulty")){
        if(!tuple(text,p,1)||p[0]>5)return "Difficulty must be 0..5.";
        v->difficulty=p[0]; return NULL;
    }
    if(!strcmp(field,"item")){
        if(!tuple(text,p,2)||!p[0]||p[0]>CONSUMABLES||p[1]>s->bytes[ITEM_LIMIT])return "Use item ID 1..37 and a count within this save's capacity.";
        v->inventory[p[0]]=p[1];return NULL;
    }
    if(!strcmp(field,"gear")){
        if(!tuple(text,p,6)||p[0]>BAG_SLOTS||p[1]<120||p[1]>468)return "Use bag index (0 adds):item ID (120..468):effect:rank:effect:rank.";
        unsigned n=p[0]-1;
        if(!p[0]){for(n=0;n<BAG_SLOTS && u16(v->bag[n]);n++);if(n==BAG_SLOTS)return "Gear bag is full.";}
        uint8_t g[6]={0};half(g,p[1]);const char *err=slot_edit(g,p+2);if(err)return err;
        memcpy(v->bag[n],g,6);return NULL;
    }
    if(*text<'1'||*text>'6'||text[1]!=':')return "Use a character ID followed by a colon and value.";
    unsigned i=text[0]-'1';text+=2;
    if(!recruited(s,i))return regular_error;
    const uint8_t *a=actor(s,i);Combat *c=&v->members[i];
    if(!strcmp(field,"level"))return tuple(text,p,1)?level_edit(c,a,p[0]):"Use character:level.";
    if(!strcmp(field,"exp")){
        if(!tuple(text,p,1))return "EXP must be 0..20000000.";
        unsigned lv=1;while(lv<200 && required_exp(lv+1)<=p[0])lv++;
        const char *err=level_edit(c,a,lv);if(err)return err;c->exp=p[0];return NULL;
    }
    if(!strcmp(field,"stat")){
        if(!has_catalog())return catalog_error;
        for(unsigned k=0;k<STAT_COUNT;k++){
            size_t len=strlen(stat_names[k]);
            if(strncmp(text,stat_names[k],len)||text[len]!=':')continue;
            unsigned mult=k?16:1;
            if(!tuple(text+len+1,p,1)||p[0]>limits[k] || p[0]*mult<160)return "Value outside the base stat range.";
            c->base[k]=p[0]*mult;return NULL;
        }
        return "Unknown base stat.";
    }
    if(!strcmp(field,"title")){
        if(!has_catalog())return catalog_error;
        if(!tuple(text,p,1)||!p[0]||p[0]>=160||!(a[0x20+p[0]/8]&(1<<(p[0]%8))))return "Choose a title owned by this member.";
        c->title=p[0];c->restore_growth=true;return NULL;
    }
    if(!strcmp(field,"learn")){
        if(!strcmp(text,"all")){
            for(unsigned k=0;k<ARTES;k++)if(arte_record(s,i,k)[0])c->learned[k]=1;
            return NULL;
        }
        unsigned j=tuple(text,p,1)?technique(s,i,p[0]):ARTES;
        if(j==ARTES)return "Technique is not in this character's move list.";
        c->learned[j]=1;return NULL;
    }
    if(!strcmp(field,"rank")){
        if(!tuple(text,p,2)||p[1]<1||p[1]>4)return "Use enchant ID:rank (1..4).";
        int n=enchant_index(a,p[0]);if(n<0)return "This enchant isn't in the character's list.";
        c->enchants[n]=p[1];return NULL;
    }
    if(!strcmp(field,"enchant")){
        if(!tuple(text,p,4)||p[1]<1||p[1]>2||p[2]>63||p[3]>4)return "Use technique:slot (1..2):enchant:rank.";
        unsigned j=technique(s,i,p[0]),side=p[1]-1;
        if(j==ARTES)return "Unknown technique for this member.";
        Combat next=*c;
        next.assigned[j][side*2]=p[2];next.assigned[j][side*2+1]=p[3];
        if(!valid_assignment(a,&next,j,side))return "Choose a learned, compatible enchant and rank.";
        *c=next;return NULL;
    }
    if(!strcmp(field,"equip")){
        if(!has_catalog())return catalog_error;
        if(!tuple(text,p,2)||!p[0]||p[0]>EQUIPMENT||!p[1]||p[1]>BAG_SLOTS)return "Use position 1..7 and a bag index 1..512.";
        uint8_t *g=v->bag[p[1]-1],*w=c->gear[p[0]-1];
        if(!fits(u16(g),i,p[0]-1)||!slots_ok(g))return "Incompatible gear, position or character.";
        uint8_t tmp[6];memcpy(tmp,g,6);memcpy(g,w,6);memcpy(w,tmp,6);return NULL;
    }
    if(!strcmp(field,"slots")){
        if(!has_catalog())return catalog_error;
        if(!tuple(text,p,5)||!p[0]||p[0]>EQUIPMENT)return "Use position:effect:rank:effect:rank.";
        return slot_edit(c->gear[p[0]-1],p+1);
    }
    return "Unknown field. See tod2-save --help.";
}
