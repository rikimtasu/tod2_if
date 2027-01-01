#include "save.h"

static void usage(void) {
    puts("ToD2 save editor - Japanese PS2 SLPS-25172, version 9 slots\n"
         "  tod2-save                         Open the desktop editor\n"
         "  tod2-save <slot>                  Open a file or slot folder in the editor\n"
         "  tod2-save inspect <slot>          Validate and print the save\n"
         "  tod2-save compare <a> <b>         Compare two saves\n"
         "  tod2-save edit <slot> <new-file> --grade 3200.00 [--clears 2]\n"
         "  Regular saves also accept --party 3,1 --gald 1000 --lens 50.\n"
         "  Options are independent. Output must be a new file.");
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
    puts("ID  Character   Level     Current/max HP       EXP");
    for (unsigned i = 0; i < MEMBERS; i++) {
        const uint8_t *a = actor(s, i);
        if (!a[0]) continue;
        printf("%2u  %-10s  %3u        %5u / %-5u  %9u\n", i + 1, character[i + 1], (unsigned)a[0x3C],
               (unsigned)u16(a + 0x3E), (unsigned)u16(a + 0x42), u32(a + 0x34));
    }
    if (clear_save(s))
        puts("New Game+ resets party and wallet. Only Grade and clears are editable here.");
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
    bool edit = !strcmp(argv[1], "edit"), diff = !strcmp(argv[1], "compare"),
         info = !strcmp(argv[1], "inspect");
    if (!edit && !diff && !info && argc == 2 && argv[1][0] != '-') return save_gui(argv[1], false);
    if (!(edit && argc >= 6 && argc % 2 == 0) && !(diff && argc == 4) && !(info && argc == 3)) {
        usage();
        return 1;
    }
    Save src, out;
    const char *err = read_save(argv[2], &src);
    if (err) return error(err);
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
        err = set_value(&v, argv[i] + 2, argv[i + 1]);
        if (err) return error(err);
    }
    err = edit_save(&src, &v, &out);
    if (!err) err = export_save(argv[3], &out);
    if (err) return error(err);
    inspect(&out);
    printf("Verified new copy: %s\n", argv[3]);
    return 0;
}
