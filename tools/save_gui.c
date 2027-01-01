// Native Windows dialog. FTLC's Windows runtime exposes POSIX headers and
// dlopen, so the small set of Win32 functions used here is bound at startup.
#include "save.h"
#include <dlfcn.h>
#include <stdarg.h>

typedef void *Window;
typedef intptr_t (*DialogProc)(Window, unsigned, uintptr_t, intptr_t);
typedef struct {
    uint32_t size, pad0;
    Window owner, instance;
    const uint16_t *filter;
    uint16_t *custom;
    uint32_t custom_size, filter_index;
    uint16_t *file;
    uint32_t capacity, pad1;
    uint16_t *short_title;
    uint32_t title_size, pad2;
    const uint16_t *initial_dir, *title;
    uint32_t flags;
    uint16_t name_offset, extension_offset;
    const uint16_t *default_extension;
    intptr_t param;
    void *hook, *resource, *reserved;
    uint32_t reserved_size, flags_ex;
} FileDialog;
static_assert(sizeof(FileDialog) == 152, "Expected the x64 OPENFILENAMEW layout");

static Window (*GetModuleHandleW)(const uint16_t *);
static unsigned (*GetCurrentDirectoryW)(unsigned, uint16_t *);
static int (*WideCharToMultiByte)(unsigned, unsigned, const uint16_t *, int, char *, int, void *,
                                  void *);
static intptr_t (*DialogBoxIndirectParamW)(Window, const void *, Window, DialogProc, intptr_t);
static int (*EndDialog)(Window, intptr_t);
static int (*MessageBoxA)(Window, const char *, const char *, unsigned);
static Window (*GetDlgItem)(Window, int);
static int (*EnableWindow)(Window, int);
static int (*IsWindowEnabled)(Window);
static int (*SetDlgItemTextA)(Window, int, const char *);
static unsigned (*GetDlgItemTextA)(Window, int, char *, int);
static intptr_t (*SendDlgItemMessageA)(Window, int, unsigned, uintptr_t, intptr_t);
static int (*GetOpenFileNameW)(FileDialog *);
static int (*GetSaveFileNameW)(FileDialog *);
static unsigned (*CommDlgExtendedError)(void);

static bool bind_windows(void) {
    void *kernel = dlopen("kernel32.dll", RTLD_NOW);
    void *user = dlopen("user32.dll", RTLD_NOW);
    void *common = dlopen("comdlg32.dll", RTLD_NOW);
    if (!kernel || !user || !common) return false;
#define BIND(lib, fn)                                                                                   \
    do {                                                                                                \
        fn = (typeof(fn))dlsym(lib, #fn);                                                               \
        if (!fn) return false;                                                                          \
    } while (0)
    BIND(kernel, GetModuleHandleW);
    BIND(kernel, GetCurrentDirectoryW);
    BIND(kernel, WideCharToMultiByte);
    BIND(user, DialogBoxIndirectParamW);
    BIND(user, EndDialog);
    BIND(user, MessageBoxA);
    BIND(user, GetDlgItem);
    BIND(user, EnableWindow);
    BIND(user, IsWindowEnabled);
    BIND(user, SetDlgItemTextA);
    BIND(user, GetDlgItemTextA);
    BIND(user, SendDlgItemMessageA);
    BIND(common, GetOpenFileNameW);
    BIND(common, GetSaveFileNameW);
    BIND(common, CommDlgExtendedError);
#undef BIND
    return true;
}

enum {
    OPEN = 10,
    SUMMARY,
    MODE,
    GRADE_BOX,
    CLEAR_BOX,
    GALD_BOX,
    LENS_BOX,
    BALANCED_COST,
    STOCK_COST,
    MAXIMUM,
    PARTY_LIST,
    UP,
    DOWN,
    RESET,
    EXPORT,
    NOTICE,
    STATUS,
    SPENDABLE,
    ROW = 100,
    BUTTON = 0x80,
    EDIT = 0x81,
    LABEL = 0x82,
    LIST = 0x83,
    TAB = 0x10000,
    BORDER = 0x800000,
    GROUPBOX = 7,
    WM_INITDIALOG = 0x110,
    WM_COMMAND = 0x111,
    WM_CLOSE = 0x10,
    EN_CHANGE = 0x300,
    LB_ADDSTRING = 0x180,
    LB_RESETCONTENT = 0x184,
    LB_SETCURSEL = 0x186,
    LB_GETCURSEL = 0x188
};

// DLGTEMPLATE and DLGITEMTEMPLATE use 16-bit units with DWORD alignment.
static _Alignas(4) uint16_t layout[4096];
static unsigned pos;
static void word(unsigned n) {
    if (pos >= COUNT(layout)) abort();
    layout[pos++] = (uint16_t)n;
}
static void dword(unsigned n) {
    word(n);
    word(n >> 16);
}
static void label(const char *text) {
    while (*text)
        word((unsigned char)*text++);
    word(0);
}
static void control(unsigned id, unsigned type, unsigned style, const char *text, unsigned x, unsigned y,
                    unsigned width, unsigned height) {
    if (pos & 1) word(0);
    layout[4]++;
    dword(0x50000000u | style); // WS_CHILD | WS_VISIBLE
    dword(0);
    word(x);
    word(y);
    word(width);
    word(height);
    word(id);
    word(0xFFFF);
    word(type);
    label(text);
    word(0);
}
static void line(unsigned id, const char *text, unsigned x, unsigned y, unsigned w) {
    control(id, LABEL, 0x80, text, x, y, w, 12); // SS_NOPREFIX
}
static void button(unsigned id, const char *text, unsigned x, unsigned y, unsigned w) {
    control(id, BUTTON, TAB, text, x, y, w, 18);
}

static void make_layout(void) {
    pos = 0;
    dword(0x80CA0840u); // popup, caption, system menu, minimize, centered, custom font
    dword(0);
    word(0);
    word(0);
    word(0);
    word(406);
    word(347);
    word(0);
    word(0);
    label("Tales of Destiny 2  |  Save editor");
    word(9);
    label("Segoe UI");
    button(OPEN, "&Open save...", 12, 10, 76);
    line(MODE, "SLPS-25172   /   PS2 Japan, Asia", 99, 13, 290);
    line(SUMMARY, "Open a save slot file, or drop its folder onto the program icon.", 12, 36, 380);

    control(0, BUTTON, GROUPBOX, "Grade Shop   /   Presets for artes, spells and enchants", 12, 53, 382,
            67);
    line(0, "Grade", 22, 69, 30);
    control(GRADE_BOX, EDIT, TAB | BORDER | 0x80, "", 54, 66, 68, 15);
    line(0, "Clears", 135, 69, 34);
    control(CLEAR_BOX, EDIT, TAB | BORDER | 0x80, "", 169, 66, 31, 15);
    line(SPENDABLE, "", 213, 69, 169);
    button(BALANCED_COST, "Balanced: 3,200", 22, 91, 116);
    button(STOCK_COST, "Original: 15,000", 145, 91, 116);
    button(MAXIMUM, "Maximum: 99,999", 268, 91, 116);

    control(0, BUTTON, GROUPBOX, "Character records", 12, 126, 223, 121);
    line(0, "Character", 22, 141, 66);
    line(0, "Lv.", 98, 141, 23);
    line(0, "HP / Max", 124, 141, 57);
    line(0, "EXP", 188, 141, 34);
    for (unsigned i = 0; i < MEMBERS; i++) {
        unsigned y = 157 + 14 * i, id = ROW + i * 4;
        line(id, character[i + 1], 22, y, 72);
        line(id + 1, "-", 98, y, 23);
        line(id + 2, "-", 124, y, 61);
        line(id + 3, "-", 188, y, 43);
    }
    control(0, BUTTON, GROUPBOX, "Stored party order", 243, 126, 151, 121);
    control(PARTY_LIST, LIST, TAB | BORDER | 0x100 | 1, "", 253, 141, 131, 73);
    button(UP, "Move &up", 253, 220, 63);
    button(DOWN, "Move &down", 321, 220, 63);
    line(0, "Gald", 14, 258, 29);
    control(GALD_BOX, EDIT, TAB | BORDER | 0x80, "", 44, 255, 69, 15);
    line(0, "Lens", 124, 258, 30);
    control(LENS_BOX, EDIT, TAB | BORDER | 0x80, "", 153, 255, 42, 15);
    line(STATUS, "", 210, 258, 184);
    control(NOTICE, LABEL, 0x80, "Exports always use a new file. Keep your original slot as a backup.",
            13, 280, 380, 27);
    button(RESET, "&Reset edits", 12, 318, 78);
    button(EXPORT, "&Export copy...", 272, 318, 122);
}

static Save original;
static Values pending;
static bool loaded, testing;
static const char *initial_path;
static Window window;

static void text(int id, const char *fmt, ...) {
    char buf[320];
    va_list args;
    va_start(args, fmt);
    vsnprintf(buf, sizeof buf, fmt, args);
    va_end(args);
    SetDlgItemTextA(window, id, buf);
}

static void enabled(int id, bool value) { EnableWindow(GetDlgItem(window, id), value); }
static intptr_t list(unsigned msg, uintptr_t index, const char *value) {
    return SendDlgItemMessageA(window, PARTY_LIST, msg, index, (intptr_t)value);
}

static void show_party(unsigned selected) {
    list(LB_RESETCONTENT, 0, NULL);
    for (unsigned i = 0; i < MEMBERS && pending.party[i]; i++) {
        char row[64];
        snprintf(row, sizeof row, "%u.   %s", i + 1, character[pending.party[i]]);
        list(LB_ADDSTRING, 0, row);
    }
    list(LB_SETCURSEL, selected, NULL);
}

static void move_member(int step) {
    int i = (int)list(LB_GETCURSEL, 0, NULL), j = i + step;
    if (!loaded || clear_save(&original) || i < 0 || i >= MEMBERS || j < 0 || j >= MEMBERS ||
        !pending.party[j])
        return;
    uint8_t old = pending.party[j];
    pending.party[j] = pending.party[i];
    pending.party[i] = old;
    show_party(j);
}

static const char *parse_box(int id, const char *name, Values *v) {
    char buf[64];
    GetDlgItemTextA(window, id, buf, sizeof buf);
    return set_value(v, name, buf);
}

static const char *prepare(Save *out) {
    Values v = pending;
    const char *err = parse_box(GRADE_BOX, "grade", &v);
    if (!err) err = parse_box(CLEAR_BOX, "clears", &v);
    if (!err) err = parse_box(GALD_BOX, "gald", &v);
    if (!err) err = parse_box(LENS_BOX, "lens", &v);
    return err ? err : edit_save(&original, &v, out);
}

static void populate(void) {
    bool clear = loaded && clear_save(&original);
    for (unsigned id = GRADE_BOX; id <= EXPORT; id++)
        enabled(id, loaded);
    if (!loaded) return;
    pending = save_values(&original);
    enabled(CLEAR_BOX, pending.clears != 0);
    enabled(GALD_BOX, !clear);
    enabled(LENS_BOX, !clear);
    enabled(UP, !clear && pending.party[1]);
    enabled(DOWN, !clear && pending.party[1]);
    text(MODE, "SLPS-25172   /   %s", clear ? "Clear save   /   New Game+" : "Regular save");
    unsigned secs = u32(original.bytes + 12) / 60;
    text(SUMMARY, "Playtime   %u:%02u:%02u          Battles   %u          Best Grade   %u.%02u",
         secs / 3600, secs / 60 % 60, secs % 60, u32(original.bytes + BATTLES),
         u32(original.bytes + GRADE + 4) / 100, u32(original.bytes + GRADE + 4) % 100);
    text(GRADE_BOX, "%u.%02u", pending.grade / 100, pending.grade % 100);
    text(CLEAR_BOX, "%u", pending.clears);
    text(GALD_BOX, "%u", pending.gald);
    text(LENS_BOX, "%u", pending.lens);
    for (unsigned i = 0; i < MEMBERS; i++) {
        const uint8_t *a = actor(&original, i);
        int id = ROW + 4 * i;
        if (!a[0]) {
            for (int k = 1; k < 4; k++)
                text(id + k, "-");
            continue;
        }
        text(id + 1, "%u", (unsigned)a[0x3C]);
        text(id + 2, "%u / %u", (unsigned)u16(a + 0x3E), (unsigned)u16(a + 0x42));
        text(id + 3, "%u", u32(a + 0x34));
    }
    show_party(0);
    text(STATUS, "Both save checks passed");
    text(NOTICE, "%s",
         clear ? "New Game+ rebuilds the party and wallet. Edit Grade and clear count here. Use a "
                 "regular save to reorder the party."
               : "Move existing members only. Party and wallet edits are experimental. Test the "
                 "exported copy on a separate card.");
}

static const char *load(const char *path) {
    Save candidate;
    const char *err = read_save(path, &candidate);
    if (!err) {
        original = candidate;
        loaded = true;
        populate();
    } else if (loaded) {
        text(STATUS, "Open failed. Previous slot retained.");
    }
    return err;
}

static void warn(const char *msg) { MessageBoxA(window, msg, "ToD2 save editor", 0x30); }

static void choose_file(bool save) {
    static uint16_t file[4096], dir[4096];
    static char path[16384];
    static const uint16_t filter[] = u"All files\0*.*\0";
    static const uint16_t suggestion[] = u"ToD2-edited.save";
    Save copy;
    if (save) {
        const char *err = prepare(&copy);
        if (err) {
            warn(err);
            return;
        }
    }
    file[0] = 0;
    if (save) memcpy(file, suggestion, sizeof suggestion);
    unsigned n = GetCurrentDirectoryW(COUNT(dir), dir);
    FileDialog dlg = {.size = sizeof dlg,
                      .owner = window,
                      .file = file,
                      .capacity = COUNT(file),
                      .filter = filter,
                      .filter_index = 1,
                      .initial_dir = save && n && n < COUNT(dir) ? dir : NULL,
                      .title = save ? u"Export a NEW file outside the memory card"
                                    : u"Open the file inside the ToD2 slot folder",
                      .flags = 0x0088080C | (save ? 0 : 0x1000)};
    if (!(save ? GetSaveFileNameW(&dlg) : GetOpenFileNameW(&dlg))) {
        if (CommDlgExtendedError()) warn("Could not open the file picker.");
        return;
    }
    if (!WideCharToMultiByte(65001, 0, file, -1, path, sizeof path, NULL, NULL)) {
        warn("Unsupported filename.");
        return;
    }
    const char *err = save ? export_save(path, &copy) : load(path);
    if (err)
        warn(err);
    else if (save)
        text(STATUS, "Copy exported and verified");
}

static intptr_t dialog(Window h, unsigned msg, uintptr_t wp, intptr_t lp) {
    (void)lp;
    if (msg == WM_INITDIALOG) {
        window = h;
        for (int id = GRADE_BOX; id <= LENS_BOX; id++)
            SendDlgItemMessageA(h, id, 0xC5, 24, 0);
        populate();
        const char *err = initial_path ? load(initial_path) : NULL;
        if (testing) {
            Save copy;
            if (!err) {
                text(GRADE_BOX, "3200.25");
                err = prepare(&copy);
                if (!err && (save_values(&copy).grade != 320025 ||
                             !!IsWindowEnabled(GetDlgItem(h, GALD_BOX)) == clear_save(&original)))
                    err = "Unexpected GUI state";
                populate();
                if (!err && (prepare(&copy) || memcmp(&copy, &original, sizeof copy)))
                    err = "GUI reset failed";
            }
            if (err)
                fprintf(stderr, "UI check: %s\n", err);
            else
                puts("OK: native dialog, edit controls, save-type restrictions, reset and preview");
            EndDialog(h, err ? 1 : 0);
        } else if (err)
            warn(err);
        return 1;
    }
    if (msg == WM_CLOSE) {
        EndDialog(h, 0);
        return 1;
    }
    if (msg != WM_COMMAND) return 0;
    unsigned id = wp & 0xFFFF, event = wp >> 16;
    if (id == GRADE_BOX && event == EN_CHANGE) {
        Values v = pending;
        if (parse_box(GRADE_BOX, "grade", &v))
            text(SPENDABLE, "Check Grade amount");
        else
            text(SPENDABLE, "Whole Grade available: %u", v.grade / 100);
    }
    if (event == EN_CHANGE && loaded) text(STATUS, "Edits in memory only");
    if (event) return 0;
    switch (id) {
    case 2:
        EndDialog(h, 0);
        break;
    case OPEN:
        choose_file(false);
        break;
    case RESET:
        populate();
        break;
    case UP:
        move_member(-1);
        break;
    case DOWN:
        move_member(1);
        break;
    case BALANCED_COST:
        text(GRADE_BOX, "3200.00");
        break;
    case STOCK_COST:
        text(GRADE_BOX, "15000.00");
        break;
    case MAXIMUM:
        text(GRADE_BOX, "99999.00");
        break;
    case EXPORT:
        if (loaded) choose_file(true);
        break;
    default:
        return 0;
    }
    return 1;
}

int save_gui(const char *path, bool self_test) {
    if (!bind_windows()) {
        fputs("Windows GUI unavailable. Use --help for CLI commands.\n", stderr);
        return 1;
    }
    initial_path = path;
    testing = self_test;
    make_layout();
    intptr_t result = DialogBoxIndirectParamW(GetModuleHandleW(NULL), layout, NULL, dialog, 0);
    if (result < 0) fputs("Failed to initialize the save editor dialog.\n", stderr);
    return result != 0;
}
