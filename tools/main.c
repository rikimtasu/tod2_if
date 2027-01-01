#include "tod2.h"
#include <errno.h>
#include <sys/stat.h>

int main(int argc, char **argv) {
    if (argc > 3 || (argc == 2 && !strcmp(argv[1], "--help"))) {
        printf("Usage: tod2 [ISO-or-directory] [output-directory]\nDefaults: %s, %s\n",
               DEFAULT_INPUT, DEFAULT_OUTPUT);
        return argc > 3;
    }
    static Overlays images;
    static char text[32768];
    read_disc(argc > 1 ? argv[1] : DEFAULT_INPUT, &images);
    close_disc();
    size_t len = build_patch(&images, text, sizeof text);
    const char *dir = argc > 2 ? argv[2] : DEFAULT_OUTPUT;
    char *path = join_path(dir, PATCH_NAME);
    char *tmp = join_path(dir, PATCH_NAME ".tmp");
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
