#include "save.h"

static void usage(void) {
    puts("ToD2 save editor - Japanese PS2 SLPS-25172, version 9 slots\n"
         "  tod2-save                         Open the desktop editor\n"
         "  tod2-save <slot>                  Open a file or slot folder in the editor\n"
         "  tod2-save inspect <slot>          Validate and print the save\n"
         "  tod2-save details <slot> <ID>     Stats, equipment and arte records for ID 1..6\n"
         "  tod2-save inventory <slot>        Supply counts and numbered equipment bag\n"
         "  tod2-save compare <a> <b>         Compare two saves\n"
         "  tod2-save edit <slot> <new-file> --grade 3200.00 [--clears 2]\n"
         "  Regular saves also accept --party 3,1 --gald 1000 --lens 50.\n"
         "  --preset melee|casters|guard|low-tp (can be repeated)\n"
         "  --hp ID:value --tp ID:value --sbm ID:value --uses ID:arteID:count\n"
         "  --level ID:level --exp ID:total --stat ID:name:value --title ID:ownedTitle\n"
         "  --learn ID:arteID|all --rank ID:effect:rank --enchant ID:arteID:side:effect:rank\n"
         "  --difficulty 0..5 --item itemID:qty --gear bag:itemID:effect:rank:effect:rank\n"
         "  --equip ID:position:bag --slots ID:position:effect:rank:effect:rank\n"
         "  Options apply in order. Output must be a new file.");
}

static int error(const char *message) {
    fprintf(stderr, "Save editor: %s\n", message);
    return 1;
}

static void inspect(const Save *s) {
    Values v = save_values(s);
    char names[100], order[32];
    format_party(names, sizeof names, v.party, true);
    format_party(order, sizeof order, v.party, false);
    unsigned secs = u32(s->bytes + 12) / 60;
    printf("ToD2save v9 | %s | preview and file CRCs valid\n",
           clear_save(s) ? "Clear save (New Game+)" : "Regular save");
    printf("Grade %u.%02u (%u spendable) | Clears %u | Gald %u | Lens %u\n", v.grade / 100,
           v.grade % 100, v.grade / 100, v.clears, v.gald, v.lens);
    printf("Playtime %u:%02u:%02u | Battles %u | Stored party %s (%s)\n", secs / 3600, secs / 60 % 60,
           secs % 60, u32(s->bytes + BATTLES), names, order);
    puts("ID  Character   Level     Current/max HP       EXP      TP     SBM");
    for (unsigned i = 0; i < MEMBERS; i++) {
        const uint8_t *a = actor(s, i);
        if (!a[0]) continue;
        printf("%2u  %-10s  %3u        %5u / %-5u  %9u  %6.2f   %4u\n", i + 1, character[i + 1],
               (unsigned)a[0x3C], (unsigned)u16(a + HP_OFFSET), (unsigned)u16(a + MAX_HP_OFFSET),
               u32(a + 0x34), v.members[i].tp, v.members[i].gauge);
    }
    if (clear_save(s))
        puts("New Game+ resets party and wallet. Only Grade and clears are editable here.");
}

static int details(const Save *s, const char *id) {
    if (id[0] < '1' || id[0] > '6' || id[1]) return error("Choose a character ID between 1 and 6.");
    unsigned i = id[0] - '1';
    if (!actor(s, i)[0]) return error("No character record for this ID.");
    Values v = save_values(s);
    const Combat *c = &v.members[i];
    char line[240];
    printf("%s | Level %u | HP %u/%u | TP %.2f | Spirit Blaster %u\n", character[i + 1],
           actor(s, i)[0x3C], c->hp, u16(actor(s, i) + MAX_HP_OFFSET), c->tp, c->gauge);
    stat_summary(s, i, line, sizeof line);
    puts(line);
    printf("Base stats (level %u, next level in %u EXP):\n",c->level,u32(actor(s,i)+0x38));
    for(unsigned k=0;k<STAT_COUNT;k++)printf("%s=%.2f%s",stat_names[k],(double)c->base[k]/(k?16:1),k%5==4?"\n":"  ");
    printf("\nTitle %u | Owned:",c->title);
    for(unsigned t=1;t<160;t++)if(actor(s,i)[0x20+t/8]&(1<<(t%8)))printf(" %u",t);
    printf("\nGrowth per level before level scaling:");
    for(unsigned k=0;k<STAT_COUNT;k++)printf(" %s:%d",stat_names[k],(int8_t)actor(s,i)[0x94+k]);
    printf("\nEnchant ID:rank:");
    for(unsigned k=0;k<ENCHANTS;k++)if(actor(s,i)[0xA2+k*2])printf(" %u:%u",actor(s,i)[0xA2+k*2],c->enchants[k]);
    puts("");
    puts("Equipment: position, item ID, two slot ID:level pairs (0 = empty)");
    for (unsigned k = 0; k < EQUIPMENT; k++) {
        gear_summary(s, i, k, line, sizeof line);
        puts(line);
    }
    puts("ID   Type   Learned  Uses   Enchant pairs  Flags  Technique");
    for (unsigned j = 0; j < ARTES; j++) {
        const uint8_t *a = arte_record(s, i, j);
        if (!a[0]) continue;
        printf("%3u  %-6s %-7s %5u   %2u:%u   %2u:%u     %02X    %s\n", a[0],
               a[1] & 8 ? "Spell" : "Arte", a[1] & 1 ? "yes" : "no", c->uses[j], a[2], a[3], a[4], a[5],
               a[1], technique_name(a[0]));
    }
    return 0;
}

static void compare(const Save *a, const Save *b) {
    unsigned total = 0, spans = 0;
    for (unsigned i = 0; i < SAVE_BYTES;) {
        if (a->bytes[i] == b->bytes[i]) {
            i++;
            continue;
        }
        unsigned start = i;
        while (i < SAVE_BYTES && a->bytes[i] != b->bytes[i])
            i++;
        total += i - start;
        if (++spans <= 64) {
            printf("%04X..%04X  ", start, i - 1);
            for (unsigned j = start; j < i && j < start + 12; j++)
                printf("%02X ", a->bytes[j]);
            printf("-> ");
            for (unsigned j = start; j < i && j < start + 12; j++)
                printf("%02X ", b->bytes[j]);
            puts(i - start > 12 ? "..." : "");
        }
    }
    printf("%u changed bytes in %u ranges (including CRC fields)%s\n", total, spans,
           spans > 64 ? "; showing first 64" : "");
}

int main(int argc, char **argv) {
    if (argc == 1) return save_gui(NULL, false);
    if (!strcmp(argv[1], "--help")) {
        usage();
        return 0;
    }
    if (argc == 3 && !strcmp(argv[1], "--ui-test")) return save_gui(argv[2], true);
    bool detail = !strcmp(argv[1], "details"), edit = !strcmp(argv[1], "edit"),
         diff = !strcmp(argv[1], "compare"), info = !strcmp(argv[1], "inspect");
    bool inventory=!strcmp(argv[1],"inventory");
    if (!inventory && !detail && !edit && !diff && !info && argc == 2 && argv[1][0] != '-')
        return save_gui(argv[1], false);
    if (!(edit && argc >= 6 && argc % 2 == 0) && !((diff || detail) && argc == 4) &&
        !((info || inventory) && argc == 3)) {
        usage();
        return 1;
    }
    Save src, out;
    const char *err = read_save(argv[2], &src);
    if (err) return error(err);
    if(inventory){
        Values v=save_values(&src);
        printf("Difficulty %u | Item limit %u | Supplies (ID:quantity)\n",v.difficulty,src.bytes[ITEM_LIMIT]);
        for(unsigned k=1;k<=CONSUMABLES;k++)printf("%u:%u%s",k,v.inventory[k],k%10?" ":"\n");
        puts("\nBag : item : effect : rank : effect : rank");
        for(unsigned k=0;k<BAG_SLOTS;k++){
            const uint8_t *g=v.bag[k];
            if(u16(g))printf("%u:%u:%u:%u:%u:%u\n",k+1,u16(g),g[2],g[4],g[3],g[5]);
        }
        return 0;
    }
    if (detail) return details(&src, argv[3]);
    if (info) {
        inspect(&src);
        return 0;
    }
    if (diff) {
        err = read_save(argv[3], &out);
        if (err) return error(err);
        compare(&src, &out);
        return 0;
    }
    Values v = save_values(&src);
    for (int i = 4; i < argc; i += 2) {
        if (strncmp(argv[i], "--", 2)) return error("Expected an option beginning with --");
        err = set_combat(&src, &v, argv[i] + 2, argv[i + 1]);
        if (err) return error(err);
    }
    err = edit_save(&src, &v, &out);
    if (!err) err = export_save(argv[3], &out);
    if (err) return error(err);
    inspect(&out);
    printf("Verified new copy: %s\n", argv[3]);
    return 0;
}
