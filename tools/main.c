#include "tod2.h"
#include <errno.h>
#include <sys/stat.h>

int main(int argc, char **argv) {
    bool debug = argc > 1 && !strcmp(argv[1], "field-debug");
    if (debug) { argv++; argc--; }
    if (argc > 3 || (argc == 2 && !strcmp(argv[1], "--help"))) {
        printf("Usage: tod2 [field-debug] [ISO-or-directory] [output-directory]\n"
               "Input: %s; output: %s or %s for field-debug\n",
               DEFAULT_INPUT, DEFAULT_OUTPUT, FIELD_OUTPUT);
        return argc > 3;
    }
    static Overlays images;
    static uint8_t field[FIELD_SIZE];
    static char text[PATCH_LIMIT];
    read_disc(argc > 1 ? argv[1] : DEFAULT_INPUT, &images);
    if (debug && read_scene(1, field, sizeof field) != FIELD_SIZE) fail("Unexpected field overlay size");
    close_disc();
    size_t len = debug ? build_field_patch(field, text, sizeof text) : build_patch(&images, text, sizeof text);
    const char *dir = argc > 2 ? argv[2] : (debug ? FIELD_OUTPUT : DEFAULT_OUTPUT);
    char *path = join_path(dir, debug ? FIELD_PATCH_NAME : PATCH_NAME);
    char *tmp = join_path(dir, debug ? FIELD_PATCH_NAME ".tmp" : PATCH_NAME ".tmp");
    if (mkdir(dir, 0755) && errno != EEXIST) fail("Cannot create directory: %s", dir);
    FILE *f = fopen(tmp, "wb");
    if (!f) fail("Cannot create %s", tmp);
    size_t written = fwrite(text, 1, len, f);
    if (fclose(f) || written != len || rename(tmp, path)) {
        remove(tmp);
        fail("Could not publish %s", path);
    }
    printf("Built %s (%zu bytes)\n", path, len);
    free(tmp);
    free(path);
    return 0;
}
