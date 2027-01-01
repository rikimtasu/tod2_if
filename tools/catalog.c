// Emit the numeric item eligibility, modifiers and limits used by this revision.
// Generated locally from the user's disc; no text, models or game code are copied.
#include "tod2.h"

static uint8_t elf[0x200000];
static const uint8_t *at(unsigned addr) { return elf + (addr-0xFF000); }

int main(int argc, char **argv) {
    DiscFiles files;
    FILE *f=open_image(argc>1?argv[1]:DEFAULT_INPUT,"SLPS_251.72",0xA86BA5E4,elf,sizeof elf,&files);
    fclose(f);
    if (files.exe.length!=1275360 || u16(at(0x215122))!=9999 || at(0x1BF210+120*28)[13]!=1)
        fail("Unexpected retail stat tables");
    puts("// Local SLPS-25172 stat catalog. Regenerate with build.cmd editor.");
    puts("static const Item items[349] = {");
    for(unsigned id=120; id<=468; id++) {
        const uint8_t *p=at(0x1BF210+id*28);
        printf("{%u,%u,{%d,%d,%d,%d}},\n",p[11],p[13],(int16_t)u16(p+14),
               (int16_t)u16(p+16),(int16_t)u16(p+18),(int16_t)u16(p+20));
    }
    puts("};\nstatic const int8_t title_bonus[160][8] = {");
    for(unsigned t=0;t<160;t++) {
        const uint8_t *p=at(0x1C34E8+16*t+4);
        putchar('{');
        for(int k=0;k<8;k++)printf("%d,",(int8_t)p[k]);
        puts("},");
    }
    puts("};\nstatic const uint8_t original_growth[6][13] = {");
    for(unsigned i=0;i<6;i++){
        const uint8_t *p=at(0x1BE3F8+i*0x200);
        putchar('{');
        for(int k=0;k<13;k++)printf("%u,",p[k]);
        puts("},");
    }
    puts("};\nstatic const int8_t effects[89][6] = {");
    for(unsigned i=0;i<32;i++) {
        const uint8_t *p=at(0x214FF8+7*i);
        if (p[0]>88 || p[1]>18 || p[4]>18) fail("Unexpected equipment effect");
        printf("[%u]={%u,%u,%d,%u,%u,%d},\n",p[0],p[1],p[2],(int8_t)p[3],p[4],p[5],(int8_t)p[6]);
    }
    puts("};");
    return ferror(stdout)!=0;
}
