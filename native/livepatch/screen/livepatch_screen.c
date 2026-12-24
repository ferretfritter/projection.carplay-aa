/* bin/livepatch-screen: projection.carplay-aa's livepatch.c with one more kind, screen (libCarPlayCore, on top of its
 * core patch): CarPlay Scale's code (screen.S, screen.c) in a new LOAD, reached from the /info answer. Site search, cave
 * and call tables are from xwtk/projection-tools livepatch_addons.c. GPL-3.0-or-later. */
#define main livepatch_main
#include "livepatch.c"
#undef main
#include "screen_gen.h"

int nav_selftest(const uint8_t *code, uint32_t n, uint32_t fn_off) { return 1; } /* the turn-by-turn self-test is not part of this tool */

#define DT_RELSZ 18
#define COUNT(a) ((int)(sizeof(a) / sizeof((a)[0])))

static int refuse(const char *kind, const char *why, uint32_t at)
{
    fprintf(stderr, "livepatch: %s: %s (0x%x)\n", kind, why, at);
    return ST_REFUSE;
}

/* ---------- sites ---------- */

struct site {
    const char *name;
    int32_t back;     /* site = where the window starts + back */
    const char *win;  /* hex, ?? = any byte (branches and literal offsets move with the code) */
    const char *fn;   /* exported function the site is in, or NULL */
    uint32_t fn_off;  /* the site's offset in it */
};

/* the one place in the executable LOAD where the window matches */
static int find_win(const struct image *im, const char *win, uint32_t *va)
{
    uint32_t n = (uint32_t)strlen(win) / 2, s, k;
    int pat[32], found = 0;
    struct load L;
    if (n > 32 || nth_load(im, 0, &L) != 0 || L.off != 0 || L.va != 0 || L.filesz > im->n)
        return -1;
    for (k = 0; k < n; k++) {
        char t[3] = {win[2 * k], win[2 * k + 1], 0};
        pat[k] = t[0] == '?' ? -1 : (int)strtol(t, NULL, 16);
    }
    for (s = 0; s + n <= L.filesz; s += 2) {
        for (k = 0; k < n && (pat[k] < 0 || im->b[s + k] == pat[k]); k++)
            ;
        if (k < n)
            continue;
        if (found++)
            return -1;
        *va = s;
    }
    return found ? 0 : -1;
}

static int locate_sites(const struct image *im, const char *kind, const struct site *S, int n, uint32_t *out)
{
    int i;
    for (i = 0; i < n; i++) {
        uint32_t v, sz, hit;
        if (find_win(im, S[i].win, &hit) != 0)
            return refuse(kind, S[i].name, 0);
        out[i] = hit + (uint32_t)S[i].back;
        if (S[i].fn && (sym_by_name(im, S[i].fn, &v, &sz) != 0 || (v & ~1u) + S[i].fn_off != out[i]))
            return refuse(kind, S[i].name, out[i]);
        if (out[i] + 32 > im->n)
            return refuse(kind, S[i].name, out[i]);
    }
    return ST_STOCK;
}

static int bytes_at(const struct image *im, uint32_t at, const char *hex)
{
    uint32_t k;
    for (k = 0; hex[2 * k]; k++) {
        char t[3] = {hex[2 * k], hex[2 * k + 1], 0};
        if (at + k >= im->n || im->b[at + k] != strtol(t, NULL, 16))
            return 0;
    }
    return 1;
}

/* the literal a Thumb ldr loads: T1, or T2 with a positive offset */
static int lit_of(const struct image *im, uint32_t at, uint32_t *lit)
{
    uint32_t h1 = r16(im->b + at), h2 = r16(im->b + at + 2);
    if ((h1 & 0xF800) == 0x4800)
        *lit = ((at + 4) & ~3u) + (h1 & 0xff) * 4;
    else if (h1 == 0xF8DF)
        *lit = ((at + 4) & ~3u) + (h2 & 0xfff);
    else
        return -1;
    return 0;
}

/* ---------- caves ---------- */

/* The library is ours if its last program header is an R|X LOAD that starts with the headers (as recv's) and has the
 * cave's marker after its table. */
static int cave_there(const struct image *im, const char *marker, uint32_t marker_at)
{
    uint32_t phoff = r32(im->b + 28), n = r16(im->b + 44), base;
    const uint8_t *p;
    if (n < 2 || phoff + n * 32 > im->n)
        return 0;
    p = im->b + phoff + (n - 1) * 32;
    base = r32(p + 4);
    marker_at += base + n * 32;
    return r32(p) == PT_LOAD && (r32(p + 24) & PF_X) && base == r32(p + 8) && base == phoff &&
           marker_at + strlen(marker) < im->n && memcmp(im->b + marker_at, marker, strlen(marker) + 1) == 0;
}

/* relocate the program headers to a new LOAD after the library and put the cave behind them (patch_recv's layout) */
static int add_cave(struct image *im, const uint8_t *cave, uint32_t len, uint32_t *at)
{
    uint32_t phoff = r32(im->b + 28), n = r16(im->b + 44), i, base, filesz, end = (uint32_t)im->n, loads = 0;
    uint32_t shend = r32(im->b + 32) + (uint32_t)r16(im->b + 46) * r16(im->b + 48);
    struct load L;
    uint8_t *b, *p;
    for (i = 0; nth_load(im, (int)i, &L) == 0; i++, loads++)
        if (L.va + L.memsz > end)
            end = L.va + L.memsz;
    if (loads != 2 || n > 15)
        return -1;
    base = page_up(end > shend ? end : shend);
    filesz = (n + 1) * 32 + len;
    b = (uint8_t *)realloc(im->b, base + filesz);
    if (!b)
        return -1;
    im->b = b;
    memset(b + im->n, 0, base + filesz - im->n);
    memcpy(b + base, b + phoff, n * 32);
    for (i = 0; i < n; i++)
        if (r32(b + base + i * 32) == PT_PHDR) {
            p = b + base + i * 32;
            w32(p + 4, base);
            w32(p + 8, base);
            w32(p + 12, base);
            w32(p + 16, (n + 1) * 32);
            w32(p + 20, (n + 1) * 32);
        }
    p = b + base + n * 32;
    w32(p, PT_LOAD);
    w32(p + 4, base);
    w32(p + 8, base);
    w32(p + 12, base);
    w32(p + 16, filesz);
    w32(p + 20, filesz);
    w32(p + 24, PF_R | PF_X);
    w32(p + 28, ELF_PAGE);
    w32(b + 28, base);
    put16(b + 44, (uint16_t)(n + 1));
    *at = base + (n + 1) * 32;
    memcpy(b + *at, cave, len);
    im->n = base + filesz;
    return parse_elf(im);
}

static int branch_to(struct image *im, uint32_t site, uint32_t target)
{
    return enc_wide(site, target, 0, im->b + site);
}

/* the GOT slot relocated against a symbol */
static int find_got(const struct image *im, const char *name, uint32_t *va)
{
    uint32_t rel, sz, str, sym, i, ro, yo, no;
    int found = 0;
    if (dyn_find(im, DT_REL, &rel) || dyn_find(im, DT_RELSZ, &sz) || dyn_find(im, DT_STRTAB, &str) ||
        dyn_find(im, DT_SYMTAB, &sym) || va_ok(im, rel, &ro) || va_ok(im, sym, &yo) || sz > im->n - ro)
        return -1;
    for (i = 0; i + 8 <= sz; i += 8) {
        uint32_t s = r32(im->b + ro + i + 4) >> 8;
        if (s == 0 || s >= (im->n - yo) / 16 || va_ok(im, str + r32(im->b + yo + s * 16), &no) != 0 ||
            strcmp((char *)im->b + no, name) != 0)
            continue;
        if (found && *va != r32(im->b + ro + i))
            return -1;
        *va = r32(im->b + ro + i);
        found = 1;
    }
    return found ? 0 : -1;
}


static const struct site info_site = {"INFO", 0, "????????079b0546002b45d1d9f80400", NULL, 0}; /* bl AirPlayCopyServerInfo */
enum { T_PLT, T_GOT, T_SYM };
/* words 0 and 1 are the stock call and the way back; the rest in screen.c's order */
static const struct { int kind; const char *name; } calls[] = {
    {T_SYM, "gLogCategory_AirPlayReceiverCore"}, {T_GOT, "kCFLDictionaryKeyCallBacksCFLTypes"},
    {T_GOT, "kCFLDictionaryValueCallBacksCFLTypes"}, {T_GOT, "kCFLArrayCallBacksCFLTypes"}, {T_PLT, "CFDictionaryGetValue"},
    {T_PLT, "CFDictionarySetValue"}, {T_PLT, "CFRelease"}, {T_PLT, "CFBinaryPlistV0CreateWithData"}, {T_PLT, "CFArrayGetCount"},
    {T_PLT, "CFArrayGetValueAtIndex"}, {T_PLT, "CFArrayCreateMutable"}, {T_PLT, "CFArrayAppendValue"},
    {T_PLT, "CFDictionaryCreateMutable"}, {T_PLT, "CFDictionarySetInt64"}, {T_PLT, "LogPrintF"}, {T_PLT, "CFGetTypeID"},
    {T_PLT, "CFArrayGetTypeID"}, {T_PLT, "CFDictionaryGetTypeID"}, {T_PLT, "CFDictionaryApplyFunction"},
    {T_PLT, "CFDictionaryGetInt64"}};

static int patch_screen(struct image *im)
{
    uint32_t t[2 + COUNT(calls)], site, sz, info, at, w;
    int i, rc;
    if (cave_there(im, "cpscreen1", SCREEN_TABLE + 4 * (2 + COUNT(calls))))
        return ST_ALREADY;
    if (locate_sites(im, "screen", &info_site, 1, &site) != ST_STOCK)
        return ST_REFUSE;
    if (sym_by_name(im, "AirPlayCopyServerInfo", &t[0], &sz) != 0 || t[0] == 0)
        return refuse("screen", "AirPlayCopyServerInfo", 0);
    if (dec_bl(site, r16(im->b + site), r16(im->b + site + 2), 1, &info) != 0 || info != (t[0] & ~1u))
        return refuse("screen", "not the stock instruction", site);
    t[0] |= 1;
    t[1] = site + 5;
    for (i = 0; i < COUNT(calls); i++) {
        rc = calls[i].kind == T_PLT ? find_plt(im, calls[i].name, &t[2 + i])
           : calls[i].kind == T_GOT ? find_got(im, calls[i].name, &t[2 + i])
           : sym_by_name(im, calls[i].name, &t[2 + i], &sz) != 0 || t[2 + i] == 0;
        if (rc != 0)
            return refuse("screen", calls[i].name, 0);
    }
    if (add_cave(im, screen_cave, sizeof screen_cave, &at) != 0)
        return refuse("screen", "no room for the cave", 0);
    w = at + SCREEN_TABLE;
    for (i = 0; i < 2 + COUNT(calls); i++)
        w32(im->b + w + 4 * i, t[i] - w);
    if (branch_to(im, site, at + SCREEN_ENTRY))
        return refuse("screen", "branch out of range", at);
    return ST_STOCK;
}

/* livepatch-screen check <file> | apply <src> <dst>: 0 stock (patched), 10 already, 1 refuse */
int main(int argc, char **argv)
{
    struct image im;
    int st, apply = argc == 4 && strcmp(argv[1], "apply") == 0;
    if (!apply && !(argc == 3 && strcmp(argv[1], "check") == 0))
        return 2;
    if (load_image(argv[2], &im) != 0)
        return ST_REFUSE;
    st = parse_elf(&im) != 0 ? refuse("screen", "not a 32-bit ARM library", 0) : patch_screen(&im);
    if (st == ST_STOCK && apply && wr_file(argv[3], im.b, im.n) != 0) {
        remove(argv[3]);
        st = refuse("screen", "cannot write the output", 0);
    }
    free(im.b);
    return st;
}
