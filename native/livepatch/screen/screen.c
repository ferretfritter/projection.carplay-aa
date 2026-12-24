/* CarPlay Scale, in DiPO's answer to the iPhone's /info request: the main
 * display's physical size is scaled (a larger screen makes iOS draw smaller), and its usable area is described as one
 * full-screen viewArea with the dock at the side. The setting is read for each answer, so a change applies at the next
 * connection. At 100% /info stays as DiPO built it.
 * From cp-climate's hooks.c (GPL-3.0-or-later; the viewArea layout is from LIVI by Lasse Heitgres).
 * Runs inside DiPO: no globals, no libc; the library is reached through the table (screen.S). */
typedef const void *CF;
typedef long CFIndex;
extern const int table[] __attribute__((visibility("hidden")));
long sys3(long nr, long a, long b, long c) __attribute__((visibility("hidden")));
#define AT(i) ((void *)((const char *)table + table[i]))
#define FN(i, type) ((type)AT(i))
/* the order of calls[] in livepatch_screen.c */
enum { T_INFO, T_RET, T_LOGCAT, T_KEYS, T_VALUES, T_ARRAYS, T_GET, T_SET, T_RELEASE, T_PLIST, T_COUNT, T_ITEM, T_NEW_ARRAY, T_APPEND,
       T_NEW_DICT, T_SET_INT, T_LOG, T_TYPE, T_ARRAY_TYPE, T_DICT_TYPE, T_APPLY, T_GET_INT };

#define CFS(name, text) static const struct { unsigned type, refs; char s[sizeof(text)]; } name \
    __attribute__((aligned(4))) = { 0x10756u, 0x7fffffffu, text }
CFS(K_displays, "displays");
CFS(K_widthPixels, "widthPixels");
CFS(K_heightPixels, "heightPixels");
CFS(K_widthPhysical, "widthPhysical");
CFS(K_heightPhysical, "heightPhysical");
CFS(K_originX, "originXPixels");
CFS(K_originY, "originYPixels");
CFS(K_viewAreas, "viewAreas");
CFS(K_initial, "initialViewArea");
CFS(K_adjacent, "adjacentViewAreas");
CFS(K_edge, "viewAreaStatusBarEdge");
CFS(K_transition, "viewAreaTransitionControl");
CFS(K_focus, "viewAreaSupportsFocusTransfer");
CFS(K_safe, "safeArea");
CFS(K_outside, "drawUIOutsideSafeArea");
CFS(K_corners, "cornerMasks");

static CF get(CF d, CF k) { return FN(T_GET, CF (*)(CF, CF))(d, k); }
static void set(CF d, CF k, CF v) { FN(T_SET, void (*)(CF, CF, CF))(d, k, v); }
static void set_int(CF d, CF k, long long v) { FN(T_SET_INT, void (*)(CF, CF, long long))(d, k, v); }
static void release(CF o) { if (o) FN(T_RELEASE, void (*)(CF))(o); }
static int is(CF o, int type) { return o && FN(T_TYPE, unsigned long (*)(CF))(o) == FN(type, unsigned long (*)(void))(); }
static CF new_array(void) { return FN(T_NEW_ARRAY, CF (*)(CF, CFIndex, const void *))(0, 0, *(void **)AT(T_ARRAYS)); }
static CF new_dict(void) {
    return FN(T_NEW_DICT, CF (*)(CF, CFIndex, const void *, const void *))(0, 0, *(void **)AT(T_KEYS), *(void **)AT(T_VALUES));
}
static void append(CF a, CF v) { FN(T_APPEND, void (*)(CF, CF))(a, v); }

/* false / true as one-object binary plists: the library exports no boolean constants */
static CF boolean(int v) {
    static const unsigned char plist[2][42] = {
        {'b','p','l','i','s','t','0','0', 8, 8, 0,0,0,0,0,0, 1,1, 0,0,0,0,0,0,0,1, 0,0,0,0,0,0,0,0, 0,0,0,0,0,0,0,9},
        {'b','p','l','i','s','t','0','0', 9, 8, 0,0,0,0,0,0, 1,1, 0,0,0,0,0,0,0,1, 0,0,0,0,0,0,0,0, 0,0,0,0,0,0,0,9}};
    int err = 0;
    return FN(T_PLIST, CF (*)(const void *, unsigned long, int *))(plist[v], 42, &err);
}

/* ---- the setting ---- */

/* the value of "key=" as one digit, its last line wins; -1 without one */
static int setting(const char *b, long n, const char *key) {
    int v = -1;
    for (long i = 0; i < n; i++) {
        long j = i, k = 0;
        if (i && b[i - 1] != '\n') continue;
        while (key[k] && j < n && b[j] == key[k]) j++, k++;
        if (key[k] || j >= n || b[j] != '=') continue;
        j++;
        v = j < n && b[j] >= '0' && b[j] <= '9' && (j + 1 == n || b[j + 1] < '0' || b[j + 1] > '9') ? b[j] - '0' : -1;
    }
    return v;
}

/* CarPlay Scale's index, 0..6 = 70%..130%, 3 = 100% */
static int scale_index(void) {
    char b[1024];
    long n = 0, r, fd = sys3(5, (long)"/data/nemesis/epp/settings", 0, 0);
    if (fd < 0) return 3;
    while (n < (long)sizeof b && (r = sys3(3, fd, (long)(b + n), (long)sizeof b - n)) > 0) n += r;
    sys3(6, fd, 0, 0);
    int v = setting(b, n, "scale_mode") == 0 ? setting(b, n, "scale_global") : -1;
    if (v < 0) v = setting(b, n, "carplay_scale");
    return v >= 0 && v <= 6 ? v : 3;
}

/* ---- /info ---- */

static void copy_entry(CF key, CF value, void *into) { set((CF)into, key, value); }

/* d's size key in mm, times 100 / percent; returns it (0: left as it is) */
static int scale_mm(CF to, CF d, CF key, int index) {
    static const unsigned short f[7] = {1463, 1280, 1138, 1024, 931, 853, 788};   /* 1024 * 100 / percent */
    int err = 0;
    long long mm = FN(T_GET_INT, long long (*)(CF, CF, int *))(d, key, &err);
    if (err || mm <= 0 || mm > 10000) return 0;
    unsigned v = ((unsigned)mm * f[index] + 512) >> 10;
    set_int(to, key, v);
    return (int)v;
}

static void rect(CF d, CF w, CF h) {
    set(d, &K_widthPixels, w);
    set(d, &K_heightPixels, h);
    set_int(d, &K_originX, 0);
    set_int(d, &K_originY, 0);
}

__attribute__((visibility("hidden"))) void screen_info(CF info) {
    int index = scale_index();
    if (index == 3) return;
    CF displays = get(info, &K_displays);
    if (!is(displays, T_ARRAY_TYPE)) return;
    CFIndex n = FN(T_COUNT, CFIndex (*)(CF))(displays);
    if (n < 1) return;
    CF first = FN(T_ITEM, CF (*)(CF, CFIndex))(displays, 0);
    if (!is(first, T_DICT_TYPE) || get(first, &K_viewAreas)) return;
    CF w = get(first, &K_widthPixels), h = get(first, &K_heightPixels);
    if (!w || !h) return;

    CF out = new_array(), copy = new_dict(), areas = new_array(), area = new_dict(), safe = new_dict(), adjacent = new_array();
    CF no = boolean(0), yes = boolean(1);
    if (out && copy && areas && area && safe && adjacent && no && yes) {
        rect(area, w, h);
        set_int(area, &K_edge, 2);             /* the dock at the side */
        set(area, &K_transition, no);
        set(area, &K_focus, no);
        rect(safe, w, h);
        set(safe, &K_outside, yes);
        set(area, &K_safe, safe);
        append(areas, area);
        FN(T_APPLY, void (*)(CF, void (*)(CF, CF, void *), void *))(first, copy_entry, (void *)copy);
        int mw = scale_mm(copy, first, &K_widthPhysical, index), mh = scale_mm(copy, first, &K_heightPhysical, index);
        if (!get(copy, &K_corners)) set(copy, &K_corners, no);
        set(copy, &K_viewAreas, areas);
        set_int(copy, &K_initial, 0);
        set(copy, &K_adjacent, adjacent);
        append(out, copy);
        for (CFIndex i = 1; i < n; i++) append(out, FN(T_ITEM, CF (*)(CF, CFIndex))(displays, i));
        set(info, &K_displays, out);
        FN(T_LOG, void (*)(void *, const char *, int, const char *, ...))(AT(T_LOGCAT), "carplay-scale", 50,
            "CarPlay Scale: /info has %dx%d mm and a viewArea, setting %d\n", mw, mh, index);
    }
    release(out); release(copy); release(areas); release(area); release(safe); release(adjacent); release(no); release(yes);
}
