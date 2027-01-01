// Type 3: keep original flag groups when possible, including dictionary reads.
// Re-encode changed tokens and references to changed bytes. The eight phases
// in the shortest-path search account for the extra flag byte every 8 tokens.
#include "tod2.h"

typedef struct { unsigned offset, bytes, span; } Group;
typedef struct { unsigned cost; uint16_t length, ref; } Path;
enum { REPEAT=4096, COPY_GROUP=4097 };
static Group keep[BATTLE_SIZE];
static Path paths[BATTLE_SIZE+1][8];
static unsigned previous[BATTLE_SIZE], buckets[65536];
static uint8_t packed[OVERLAY_LIMIT], check[BATTLE_SIZE];

// The caller has already decoded and validated this stream with unpack_type3.
static void index_groups(const uint8_t *src,const uint8_t *old,const uint8_t *data,unsigned length) {
    memset(keep,0,sizeof keep);
    unsigned pos=0, off=9;
    while(pos<length){
        unsigned start=pos, first=off, flags=src[off++];
        bool usable=true;
        for(unsigned j=0;j<8 && pos<length;j++,flags>>=1){
            unsigned low=src[off++], n=1;
            if(!(flags&1)){
                unsigned hi=src[off++];
                if((hi&15)!=15){
                    n=(hi&15)+3;
                    unsigned ref=low+((hi&240)<<4);
                    unsigned distance=((pos+0xFEF-ref-1)&4095)+1;
                    for(unsigned k=0;k<n;k++)if(pos+k>=distance &&
                        data[pos+k]!=data[pos+k-distance])usable=false;
                }else if(hi==15){ n=low+19; off++; }
                else n=(hi>>4)+3;
            }
            pos+=n;
        }
        if(usable && !memcmp(old+start,data+start,pos-start))
            keep[start]=(Group){first,off-first,pos-start};
    }
    memset(buckets,0,sizeof buckets);
    for(unsigned i=0;i+2<length;i++){
        unsigned key=(u16(data+i)*257u+data[i+2])&65535;
        previous[i]=buckets[key];buckets[key]=i+1;
    }
}

static void offer(Path *p, unsigned cost, unsigned n, unsigned ref){
    if(cost<p->cost)*p=(Path){cost,n,ref};
}

static unsigned encode(const uint8_t *src,const uint8_t *data,unsigned weight,unsigned length){
    memset(paths[length],0,sizeof paths[length]);
    for(int i=(int)length-1;i>=0;i--){
        unsigned run=1, match=0, ref=0, left=length-i;
        while(run<274 && run<left && data[i+run]==data[i])run++;
        if(left>=3 && run<17){
            for(unsigned at=previous[i];at && i+1-at<=4096;at=previous[at-1]){
                unsigned n=0;
                while(n<17 && n<left && data[at-1+n]==data[i+n])n++;
                if(n>match){ match=n;ref=(at-1+0xFEF)&4095; }
                if(match==17)break;
            }
        }
        for(unsigned phase=0;phase<8;phase++){
            Path *p=&paths[i][phase];unsigned next=(phase+1)&7;
            unsigned base=(1+!phase)*(weight+1);
            *p=(Path){paths[i+1][next].cost+base,1,0};
            for(unsigned n=3;n<=match;n++)
                offer(p,paths[i+n][next].cost+base+weight+1,n,ref);
            for(unsigned n=4;n<=run;n++)
                offer(p,paths[i+n][next].cost+base+(n<19?1:2)*(weight+1),n,REPEAT);
            Group g=keep[i];
            if(!phase && g.span)offer(p,paths[i+g.span][0].cost+g.bytes*weight,g.span,COPY_GROUP);
        }
    }
    unsigned off=9,flag=0,phase=0;
    for(unsigned i=0;i<length;){
        Path p=paths[i][phase];unsigned n=p.length;
        if(!n || off+32>sizeof packed)fail("Encoder overflow");
        if(p.ref==COPY_GROUP){
            memcpy(packed+off,src+keep[i].offset,keep[i].bytes);off+=keep[i].bytes;
        }else{
            if(!phase){flag=off++;packed[flag]=0;}
            if(n==1){packed[flag]|=1u<<phase;packed[off++]=data[i];}
            else if(p.ref!=REPEAT){packed[off++]=p.ref;packed[off++]=((p.ref>>4)&240)|(n-3);}
            else if(n<=18){packed[off++]=data[i];packed[off++]=((n-3)<<4)|15;}
            else{packed[off++]=n-19;packed[off++]=15;packed[off++]=data[i];}
            phase=(phase+1)&7;
        }
        i+=n;
    }
    return off-9;
}

void pack_scene(uint8_t *src,size_t cap,const uint8_t *old,const uint8_t *data,unsigned length){
    if(!length || length>BATTLE_SIZE || unpack_type3(src,cap,check,sizeof check)!=length || memcmp(check,old,length))
        fail("Unexpected source scene");
    if(!memcmp(old,data,length))return;
    index_groups(src,old,data,length);
    unsigned budget=u32(src+1),n=0;
    for(unsigned w=1;w<=4096;w*=2){
        n=encode(src,data,w,length);
        if(n<=budget)break;
    }
    if(n>budget)fail("Scene stream exceeds its original extent (%u > %u)",n,budget);
    memcpy(src+1,&n,4);memcpy(src+9,packed+9,n);
    if(unpack_type3(src,cap,check,sizeof check)!=length || memcmp(check,data,length))
        fail("Encoded scene did not round-trip");
    printf("OK: type-3 %s stream %u -> %u bytes, %u decoded bytes verified\n",
           length==BATTLE_SIZE?"battle":"world",budget,n,length);
}
