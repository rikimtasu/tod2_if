#include "tod2.h"
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>

void pack_scene(uint8_t *src,size_t cap,const uint8_t *old,const uint8_t *data,unsigned length);
static Overlays original,mod;
// Compare in large runs to avoid seeking between the two ISOs every MiB.
static uint8_t pack[OVERLAY_LIMIT],raw[OVERLAY_LIMIT],block[32<<20],actual[sizeof block];
static const uint64_t size=3234004992ULL;
typedef struct { uint64_t start; size_t length; const uint8_t *bytes; } Range;
static Range edits[6];

static FILE *prepare(const char *input,Preset preset){
    read_disc(input,&original);
    DiscFiles files;
    FILE *f=disc_stream(&files);
    if(fseek(f,0,SEEK_END) || ftell(f)!=(long)size)fail("Expected a 3,234,004,992-byte Japan/Asia ISO");
    patched_image(&original,&mod,preset);
    if(read_member(0x1F77,raw)!=BATTLE_SIZE || memcmp(raw,original.battle,BATTLE_SIZE))
        fail("Raw and compressed battle scenes disagree");
    size_t len=read_member(0x11,pack);
    unsigned begin=u32(pack+4), end=u32(pack+8),world=u32(pack+12);
    if(begin<16 || end<=begin || world<=end || world>=len)fail("Invalid scene directory");
    if(read_member(0x2324,raw)!=WORLD_SIZE || memcmp(raw,original.world,WORLD_SIZE))
        fail("Raw and compressed world scenes disagree");
    pack_scene(pack+begin,end-begin,original.battle,mod.battle,BATTLE_SIZE);
    pack_scene(pack+world,len-world,original.world,mod.world,WORLD_SIZE);
    edits[0]=(Range){2048ULL*files.exe.sector,ELF_SIZE,mod.elf};
    edits[1]=(Range){member_offset(0x11)+begin,end-begin,pack+begin};
    edits[2]=(Range){member_offset(0x11)+world,len-world,pack+world};
    edits[3]=(Range){member_offset(0x1AA0),SHOP_SIZE,mod.shop};
    edits[4]=(Range){member_offset(0x1F77),BATTLE_SIZE,mod.battle};
    edits[5]=(Range){member_offset(0x2324),WORLD_SIZE,mod.world};
    for(unsigned i=0;i<COUNT(edits);i++){
        Range e=edits[i];
        if(e.start+e.length>size || (i && edits[i-1].start+edits[i-1].length>e.start))
            fail("Invalid or overlapping disc extents");
    }
    uint32_t crc=0;
    for(unsigned k=0;k<ELF_SIZE;k+=4)crc^=u32(mod.elf+k);
    printf("Patched ELF CRC: %08X\n",crc);
    return f;
}

// The verification pass reconstructs the expected contents from the read-only
// source again, covering every byte, including unmodified files and padding.
static bool transfer(FILE *input,int fd,FILE *verify,unsigned edit_count){
    if(fseek(input,0,SEEK_SET))return false;
    for(uint64_t pos=0;pos<size;pos+=sizeof block){
        size_t n=size-pos<sizeof block?size-pos:sizeof block;
        if(fread(block,1,n,input)!=n)return false;
        for(unsigned i=0;i<edit_count;i++){
            Range e=edits[i];
            uint64_t start=pos>e.start?pos:e.start,end=pos+n<e.start+e.length?pos+n:e.start+e.length;
            if(end>start)memcpy(block+(start-pos),e.bytes+(start-e.start),end-start);
        }
        if(verify){
            if(fread(actual,1,n,verify)!=n || memcmp(actual,block,n)){
                fprintf(stderr,"Unexpected ISO block at offset %llu\n",(unsigned long long)pos);return false;
            }
        }else for(size_t sent=0;sent<n;){
            ssize_t done=write(fd,block+sent,n-sent);
            if(done<0 && errno==EINTR)continue;
            if(done<=0)return false;
            sent+=done;
        }
    }
    if(fgetc(input)!=EOF || ferror(input))return false;
    return !verify || (fgetc(verify)==EOF && !ferror(verify));
}

int main(int argc,char **argv){
    if(argc==4 && !strcmp(argv[1],"compare")){
        // No preset, decompression or substitution during the final xdelta
        // comparison. Read the two independent image files byte for byte.
        FILE *tested=fopen(argv[2],"rb"),*decoded=fopen(argv[3],"rb");
        if(!tested || !decoded)fail("Cannot open both images for comparison");
        bool same=transfer(tested,-1,decoded,0);
        fclose(tested);fclose(decoded);
        if(!same)fail("Images differ or do not have the expected disc size");
        puts("OK: tested and reconstructed images are byte-identical (3,234,004,992 bytes)");
        return 0;
    }
    bool check=argc>=4 && !strcmp(argv[1],"verify");
    if(argc<4 || argc>5 || (!check && strcmp(argv[1],"create")))
        fail("Usage: image create|verify <clean.iso> <output.iso> [Balanced|PSP-QoL|Balanced-Plus]\n"
             "       image compare <tested.iso> <reconstructed.iso>");
    Preset preset=BALANCED_DISC;
    if(argc==5){
        if(!strcmp(argv[4],"PSP-QoL"))preset=PSP_QOL_DISC;
        else if(!strcmp(argv[4],"Balanced-Plus"))preset=PLUS_DISC;
        else if(strcmp(argv[4],"Balanced"))fail("Unknown preset");
    }
    FILE *input=prepare(argv[2],preset);
    if(!check){
        int fd=open(argv[3],O_WRONLY|O_CREAT|O_EXCL,0600);
        if(fd<0)fail("Choose a new output file in a writable directory");
        bool ok=transfer(input,fd,NULL,COUNT(edits));
        if(close(fd) || !ok){remove(argv[3]);fail("Cannot write image copy");}
    }
    FILE *verify=fopen(argv[3],"rb");
    bool ok=verify && transfer(input,-1,verify,COUNT(edits));
    if(verify)fclose(verify);
    close_disc();
    if(!ok){if(!check)remove(argv[3]);fail("Image verification failed");}
    puts("OK: all 3,234,004,992 bytes match the clean disc plus the selected edits");
    return 0;
}
