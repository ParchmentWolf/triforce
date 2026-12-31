/* (Triforce) Enhancements' Cosmetics page: Link's colours, a colour a part and an age, shown at once in play and on the pause
   menu's Link, the game's files as they are.

   The renderer dyes them (gpu/vk/char_dye.h): each texture of a part is served with a mark in its smallest level
   (hos_cosmetics_romfs, from the mod's or the game's own, kept in <game>/cosmetics). One only he wears is dyed wherever it is drawn,
   and its draws tell the renderer his model: what he shares (the Kokiri their cloth, everyone the iris) is dyed on it alone. His
   tunics, gauntlets, boots, swords and shields are the adult's whoever has them: theirs are the colours of the age he is now.

   The colours are kept as the launcher's Character page keeps them, <game>/mods/~Link colors/link_colors.json: either reads the
   other's (Linkle's, with her mod on, ~Linkle colors/). The recoloured files its Apply makes beside it are not served (host/mods.c): the dye does what they did. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "hos_paths.h"
#include "oot_body.h"
#include "../gpu/vk/vk_api.h"
#include "../gpu/vk/link_parts.h"   /* (the parts, where each lies) */
#include "../third_party/zstd/lib/zstd.h"

extern const char *hos_romfs_dir;   /* nn_fs.c */
void rx_option_set(int id, int value);

#define SLOT_ANYONE 29       /* (char_dye.h's slots kAnyone, kChild and kAdult: NetPlay's puppets have the first ones) */
#define SLOT_CHILD 30
#define SLOT_ADULT 31

#define MOST 128
static const LinkPiece *pieces = link_pieces;   /* (who is played: hero) */
static int npieces = LINK_PIECES, linkle, hero_now;   /* (hero_now: link_parts.h HERO_*) */
/* the mod folder a mod file is in (host/mods.c's host path, ...\mods\<folder>\romfs\...), into out */
static void mod_folder(const char *host, char *out, size_t cap) {
    const char *r = strstr(host, "\\romfs\\"), *r2 = strstr(host, "/romfs/");
    if (!r || (r2 && r2 < r)) r = r2;
    const char *e = r ? r : host + strlen(host), *b = e;
    while (b > host && b[-1] != '\\' && b[-1] != '/') b--;
    snprintf(out, cap, "%.*s", (int)(e - b), b);
}
static void hero(void) {   /* (who is played, from the start on: the mod of the model whose folder sorts last, as host/mods.c serves a file) */
    static volatile LONG known;
    if (InterlockedCompareExchange(&known, 0, 0) == 2) return;
    if (InterlockedCompareExchange(&known, 1, 0) == 0) {
        int hos_mods_file(const char *rel, char *out, size_t cap);
        static const struct { const char *model; int hero; } models[] = {{LINKLE_MODEL, HERO_LINKLE}, {RUTO_MODEL, HERO_RUTO}, {ZELDA_MODEL, HERO_ZELDA}, {MALON_MODEL, HERO_MALON}};
        char path[MAX_PATH], folder[MAX_PATH], best[MAX_PATH] = "", seen[512] = "";
        for (size_t i = 0; i < sizeof models / sizeof models[0]; i++) {
            if (!hos_mods_file(models[i].model, path, sizeof path)) continue;
            int h = models[i].hero;
            if (h == HERO_RUTO) {   /* (Revali's mod gives his as the Gerudo's too: Ruto's has a file of hers beside it) */
                char own[MAX_PATH + 96];
                const char *r = strstr(path, "romfs");
                snprintf(own, sizeof own, "%.*s%s", r ? (int)(r + 6 - path) : 0, path, RUTO_OWN);
                if (!r || GetFileAttributesA(own) == INVALID_FILE_ATTRIBUTES) h = HERO_REVALI;
            }
            mod_folder(path, folder, sizeof folder);
            snprintf(seen + strlen(seen), sizeof seen - strlen(seen), "%s%s (%s)", seen[0] ? ", " : "", link_heroes[h].name, folder);
            if (!best[0] || _stricmp(folder, best) > 0) snprintf(best, sizeof best, "%s", folder), hero_now = h;
        }
        pieces = link_heroes[hero_now].pieces, npieces = link_heroes[hero_now].npieces, linkle = hero_now == HERO_LINKLE;
        if (npieces > MOST) hos_log("cosmetics: %s has %d parts, past %d: the first %d alone", link_heroes[hero_now].name, npieces, MOST, MOST), npieces = MOST;
        if (strchr(seen, ',')) hos_log("cosmetics: several characters' mods are on: %s; %s is played, the others' files mix with hers: turn the others off", seen, link_heroes[hero_now].name);
        else if (seen[0]) hos_log("cosmetics: %s is played (%s)", link_heroes[hero_now].name, best);
        InterlockedExchange(&known, 2);
    }
    while (InterlockedCompareExchange(&known, 0, 0) != 2) Sleep(0);
}
static const char *age_key(int adult) {
    static char keys[HEROES][2][24];
    char *k = keys[hero_now][adult];
    if (!k[0]) snprintf(k, sizeof keys[0][0], hero_now ? "\"%s:%s\"" : "\"%.0s%s\"", link_heroes[hero_now].key, adult ? "adult" : "child");
    return k;
}

int hos_oot_cosmetics_linkle(void) { hero(); return linkle; }   /* (host/oot_timeless.c) */

static int first_of(int i) {   /* (a texture's place: the first piece that names it) */
    for (int k = 0; k < i; k++) if (!strcmp(pieces[k].tex, pieces[i].tex)) return k;
    return i;
}

static int shared(int i) {   /* (another's too: dyed on him alone. Ruto's, Zelda's, Malon's and Revali's are NPCs' textures) */
    return !strncmp(pieces[i].tex, "Angin_Tile_", 11) || !strncmp(pieces[i].tex, "Eye_", 4) || !strncmp(pieces[i].tex, "CmnTex_", 7) ||
           (hero_now > HERO_LINKLE && strstr(pieces[i].tex, "Npc_"));
}
static unsigned mark_of(int i) {   /* (by whose it is: char_dye.h kChildPart and kAdultPart) */
    i = first_of(i);
    return (shared(i) ? 3000u : !strcmp(pieces[i].age, "child") ? 4000u : 5000u) + (unsigned)i;
}

/* ---- the colours */
#define COLORS 64
typedef struct { char part[24]; uint8_t rgb[3], speed; } Color;   /* (speed: Rainbow's, 1 to 100; 0 the colour stays) */
static Color colors[2][COLORS];   /* (0 the child's, 1 the adult's) */
static int ncolors[2];
static char others[4096];         /* (the file's colours of the other one, Link's or Linkle's, kept as they are) */
static int loaded, version = 1;   /* (version: moves with a change, for the renderer to be told) */
static SRWLOCK lock = SRWLOCK_INIT;
int hos_pad_right(int up);   /* (nn_hid.c) */

static int gear_part(const char *part) {   /* (a tunic's, the boots', a sword's, a shield's) */
    static const char *const starts[] = {"goron", "zora", "iron_", "hover_", "kokiri_sword", "kokiri_hilt", "kokiri_blade", "master_", "biggoron_", "deku_", "hylian_", "mirror_",
                                         "gloves", "gauntlet_", "silver_", "golden_", "bracelet_"};
    for (size_t i = 0; i < sizeof starts / sizeof starts[0]; i++) if (!strncmp(part, starts[i], strlen(starts[i]))) return 1;
    return 0;
}
static int known(int adult, const char *part) {
    if (!strcmp(part, "navi") || !strcmp(part, "eyes")) return 1;
    if (!adult && gear_part(part)) adult = 1;   /* (young Link's too, with Timeless Equipment) */
    for (int i = 0; i < npieces; i++)
        if (!strcmp(pieces[i].age, adult ? "adult" : "child") && !strcmp(pieces[i].part, part)) return 1;
    return 0;
}
static Color *color_of(int adult, const char *part) {
    for (int i = 0; i < ncolors[adult]; i++) if (!strcmp(colors[adult][i].part, part)) return &colors[adult][i];
    return NULL;
}
static void color_put(int adult, const char *part, const uint8_t rgb[3]) {   /* (rgb NULL: the game's own again) */
    Color *col = color_of(adult, part);
    if (!rgb) {
        if (col) *col = colors[adult][--ncolors[adult]];
        return;
    }
    if (!col && ncolors[adult] < COLORS && strlen(part) < sizeof col->part) {
        col = &colors[adult][ncolors[adult]++];
        strcpy(col->part, part), col->speed = 0;
    }
    if (col) memcpy(col->rgb, rgb, 3);
}

/* ---- files */
static int game_folder(char *out, size_t cap) {   /* (with its separator) */
    hos_game_path_a(out, (DWORD)cap);
    char *s = strrchr(out, '\\'), *f = strrchr(out, '/');
    if (f > s) s = f;
    if (!s) return 0;
    s[1] = 0;
    return 1;
}
static uint8_t *file_read(const char *path, size_t *n) {   /* (a zero after it) */
    HANDLE h = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) return NULL;
    LARGE_INTEGER sz = {0};
    uint8_t *d = NULL;
    size_t got = 0;
    if (GetFileSizeEx(h, &sz) && sz.QuadPart > 0 && sz.QuadPart < (64LL << 20) && (d = (uint8_t *)malloc((size_t)sz.QuadPart + 1))) {
        DWORD r = 0;
        while (got < (size_t)sz.QuadPart && ReadFile(h, d + got, (DWORD)((size_t)sz.QuadPart - got), &r, NULL) && r) got += r;
        if (got != (size_t)sz.QuadPart) free(d), d = NULL;
        else d[got] = 0;
    }
    CloseHandle(h);
    *n = d ? got : 0;
    return d;
}
static int file_write(const char *path, const void *d, size_t n) {   /* (whole or not at all) */
    char tmp[MAX_PATH + 8];
    snprintf(tmp, sizeof tmp, "%s.tmp", path);
    HANDLE h = CreateFileA(tmp, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) return 0;
    DWORD put = 0;
    const int ok = WriteFile(h, d, (DWORD)n, &put, NULL) && put == n;
    CloseHandle(h);
    if (ok && MoveFileExA(tmp, path, MOVEFILE_REPLACE_EXISTING)) return 1;
    DeleteFileA(tmp);
    return 0;
}

/* the pairs "part": "#rrggbb" of the file's object named key, or "part": "~speed" of a Rainbow's */
static void colors_of(const char *text, const char *key, int adult) {
    const char *at = strstr(text, key), *open = at ? strchr(at + strlen(key), '{') : NULL, *end = open ? strchr(open, '}') : NULL;
    for (const char *q = open; q && q < end;) {
        const char *k0 = strchr(q, '"');
        if (!k0 || k0 > end) break;
        const char *k1 = strchr(k0 + 1, '"'), *v0 = k1 ? strchr(k1 + 1, '"') : NULL, *v1 = v0 ? strchr(v0 + 1, '"') : NULL;
        if (!v1 || v1 > end) break;
        unsigned rgb;
        char part[24];
        if ((size_t)(k1 - k0 - 1) < sizeof part && v0[1] == '#' && sscanf(v0 + 2, "%6x", &rgb) == 1) {
            memcpy(part, k0 + 1, (size_t)(k1 - k0 - 1)), part[k1 - k0 - 1] = 0;
            const uint8_t c[3] = {(uint8_t)(rgb >> 16), (uint8_t)(rgb >> 8), (uint8_t)rgb};
            if (known(adult, part)) color_put(adult, part, c);
        } else if ((size_t)(k1 - k0 - 1) < sizeof part && v0[1] == '~' && sscanf(v0 + 2, "%3u", &rgb) == 1) {
            memcpy(part, k0 + 1, (size_t)(k1 - k0 - 1)), part[k1 - k0 - 1] = 0;
            Color *col = color_of(adult, part);
            if (col) col->speed = (uint8_t)(rgb > 100 ? 100 : rgb);
        }
        q = v1 + 1;
    }
}
static void load(void) {   /* (lock held) */
    if (loaded) return;
    loaded = 1;
    char dir[MAX_PATH], path[MAX_PATH + 64];
    if (!game_folder(dir, sizeof dir)) return;
    size_t n = 0;
    snprintf(path, sizeof path, "%smods/~%s colors/link_colors.json", dir, link_heroes[hero_now].name);
    char *text = (char *)file_read(path, &n);
    if (!text) return;
    colors_of(text, age_key(0), 0), colors_of(text, age_key(1), 1);
    const char *runs = strstr(text, "\"rainbow\"");
    if (runs) colors_of(runs, age_key(0), 0), colors_of(runs, age_key(1), 1);
    for (int i = 0; i < 2 * HEROES; i++) {   /* (the others' colours in it kept as they are: the launcher's file has Link's and Linkle's both) */
        if (i / 2 == hero_now) continue;
        char key[32];
        snprintf(key, sizeof key, i / 2 ? "\"%s:%s\"" : "\"%.0s%s\"", link_heroes[i / 2].key, i % 2 ? "adult" : "child");
        const char *at = strstr(text, key), *end = at ? strchr(at, '}') : NULL;
        const size_t have = strlen(others);
        if (end && have + (size_t)(end - at) + 16 < sizeof others) snprintf(others + have, sizeof others - have, "    %.*s,\n", (int)(end + 1 - at), at);
    }
    free(text);
    hos_log("cosmetics: %s's colours: %d as a child, %d as an adult (%s)", link_heroes[hero_now].name, ncolors[0], ncolors[1], path);
}
static void save(void) {   /* (lock held) */
    char dir[MAX_PATH], path[MAX_PATH + 64], off[MAX_PATH + 64], text[16384];
    if (!game_folder(dir, sizeof dir)) return;
    snprintf(path, sizeof path, "%smods", dir), CreateDirectoryA(path, NULL);
    snprintf(path, sizeof path, "%smods/~%s colors", dir, link_heroes[hero_now].name), snprintf(off, sizeof off, "%smods/%s~%s colors", dir, hero_now ? "_" : "-", link_heroes[hero_now].name);
    if (GetFileAttributesA(path) == INVALID_FILE_ATTRIBUTES && !MoveFileExA(off, path, 0)) CreateDirectoryA(path, NULL);
    size_t k = (size_t)snprintf(text, sizeof text, "{\n  \"colors\": {\n");
    for (int a = 0; a < 2; a++) {
        k += (size_t)snprintf(text + k, sizeof text - k, "    %s: {", age_key(a));
        for (int gear = 0, n = 0; gear < 2; gear++)   /* (his own parts first: NetPlay tells the others the first ones of a long list) */
            for (int i = 0; i < ncolors[a]; i++) {
                if (gear_part(colors[a][i].part) != gear) continue;
                k += (size_t)snprintf(text + k, sizeof text - k, "%s\n      \"%s\": \"#%02x%02x%02x\"", n++ ? "," : "", colors[a][i].part, colors[a][i].rgb[0],
                                      colors[a][i].rgb[1], colors[a][i].rgb[2]);
            }
        k += (size_t)snprintf(text + k, sizeof text - k, "%s},\n", ncolors[a] ? "\n    " : "");
    }
    char made[40] = "";
    const time_t now = time(NULL);
    const struct tm *u = gmtime(&now);
    if (u) strftime(made, sizeof made, "%Y-%m-%dT%H:%M:%SZ", u);
    k += (size_t)snprintf(text + k, sizeof text - k, "%s    \"hero\": \"%s\"\n  },\n  \"rainbow\": {\n", others, hero_now ? link_heroes[hero_now].key : "link");
    for (int a = 0; a < 2; a++) {   /* (the launcher's file has no such part and passes it by) */
        int n = 0;
        k += (size_t)snprintf(text + k, sizeof text - k, "    %s: {", age_key(a));
        for (int i = 0; i < ncolors[a]; i++)
            if (colors[a][i].speed) k += (size_t)snprintf(text + k, sizeof text - k, "%s\"%s\": \"~%d\"", n++ ? ", " : "", colors[a][i].part, colors[a][i].speed);
        k += (size_t)snprintf(text + k, sizeof text - k, "}%s\n", a ? "" : ",");
    }
    k += (size_t)snprintf(text + k, sizeof text - k, "  },\n  \"ootrr\": null,\n  \"made\": \"%s\"\n}", made);
    snprintf(off, sizeof off, "%s/link_colors.json", path);
    const int ok = k < sizeof text && file_write(off, text, k);
    char mod[96];
    snprintf(mod, sizeof mod, "{\n  \"name\": \"%s's colors\",\n  \"author\": \"Triforce\"\n}", link_heroes[hero_now].name);
    snprintf(path + strlen(path), sizeof path - strlen(path), "/triforce_mod.json");
    if (GetFileAttributesA(path) == INVALID_FILE_ATTRIBUTES) file_write(path, mod, strlen(mod));
    hos_log("cosmetics: %s's colours %s: %d as a child, %d as an adult (%s)", link_heroes[hero_now].name, ok ? "kept" : "NOT kept", ncolors[0], ncolors[1], off);
}

/* ---- the marked textures */
static uint32_t rd16(const uint8_t *p) { return (uint32_t)(p[0] | p[1] << 8); }
static uint32_t rd32(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static uint64_t rd64(const uint8_t *p) { return rd32(p) | (uint64_t)rd32(p + 4) << 32; }
/* the mark in the last level's first block, as char_dye.h id_of, id_of_bc and id_of_bc7 read it: 1 made */
static int mark(uint8_t *b, size_t n, unsigned id) {
    uint8_t *brti = NULL;
    for (size_t i = 0; !brti && i + 4 <= n && i < 0x10000; i++) if (!memcmp(b + i, "BRTI", 4)) brti = b + i;
    if (!brti || (size_t)(brti - b) + 0x78 > n) return 0;
    const uint32_t kind = rd32(brti + 0x1c) >> 8, levels = rd16(brti + 0x16);
    const uint64_t table = rd64(brti + 0x70);
    if (kind == 0x0b && levels > 2 && table + 8ull * levels <= n) {   /* (plain texels: in the last level but one, 2 x 2, its first row of them) */
        const uint64_t at = rd64(b + table + 8ull * (levels - 2));
        const uint8_t m[8] = {0x50, 0x4e, 0x54, 0x49, (uint8_t)id, (uint8_t)(id >> 8), 0xa5, 0x5a};
        if (at + 8 > n) return 0;
        memcpy(b + at, m, 8);
        return 1;
    }
    const int astc = kind >= 0x2d && kind <= 0x3a, bc = kind == 0x1a ? 1 : kind == 0x1c ? 3 : kind == 0x20 ? 7 : 0;
    if ((!astc && !bc) || levels < 2 || table + 8ull * levels > n) return 0;   /* (one level alone: the mark would be the picture) */
    const uint64_t last = rd64(b + table + 8ull * (levels - 1));
    if (last + 16 > n) return 0;
    const uint8_t lo = (uint8_t)id, hi = (uint8_t)(id >> 8);
    const uint8_t a[16] = {0xfc, 0xfd, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0x4e, 0x50, 0x49, 0x54, lo, hi, 0xff, 0xff};
    const uint8_t c7[16] = {0, 0x4e, 0x50, 0x54, 0x49, lo, hi, 0xa5, 0x5a}, c1[8] = {0x50, 0x4e, 0x54, 0x49, lo, hi, 0xa5, 0x5a};
    if (astc) memcpy(b + last, a, 16);
    else if (bc == 7) memcpy(b + last, c7, 16);
    else memcpy(b + last + (bc == 3 ? 8 : 0), c1, 8);
    return 1;
}
/* a .zs file unpacked, with the game's own dictionary when its frame was made with it (Pack/ZsDic.pack.zs, zs.zsdic) */
static uint8_t *unpack(const uint8_t *in, size_t n, const ZSTD_DDict *dict, size_t *out_n) {
    const unsigned long long size = ZSTD_getFrameContentSize(in, n);
    if (!size || size == ZSTD_CONTENTSIZE_ERROR || size == ZSTD_CONTENTSIZE_UNKNOWN || size > (64u << 20)) return NULL;
    uint8_t *out = (uint8_t *)malloc((size_t)size);
    ZSTD_DCtx *z = out ? ZSTD_createDCtx() : NULL;
    const size_t got = !z ? 0 : dict ? ZSTD_decompress_usingDDict(z, out, (size_t)size, in, n, dict) : ZSTD_decompressDCtx(z, out, (size_t)size, in, n);
    ZSTD_freeDCtx(z);
    if (got != size) return free(out), NULL;
    *out_n = got;
    return out;
}
static const ZSTD_DDict *dictionary(void) {   /* (lock held) */
    static ZSTD_DDict *dict;
    static int tried;
    if (tried || !hos_romfs_dir) return dict;
    tried = 1;
    char path[MAX_PATH + 32];
    size_t n = 0, pn = 0;
    snprintf(path, sizeof path, "%s/Pack/ZsDic.pack.zs", hos_romfs_dir);
    uint8_t *raw = file_read(path, &n), *p = raw ? unpack(raw, n, NULL, &pn) : NULL;
    free(raw);
    if (p && pn > 0x20 && !memcmp(p, "SARC", 4)) {
        const uint32_t data = rd32(p + 12), count = rd16(p + 0x1a);
        const size_t names = 0x20 + 16 * (size_t)count + 8;
        for (uint32_t i = 0; i < count && 0x20 + 16 * (size_t)(i + 1) <= pn; i++) {
            const uint8_t *node = p + 0x20 + 16 * (size_t)i;
            const size_t name = names + 4 * (size_t)(rd32(node + 4) & 0xffffff);
            const uint32_t a = rd32(node + 8), b = rd32(node + 12);
            if (name + 9 <= pn && !memcmp(p + name, "zs.zsdic", 9) && a < b && (size_t)data + b <= pn) dict = ZSTD_createDDict(p + data + a, b - a);
        }
    }
    free(p);
    return dict;
}
static int write_packed(const char *path, const uint8_t *d, size_t n) {   /* (a zstd frame of raw blocks, as host/prompts.c) */
    const size_t block = 128u << 10, blocks = (n + block - 1) / block;
    uint8_t *out = (uint8_t *)malloc(9 + blocks * 3 + n);
    if (!out) return 0;
    size_t o = 0;
    out[o++] = 0x28, out[o++] = 0xb5, out[o++] = 0x2f, out[o++] = 0xfd, out[o++] = 0xa0;
    for (int k = 0; k < 4; k++) out[o++] = (uint8_t)(n >> (8 * k));
    for (size_t at = 0; at < n;) {
        const size_t part = n - at > block ? block : n - at;
        const uint32_t head = (uint32_t)(at + part >= n) | (uint32_t)(part << 3);
        out[o++] = (uint8_t)head, out[o++] = (uint8_t)(head >> 8), out[o++] = (uint8_t)(head >> 16);
        memcpy(out + o, d + at, part), o += part, at += part;
    }
    const int ok = file_write(path, out, o);
    free(out);
    return ok;
}
/* host/mods.c hos_mods_romfs: a part's texture (key: its path, lower case; host: the mod's file of it, NULL the game's) served
   marked: 1, out its file. Made once, again when the file it is made from is another */
int hos_cosmetics_romfs(const char *rel, const char *key, const char *host, char *out, size_t cap) {
    static signed char made[MOST];   /* (0 not looked at, 1 there, -1 cannot be) */
    if (strncmp(key, "tex/", 4)) return 0;
    hero();
    int i = 0;
    for (; i < npieces; i++) {
        const char *a = pieces[i].tex, *b = key + 4;
        while (*a && (*a >= 'A' && *a <= 'Z' ? *a + 32 : *a) == *b) a++, b++;
        if (!*a && !strcmp(b, ".bntx.zs")) break;
    }
    if (i == npieces || !hos_romfs_dir) return 0;
    char dir[MAX_PATH], src[MAX_PATH + 160], dst[MAX_PATH + 160], note[MAX_PATH + 160], want[MAX_PATH + 240];
    if (!game_folder(dir, sizeof dir)) return 0;
    snprintf(dst, sizeof dst, "%scosmetics/Tex/%s.bntx.zs", dir, pieces[i].tex);
    AcquireSRWLockExclusive(&lock);
    if (!made[i]) {
        made[i] = -1;
        if (host) snprintf(src, sizeof src, "%s", host);
        else snprintf(src, sizeof src, "%s/%s", hos_romfs_dir, rel);
        WIN32_FIND_DATAA at;
        HANDLE look = FindFirstFileA(src, &at);
        if (look != INVALID_HANDLE_VALUE) {
            FindClose(look);
            snprintf(want, sizeof want, "4 %u %s %lu %lu %lu", mark_of(i), src, (unsigned long)at.nFileSizeLow, (unsigned long)at.ftLastWriteTime.dwLowDateTime,
                     (unsigned long)at.ftLastWriteTime.dwHighDateTime);
            snprintf(note, sizeof note, "%s.from", dst);
            size_t n = 0, dn = 0;
            char *was = (char *)file_read(note, &n);
            if (was && !strcmp(was, want) && GetFileAttributesA(dst) != INVALID_FILE_ATTRIBUTES) made[i] = 1;
            free(was);
            if (made[i] != 1) {
                uint8_t *raw = file_read(src, &n), *d = raw ? unpack(raw, n, NULL, &dn) : NULL;
                if (raw && !d) d = unpack(raw, n, dictionary(), &dn);
                free(raw);
                char folder[MAX_PATH + 32];
                snprintf(folder, sizeof folder, "%scosmetics", dir), CreateDirectoryA(folder, NULL);
                snprintf(folder, sizeof folder, "%scosmetics/Tex", dir), CreateDirectoryA(folder, NULL);
                if (d && mark(d, dn, mark_of(i)) && write_packed(dst, d, dn) && file_write(note, want, strlen(want))) made[i] = 1;
                else hos_log("cosmetics: %s cannot be dyed (%s)", pieces[i].tex, d ? "its format, or no room for it" : src);
                free(d);
            }
        }
    }
    const int ok = made[i] == 1;
    ReleaseSRWLockExclusive(&lock);
    if (ok) snprintf(out, cap, "%s", dst);
    return ok;
}

/* ---- the renderer told */
static SRWLOCK say_lock = SRWLOCK_INIT;
void hos_dye_say(unsigned id, const uint8_t *say, int n) {   /* (char_dye.h option: the bytes, then their id; one at a time) */
    AcquireSRWLockExclusive(&say_lock);
    for (int i = 0; i < n; i++) rx_option_set(HOS_OPT_DYE_BYTE, say[i]);
    rx_option_set(HOS_OPT_DYE_SAID, (int)id);
    ReleaseSRWLockExclusive(&say_lock);
}
static void put16(uint8_t *o, int *k, unsigned v) { o[(*k)++] = (uint8_t)v, o[(*k)++] = (uint8_t)(v >> 8); }
static int age_now;   /* (1 the child, 2 the adult; 0 not known) */
static int tunic_now;   /* (young Linkle's, with Timeless Equipment: 1 the Goron Tunic, 2 the Zora Tunic; her own clothes are coloured for it) */
static const Color *cloth_of(int a, const char *part) {   /* (lock held) */
    static const Color own[2] = {{"goron", {LINKLE_CHILD_GORON >> 16, LINKLE_CHILD_GORON >> 8 & 255, LINKLE_CHILD_GORON & 255}, 0},
                                 {"zora", {LINKLE_CHILD_ZORA >> 16, LINKLE_CHILD_ZORA >> 8 & 255, LINKLE_CHILD_ZORA & 255}, 0}};
    const int worn = a == 0 && linkle && !strcmp(part, "kokiri") ? __atomic_load_n(&tunic_now, __ATOMIC_RELAXED) : 0;
    if (!worn) return color_of(a, part);
    const Color *col = color_of(0, own[worn - 1].part);
    return col ? col : &own[worn - 1];
}
static void colors_say(void) {   /* (lock held) each texture of each age: its parts' colours, the ones not set left out */
    static uint8_t told[2][MOST][480];   /* (what each was last told as: one that is the same is not dyed again) */
    for (int a = 0; a < 2; a++)
        for (int i = 0; i < npieces; i++) {
            if (first_of(i) != i || (!shared(i) && a != (strcmp(pieces[i].age, "child") != 0))) continue;
            uint8_t say[480] = {0};
            int k = 1, np = 0;
            for (int j = i; j < npieces; j++) {
                const LinkPiece *p = &pieces[j];
                if (strcmp(p->tex, pieces[i].tex) || strcmp(p->age, a ? "adult" : "child") || k + 12 + 8 * p->areas > (int)sizeof say) continue;
                const int tunic = gear_part(p->part);
                const Color *col = cloth_of(tunic && __atomic_load_n(&age_now, __ATOMIC_RELAXED) == 1 ? 0 : a, p->part);
                const int band = p->hue_hi > 0;
                int stays = 0;   /* (not set, within a texture whose rest is: told, so that the rest does not go over it) */
                for (int r = j + 1; !col && band && r < npieces; r++) {
                    const LinkPiece *o = &pieces[r];
                    stays |= !strcmp(o->tex, p->tex) && !strcmp(o->age, p->age) && o->hue_hi <= 0 && color_of(gear_part(o->part) && __atomic_load_n(&age_now, __ATOMIC_RELAXED) == 1 ? 0 : a, o->part);
                }
                if (!col && !stays) continue;
                if (col) memcpy(say + k, col->rgb, 3);
                k += 3;
                put16(say, &k, band ? (unsigned)(p->hue_lo * 10) : 0), put16(say, &k, band ? (unsigned)(p->hue_hi * 10) : 3600);
                say[k++] = band ? (uint8_t)(p->sat * 250) : 0, say[k++] = (uint8_t)(p->val * 250), say[k++] = 252, say[k++] = (uint8_t)((!col ? 0x40 : col->speed ? 0x80 : 0) | p->areas);
                if (col && col->speed) say[k++] = col->speed;
                for (int q = 0; q < 4 * p->areas; q++) put16(say, &k, (unsigned)(p->area[q / 4][q % 4] * 10000));
                np++;
            }
            say[0] = (uint8_t)np;
            if (!memcmp(say, told[a][i], sizeof say)) continue;
            memcpy(told[a][i], say, sizeof say);
            hos_dye_say((unsigned)(!shared(i) ? SLOT_ANYONE : a ? SLOT_ADULT : SLOT_CHILD) << 16 | mark_of(i), say, np ? k : 1);
        }
}

static void colours_tell(void) {   /* (the file's colours told once, then each change) */
    static int told, told_age, told_tunic;
    int hos_oot_timeless_tunic(void);   /* (host/oot_timeless.c) */
    hero();
    AcquireSRWLockExclusive(&lock);
    load();
    const int age = __atomic_load_n(&age_now, __ATOMIC_RELAXED), tunic = linkle ? hos_oot_timeless_tunic() : 0;
    __atomic_store_n(&tunic_now, tunic, __ATOMIC_RELAXED);
    if ((told != version || told_age != age || told_tunic != tunic) && (told || tunic || ncolors[0] + ncolors[1])) colors_say(), told = version, told_age = age, told_tunic = tunic;
    ReleaseSRWLockExclusive(&lock);
}
static uint64_t ld64_ok(uint64_t a) { return a >= 0x10000 && hos_guest_range(a, 8) ? *(const uint64_t *)GP(a) : 0; }
/* (our character's skinning palettes' places, told for her age's slot when they move: the textures she shares with others are dyed
   on her model by them, as NetPlay's puppets are. One with no texture of her own (Ruto, Zelda, Revali) is known by these alone) */
static void palettes_tell(Ctx *c, uint64_t actor, int age) {
    static uint64_t sent[4];
    static int sent_age;
    if (age != sent_age) {
        if (sent_age) {
            uint8_t none[8] = {0};
            hos_dye_say(0x40000000u | (unsigned)(sent_age == 1 ? SLOT_CHILD : SLOT_ADULT), none, 8);
        }
        memset(sent, 0, sizeof sent), sent_age = age;
    }
    const uint64_t model = oot_call(c, 0x80994de0ULL, actor, 0, 0, 0), parts = model ? ld64_ok(model + 0x28) : 0;
    const int np = parts && hos_guest_range(model + 0x20, 4) ? (int)*(const uint32_t *)GP(model + 0x20) : 0;
    for (int q = 0; q < 4 && q < np; q++) {
        const uint64_t pk = ld64_ok(parts + (uint64_t)q * 8), inst = pk ? ld64_ok(pk) : 0;
        const uint64_t w = inst ? ld64_ok(inst + 0x1a8) : 0, pal = w ? ld64_ok(w + 8) : 0;
        if (!pal || pal == sent[q]) continue;
        uint8_t say[8];
        for (int i = 0; i < 8; i++) say[i] = (uint8_t)(pal >> (8 * i));
        hos_dye_say(0x40000000u | (unsigned)(age == 1 ? SLOT_CHILD : SLOT_ADULT), say, 8);
        sent[q] = pal;
    }
}
void hos_oot_cosmetics_update(Ctx *c, uint64_t actor) {   /* (Link's update, host/hos_main.c) */
    const int age = oot_call(c, 0x804d6db0ULL, actor, 0, 0, 0) & 1 ? 1 : 2;
    __atomic_store_n(&age_now, age, __ATOMIC_RELAXED);
    colours_tell();
    palettes_tell(c, actor, age);
}
void hos_oot_cosmetics_menu(Ctx *c) {   /* (a game's menu's update, host/oot_menu.c) */
    (void)c;
    colours_tell();
}

/* ---- the page (gpu/vk/vk_menu.cpp, through MkwVkHost's cosmetics) */
int hos_oot_cosmetics(int op, int which, const char *part, unsigned *rgb) {
    int r = 0;
    const int adult = which == 2;
    if (op == HOS_COSMETICS_STICK) return hos_pad_right(which);
    hero();
    if (op == HOS_COSMETICS_HERO) return hero_now;
    if (op == HOS_COSMETICS_LINK) return __atomic_load_n(&age_now, __ATOMIC_RELAXED);
    AcquireSRWLockExclusive(&lock);
    load();
    if (op == HOS_COSMETICS_GET && part && rgb) {
        const Color *col = known(adult, part) ? color_of(adult, part) : NULL;
        if (col) *rgb = (unsigned)(col->rgb[0] << 16 | col->rgb[1] << 8 | col->rgb[2]), r = 1;
    } else if (op == HOS_COSMETICS_SET && part && known(adult, part)) {
        const uint8_t c[3] = {(uint8_t)((rgb ? *rgb : 0) >> 16), (uint8_t)((rgb ? *rgb : 0) >> 8), (uint8_t)(rgb ? *rgb : 0)};
        const int both = !strcmp(part, "navi") || !strcmp(part, "eyes");   /* (one fairy, one iris: both ages') */
        for (int a = 0; a < 2; a++) if (both || a == adult) color_put(a, part, rgb ? c : NULL);
        version++, r = 1;
    } else if (op == HOS_COSMETICS_GET_RAINBOW && part && rgb) {
        const Color *col = known(adult, part) ? color_of(adult, part) : NULL;
        *rgb = col ? col->speed : 0, r = *rgb > 0;
    } else if (op == HOS_COSMETICS_SET_RAINBOW && part) {
        const int both = !strcmp(part, "navi") || !strcmp(part, "eyes");
        for (int a = 0; a < 2; a++) {
            Color *col = both || a == adult ? color_of(a, part) : NULL;
            if (col) col->speed = (uint8_t)(rgb && *rgb <= 100 ? *rgb : 0), version++, r = 1;
        }
    } else if (op == HOS_COSMETICS_KEEP) save(), r = 1;
    ReleaseSRWLockExclusive(&lock);
    if (op == HOS_COSMETICS_KEEP) colours_tell();
    return r;
}
