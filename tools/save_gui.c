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
    MELEE,
    CASTERS,
    GUARD_TEST,
    RECOVERY_TEST,
    WHO,
    HP_BOX,
    TP_BOX,
    GAUGE_BOX,
    STATS,
    GEAR,
    ARTE_LIST,
    USES_BOX,
    ARTE_INFO,
    ROW = 100,
    BUTTON = 0x80,
    EDIT = 0x81,
    LABEL = 0x82,
    LIST = 0x83,
    COMBO = 0x85,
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
    LB_GETCURSEL = 0x188,
    CB_ADDSTRING = 0x143,
    CB_GETCURSEL = 0x147,
    CB_RESETCONTENT = 0x14B,
    CB_SETCURSEL = 0x14E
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
    word(624);
    word(375);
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

    control(0, BUTTON, GROUPBOX, "Choose a character", 12, 126, 223, 121);
    line(0, "Character", 22, 141, 66);
    line(0, "Lv.", 98, 141, 23);
    line(0, "HP / Max", 124, 141, 57);
    line(0, "EXP", 188, 141, 34);
    for (unsigned i = 0; i < MEMBERS; i++) {
        unsigned y = 157 + 14 * i, id = ROW + i * 4;
        control(id, BUTTON, TAB, character[i + 1], 22, y - 2, 65, 13);
        line(id + 1, "-", 98, y, 23);
        line(id + 2, "-", 124, y, 61);
        line(id + 3, "-", 188, y, 43);
    }
    control(0, BUTTON, GROUPBOX, "Party order", 243, 126, 151, 121);
    control(PARTY_LIST, LIST, TAB | BORDER | 0x100 | 0x200000 | 1, "", 253, 141, 131, 73);
    button(UP, "Move &up", 253, 220, 63);
    button(DOWN, "Move &down", 321, 220, 63);
    line(0, "Gald", 14, 258, 29);
    control(GALD_BOX, EDIT, TAB | BORDER | 0x80, "", 44, 255, 69, 15);
    line(0, "Lens", 124, 258, 30);
    control(LENS_BOX, EDIT, TAB | BORDER | 0x80, "", 153, 255, 42, 15);
    line(STATUS, "", 210, 258, 184);
    control(0, BUTTON, GROUPBOX, "Test presets   /   Formation or resources for the first four", 12, 277,
            382, 41);
    button(MELEE, "Melee party", 22, 292, 83);
    button(CASTERS, "Caster party", 111, 292, 83);
    button(GUARD_TEST, "991 gauge", 200, 292, 83);
    button(RECOVERY_TEST, "10 TP", 289, 292, 95);
    control(NOTICE, LABEL, 0x80, "Exports always use a new file. Keep your original slot as a backup.",
            13, 326, 380, 32);

    control(WHO, BUTTON, GROUPBOX, "Combat setup", 405, 6, 207, 112);
    line(0, "HP", 415, 20, 44);
    line(0, "TP", 476, 20, 44);
    line(0, "SB gauge", 537, 20, 58);
    control(HP_BOX, EDIT, TAB | BORDER | 0x80, "", 415, 32, 54, 15);
    control(TP_BOX, EDIT, TAB | BORDER | 0x80, "", 476, 32, 54, 15);
    control(GAUGE_BOX, EDIT, TAB | BORDER | 0x80, "", 537, 32, 65, 15);
    control(STATS, LABEL, 0x80, "", 415, 54, 190, 61);
    control(0, BUTTON, GROUPBOX, "Equipment   /   Item ID and slots (ID:level)", 405, 123, 207, 106);
    control(GEAR, LABEL, 0x80, "", 415, 138, 190, 87);
    control(0, BUTTON, GROUPBOX, "Artes and spells", 405, 234, 207, 84);
    line(0, "Technique", 415, 248, 112);
    line(0, "Uses", 548, 248, 50);
    control(ARTE_LIST, COMBO, TAB | 0x200000 | 3, "", 415, 261, 124, 123);
    control(USES_BOX, EDIT, TAB | BORDER | 0x80, "", 548, 261, 54, 15);
    control(ARTE_INFO, LABEL, 0x80, "", 415, 284, 188, 30);
    button(RESET, "&Reset edits", 405, 337, 86);
    button(EXPORT, "&Export copy...", 498, 337, 114);
}

static Save original;
static Values pending;
static bool loaded, testing;
static const char *initial_path;
static Window window;
static unsigned current, row_count, rows[ARTES];
static int selected_arte;
static bool filling, changed[4];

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
        snprintf(row, sizeof row, "%u.   %-10s   %s", i + 1, character[pending.party[i]],
                 clear_save(&original) ? ""
                 : i < ACTIVE          ? "Active"
                                       : "Reserve");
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
    text(STATUS, "Party order edited in memory");
}

static void warn(const char *msg);

static void select_arte(int selected) {
    selected_arte = selected;
    filling = true;
    if (selected < 0 || (unsigned)selected >= row_count) {
        enabled(USES_BOX, false);
        text(USES_BOX, "");
        text(ARTE_INFO, "No techniques recorded");
    } else {
        unsigned slot = rows[selected];
        const uint8_t *a = arte_record(&original, current, slot);
        text(USES_BOX, "%u", pending.members[current].uses[slot]);
        text(ARTE_INFO, "%s   /   Enchants (ID:level)\r\n%u:%u      %u:%u",
             a[1] & 1 ? "Learned" : "Locked", a[2], a[3], a[4], a[5]);
        enabled(USES_BOX, !clear_save(&original) && recruited(&original, current) && (a[1] & 1));
    }
    filling = false;
    changed[3] = false;
}

static void show_member(unsigned i) {
    current = i;
    const Combat *c = &pending.members[i];
    const uint8_t *a = actor(&original, i);
    bool can_edit = !clear_save(&original) && recruited(&original, i);
    filling = true;
    text(WHO, "%s   /   %s", character[i + 1], can_edit ? "Combat setup" : "Read only");
    text(HP_BOX, "%u", c->hp);
    if (c->tp >= 0 && c->tp <= 100 && c->tp == (unsigned)c->tp)
        text(TP_BOX, "%.0f", c->tp);
    else
        text(TP_BOX, "%.2f", c->tp);
    text(GAUGE_BOX, "%u", c->gauge);
    enabled(HP_BOX, can_edit && u16(a + HP_OFFSET) > 0);
    enabled(TP_BOX, can_edit);
    enabled(GAUGE_BOX, can_edit);
    char stats[240], gear[320] = {0};
    stat_summary(&original, i, stats, sizeof stats);
    text(STATS, "%s", stats);
    for (unsigned j = 0; j < EQUIPMENT; j++) {
        if (j) strcat(gear, "\r\n");
        size_t used = strlen(gear);
        gear_summary(&original, i, j, gear + used, sizeof gear - used);
    }
    text(GEAR, "%s", gear);
    SendDlgItemMessageA(window, ARTE_LIST, CB_RESETCONTENT, 0, 0);
    row_count = 0;
    for (unsigned j = 0; j < ARTES; j++) {
        const uint8_t *tech = arte_record(&original, i, j);
        if (!tech[0]) continue;
        char name[48];
        snprintf(name, sizeof name, "%u - %s", tech[0], technique_name(tech[0]));
        rows[row_count++] = j;
        SendDlgItemMessageA(window, ARTE_LIST, CB_ADDSTRING, 0, (intptr_t)name);
    }
    enabled(ARTE_LIST, row_count > 0);
    SendDlgItemMessageA(window, ARTE_LIST, CB_SETCURSEL, 0, 0);
    memset(changed, 0, sizeof changed);
    select_arte(row_count ? 0 : -1);
}

// Only parse changed controls. A rounded display must not overwrite fractional TP.
static const char *store_member(void) {
    const int controls[] = {HP_BOX, TP_BOX, GAUGE_BOX, USES_BOX};
    const char *fields[] = {"hp", "tp", "sbm", "uses"};
    Values v = pending;
    for (unsigned k = 0; k < COUNT(controls); k++) {
        if (!changed[k]) continue;
        char buf[64], arg[96];
        GetDlgItemTextA(window, controls[k], buf, sizeof buf);
        if (k == 3) {
            if (selected_arte < 0 || (unsigned)selected_arte >= row_count)
                return "Select an arte or spell.";
            unsigned id = arte_record(&original, current, rows[selected_arte])[0];
            snprintf(arg, sizeof arg, "%u:%u:%s", current + 1, id, buf);
        } else
            snprintf(arg, sizeof arg, "%u:%s", current + 1, buf);
        const char *err = set_combat(&original, &v, fields[k], arg);
        if (err) return err;
    }
    pending = v;
    text(ROW + current * 4 + 2, "%u / %u", v.members[current].hp,
         u16(actor(&original, current) + MAX_HP_OFFSET));
    memset(changed, 0, sizeof changed);
    return NULL;
}

static void preset(unsigned id) {
    const char *names[] = {"melee", "casters", "guard", "low-tp"};
    const char *err = store_member();
    if (!err) err = apply_preset(&original, &pending, names[id - MELEE]);
    if (err) {
        warn(err);
        return;
    }
    show_party(0);
    show_member(pending.party[0] - 1);
    text(STATUS, "Preset applied in memory");
}

static const char *parse_box(int id, const char *name, Values *v) {
    char buf[64];
    GetDlgItemTextA(window, id, buf, sizeof buf);
    return set_value(v, name, buf);
}

static const char *prepare(Save *out) {
    const char *err = store_member();
    if (err) return err;
    Values v = pending;
    err = parse_box(GRADE_BOX, "grade", &v);
    if (!err) err = parse_box(CLEAR_BOX, "clears", &v);
    if (!err) err = parse_box(GALD_BOX, "gald", &v);
    if (!err) err = parse_box(LENS_BOX, "lens", &v);
    return err ? err : edit_save(&original, &v, out);
}

static void populate(void) {
    bool clear = loaded && clear_save(&original);
    for (unsigned id = GRADE_BOX; id <= EXPORT; id++)
        enabled(id, loaded);
    for (unsigned id = MELEE; id <= RECOVERY_TEST; id++)
        enabled(id, loaded && !clear);
    for (unsigned i = 0; i < MEMBERS; i++)
        enabled(ROW + 4 * i, loaded && actor(&original, i)[0]);
    if (!loaded) {
        enabled(HP_BOX, false);
        enabled(TP_BOX, false);
        enabled(GAUGE_BOX, false);
        enabled(ARTE_LIST, false);
        enabled(USES_BOX, false);
    }
    if (!loaded) return;
    pending = save_values(&original);
    enabled(MELEE, !clear && pending.party[5]);
    enabled(CASTERS, !clear && pending.party[5]);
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
    show_member(pending.party[0] - 1);
    text(STATUS, "Both save checks passed");
    text(NOTICE, "%s",
         clear ? "New Game+ rebuilds the party and wallet. Edit Grade and clear count here. Use a "
                 "regular save to reorder the party."
               : "Click a name to edit HP, TP, Spirit Blaster gauge or learned technique uses. "
                 "Presets stack. Test exports on a separate card.");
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
        for (int id = HP_BOX; id <= USES_BOX; id++)
            if (id <= GAUGE_BOX || id == USES_BOX) SendDlgItemMessageA(h, id, 0xC5, 16, 0);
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
                if (!err && !clear_save(&original) && pending.party[5]) {
                    preset(CASTERS);
                    preset(GUARD_TEST);
                    preset(RECOVERY_TEST);
                    if (current != 1 || pending.party[1] != 6 || pending.members[current].gauge != 991 ||
                        pending.members[current].tp != 10)
                        err = "GUI test presets failed";
                    show_member(0);
                    text(GAUGE_BOX, "413");
                    text(TP_BOX, "37");
                    bool test_usage = selected_arte == 0 && IsWindowEnabled(GetDlgItem(h, USES_BOX));
                    unsigned slot = rows[0];
                    if (test_usage) text(USES_BOX, "400");
                    if (!err) err = store_member();
                    show_member(5);
                    if (!err) err = prepare(&copy);
                    if (!err) {
                        Values result = save_values(&copy);
                        if (result.members[0].tp != 37 || result.members[0].gauge != 413 ||
                            (test_usage && result.members[0].uses[slot] != 400) ||
                            result.members[5].tp != 10)
                            err = "Member edits did not survive character switching";
                    }
                    populate();
                    if (!err && (prepare(&copy) || memcmp(&copy, &original, sizeof copy)))
                        err = "GUI combat reset failed";
                }
            }
            if (err)
                fprintf(stderr, "UI check: %s\n", err);
            else
                puts("OK: native dialog, available combat controls, save-type restrictions, reset and "
                     "preview");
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
    if (loaded && !filling) {
        if (event == EN_CHANGE) {
            if (id >= HP_BOX && id <= GAUGE_BOX) changed[id - HP_BOX] = true;
            if (id == USES_BOX) changed[3] = true;
        }
        if (id == ARTE_LIST && event == 1) {
            int row = (int)SendDlgItemMessageA(h, ARTE_LIST, CB_GETCURSEL, 0, 0);
            const char *err = store_member();
            if (err) {
                SendDlgItemMessageA(h, ARTE_LIST, CB_SETCURSEL, selected_arte, 0);
                warn(err);
            } else
                select_arte(row);
            return 1;
        }
        if (!event && id >= ROW && id < ROW + MEMBERS * 4 && (id - ROW) % 4 == 0) {
            const char *err = store_member();
            if (err)
                warn(err);
            else
                show_member((id - ROW) / 4);
            return 1;
        }
        if (!event && id >= MELEE && id <= RECOVERY_TEST) {
            preset(id);
            return 1;
        }
    }
    if (id == GRADE_BOX && event == EN_CHANGE) {
        Values v = pending;
        if (parse_box(GRADE_BOX, "grade", &v))
            text(SPENDABLE, "Check Grade amount");
        else
            text(SPENDABLE, "Whole Grade available: %u", v.grade / 100);
    }
    if (event == EN_CHANGE && loaded && !filling) text(STATUS, "Edits in memory only");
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
