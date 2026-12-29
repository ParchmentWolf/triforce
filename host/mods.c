/* Mods, in the layout emulators use, so RomFS mods made for them work as they are:
     <mods>/<name>/romfs/...          files that replace (or add to) the game's RomFS
     <mods>/<name>/exefs/...          .ips and .pchtxt patches of the game's code: applied when the game is built
     <mods>/<name>/cheats/<id>.txt    a cheat file for the build of the game with that id: run by host/mod_cheats.c
   <mods> is the "mods" folder beside the executable, or HOS_MODS=<dir>. A mod may sit deeper, as emulators keep them
   (<mods>/contents/<title id>/<name>/romfs): any folder holding a romfs, exefs or cheats folder is a mod. Folders whose
   names start with '-' or '_' are left out (off). When two mods have the same file, the one whose path sorts last wins
   (name them 01-..., 02-... to order them).
   Every mod file is indexed once at the start (no disk lookups per open); nn_fs.c asks hos_mods_romfs for each rom:
   path and lists a folder's mod-only entries with the game's own (hos_mods_dir_extras). HOS_FS_OVERLAY (nn_fs.c) is
   looked at after this, so a test overlay wins over mods.
   (Triforce) exefs patches cannot be applied here: the code is compiled ahead of time. A build applies them to the code it
   translates (nx2/code_mods.py walks the mods folder as find_mods below does) and writes what it did into the game
   folder; the start holds that against the mods folder as it is now (mod_code.h) and says in the log which patch files
   are built in and which wait for a build: one added or edited since, and one that is built in and has been taken away
   or switched off, which the game has until it is built again.
   From Skybound's loader (NotRexed/SkyboundTotk a64-kit/hos/mods.c, MIT): its RomFS part. */
#include "hos.h"
#include "hos_paths.h"
#include "mod_code.h"
#include "save_files.h"   /* ((Triforce) game modes: this run's file, rando_seed_scan */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "../gpu/vk/vr_server.h"   /* ((Triforce VR) VR on by a VR server running at the start */
#include "../gpu/vk/vk_api.h"     /* ((Triforce) HOS_OPT_TIMELESS */

typedef struct { char *key; char *host; uint64_t size; int is_dir, logged, seed; volatile uint64_t need; } Entry;   /* key: romfs path, lower case, '/'; need: hos_mods_table_size's; seed: the randomizer seed's (rando_seed_scan) */
static Entry *table;
extern const char *hos_romfs_dir;   /* (nn_fs.c: the game's RomFS folder) */
static size_t table_cap, table_n;
static char mods_root[MAX_PATH];   /* ((Triforce) the mods folder, as mods_scan found it: hos_mods_from_mod) */

/* ((Triforce, 12-07) A host path of ours opened with fopen: the table's paths and the ones made here are joined with Windows'
   backslashes, which CreateFileA's Linux side turns into slashes and fopen takes as part of a name. Every mod file's unpacked
   size read as 0 on Linux, so no mod file got its room (hos_mods_table_size), and NetPlay's larger actor tables aborted the
   game at its start on the Steam Deck */
static FILE *host_fopen(const char *path, const char *mode) {
#ifdef _WIN32
    return fopen(path, mode);
#else
    char p[MAX_PATH];
    size_t i = 0;
    for (; path[i] && i + 1 < sizeof p; i++) p[i] = path[i] == '\\' ? '/' : path[i];
    p[i] = 0;
    return fopen(p, mode);
#endif
}

static uint64_t hash_str(const char *s) {
    uint64_t h = 0xcbf29ce484222325ull;
    for (; *s; s++) h = (h ^ (uint8_t)*s) * 0x100000001b3ull;
    return h;
}
/* (the key of a RomFS path: lower case, '/' for '\\', and one '/' for a run of them. The audio thread opens a stream as
   "Voice/Resource//Stream/x.bwav": a loose RomFS takes that, as Windows does, and a mod's file must be found the same (a
   mod's streamed .bwav, voice lines and music, was never found: the game's own played)) */
static void lower_slash(char *s) {
    char *const start = s, *w = s;
    for (; *s; s++) {
        const char c = *s == '\\' ? '/' : (char)tolower((unsigned char)*s);
        if (c == '/' && w > start && w[-1] == '/') continue;
        *w++ = c;
    }
    *w = 0;
}
static const char *last_sep(const char *s) {   /* (a host path: '\' on Windows, '/' from host/posix) */
    const char *b = strrchr(s, '\\'), *f = strrchr(s, '/');
    return b > f ? b : f;
}
static Entry *find(const char *key) {
    if (!table_cap) return NULL;
    for (size_t i = hash_str(key) & (table_cap - 1);; i = (i + 1) & (table_cap - 1)) {
        if (!table[i].key) return NULL;
        if (!strcmp(table[i].key, key)) return &table[i];
    }
}
/* ((Triforce, 12-04) #bug-tracker "Crashed When Equipping Zora's Tunic" (v0.9.1, Playable Linkle + the launcher's Character
   tab): the Character tab's "~Link colors" sorts last, so its recoloured copy of the game's own Link (Model/Player_Adult...
   .bfres, the tunics' textures) went over Playable Linkle's model; with the rest of Linkle's files around it the game wrote
   through a null pointer as the Zora Tunic went on. A file another mod carries now stays that mod's: the colours give way
   (those parts keep the other mod's look), counted and logged after the scan */
static int link_colors_path(const char *host) {
    const char *m = strstr(host, "~Link colors");
    return m && m > host && (m[-1] == 92 || m[-1] == '/') && (m[12] == 92 || m[12] == '/');   /* (92: a backslash) */
}
static int colors_gave_way;
static int putting_seed;   /* (rando_seed_scan) */
static char colors_first[160];
static void put(const char *key, const char *host, uint64_t size, int is_dir) {
    if ((table_n + 1) * 2 > table_cap) {   /* (grow: rehash) */
        Entry *old = table;
        const size_t old_cap = table_cap;
        table_cap = table_cap ? table_cap * 2 : 1024;
        table = (Entry *)calloc(table_cap, sizeof *table);
        table_n = 0;
        for (size_t i = 0; i < old_cap; i++)
            if (old[i].key) {
                size_t j = hash_str(old[i].key) & (table_cap - 1);
                while (table[j].key) j = (j + 1) & (table_cap - 1);
                table[j] = old[i];
                table_n++;
            }
        free(old);
    }
    size_t i = hash_str(key) & (table_cap - 1);
    while (table[i].key && strcmp(table[i].key, key)) i = (i + 1) & (table_cap - 1);
    if (table[i].key && !is_dir && !table[i].is_dir && link_colors_path(host) && !link_colors_path(table[i].host)) {
        if (!colors_gave_way++) snprintf(colors_first, sizeof colors_first, "%s", key);
        return;   /* (the other mod's file stays: above) */
    }
    if (!table[i].key) table[i].key = _strdup(key), table_n++;
    else free(table[i].host);
    table[i].host = _strdup(host);
    table[i].size = size;
    table[i].is_dir = is_dir;
    table[i].seed = putting_seed;
}

/* a mod's romfs folder, recursively: rel is the path inside the RomFS so far ("" at its root) */
static int index_romfs(const char *host_dir, const char *rel, int depth) {
    if (depth > 32) return 0;   /* (hookshot: no RomFS is this deep) */
    if (!depth) {   /* (hookshot) the romfs folder itself a link (to / in a mod's archive): the walk covered the whole disk */
        const DWORD at = GetFileAttributesA(host_dir);
        if (at != INVALID_FILE_ATTRIBUTES && (at & FILE_ATTRIBUTE_REPARSE_POINT)) {
            hos_log("mods: %s is a link to a folder: left out", host_dir);
            return 0;
        }
    }
    char pat[MAX_PATH];
    snprintf(pat, sizeof pat, "%s\\*", host_dir);
    WIN32_FIND_DATAA fd;
    HANDLE f = FindFirstFileA(pat, &fd);
    if (f == INVALID_HANDLE_VALUE) return 0;
    int files = 0;
    do {
        if (!strcmp(fd.cFileName, ".") || !strcmp(fd.cFileName, "..")) continue;
        char host[MAX_PATH], key[MAX_PATH];
        snprintf(host, sizeof host, "%s\\%s", host_dir, fd.cFileName);
        /* (hookshot) a link to a folder is not followed (two links back up made the walk endless); links to files are
           (mod managers place files as links) */
        if ((fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) && (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) {
            hos_log("mods: %s is a link to a folder: left out", host);
            continue;
        }
        snprintf(key, sizeof key, "%s%s%s", rel, *rel ? "/" : "", fd.cFileName);
        lower_slash(key);
        const int is_dir = (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
        put(key, host, ((uint64_t)fd.nFileSizeHigh << 32) | fd.nFileSizeLow, is_dir);
        if (is_dir) {
            char sub_rel[MAX_PATH];
            snprintf(sub_rel, sizeof sub_rel, "%s%s%s", rel, *rel ? "/" : "", fd.cFileName);
            files += index_romfs(host, sub_rel, depth + 1);
        } else {
            files++;
        }
    } while (FindNextFileA(f, &fd));
    FindClose(f);
    return files;
}

/* the mod folders under root, sorted (a mod: a folder holding romfs, exefs or cheats) */
typedef struct { char path[MAX_PATH]; char name[MAX_PATH]; } Mod;
static Mod *mods;
static int nmods, cap_mods;
static void find_mods(const char *dir, const char *name, int depth) {
    char probe[MAX_PATH];
    snprintf(probe, sizeof probe, "%s\\romfs", dir);
    const int has_romfs = GetFileAttributesA(probe) != INVALID_FILE_ATTRIBUTES;
    snprintf(probe, sizeof probe, "%s\\exefs", dir);
    const int has_exefs = GetFileAttributesA(probe) != INVALID_FILE_ATTRIBUTES;
    snprintf(probe, sizeof probe, "%s\\cheats", dir);   /* (Triforce: a mod of cheats alone) */
    const int has_cheats = GetFileAttributesA(probe) != INVALID_FILE_ATTRIBUTES;
    if ((has_romfs || has_exefs || has_cheats) && depth > 0) {
        if (nmods == cap_mods) mods = (Mod *)realloc(mods, sizeof *mods * (size_t)(cap_mods = cap_mods ? cap_mods * 2 : 16));
        snprintf(mods[nmods].path, MAX_PATH, "%s", dir);
        snprintf(mods[nmods].name, MAX_PATH, "%s", name);
        nmods++;
        return;
    }
    if (depth >= 4) return;
    char pat[MAX_PATH];
    snprintf(pat, sizeof pat, "%s\\*", dir);
    WIN32_FIND_DATAA fd;
    HANDLE f = FindFirstFileA(pat, &fd);
    if (f == INVALID_HANDLE_VALUE) return;
    do {
        if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || fd.cFileName[0] == '.') continue;
        if (fd.cFileName[0] == '-' || fd.cFileName[0] == '_') {
            hos_log("mods: %s\\%s is off (its name starts with %c)", dir, fd.cFileName, fd.cFileName[0]);
            continue;
        }
        char sub[MAX_PATH], sub_name[MAX_PATH];
        snprintf(sub, sizeof sub, "%s\\%s", dir, fd.cFileName);
        snprintf(sub_name, sizeof sub_name, "%s%s%s", name, *name ? "/" : "", fd.cFileName);
        find_mods(sub, sub_name, depth + 1);
    } while (FindNextFileA(f, &fd));
    FindClose(f);
}
static int mod_cmp(const void *a, const void *b) { return _stricmp(((const Mod *)a)->name, ((const Mod *)b)->name); }

/* (Triforce) a file's bytes, at most `most` of them (a larger file: NULL), with a 0 after them; freed by the caller */
static char *read_whole(const char *path, size_t most, size_t *len) {
    FILE *f = host_fopen(path, "rb");
    if (!f) return NULL;
    char *data = NULL;
    size_t n = 0, cap = 0;
    for (;;) {   /* (in pieces: no room taken for more than the file has) */
        if (n == cap) {
            cap = cap ? cap * 2 : 4096;
            char *more = cap <= most + 4096 ? (char *)realloc(data, cap + 1) : NULL;
            if (!more) {
                free(data);
                fclose(f);
                return NULL;
            }
            data = more;
        }
        const size_t got = fread(data + n, 1, cap - n, f);
        if (!got) break;
        n += got;
    }
    fclose(f);
    if (n > most) {
        free(data);
        return NULL;
    }
    data[n] = 0;
    *len = n;
    return data;
}

/* (Triforce) The mods' code patches against what the game was built with (mod_code.h, nx2/code_mods.py): the build's
   record from the game folder, a line in the log for each patch file of a mod, and how many wait for a build */
enum { BUILT_MOST = 512 };
static ModCodeEntry *built;
static int nbuilt, code_waits;
static void code_record_load(void) {
    char path[MAX_PATH + 32];
    hos_game_path_a(path, MAX_PATH);
    char *slash = (char *)last_sep(path);
    if (!slash) return;
    snprintf(slash + 1, sizeof path - (size_t)(slash + 1 - path), "%s", MOD_CODE_RECORD);
    size_t len = 0;
    char *text = read_whole(path, 1 << 20, &len);
    if (!text) return;   /* (no record: a game built without code patches) */
    built = (ModCodeEntry *)calloc(BUILT_MOST, sizeof *built);
    if (built) nbuilt = mod_code_parse(text, built, BUILT_MOST);
    free(text);
}
/* (returns how many of this mod's patches wait for a build: new since it, or changed; *refused: how many the build refused) */
static int code_patches(const Mod *mod, int *refused) {
    *refused = 0;
    char pat[MAX_PATH];
    snprintf(pat, sizeof pat, "%s\\exefs\\*", mod->path);
    WIN32_FIND_DATAA fd;
    HANDLE f = FindFirstFileA(pat, &fd);
    if (f == INVALID_HANDLE_VALUE) return 0;
    int waits = 0;
    do {
        if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || !mod_code_is_patch(fd.cFileName)) continue;
        char path[MAX_PATH], rel[MOD_CODE_PATH];
        snprintf(path, sizeof path, "%s\\exefs\\%s", mod->path, fd.cFileName);
        snprintf(rel, sizeof rel, "%s/exefs/%s", mod->name, fd.cFileName);
        size_t len = 0;
        char *data = read_whole(path, 16 << 20, &len);
        const char *why = "";
        const int state = data ? mod_code_state(built, nbuilt, rel, mod_code_fnv(data, len), len, &why) : MOD_CODE_WAITS;
        free(data);
        if (state == MOD_CODE_BUILT) hos_log("mods: %s is built into the game", rel);
        else if (state == MOD_CODE_REFUSED) hos_log("mods: %s was not applied when the game was built: %s", rel, why);
        else if (state == MOD_CODE_CHANGED) hos_log("mods: %s changed since the game was built: the game has it as it was then", rel);
        else hos_log("mods: %s is not built into the game", rel);
        waits += state == MOD_CODE_CHANGED || state == MOD_CODE_WAITS;
        /* (one for another build of the game holds nothing back: mods carry a patch per game version, nx2/code_mods.py OtherBuild) */
        *refused += state == MOD_CODE_REFUSED && strncmp(why, "it is for build ", 16) != 0;
    } while (FindNextFileA(f, &fd));
    FindClose(f);
    code_waits += waits;
    return waits;
}
/* (and the patches the game has that the mods folder no longer does, with or without a mods folder) */
static void code_patches_gone(void) {
    int at = 0;
    for (const ModCodeEntry *e; (e = mod_code_gone(built, nbuilt, &at)) != NULL; code_waits++)
        hos_log("mods: %s is built into the game, and is gone from the mods folder or switched off: the game has it until it is built again",
                e->path);
    if (code_waits)
        hos_log("mods: %d code patches wait for a build: they are applied when the game is built. Build it again for the mods folder as "
                "it is now (Triforce Setup, or nx2/make_game.py --update with the game folder)", code_waits);
}

/* (Triforce) a mod's cheat file for this build of the game, cheats\<the first 16 digits of main's build id>.txt (the
   name's case does not matter), to host/mod_cheats.c; one named after another build is said and left */
static void cheat_files(const Mod *mod) {
    void hos_mod_cheats_add(const char *mod, const char *path);
    char pat[MAX_PATH], id[17];
    snprintf(id, sizeof id, "%.16s", hos_main_build_id);
    snprintf(pat, sizeof pat, "%s\\cheats\\*", mod->path);
    WIN32_FIND_DATAA fd;
    HANDLE f = FindFirstFileA(pat, &fd);
    if (f == INVALID_HANDLE_VALUE) return;
    do {
        const size_t n = strlen(fd.cFileName);
        if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || n != 20 || _stricmp(fd.cFileName + 16, ".txt")) continue;
        if (strspn(fd.cFileName, "0123456789abcdefABCDEF") != 16) continue;   /* (not named after a build: not a cheat file) */
        char path[MAX_PATH];
        snprintf(path, sizeof path, "%s\\cheats\\%s", mod->path, fd.cFileName);
        if (strlen(id) == 16 && !_strnicmp(fd.cFileName, id, 16)) hos_mod_cheats_add(mod->name, path);
        else hos_log("mods: %s/cheats/%s is for another build of the game (this one is %s): not read", mod->name, fd.cFileName, id);
    } while (FindNextFileA(f, &fd));
    FindClose(f);
}

static void mods_scan(void) {
    char root[MAX_PATH];
    if (getenv("HOS_MODS")) {
        snprintf(root, sizeof root, "%s", getenv("HOS_MODS"));
    } else {
        hos_game_path_a(root, sizeof root);
        char *slash = (char *)last_sep(root);
        if (!slash) return;
        snprintf(slash + 1, sizeof root - (size_t)(slash + 1 - root), "mods");
    }
    if (GetFileAttributesA(root) == INVALID_FILE_ATTRIBUTES) return;
    snprintf(mods_root, sizeof mods_root, "%s", root);
    find_mods(root, "", 0);
    if (!nmods) {
        hos_log("mods: none in %s (a mod: <name>\\romfs)", root);
        return;
    }
    qsort(mods, (size_t)nmods, sizeof *mods, mod_cmp);
    for (int i = 0; i < nmods; i++) {
        char dir[MAX_PATH];
        snprintf(dir, sizeof dir, "%s\\romfs", mods[i].path);
        /* (Triforce: its exefs patches, built in or waiting, first. (11-18) A mod whose code waits for a build keeps its RomFS
           files waiting too: the game crashed at its start with a mod's new files over its old code (Classic Item Slots
           put in by the Mods menu, #bug-tracker "Crashing on startup"; a build put them in step). They come with the code,
           at the next build. HOS_MODS_SPLIT=1: the files now anyway, as before) */
        /* ((Triforce, 11-25) and a mod whose code the build refused (a code cave, another build) is off whole: its RomFS
           files were made for its code. A player's "More Tunics" had its two code-cave patches refused and its 172 files
           (new tunics in the actor and game data tables) loaded over the game's own code; crashes at every loading screen) */
        int refused = 0;
        const int waits = code_patches(&mods[i], &refused);
        static int split = -1;
        if (split < 0) split = getenv("HOS_MODS_SPLIT") && atoi(getenv("HOS_MODS_SPLIT")) == 1;
        const int hold = waits > 0 && !split, off = refused > 0 && !split;
        /* ((Triforce) the launcher's recoloured files are not served: the renderer dyes Link from the colours beside them (oot_cosmetics.c) */
        const int dyed = !strcmp(mods[i].name, "~Link colors") || !strcmp(mods[i].name, "~Linkle colors");
        const int files = hold || off || dyed ? 0 : index_romfs(dir, "", 0);
        if (!off) cheat_files(&mods[i]);    /* (and its cheat file) */
        if (off)
            hos_log("mods: %s is off: %d of its code patch(es) could not be built in, and its RomFS files and cheats go with its code "
                    "(HOS_MODS_SPLIT=1: its files anyway)", mods[i].name, refused);
        else if (hold)
            hos_log("mods: %s: its RomFS files wait for the build too, with its code (%d patch(es) not built in yet)", mods[i].name, waits);
        else
            hos_log("mods: %s: %d RomFS files", mods[i].name, files);
    }
    hos_log("mods: %d mods from %s: %zu RomFS entries", nmods, root, table_n);
    if (colors_gave_way)
        hos_log("mods: ~Link colors (the launcher's Character tab) gave way to another mod in %d files, the first %s: those parts keep "
                "that mod's look", colors_gave_way, colors_first);
}

/* ((Triforce VR) VR's texts and HUD hints: vr_text/<scheme>/romfs beside the game, laid out as a mod's romfs (the text tools'
   vr_build.py writes them, one folder per Control Scheme: gesture, simplified; text_tweak/ is every mode's, all_text_scan). With VR on (the options file's vr=1) the
   Control Scheme's (vr_control_scheme: 0 Standard, 1 Full Gesture) are put over the mods' own; with VR off, none: the game's texts.
   The game reads its texts once, at its start, as it takes VR's switch: either changed, at the next start */
static void vr_text_scan(void) {
    int hos_ini_option(const char *key, int otherwise);
    char root[MAX_PATH];
    hos_game_path_a(root, sizeof root);
    char *slash = (char *)last_sep(root);
    if (!slash) return;
    if (!vr_server_running()) return;   /* (VR: a VR server running at the start, vr_server.h) */
    int v = hos_ini_option("vr_control_scheme", -1);   /* (0 Standard, 1 Full Gesture; before 12-02 vr_scheme: 0 Full Gesture, 1 Simplified) */
    if (v < 0) v = hos_ini_option("vr_scheme", 0) == 1 ? 0 : 1;
    const char *scheme = v == 0 ? "simplified" : "gesture";
    snprintf(slash + 1, sizeof root - (size_t)(slash + 1 - root), "vr_text\\%s\\romfs", scheme);
    if (GetFileAttributesA(root) == INVALID_FILE_ATTRIBUTES) return;
    hos_log("mods: VR's texts (%s): %d RomFS files", scheme, index_romfs(root, "", 0));
}

/* ((Triforce) text_tweak/romfs: every mode's, every language's texts (the ocarina's N64 controls: scripts/text_tweak), under
   the mods' own (a mod's texts are its own) and VR's */
static void all_text_scan(void) {
    char root[MAX_PATH];
    hos_game_path_a(root, sizeof root);
    char *slash = (char *)last_sep(root);
    if (!slash) return;
    snprintf(slash + 1, sizeof root - (size_t)(slash + 1 - root), "text_tweak\\romfs");
    if (GetFileAttributesA(root) != INVALID_FILE_ATTRIBUTES) hos_log("mods: the texts for every mode: %d RomFS files", index_romfs(root, "", 0));
}

/* ((Triforce) add_anims/romfs: animations added to Link (scripts/add_anims, made from the game's own clips), under every other folder:
   its size table is the one vr_text's are made over */
static void add_anims_scan(void) {
    char root[MAX_PATH];
    hos_game_path_a(root, sizeof root);
    char *slash = (char *)last_sep(root);
    if (!slash) return;
    snprintf(slash + 1, sizeof root - (size_t)(slash + 1 - root), "add_anims\\romfs");
    if (GetFileAttributesA(root) != INVALID_FILE_ATTRIBUTES) hos_log("mods: added animations: %d RomFS files", index_romfs(root, "", 0));
}

/* ((Triforce) netplay/romfs: NetPlay's puppets (scripts/netplay/puppet_pack.py: their packs, their rows in the actor tables),
   over add_anims' (its size table is made over add_anims') and under every other folder */
static void netplay_scan(void) {
    char root[MAX_PATH];
    hos_game_path_a(root, sizeof root);
    char *slash = (char *)last_sep(root);
    if (!slash) return;
    snprintf(slash + 1, sizeof root - (size_t)(slash + 1 - root), "netplay\\romfs");
    if (GetFileAttributesA(root) != INVALID_FILE_ATTRIBUTES) hos_log("mods: NetPlay's puppets: %d RomFS files", index_romfs(root, "", 0));
}

/* ((Triforce) timeless/romfs: the animations each Link lacks, lent by the other (scripts/add_anims/lend_anims.py), for Cheats'
   Timeless Equipment. The game reads Link's pack when it loads him at an age, and the pack names his animation files: it is the
   one that names the lent ones too only if the row is on then. With it off the game's own (or add_anims') is given, as on the
   console. A lent file itself is asked for by that pack alone. The size table with their room is the one always served: it is
   read once, at the start */
static char timeless_root[MAX_PATH];
static void timeless_scan(void) {
    char root[MAX_PATH], sys[MAX_PATH + 16];
    hos_game_path_a(root, sizeof root);
    char *slash = (char *)last_sep(root);
    if (!slash) return;
    snprintf(slash + 1, sizeof root - (size_t)(slash + 1 - root), "timeless\\romfs");
    if (GetFileAttributesA(root) == INVALID_FILE_ATTRIBUTES) return;
    snprintf(timeless_root, sizeof timeless_root, "%s", root);
    snprintf(sys, sizeof sys, "%s\\System", root);
    index_romfs(sys, "system", 0);
}
/* ((Triforce) big_shields/romfs: the Hylian and Mirror Shields' packs without the tag that has young Link crouch behind them
   (scripts/add_anims/big_shields.py), for Mechanics > Items' Child holds big shields: given each time the game loads one while the
   row is on (a mod's own shield is left as it is); with it off the game's own */
static char big_shields_root[MAX_PATH];
static void big_shields_scan(void) {
    char root[MAX_PATH];
    hos_game_path_a(root, sizeof root);
    char *slash = (char *)last_sep(root);
    if (!slash) return;
    snprintf(slash + 1, sizeof root - (size_t)(slash + 1 - root), "big_shields\\romfs");
    if (GetFileAttributesA(root) != INVALID_FILE_ATTRIBUTES) snprintf(big_shields_root, sizeof big_shields_root, "%s", root);
}
static char shield_packs[2][MAX_PATH];   /* (shield_packs_make: the Hylian's, the Mirror's, made over a pack below) */
static int big_shields_romfs(const char *rel, const char *key, const Entry *e, char *out, size_t cap) {
    int rx_option(int id, int otherwise);
    int hos_ini_option(const char *name, int otherwise);
    const int k = !strcmp(key, "pack/actor/weapon_shield_mirror.pack.zs");
    if (!big_shields_root[0] || (!k && strcmp(key, "pack/actor/weapon_shield_hylian.pack.zs"))) return 0;
    if (e && !shield_packs[k][0]) return 0;   /* (a pack below its tag could not be changed in: shield_packs_make says why) */
    if (rx_option(HOS_OPT_CHILD_BIG_SHIELD, hos_ini_option("child_big_shield", 0)) <= 0) return 0;
    if (e) return snprintf(out, cap, "%s", shield_packs[k]), 1;
    snprintf(out, cap, "%s\\%s", big_shields_root, rel);
    return 1;
}
/* ((Triforce) fasterquest/<mask>/romfs: FasterQuest's Skips that are copies of the game's own files (scripts/add_anims/fasterquest.py,
   its FILES: the rows of each file in the same order), each given while a row that changes it is on, as the game loads it: the copy
   made for the rows on now (mask: bit 0 its first row's). A mod's own file is left as it is */
static char fasterquest_root[MAX_PATH];
static void fasterquest_scan(void) {
    char root[MAX_PATH];
    hos_game_path_a(root, sizeof root);
    char *slash = (char *)last_sep(root);
    if (!slash) return;
    snprintf(slash + 1, sizeof root - (size_t)(slash + 1 - root), "fasterquest");
    if (GetFileAttributesA(root) != INVALID_FILE_ATTRIBUTES) snprintf(fasterquest_root, sizeof fasterquest_root, "%s", root);
}
static const struct { const char *key; int option[3]; const char *ini[3]; } fasterquest_files[] = {
    {"event/eventsetting/eventsettingcomponent/skipsetting/disableskip.engine__event__skipsetting.bgyml", {HOS_OPT_SKIP_UNLOCK}, {"skip_unlock"}},
    {"event/eventflow/dm_sy_get.bfevfl.zs", {HOS_OPT_FAST_PICKUPS, HOS_OPT_SHORT_GETS}, {"fast_pickups", "short_gets"}},
    {"event/eventflow/dm_sy_treasurebox.bfevfl.zs", {HOS_OPT_FAST_PICKUPS, HOS_OPT_SHORT_GETS, HOS_OPT_BIG_CHESTS},
     {"fast_pickups", "short_gets", "big_chests"}},
    {"event/eventflow/dm_sy_treasureboxsmall.bfevfl.zs", {HOS_OPT_FAST_PICKUPS, HOS_OPT_SHORT_GETS, HOS_OPT_BIG_CHESTS},
     {"fast_pickups", "short_gets", "big_chests"}},
    {"rsdb/eventsetting.product.111.rstbl.byml.zs", {HOS_OPT_BIG_CHESTS}, {"big_chests"}},
    {"rsdb/gameanalyzedeventinfo.product.111.rstbl.byml.zs", {HOS_OPT_BIG_CHESTS}, {"big_chests"}},
    {"event/eventflow/dm_sy_get_withoutplayer.bfevfl.zs", {HOS_OPT_SHORT_GETS}, {"short_gets"}},
    {"event/eventflow/getpouchcontent.bfevfl.zs", {HOS_OPT_SHORT_GETS}, {"short_gets"}},
    {"event/eventflow/defeat_ganon.bfevfl.zs", {HOS_OPT_SKIP_TOWER}, {"skip_tower"}},
    {"banc/insideganoncastle/insideganoncastle_dynamic.bcett.byml.zs", {HOS_OPT_SKIP_TOWER}, {"skip_tower"}},
    {"event/eventflow/npc_skullkid_child_02.bfevfl.zs", {HOS_OPT_FAST_SKULL_KIDS}, {"fast_skull_kids"}},
    {"event/eventflow/goto_hyrulecastle.bfevfl.zs", {HOS_OPT_SKIP_STORY}, {"skip_story"}},
    {"event/eventflow/dm_kokiri_0155.bfevfl.zs", {HOS_OPT_SKIP_STORY}, {"skip_story"}},
    {"event/eventflow/get_stoneofwater.bfevfl.zs", {HOS_OPT_SKIP_STORY}, {"skip_story"}},
    {"event/eventflow/dm_sy_bancchangearrive.bfevfl.zs", {HOS_OPT_SKIP_STORY}, {"skip_story"}},
    {"event/eventflow/dooroftime.bfevfl.zs", {HOS_OPT_SKIP_STORY}, {"skip_story"}},
    {"event/eventflow/allsage.bfevfl.zs", {HOS_OPT_SKIP_STORY}, {"skip_story"}},
    {"event/eventflow/dm_melodyget_forest.bfevfl.zs", {HOS_OPT_SKIP_STORY}, {"skip_story"}},
    {"event/eventflow/dm_melodyget_fire.bfevfl.zs", {HOS_OPT_SKIP_STORY}, {"skip_story"}},
    {"event/eventflow/dm_melodyget_water.bfevfl.zs", {HOS_OPT_SKIP_STORY}, {"skip_story"}},
    {"event/eventflow/dm_melodyget_shadow.bfevfl.zs", {HOS_OPT_SKIP_STORY}, {"skip_story"}},
    {"event/eventflow/dm_melodyget_spilit.bfevfl.zs", {HOS_OPT_SKIP_STORY}, {"skip_story"}},
    {"event/eventflow/dm_melodyget_shine.bfevfl.zs", {HOS_OPT_SKIP_STORY}, {"skip_story"}},
};
/* (the file of ours for a RomFS path's key, whatever its rows: its index, -1 none) */
static int fasterquest_file(const char *key) {
    if (!fasterquest_root[0]) return -1;
    for (size_t i = 0; i < sizeof fasterquest_files / sizeof fasterquest_files[0]; i++)
        if (!strcmp(key, fasterquest_files[i].key)) return (int)i;
    return -1;
}
static char fasterquest_over[MAX_PATH];   /* (fasterquest_layer: its copies made over the files below, "" none) */
static int fasterquest_romfs(const char *rel, const char *key, const Entry *e, char *out, size_t cap) {
    int rx_option(int id, int otherwise);
    int hos_ini_option(const char *name, int otherwise);
    const int i = fasterquest_file(key);
    if (i < 0) return 0;
    static int big_at_start = -1;   /* (Big Chests takes a restart: its tables are read once, so its flows keep the start's value too) */
    if (big_at_start < 0) big_at_start = rx_option(HOS_OPT_BIG_CHESTS, hos_ini_option("big_chests", 0)) > 0;
    int mask = 0;
    for (int k = 0; k < 3 && fasterquest_files[i].option[k]; k++) {
        const int id = fasterquest_files[i].option[k];
        if (id == HOS_OPT_BIG_CHESTS ? big_at_start : rx_option(id, hos_ini_option(fasterquest_files[i].ini[k], 0)) > 0) mask |= 1 << k;
    }
    if (!mask) return 0;
    if (fasterquest_over[0]) {   /* ((Triforce, 12-27) its copy made over the file below, when there is one */
        snprintf(out, cap, "%s\\%d\\romfs\\%s", fasterquest_over, mask, rel);
        if (GetFileAttributesA(out) != INVALID_FILE_ATTRIBUTES) return 1;
    }
    if (e) return 0;   /* (a file below its changes could not be made over: fasterquest_over.log says why) */
    snprintf(out, cap, "%s\\%d\\romfs\\%s", fasterquest_root, mask, rel);
    return 1;
}
/* ((Triforce, 12-27) FasterQuest's Skips over a file below them (a mod's, a randomizer seed's): fasterquest/ holds copies of the
   game's own files, so where one is below, OOTRR's own edits (the ones scripts/add_anims/fasterquest.py was ported from) are made
   over it at the start by OOTRR's program (randomizer-tool: fq-layer, our patch scripts/rando/ootrr_patches/02-fasterquest-layer)
   into <game>fasterquest_over/<mask>/romfs, made again only when a file below (or the program) changed. One it cannot change is
   given as it is (a seed's own cut already: OOTRR's story skips and short gets) */
static void fasterquest_layer(void) {
    int hos_rando_tool(char *out, size_t cap), hos_rando_run(const char *const *argv, const char *log);
    char game[MAX_PATH], tool[MAX_PATH], dir[MAX_PATH + 32], list[MAX_PATH + 32], logp[MAX_PATH + 32], from[MAX_PATH + 48];
    hos_game_path_a(game, sizeof game);
    char *slash = (char *)last_sep(game);
    if (!slash || !fasterquest_root[0] || !hos_romfs_dir || !hos_rando_tool(tool, sizeof tool)) return;
    slash[1] = 0;
    static const char rauru[] = "event/eventflow/dm_sageroom_0005.bfevfl.zs";   /* (DoorOfTime gives his gift: a seed's item) */
    size_t cap = 16384, n = 0, sn = 0;
    char *text = (char *)malloc(cap), *stamp = (char *)malloc(cap);
    if (!text || !stamp) return free(text), free(stamp);
    const size_t files = sizeof fasterquest_files / sizeof fasterquest_files[0];
    WIN32_FIND_DATAA at;
    HANDLE look = FindFirstFileA(tool, &at);
    if (look != INVALID_HANDLE_VALUE) FindClose(look);
    sn += (size_t)snprintf(stamp + sn, cap - sn, "1 %lu %lu\n", (unsigned long)at.nFileSizeLow, (unsigned long)at.ftLastWriteTime.dwLowDateTime);
    for (size_t i = 0; i <= files && n + 2 * MAX_PATH < cap && sn + 2 * MAX_PATH < cap; i++) {
        const char *key = i < files ? fasterquest_files[i].key : rauru;
        const Entry *e = find(key);
        if (!e || e->is_dir) continue;
        char host[MAX_PATH];
        snprintf(host, sizeof host, "%s", e->host);
#ifndef _WIN32
        for (char *c = host; *c; c++) if (*c == 92) *c = '/';   /* (OOTRR is a program of its own: no path shim for it) */
#endif
        n += (size_t)snprintf(text + n, cap - n, "%s=%s\n", key, host);
        look = FindFirstFileA(e->host, &at);
        if (look != INVALID_HANDLE_VALUE) FindClose(look);
        sn += (size_t)snprintf(stamp + sn, cap - sn, "%s %lu %lu\n", e->host, (unsigned long)at.nFileSizeLow, (unsigned long)at.ftLastWriteTime.dwLowDateTime);
    }
    if (!n) return free(text), free(stamp);   /* (no file below: fasterquest/'s own copies) */
    snprintf(dir, sizeof dir, "%sfasterquest_over", game);
    snprintf(from, sizeof from, "%s\\from.txt", dir);
    size_t was_n = 0;
    char *was = read_whole(from, 1 << 20, &was_n);
    const int same = was && was_n == sn && !memcmp(was, stamp, sn);
    free(was);
    if (!same) {
        snprintf(list, sizeof list, "%sfasterquest_over.list", game);
        snprintf(logp, sizeof logp, "%sfasterquest_over.log", game);
        HANDLE f = CreateFileA(list, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
        DWORD wrote = 0;
        const int listed = f != INVALID_HANDLE_VALUE && WriteFile(f, text, (DWORD)n, &wrote, NULL) && wrote == n;
        if (f != INVALID_HANDLE_VALUE) CloseHandle(f);
        char romfs[MAX_PATH], out_dir[MAX_PATH + 32], list_arg[MAX_PATH + 32];
        snprintf(romfs, sizeof romfs, "%s", hos_romfs_dir), snprintf(out_dir, sizeof out_dir, "%s", dir), snprintf(list_arg, sizeof list_arg, "%s", list);
#ifndef _WIN32
        for (char *c = out_dir; *c; c++) if (*c == 92) *c = '/';
        for (char *c = list_arg; *c; c++) if (*c == 92) *c = '/';
#endif
        const char *argv[] = {tool, "fq-layer", "--romfs", romfs, "--out", out_dir, "--list", list_arg, NULL};
        const DWORD t0 = GetTickCount();
        const int ok = listed && hos_rando_run(argv, logp);
        if (ok) {
            f = CreateFileA(from, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
            if (f != INVALID_HANDLE_VALUE) WriteFile(f, stamp, (DWORD)sn, &wrote, NULL), CloseHandle(f);
        }
        hos_log("mods: FasterQuest over the files below: %s in %lu ms (%s)", ok ? "made" : "could not be made", (unsigned long)(GetTickCount() - t0), logp);
        if (!ok) return free(text), free(stamp);
    } else {
        hos_log("mods: FasterQuest over the files below: as made before (%s)", dir);
    }
    snprintf(fasterquest_over, sizeof fasterquest_over, "%s", dir);
    free(text), free(stamp);
}
static char lent_packs[2][MAX_PATH];   /* (lent_packs_make: the adult's, the child's) */
static int timeless_romfs(const char *rel, const char *key, const Entry *e, char *out, size_t cap) {
    int rx_option(int id, int otherwise);
    int hos_ini_option(const char *name, int otherwise);
    if (!timeless_root[0]) return 0;
    if (e && strstr(key, ".skeleton.")) return 0;   /* (Linkle's, under a lent project's name: lent_packs_make) */
    if (!strncmp(key, "model/triforce_lent_", 20) || !strncmp(key, "animationevent/animation/triforce_lent_", 39)) {
        snprintf(out, cap, "%s\\%s", timeless_root, rel);
        return 1;
    }
    const int child = !strcmp(key, "pack/actor/player_child.pack.zs");
    if (!child && strcmp(key, "pack/actor/player_adult.pack.zs")) return 0;
    const int over = e && lent_packs[child][0];   /* (a pack below, the lent ones put over it: lent_packs_make) */
    if (e && !over && !strstr(e->host, "add_anims")) return 0;   /* (one they could not go over: lent_packs_make says why) */
    const int on = rx_option(HOS_OPT_TIMELESS, hos_ini_option("timeless_equipment", 0)) > 0;
    hos_log("mods: Link's pack (%s) loaded %s the lent animations", child ? "child" : "adult", on ? "with" : "without");
    if (!on) return 0;
    if (over) return snprintf(out, cap, "%s", lent_packs[child]), 1;
    snprintf(out, cap, "%s\\Pack\\Actor\\Player_%s.pack.zs", timeless_root, child ? "Child" : "Adult");
    return 1;
}

/* ((Triforce, 12-06) A mod's own size table (Playable Linkle ships one) is served over ours, and ours carry what the game's
   lacks: NetPlay's puppets' rows grew RSDB/ActorInfo past the figure Linkle's table gives it, and the game aborted at its
   start, reading the actor tables. When a mod has one, the table served is made here at each start from all of them
   (add_anims', NetPlay's, the texts', every mod's): each entry its largest figure, in <game>/mods_sizes/ */
#include "../third_party/zstd/lib/zstd.h"
typedef struct { uint32_t crc, size; } SizeRow;
static int size_row_cmp(const void *a, const void *b) {
    const SizeRow *x = (const SizeRow *)a, *y = (const SizeRow *)b;
    return x->crc < y->crc ? -1 : x->crc > y->crc ? 1 : x->size > y->size ? -1 : x->size < y->size;
}
static const ZSTD_DDict *zs_dict(unsigned id);
static uint8_t *unzs_file(const char *path, size_t *n) {
    HANDLE h = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);   /* (not fopen: its backslashes on Linux) */
    if (h == INVALID_HANDLE_VALUE) return NULL;
    LARGE_INTEGER sz = {0};
    size_t pn = GetFileSizeEx(h, &sz) && sz.QuadPart > 0 && sz.QuadPart < (64LL << 20) ? (size_t)sz.QuadPart : 0, got = 0;
    uint8_t *p = pn ? (uint8_t *)malloc(pn) : NULL;
    DWORD r = 0;
    while (p && got < pn && ReadFile(h, p + got, (DWORD)(pn - got), &r, NULL) && r) got += r;
    CloseHandle(h);
    if (!p || got != pn) { free(p); return NULL; }
    const unsigned long long size = ZSTD_getFrameContentSize(p, pn);
    uint8_t *d = size && size < (64ull << 20) && size != ZSTD_CONTENTSIZE_UNKNOWN && size != ZSTD_CONTENTSIZE_ERROR ? (uint8_t *)malloc((size_t)size) : NULL;
    const unsigned id = ZSTD_getDictID_fromFrame(p, pn);   /* ((Triforce, 12-27) the game's packs and a mod's or seed's are made with its dictionaries */
    const ZSTD_DDict *dict = id ? zs_dict(id) : NULL;
    ZSTD_DCtx *z = d && dict ? ZSTD_createDCtx() : NULL;
    if (d && (id && !dict)) free(d), d = NULL;
    else if (d && (dict ? ZSTD_decompress_usingDDict(z, d, (size_t)size, p, pn, dict) : ZSTD_decompress(d, (size_t)size, p, pn)) != size) free(d), d = NULL;
    ZSTD_freeDCtx(z);
    free(p);
    *n = d ? (size_t)size : 0;
    return d;
}
/* b as a zstd frame of raw blocks (host/prompts.c) in the file path: the file's size, 0 not written */
static size_t zs_raw_write(const char *path, const uint8_t *b, size_t n) {
    uint8_t *out = (uint8_t *)malloc(12 + 3 * (n / (128u << 10) + 1) + n);
    if (!out || !n) return free(out), 0;
    size_t o = 0, at = 0;
    out[o++] = 0x28, out[o++] = 0xb5, out[o++] = 0x2f, out[o++] = 0xfd, out[o++] = 0xa0;
    for (int k = 0; k < 4; k++) out[o++] = (uint8_t)(n >> (8 * k));
    while (at < n) {
        const size_t part = n - at > (128u << 10) ? (128u << 10) : n - at;
        const uint32_t bh = (uint32_t)(at + part >= n) | (uint32_t)(part << 3);
        out[o++] = (uint8_t)bh, out[o++] = (uint8_t)(bh >> 8), out[o++] = (uint8_t)(bh >> 16);
        memcpy(out + o, b + at, part), o += part, at += part;
    }
    HANDLE f = CreateFileA(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    DWORD put_n = 0;
    const int ok = f != INVALID_HANDLE_VALUE && WriteFile(f, out, (DWORD)o, &put_n, NULL) && put_n == o;
    if (f != INVALID_HANDLE_VALUE) CloseHandle(f);
    free(out);
    return ok ? o : 0;
}

typedef struct { const uint8_t *b; size_t n; uint32_t data, files; const uint8_t *nodes, *names; } Sarc;
static int sarc_open(Sarc *s, const uint8_t *b, size_t n) {
    uint16_t head, files;
    memset(s, 0, sizeof *s);
    if (!b || n < 64 || memcmp(b, "SARC", 4)) return 0;
    memcpy(&head, b + 4, 2), memcpy(&s->data, b + 12, 4);
    if ((size_t)head + 12 > n || s->data > n) return 0;
    memcpy(&files, b + head + 6, 2);
    if ((size_t)head + 12 + 16ull * files + 8 > s->data) return 0;
    s->b = b, s->n = n, s->files = files, s->nodes = b + head + 12, s->names = s->nodes + 16ull * files + 8;
    return 1;
}
static const char *sarc_at(const Sarc *s, uint32_t i, const uint8_t **d, uint32_t *n) {   /* (a file's name; its bytes) */
    uint32_t node[4];
    memcpy(node, s->nodes + 16ull * i, 16);
    const uint8_t *name = s->names + (node[1] & 0xffffff) * 4ull;
    if (name >= s->b + s->data || !memchr(name, 0, (size_t)(s->b + s->data - name)) || node[2] > node[3] || node[3] > s->n - s->data) return NULL;
    *d = s->b + s->data + node[2], *n = node[3] - node[2];
    return (const char *)name;
}
static int sarc_find(const Sarc *s, const char *want, const uint8_t **d, uint32_t *n) {
    for (uint32_t i = 0; i < s->files; i++) {
        const char *name = sarc_at(s, i, d, n);
        if (name && !strcmp(name, want)) return 1;
    }
    return 0;
}
/* ((Triforce, 12-27) the game's zstd dictionaries (its RomFS's Pack/ZsDic.pack.zs, a plain frame): the one of an id */
static const ZSTD_DDict *zs_dict(unsigned id) {
    static ZSTD_DDict *dicts[8];
    static int ndicts, tried;
    if (!tried && hos_romfs_dir) {
        tried = 1;
        char path[MAX_PATH];
        size_t pn = 0;
        snprintf(path, sizeof path, "%s\\Pack\\ZsDic.pack.zs", hos_romfs_dir);
        uint8_t *p = unzs_file(path, &pn);
        Sarc z;
        if (sarc_open(&z, p, pn))
            for (uint32_t i = 0; i < z.files && ndicts < 8; i++) {
                const uint8_t *d;
                uint32_t dn;
                const char *name = sarc_at(&z, i, &d, &dn);
                const size_t ln = name ? strlen(name) : 0;
                if (ln > 6 && !strcmp(name + ln - 6, ".zsdic") && (dicts[ndicts] = ZSTD_createDDict(d, dn))) ndicts++;
            }
        free(p);
    }
    for (int i = 0; i < ndicts; i++) if (ZSTD_getDictID_fromDDict(dicts[i]) == id) return dicts[i];
    return NULL;
}
/* ((Triforce, 12-27) Timeless Equipment over a pack below it: a mod's Link (Playable Linkle's, any other's) or a randomizer seed's.
   Its pack is made here from that one at each start: each file timeless/'s pack has otherwise than the game's own (his AnimationParam,
   what he keeps ready to draw and throws: ActorHolderParam, ShooterParam) as timeless/ has it, the rest of it the pack below's; young Linkle's AnimationParam the one lend_anims.py made for
   her. Each lent project of hers is fitted from young Link's skeleton, the file her mod has for its own */
static void lent_packs_make(void) {
    int hos_oot_cosmetics_linkle(void);   /* (oot_cosmetics.c: her mod is on) */
    char game[MAX_PATH], path[MAX_PATH + 160];
    hos_game_path_a(game, sizeof game);
    char *slash = (char *)last_sep(game);
    if (!slash || !timeless_root[0]) return;
    slash[1] = 0;
    static const char linkle_anim[] = "Component/AnimationParam/Player_Linkle_Child.engine__component__AnimationParam.bgyml";
    const int linkle = hos_oot_cosmetics_linkle();
    for (int child = 0; child < 2; child++) {
        const char *const who = child ? "Child" : "Adult";
        const Entry *e = find(child ? "pack/actor/player_child.pack.zs" : "pack/actor/player_adult.pack.zs");
        if (!e || strstr(e->host, "add_anims")) continue;   /* (the game's own Link, or add_anims': timeless/'s pack is his) */
        size_t hn = 0, tn = 0, pn = 0, gn = 0;
        uint8_t *hb = unzs_file(e->host, &hn), *tb, *pb = NULL, *gb = NULL;
        snprintf(path, sizeof path, "%s\\Pack\\Actor\\Player_%s.pack.zs", timeless_root, who);
        tb = unzs_file(path, &tn);
        if (hos_romfs_dir) snprintf(path, sizeof path, "%s\\Pack\\Actor\\Player_%s.pack.zs", hos_romfs_dir, who), gb = unzs_file(path, &gn);
        if (child && linkle) snprintf(path, sizeof path, "%s\\%s.zs", timeless_root, linkle_anim), pb = unzs_file(path, &pn);
        Sarc h, t, g;
        int anim = 0, set = 0;
        uint8_t *out = sarc_open(&h, hb, hn) && sarc_open(&t, tb, tn) && sarc_open(&g, gb, gn) ? (uint8_t *)calloc(1, hn + tn + pn + 16ull * h.files + 16) : NULL;
        size_t o = out ? h.data : 0;
        if (out) {
            memcpy(out, hb, h.data);
            for (uint32_t i = 0; i < h.files; i++) {   /* (each file again, 8 to 16 bytes apart as the game's packs have them) */
                const uint8_t *d, *td, *gd;
                uint32_t n, tdn, gdn;
                const char *name = sarc_at(&h, i, &d, &n);
                if (!name) { anim = 0; break; }
                if (pb && !strcmp(name, linkle_anim)) d = pb, n = (uint32_t)pn, anim++, set++;
                else if (sarc_find(&t, name, &td, &tdn) && (!sarc_find(&g, name, &gd, &gdn) || gdn != tdn || memcmp(gd, td, tdn)))   /* (lent_anims.py's) */
                    d = td, n = tdn, anim += !strncmp(name, "Component/AnimationParam/", 25), set++;
                o = (o + 15) & ~(size_t)15;
                const uint32_t span[2] = {(uint32_t)(o - h.data), (uint32_t)(o - h.data) + n};
                memcpy(out + (h.nodes - hb) + 16ull * i + 8, span, 8), memcpy(out + o, d, n), o += n;
            }
            const uint32_t whole = (uint32_t)o;
            memcpy(out + 8, &whole, 4);
        }
        if (anim) {
            snprintf(path, sizeof path, "%smods_sizes", game), CreateDirectoryA(path, NULL);
            snprintf(path, sizeof path, "%smods_sizes\\Lent_%s.pack.zs", game, who);
            if (zs_raw_write(path, out, o)) snprintf(lent_packs[child], sizeof lent_packs[child], "%.*s", (int)sizeof lent_packs[child] - 1, path);
        }
        hos_log("mods: Link's pack (%s) below Timeless Equipment (%s): %s", child ? "child" : "adult", e->seed ? "the seed's" : e->host,
                lent_packs[child][0] ? "the lent animations and items put over it" : "no AnimationParam of Link's in it: the pack below as it is");
        (void)set;
        free(out), free(pb), free(tb), free(hb), free(gb);
    }
    const Entry *sk = linkle ? find("model/linkl__child_01_animation.skeleton.bfres.zs") : NULL;
    if (!sk || !lent_packs[1][0]) return;
    char host[MAX_PATH];
    const uint64_t size = sk->size;
    snprintf(host, sizeof host, "%s", sk->host);   /* (put may move the table) */
    static const char *const parts[] = {"01", "02", "02_h", "03", "04", "cba"};
    for (size_t i = 0; i < sizeof parts / sizeof *parts; i++) {
        char key[80];
        snprintf(key, sizeof key, "model/triforce_lent_adult_%s.skeleton.bfres.zs", parts[i]);
        put(key, host, size, 0);
    }
}
/* ((Triforce, 12-27) Child holds big shields over a shield pack below it (a mod's, a seed's): the one tag big_shields.py takes out
   of the shield's ShieldParam (the word its file and the game's differ in) changed so in the pack below's too, at each start */
static void shield_packs_make(void) {
    char game[MAX_PATH], path[MAX_PATH + 160], param[160];
    hos_game_path_a(game, sizeof game);
    char *slash = (char *)last_sep(game);
    if (!slash || !big_shields_root[0] || !hos_romfs_dir) return;
    slash[1] = 0;
    static const char *const names[2] = {"Weapon_Shield_Hylian", "Weapon_Shield_Mirror"};
    for (int k = 0; k < 2; k++) {
        char key[96];
        snprintf(key, sizeof key, "pack/actor/%s.pack.zs", names[k]);
        lower_slash(key);
        const Entry *e = find(key);
        if (!e) continue;
        snprintf(param, sizeof param, "Component/ShieldParam/%s.game__component__ShieldParam.bgyml", names[k]);
        size_t on = 0, gn = 0, bn = 0;
        snprintf(path, sizeof path, "%s\\Pack\\Actor\\%s.pack.zs", big_shields_root, names[k]);
        uint8_t *ob = unzs_file(path, &on);
        snprintf(path, sizeof path, "%s\\Pack\\Actor\\%s.pack.zs", hos_romfs_dir, names[k]);
        uint8_t *gb = unzs_file(path, &gn), *bb = unzs_file(e->host, &bn);
        Sarc os_, gs, bs;
        const uint8_t *od, *gd, *bd;
        uint32_t odn, gdn, bdn;
        int ok = sarc_open(&os_, ob, on) && sarc_open(&gs, gb, gn) && sarc_open(&bs, bb, bn) && sarc_find(&os_, param, &od, &odn) &&
                 sarc_find(&gs, param, &gd, &gdn) && sarc_find(&bs, param, &bd, &bdn) && odn == gdn;
        uint32_t was = 0, now = 0;
        int diffs = 0;
        for (uint32_t i = 0; ok && i + 4 <= odn; i += 4)
            if (memcmp(od + i, gd + i, 4)) memcpy(&was, gd + i, 4), memcpy(&now, od + i, 4), diffs++;
        ok = ok && diffs == 1;
        long at = -1;
        for (uint32_t i = 0; ok && i + 4 <= bdn; i++)
            if (!memcmp(bd + i, &was, 4)) { if (at >= 0) { ok = 0; break; } at = (long)i; }
        if (ok && at >= 0) {
            memcpy(bb + (bd - bb) + at, &now, 4);
            snprintf(path, sizeof path, "%smods_sizes", game), CreateDirectoryA(path, NULL);
            snprintf(path, sizeof path, "%smods_sizes\\BigShield_%s.pack.zs", game, names[k]);
            if (zs_raw_write(path, bb, bn)) snprintf(shield_packs[k], sizeof shield_packs[k], "%.*s", (int)sizeof shield_packs[k] - 1, path);
        }
        hos_log("mods: %s below Child holds big shields (%s): %s", names[k], e->seed ? "the seed's" : e->host,
                shield_packs[k][0] ? "its tag changed over it" : "its tag not found once: the pack below as it is");
        free(ob), free(gb), free(bb);
    }
}

static void merge_size_tables(void) {
    char game[MAX_PATH];
    hos_game_path_a(game, sizeof game);
    char *slash = (char *)last_sep(game);
    if (!slash || !table_cap) return;
    slash[1] = 0;
    for (size_t t = 0; t < table_cap; t++) {
        const char *key = table[t].key;
        static const char prefix[] = "system/resource/resourcesizetable.";
        const size_t kn = key ? strlen(key) : 0;
        if (!key || table[t].is_dir || strncmp(key, prefix, sizeof prefix - 1) || kn < 15 || strcmp(key + kn - 14, ".rsizetable.zs")) continue;
        const char *sep = last_sep(table[t].host), *name = sep ? sep + 1 : table[t].host;   /* (its name as on disk: not the key's lower case) */
        char paths[40][MAX_PATH];
        int np = 0, from_mods = 0;
        static const char *const ours[] = {"add_anims", "netplay", "timeless", "text_tweak", "vr_text\\all", "vr_text\\gesture", "vr_text\\simplified"};
        for (size_t i = 0; i < sizeof ours / sizeof *ours; i++)
            snprintf(paths[np++], MAX_PATH, "%s%s\\romfs\\System\\Resource\\%s", game, ours[i], name);
        for (int m = 0; m < nmods && np < 40; m++) {
            snprintf(paths[np], MAX_PATH, "%s\\romfs\\System\\Resource\\%s", mods[m].path, name);
            if (GetFileAttributesA(paths[np]) != INVALID_FILE_ATTRIBUTES) np++, from_mods++;
        }
        if (!from_mods) return;
        {   /* ((Triforce) the seed played's own table too (a randomizer's or an Archipelago slot's): the files it adds (its keys'
               colours, say) have rows only there, and a load that finds no row for them never ends */
            int first = 0;
            const char *dir = hos_save_files_dir(&first);
            if (dir && np < 40 && (hos_save_files_mode() == SAVE_MODE_RANDO || hos_save_files_mode() == SAVE_MODE_AP)) {
                snprintf(paths[np], MAX_PATH, "%s\\seed\\romfs\\System\\Resource\\%s", dir, name);
                if (GetFileAttributesA(paths[np]) != INVALID_FILE_ATTRIBUTES) np++;
            }
        }
        SizeRow *rows = NULL;
        size_t nrows = 0, cap_rows = 0, nnames = 0;
        uint8_t *names = NULL;
        uint32_t ver = 0, strsz = 0;
        int used = 0;
        for (int i = 0; i < np; i++) {
            size_t n = 0;
            uint8_t *b = GetFileAttributesA(paths[i]) != INVALID_FILE_ATTRIBUTES ? unzs_file(paths[i], &n) : NULL;
            uint32_t h[4];
            if (b && n >= 22 && !memcmp(b, "RESTBL", 6)) memcpy(h, b + 6, sizeof h);
            if (!b || n < 22 || memcmp(b, "RESTBL", 6) || (strsz && h[1] != strsz) || 22 + 8ull * h[2] + (uint64_t)(h[1] + 4) * h[3] > n) { free(b); continue; }
            ver = h[0], strsz = h[1], used++;
            if (nrows + h[2] > cap_rows) rows = (SizeRow *)realloc(rows, sizeof *rows * (cap_rows = (nrows + h[2]) * 2));
            memcpy(rows + nrows, b + 22, 8ull * h[2]), nrows += h[2];
            const uint8_t *list = b + 22 + 8ull * h[2];
            for (uint32_t k = 0; k < h[3]; k++) {   /* (the names it keeps whole: the largest figure each) */
                const uint8_t *e = list + (size_t)(strsz + 4) * k;
                size_t j = 0;
                while (j < nnames && memcmp(names + (size_t)(strsz + 4) * j, e, strsz)) j++;
                if (j == nnames) names = (uint8_t *)realloc(names, (size_t)(strsz + 4) * ++nnames), memcpy(names + (size_t)(strsz + 4) * j, e, strsz + 4);
                uint32_t a, c;
                memcpy(&a, names + (size_t)(strsz + 4) * j + strsz, 4), memcpy(&c, e + strsz, 4);
                if (c > a) memcpy(names + (size_t)(strsz + 4) * j + strsz, &c, 4);
            }
            free(b);
        }
        qsort(rows, nrows, sizeof *rows, size_row_cmp);
        size_t kept = 0;
        for (size_t i = 0; i < nrows; i++) if (!kept || rows[kept - 1].crc != rows[i].crc) rows[kept++] = rows[i];
        const size_t body = 22 + 8 * kept + (size_t)(strsz + 4) * nnames;
        uint8_t *d = used ? (uint8_t *)malloc(body) : NULL;
        if (d) {
            const uint32_t h[4] = {ver, strsz, (uint32_t)kept, (uint32_t)nnames};
            memcpy(d, "RESTBL", 6), memcpy(d + 6, h, sizeof h), memcpy(d + 22, rows, 8 * kept);
            if (nnames) memcpy(d + 22 + 8 * kept, names, (size_t)(strsz + 4) * nnames);
            char dir[MAX_PATH], path[MAX_PATH];
            snprintf(dir, sizeof dir, "%smods_sizes", game);
            CreateDirectoryA(dir, NULL);
            snprintf(path, sizeof path, "%s\\%s", dir, name);
            const size_t o = zs_raw_write(path, d, body);
            if (o) {
                put(key, path, o, 0);
                hos_log("mods: %d mod(s) carry a size table: the one served is made from %d tables, every entry at its largest (%zu entries)",
                            from_mods, used, kept);
            }
        }
        free(d), free(rows), free(names);
        return;
    }
}

/* ((Triforce, 12-29) a seed's text archives, packs and RSDB tables with the file over them: a layer that brings a whole one the seed
   changes too (our texts for every mode, a mod's, VR's) took away the seed's own text (its keys' and compasses' messages: their
   gets stopped before the text box) and rows. OOTRR's program merges each with the one over it against the game's own
   (randomizer-tool: seed-merge, our patch scripts/rando/ootrr_patches/02-fasterquest-layer) into <game>seed_merge, made again
   only when a file (or the program) changed; the merged file is served in the upper one's place, and FasterQuest's rows are
   made over it */
static char seed_romfs[MAX_PATH];   /* (rando_seed_scan: the seed's RomFS folder, "" none) */
enum { SEED_OWN = 4096 };
static char (*seed_own)[2][MAX_PATH];   /* (rando_seed_scan: its mergeable files, key and its path) */
static size_t seed_own_n;
static int seed_mergeable(const char *key) {
    const size_t n = strlen(key);
    return (!strncmp(key, "mals/", 5) && n > 8 && !strcmp(key + n - 8, ".sarc.zs")) ||
           (!strncmp(key, "pack/", 5) && n > 8 && !strcmp(key + n - 8, ".pack.zs")) ||   /* (a mod's Link over the seed's: Playable Linkle's) */
           (!strncmp(key, "rsdb/", 5) && n > 14 && !strcmp(key + n - 14, ".rstbl.byml.zs"));
}
static void seed_merge(void) {
    int hos_rando_tool(char *out, size_t cap), hos_rando_run(const char *const *argv, const char *log);
    char game[MAX_PATH], tool[MAX_PATH], dir[MAX_PATH + 32], list[MAX_PATH + 32], logp[MAX_PATH + 32], from[MAX_PATH + 48];
    if (!seed_romfs[0] || !hos_romfs_dir || !hos_rando_tool(tool, sizeof tool)) return;
    hos_game_path_a(game, sizeof game);
    char *slash = (char *)last_sep(game);
    if (!slash) return;
    slash[1] = 0;
    const size_t root_n = strlen(seed_romfs);
    size_t cap = 1 << 20, n = 0, sn = 0, keys_n = 0;
    char *text = (char *)malloc(cap), *stamp = (char *)malloc(cap);
    char (*keys)[MAX_PATH] = (char (*)[MAX_PATH])malloc(SEED_OWN * sizeof *keys), (*rels)[MAX_PATH] = (char (*)[MAX_PATH])malloc(SEED_OWN * sizeof *rels);
    if (!text || !stamp || !keys || !rels) return free(text), free(stamp), free(keys), free(rels);
    WIN32_FIND_DATAA at;
    HANDLE look = FindFirstFileA(tool, &at);
    if (look != INVALID_HANDLE_VALUE) FindClose(look);
    sn += (size_t)snprintf(stamp + sn, cap - sn, "1 %lu %lu\n", (unsigned long)at.nFileSizeLow, (unsigned long)at.ftLastWriteTime.dwLowDateTime);
    for (size_t i = 0; i < seed_own_n && keys_n < SEED_OWN && n + 3 * MAX_PATH < cap && sn + 3 * MAX_PATH < cap; i++) {
        const Entry *e = find(seed_own[i][0]);
        if (!e || e->is_dir || e->seed || strlen(seed_own[i][1]) <= root_n) continue;
        char rel[MAX_PATH], low[MAX_PATH], top[MAX_PATH];
        snprintf(low, sizeof low, "%s", seed_own[i][1]);
        look = FindFirstFileA(low, &at);
        if (look != INVALID_HANDLE_VALUE) FindClose(look);
        snprintf(rel, sizeof rel, "%s", low + root_n + 1);
        snprintf(top, sizeof top, "%s", e->host);
        for (char *c = rel; *c; c++) if (*c == 92) *c = '/';
        sn += (size_t)snprintf(stamp + sn, cap - sn, "%s %lu %lu\n", low, (unsigned long)at.nFileSizeLow, (unsigned long)at.ftLastWriteTime.dwLowDateTime);
        look = FindFirstFileA(top, &at);
        if (look != INVALID_HANDLE_VALUE) FindClose(look);
        sn += (size_t)snprintf(stamp + sn, cap - sn, "%s %lu %lu\n", top, (unsigned long)at.nFileSizeLow, (unsigned long)at.ftLastWriteTime.dwLowDateTime);
#ifndef _WIN32
        for (char *c = low; *c; c++) if (*c == 92) *c = '/';   /* (OOTRR is a program of its own: no path shim for it) */
        for (char *c = top; *c; c++) if (*c == 92) *c = '/';
#endif
        n += (size_t)snprintf(text + n, cap - n, "%s\t%s\t%s\n", rel, low, top);
        snprintf(rels[keys_n], MAX_PATH, "%s", rel);
        snprintf(keys[keys_n++], MAX_PATH, "%s", e->key);
    }
    if (!keys_n) return free(text), free(stamp), free(keys), free(rels);
    snprintf(dir, sizeof dir, "%sseed_merge", game);
    snprintf(from, sizeof from, "%s\\from.txt", dir);
    size_t was_n = 0;
    char *was = read_whole(from, 1 << 20, &was_n);
    const int same = was && was_n == sn && !memcmp(was, stamp, sn);
    free(was);
    if (!same) {
        snprintf(list, sizeof list, "%sseed_merge.list", game);
        snprintf(logp, sizeof logp, "%sseed_merge.log", game);
        HANDLE f = CreateFileA(list, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
        DWORD wrote = 0;
        const int listed = f != INVALID_HANDLE_VALUE && WriteFile(f, text, (DWORD)n, &wrote, NULL) && wrote == n;
        if (f != INVALID_HANDLE_VALUE) CloseHandle(f);
        char romfs[MAX_PATH], out_dir[MAX_PATH + 32], list_arg[MAX_PATH + 32];
        snprintf(romfs, sizeof romfs, "%s", hos_romfs_dir), snprintf(out_dir, sizeof out_dir, "%s", dir), snprintf(list_arg, sizeof list_arg, "%s", list);
#ifndef _WIN32
        for (char *c = out_dir; *c; c++) if (*c == 92) *c = '/';
        for (char *c = list_arg; *c; c++) if (*c == 92) *c = '/';
#endif
        const char *argv[] = {tool, "seed-merge", "--romfs", romfs, "--out", out_dir, "--list", list_arg, NULL};
        const DWORD t0 = GetTickCount();
        const int ok = listed && hos_rando_run(argv, logp);
        if (ok) {
            f = CreateFileA(from, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
            if (f != INVALID_HANDLE_VALUE) WriteFile(f, stamp, (DWORD)sn, &wrote, NULL), CloseHandle(f);
        }
        hos_log("mods: the seed's texts and tables with the files over them: %s in %lu ms (%s)", ok ? "merged" : "could not be merged",
                (unsigned long)(GetTickCount() - t0), logp);
        if (!ok) return free(text), free(stamp), free(keys), free(rels);
    }
    int served = 0;
    for (size_t k = 0; k < keys_n; k++) {
        char merged[MAX_PATH + 64];
        snprintf(merged, sizeof merged, "%s\\%s", dir, rels[k]);   /* (the tool writes the seed's own names) */
        for (char *c = merged + strlen(dir) + 1; *c; c++) if (*c == '/') *c = 92;
        look = FindFirstFileA(merged, &at);
        if (look == INVALID_HANDLE_VALUE) continue;
        FindClose(look);
        put(keys[k], merged, at.nFileSizeLow, 0);
        served++;
    }
    hos_log("mods: the seed's texts and tables with the files over them: %d of %zu served merged (%s)", served, keys_n, dir);
    free(text), free(stamp), free(keys), free(rels);
}

/* ((Triforce) game modes) a randomizer seed's own files (its folder's seed\\romfs, OOTRR's: host/rando_seed.c; an Archipelago
   slot's, host/ap_seed.c), first, under everything else: the file this run plays is that seed's, and nothing of it is served to another file.
   ((Triforce, 12-27) the seed sits on the game's files alone: our layers (animations, texts) and the mods go over it; Timeless
   Equipment and the big shields are made over whatever pack is below them, a seed's too (lent_packs_make, shield_packs_make).
   FasterQuest's rows are made over a file below too (fasterquest_layer): a seed's flows keep its own items */
static void rando_seed_scan(void) {
    int first = 0;
    const char *dir = hos_save_files_dir(&first);
    if (!dir || (hos_save_files_mode() != SAVE_MODE_RANDO && hos_save_files_mode() != SAVE_MODE_AP)) return;
    void hos_rando_coop_swap(const char *dir);   /* ((Triforce) host/rando_seed.c: a seed made again for NetPlay's co-op, put in place */
    if (hos_save_files_mode() == SAVE_MODE_RANDO) hos_rando_coop_swap(dir);
    char romfs[MAX_PATH];
    snprintf(romfs, sizeof romfs, "%s\\seed\\romfs", dir);
    if (GetFileAttributesA(romfs) == INVALID_FILE_ATTRIBUTES) {
        hos_log("mods: this randomizer file has no seed in it (%s): the game's own files", romfs);
        return;
    }
    putting_seed = 1;
    const int n = index_romfs(romfs, "", 0);
    putting_seed = 0;
    snprintf(seed_romfs, sizeof seed_romfs, "%s", romfs);
    seed_own = (char (*)[2][MAX_PATH])calloc(SEED_OWN, sizeof *seed_own);
    for (size_t i = 0; seed_own && i < table_cap && seed_own_n < SEED_OWN; i++)
        if (table[i].key && table[i].seed && !table[i].is_dir && seed_mergeable(table[i].key))
            snprintf(seed_own[seed_own_n][0], MAX_PATH, "%s", table[i].key), snprintf(seed_own[seed_own_n++][1], MAX_PATH, "%s", table[i].host);
    hos_log("mods: the randomizer seed's %d RomFS files, under the mods' and ours (%s)", n, romfs);
}

/* hos_main.c, once the image is loaded (image_path: not used; exefs patches are applied when the game is built) */
void hos_mods_init(const char *image_path) {
    void hos_mod_cheats_ready(void);
    (void)image_path;
    code_record_load();
    rando_seed_scan();   /* ((Triforce) game modes: a randomizer seed's files first, everything else over them */
    add_anims_scan();
    netplay_scan();
    timeless_scan();
    big_shields_scan();
    fasterquest_scan();
    all_text_scan();
    mods_scan();
    vr_text_scan();   /* ((Triforce VR) after the mods: over theirs */
    seed_merge();   /* ((Triforce) a seed's texts and tables with the files over them, before FasterQuest's rows over those */
    merge_size_tables();
    lent_packs_make();
    shield_packs_make();
    fasterquest_layer();
    code_patches_gone();
    hos_mod_cheats_ready();   /* (mod_cheats.c: every mod's cheat file is read) */
}

/* ((Triforce) the pictures of Link the menus draw) a mod's own file for a RomFS path, its place in out: 1, 0 none has it */
int hos_mods_file(const char *rel, char *out, size_t cap) {
    char key[MAX_PATH];
    snprintf(key, sizeof key, "%s", rel);
    lower_slash(key);
    const Entry *e = table_n ? find(key) : NULL;
    if (!e || e->is_dir) return 0;
    snprintf(out, cap, "%s", e->host);
    return 1;
}

/* nn_fs.c: the mod file for a RomFS path ("UI/x.zs", no mount, no leading slash), or 0 */
int hos_mods_romfs(const char *rel, char *out, size_t cap) {
    char key[MAX_PATH];
    snprintf(key, sizeof key, "%s", rel);
    lower_slash(key);
    int hos_prompts_romfs(const char *key, char *out, size_t cap);   /* prompts.c: the button prompts, where no mod has the file */
    int hos_netplay_romfs(const char *key, char *out, size_t cap);   /* ((Triforce) netplay_chars.c: the puppets' characters */
    if (hos_netplay_romfs(key, out, cap)) return 1;
    int hos_scenes_romfs(const char *key, char *out, size_t cap);    /* ((Triforce, 11-24) scenes.c: the Foliage and Rain rows' files */
    Entry *e = table_n ? find(key) : NULL;
    if (timeless_romfs(rel, key, e, out, cap)) return 1;   /* ((Triforce) Timeless Equipment's */
    if (big_shields_romfs(rel, key, e, out, cap)) return 1;   /* ((Triforce) Child holds big shields' */
    if (fasterquest_romfs(rel, key, e, out, cap)) return 1;   /* (its copy made over a file below, a seed's too: fasterquest_layer) */   /* ((Triforce) FasterQuest's Skips' files */
    int hos_cosmetics_romfs(const char *rel, const char *key, const char *host, char *out, size_t cap);   /* ((Triforce) Link's parts' textures, marked for his colours: oot_cosmetics.c */
    if (hos_cosmetics_romfs(rel, key, e && !e->is_dir ? e->host : NULL, out, cap)) return 1;
    if (!e || e->is_dir) return hos_prompts_romfs(key, out, cap) || hos_scenes_romfs(key, out, cap);
    snprintf(out, cap, "%s", e->host);
    static volatile LONG logged;
    if (!e->logged && InterlockedIncrement(&logged) <= 200) hos_log("mods: %s <- %s", rel, e->host);
    e->logged = 1;
    return 1;
}

/* ((Triforce) 11-17) The size a zstd file holds once unpacked: its frame header's content size (0: not a zstd frame, or
   the size not written) */
static uint64_t zs_content_size(const char *host_path) {
    FILE *f = host_fopen(host_path, "rb");
    if (!f) return 0;
    uint8_t h[18] = {0};
    const size_t n = fread(h, 1, sizeof h, f);
    fclose(f);
    if (n < 6 || h[0] != 0x28 || h[1] != 0xb5 || h[2] != 0x2f || h[3] != 0xfd) return 0;
    const int fcs_flag = h[4] >> 6, single = h[4] >> 5 & 1, dict = h[4] & 3;
    const size_t at = 5 + (single ? 0 : 1) + (size_t)(dict == 3 ? 4 : dict);
    const size_t len = fcs_flag == 0 ? (single ? 1 : 0) : fcs_flag == 1 ? 2 : fcs_flag == 2 ? 4 : 8;
    if (!len || at + len > n) return 0;
    uint64_t v = 0;
    for (size_t i = 0; i < len; i++) v |= (uint64_t)h[at + i] << (8 * i);
    return len == 2 ? v + 256 : v;
}

/* ((Triforce) 11-17) The memory the game makes for loading a file is the ResourceSizeTable's figure for its path (the
   lifted f_801b6340 asks the table, f_836e3d30, and this is called with the answer: nx2/oot_patches.py patch_mod_sizes).
   For a file a mod serves, the table's figure (the game's, or the one the mod ships) can be too small: a model with more
   materials and shapes than the one it replaces needs more beside its own bytes, and the game does not check the
   allocations that then fail (the Dark Link mod's Deku Shield and Slingshot crashed loading a child save, a write to
   address 0). So a mod's file gets at least its unpacked size and room beside it: an eighth of it, 128 KB at least, and
   64 KB more (a model needs about 8 KB, and 3 to 4 KB a material and a shape: 99 of the game's own fitted, 11-17). The
   game's own files keep the table's figure; a figure is only ever raised. size: the table's, path: the guest's path */
volatile LONG hos_mods_size_hook_seen;   /* ((Triforce, 11-18) the lifted code calls the hook below: prompts.c asks */
int hos_prompts_font_file(const char *key, char *out, size_t cap);   /* prompts.c */
uint64_t hos_mods_table_size(uint64_t size, uint64_t path) {
    if (!hos_mods_size_hook_seen) InterlockedExchange(&hos_mods_size_hook_seen, 1);
    if (!path) return size;
    const char *p = (const char *)GP(path);
    char rel[MAX_PATH], key[MAX_PATH];
    size_t i = 0;
    for (; i + 4 < sizeof rel && p[i]; i++) rel[i] = p[i];
    rel[i] = 0;
    snprintf(key, sizeof key, "%s.zs", rel);   /* (the table names the unpacked file; the RomFS has it packed) */
    lower_slash(key);
    {   /* ((Triforce) a puppet's character's file (netplay_chars.c), from its size each time (a slot's files are made while the
           game runs): a model a quarter more, 512 KB at least, 4 MB at most (Linkle's adult model, 1.5 MB, ran out of an eighth's room) */
        int hos_netplay_romfs(const char *key, char *out, size_t cap);
        char np[MAX_PATH];
        if (hos_netplay_romfs(key, np, sizeof np)) {
            const uint64_t real = zs_content_size(np);
            const int model = !strncmp(key, "model/", 6);   /* (a texture: a mod's room) */
            const uint64_t part = model ? real / 4 : real / 8, most = model ? (4u << 20) : (2u << 20), least = model ? (512u << 10) : (128u << 10);
            const uint64_t room = part < most ? (part > least ? part : least) : most;
            const uint64_t need = real ? (real + room + (64u << 10) + 0xfff) & ~(uint64_t)0xfff : 0;
            return need > (uint32_t)size ? need : size;
        }
    }
    if (!table_n) return size;
    Entry *e = find(key);
    int packed = 1;
    if (!e) {
        /* ((Triforce, 11-18) the button prompts' font, larger than the game's: with a mod's own size table served, ours
           (prompts/rsizetable.zs, which has room for it) is not, so its room comes from here instead. Before, prompts.c
           gave the prompts up whenever a mod had a size table (#bug-tracker 11-18: "Button Prompt UI Broken", with the
           Young Link Rides Pony Epona mod) */
        char built[MAX_PATH];
        if (hos_prompts_font_file(key, built, sizeof built)) {
            const uint64_t real = zs_content_size(built);
            const uint64_t need = real ? (real + (64u << 10) + 0xfff) & ~(uint64_t)0xfff : 0;
            static volatile LONG told_font;
            if (need > (uint32_t)size && !InterlockedExchange(&told_font, 1))
                hos_log("mods: the button prompts' font gets %llu bytes to load in (the size table's %llu; the font %llu unpacked)",
                        (unsigned long long)need, (unsigned long long)(uint32_t)size, (unsigned long long)real);
            return need > (uint32_t)size ? need : size;
        }
        {   /* ((Triforce) FasterQuest's files (fasterquest_romfs), some larger than the game's: room for each, its row on or not */
            const int fq = fasterquest_file(key);
            if (fq >= 0) {
                char host[MAX_PATH];
                uint64_t real = 0;   /* (the largest of its copies) */
                for (int mask = 1; mask < 8; mask++) {
                    snprintf(host, sizeof host, "%s\\%d\\romfs\\%s.zs", fasterquest_root, mask, rel);   /* (the game's path, its own case) */
                    const uint64_t one = GetFileAttributesA(host) != INVALID_FILE_ATTRIBUTES ? zs_content_size(host) : 0;
                    if (one > real) real = one;
                }
                const uint64_t need = real ? (real + (64u << 10) + 0xfff) & ~(uint64_t)0xfff : 0;
                return need > (uint32_t)size ? need : size;
            }
        }
        snprintf(key, sizeof key, "%s", rel);
        lower_slash(key);
        e = find(key), packed = 0;
    }
    if (!e || e->is_dir) return size;
    uint64_t need = e->need;
    if (!need) {
        const uint64_t real = packed ? zs_content_size(e->host) : e->size;
        if (!real) return size;   /* (a packed file whose header has no size: the table's figure, as the game has it) */
        /* ((Triforce, 11-27) at most 2 MB: two crash reports with big mods (a 50 MB-a-file animation mod, a 206 MB mod) ran
           the game's heap out while loading (an allocation returned 0, written through), an eighth of each file on top of the
           files' own size. A model's materials and shapes need a few KB each; 2 MB is far more than any of the game's needed */
        const uint64_t eighth = real / 8 < (2u << 20) ? real / 8 : (2u << 20);
        const uint64_t room = eighth > (128u << 10) ? eighth : (128u << 10);
        need = (real + room + (64u << 10) + 0xfff) & ~(uint64_t)0xfff;
        if (need > 0xfffff000u) need = 0xfffff000u;
        e->need = need;
        static volatile LONG told;
        if (need > (uint32_t)size && InterlockedIncrement(&told) <= 100)
            hos_log("mods: %s gets %llu bytes to load in (the size table's %llu; the file %llu unpacked)", rel,
                    (unsigned long long)need, (unsigned long long)(uint32_t)size, (unsigned long long)real);
    }
    return need > (uint32_t)size ? need : size;
}

/* ((Triforce) netplay_chars.c: 1 when the file the game is served for key comes from a mod in the mods folder (not Triforce's own
   folders: add_anims, netplay, the texts) */
int hos_mods_from_mod(const char *key) {
    Entry *e = table_n ? find(key) : NULL;
    const size_t rn = strlen(mods_root);
    return e && !e->is_dir && rn && !strncmp(e->host, mods_root, rn) && (e->host[rn] == 92 || e->host[rn] == '/');
}
/* ((Triforce) netplay_chars.c, after the start: each mod file whose key (lower case, '/') starts with prefix, with its host path */
void hos_mods_each(const char *prefix, void (*fn)(void *arg, const char *key, const char *host), void *arg) {
    const size_t pn = strlen(prefix);
    for (size_t i = 0; i < table_cap; i++)
        if (table[i].key && !table[i].is_dir && !strncmp(table[i].key, prefix, pn)) fn(arg, table[i].key, table[i].host);
}

/* prompts.c: 1 when a mod has a file whose key (lower case, '/') starts with prefix and ends with suffix */
int hos_mods_has(const char *prefix, const char *suffix) {
    const size_t pn = strlen(prefix), sn = strlen(suffix);
    for (size_t i = 0; i < table_cap; i++) {
        const char *k = table[i].key;
        const size_t kn = k ? strlen(k) : 0;
        if (k && !table[i].is_dir && kn >= pn + sn && !strncmp(k, prefix, pn) && !strcmp(k + kn - sn, suffix)) return 1;
    }
    return 0;
}

/* nn_fs.c, listing a RomFS folder: fn(arg, name, is_dir, size) for each mod entry directly in it that the game's own
   folder (base_dir, a host path; may not exist) does not have. Returns how many. */
int hos_mods_dir_extras(const char *rel, const char *base_dir, void (*fn)(void *, const char *, int, uint64_t),
                        void *arg) {
    if (!table_n) return 0;
    char prefix[MAX_PATH];
    snprintf(prefix, sizeof prefix, "%s", rel);
    lower_slash(prefix);
    size_t pn = strlen(prefix);
    while (pn && prefix[pn - 1] == '/') prefix[--pn] = 0;
    int n = 0;
    for (size_t i = 0; i < table_cap; i++) {
        const Entry *e = &table[i];
        if (!e->key) continue;
        const char *k = e->key;
        if (pn && (strncmp(k, prefix, pn) || k[pn] != '/')) continue;
        const char *name = pn ? k + pn + 1 : k;
        if (!*name || strchr(name, '/')) continue;   /* (deeper) */
        const char *real = last_sep(e->host);   /* (the name as the mod spells it) */
        real = real ? real + 1 : e->host;
        char base[MAX_PATH];
        snprintf(base, sizeof base, "%s\\%s", base_dir, real);
        if (GetFileAttributesA(base) != INVALID_FILE_ATTRIBUTES) continue;
        fn(arg, real, e->is_dir, e->size);
        n++;
    }
    return n;
}
