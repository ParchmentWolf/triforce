/* (Triforce) A Randomizer seed made: the title screen's Game Mode, Randomizer's Generate.

   The menu writes the Randomizer page's settings as OOTRR's settings file (randomizer_seed.json, beside triforce_options.ini:
   gpu/vk/vk_menu.cpp rando_settings_write) and asks (HOS_OPT_RANDO_ASK). Here, on a thread of its own, OOTRR (the game folder's
   randomizer-tool, built by scripts/rando/ootrr_tool.py) makes it in a folder of the mode's, beside Vanilla's files:
     <randomizer>\.making\    settings.json, seed.ootrr and spoiler.txt (`ootrr generate`), then the seed's game files
                              (`ootrr build ... --host hookshot`): seed\romfs, OOTRR's mod; generate.log, build.log its words
   and the whole folder becomes user-<id>, its id from the seed file's bytes: the same seed, settings and release are the same
   file (made again: the one there kept, nothing made twice). That file is kept as the next start's (host/save_files.c
   hos_save_files_pick) and the menu restarts the game on it; host/mods.c serves its seed\romfs over every mod's then.
   The menu is told what became of it (HOS_OPT_RANDO_SAID) at the game's present, from here alone.
   A seed file given (hos_rando_seed_take: a NetPlay lobby's, host/netplay_rando.c) is made the same way without `ootrr
   generate`: its own bytes are the world, so a file of it made before is played as it is, and none is built twice. */
#include "hos.h"
#include "hos_paths.h"
#include "save_files.h"
#include "../gpu/vk/vk_api.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <windows.h>
#ifndef _WIN32
#include <fcntl.h>
#include <spawn.h>
#include <sys/wait.h>
extern char **environ;
#endif

int rx_option(int id, int otherwise);
void rx_option_set(int id, int value);
extern const char *hos_romfs_dir;

enum { SEED_PATH = MAX_PATH + 96 };
static volatile LONG seed_state;   /* (HOS_RANDO_*: the thread's, told to the menu by the present) */
static char seed_folder[SAVE_FOLDER_NAME + 1];
static char seed_given[SEED_PATH];   /* (the seed file to make, hos_rando_seed_take; "" Generate's own) */

/* the game folder, with its separator at the end ("" none) */
static int game_dir(char *out, size_t cap) {
    char path[MAX_PATH];
    const DWORD n = hos_game_path_a(path, MAX_PATH);
    char *slash = n ? (strrchr(path, 92) ? strrchr(path, 92) : strrchr(path, 47)) : NULL;
    if (!slash) return 0;
    slash[1] = 0;
    return snprintf(out, cap, "%s", path) < (int)cap;
}

/* a folder and what it holds, gone (its links are not followed: removed as entries) */
static void remove_tree(const char *dir) {
    char pat[SEED_PATH];
    WIN32_FIND_DATAA fd;
    snprintf(pat, sizeof pat, "%s\\*", dir);
    HANDLE h = FindFirstFileA(pat, &fd);
    if (h != INVALID_HANDLE_VALUE) {
        do {
            if (!strcmp(fd.cFileName, ".") || !strcmp(fd.cFileName, "..")) continue;
            char path[SEED_PATH];
            snprintf(path, sizeof path, "%s\\%s", dir, fd.cFileName);
            if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && !(fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)) remove_tree(path);
            else if (!DeleteFileA(path)) RemoveDirectoryA(path);
        } while (FindNextFileA(h, &fd));
        FindClose(h);
    }
    RemoveDirectoryA(dir);
}

/* OOTRR run with its arguments (argv[0] its program), its words into log: 1 when it ended well (host/mods.c too: hos_rando_run) */
static int run(const char *const *argv, const char *log) {
#ifdef _WIN32
    char line[8 * SEED_PATH];
    size_t at = 0;
    for (int i = 0; argv[i] && at + 4 < sizeof line; i++)   /* (each argument quoted: the folders may have spaces) */
        at += (size_t)snprintf(line + at, sizeof line - at, "%s\"%s\"", i ? " " : "", argv[i]);
    SECURITY_ATTRIBUTES sa = {sizeof sa, NULL, TRUE};
    HANDLE out = CreateFileA(log, GENERIC_WRITE, FILE_SHARE_READ, &sa, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    STARTUPINFOA si;
    PROCESS_INFORMATION pi;
    memset(&si, 0, sizeof si), memset(&pi, 0, sizeof pi);
    si.cb = sizeof si, si.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW, si.wShowWindow = SW_HIDE;
    si.hStdOutput = si.hStdError = out, si.hStdInput = NULL;
    const BOOL started = CreateProcessA(NULL, line, NULL, NULL, TRUE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi);
    if (out != INVALID_HANDLE_VALUE) CloseHandle(out);
    if (!started) return 0;
    WaitForSingleObject(pi.hProcess, INFINITE);
    DWORD code = 1;
    GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hProcess), CloseHandle(pi.hThread);
    return code == 0;
#else
    char *args[16];
    int n = 0;
    for (; argv[n] && n < 15; n++) args[n] = (char *)argv[n];
    args[n] = NULL;
    posix_spawn_file_actions_t fa;
    posix_spawn_file_actions_init(&fa);
    posix_spawn_file_actions_addopen(&fa, 0, "/dev/null", O_RDONLY, 0);
    posix_spawn_file_actions_addopen(&fa, 1, log, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    posix_spawn_file_actions_adddup2(&fa, 1, 2);
    pid_t pid;
    const int started = posix_spawn(&pid, args[0], &fa, NULL, args, environ) == 0;
    posix_spawn_file_actions_destroy(&fa);
    if (!started) return 0;
    int status = 0;
    while (waitpid(pid, &status, 0) < 0) {}
    return WIFEXITED(status) && WEXITSTATUS(status) == 0;
#endif
}

/* OOTRR's seed hash (its "seed hash ids:" line in generate.log: the five icons, the game's ids) as hash.txt beside it, for
   Save Select's card (host/save_files.c). 1 when written */
static int hash_keep(const char *log, const char *out) {
    FILE *f = fopen(log, "rb");
    if (!f) return 0;
    char line[512], ids[256] = "";
    while (fgets(line, sizeof line, f))
        if (!strncmp(line, "seed hash ids: ", 15)) {
            size_t n = 0;
            for (const char *p = line + 15; *p && *p != '\n' && *p != '\r' && n + 1 < sizeof ids; p++)
                if (*p != ' ') ids[n++] = *p;
            ids[n] = 0;
        }
    fclose(f);
    if (!ids[0] || !(f = fopen(out, "wb"))) return 0;
    fprintf(f, "%s\n", ids);
    return fclose(f) == 0;
}

/* the seed file's id: a 64-bit FNV-1a of its bytes, its first 40 bits as 10 hex digits; 0 when it cannot be read */
static int seed_id(const char *path, char *out, size_t cap) {
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    uint64_t h = 0xCBF29CE484222325ull;
    unsigned char b[4096];
    size_t n, total = 0;
    while ((n = fread(b, 1, sizeof b, f)) > 0)
        for (size_t i = 0; i < n; i++) h = (h ^ b[i]) * 1099511628211ull, total++;
    fclose(f);
    return total && snprintf(out, cap, "user-%010llx", (unsigned long long)(h >> 24)) < (int)cap;
}

/* ((Triforce, 12-27) OOTRR's program in the game folder (randomizer-tool): 1, 0 none (host/mods.c's FasterQuest over a file below) */
int hos_rando_tool(char *out, size_t cap) {
    char game[MAX_PATH];
    if (!game_dir(game, sizeof game)) return 0;
#ifdef _WIN32
    snprintf(out, cap, "%srandomizer-tool\\ootrr.exe", game);
#else
    snprintf(out, cap, "%srandomizer-tool/ootrr", game);
#endif
    return GetFileAttributesA(out) != INVALID_FILE_ATTRIBUTES;
}

static DWORD WINAPI make_seed(void *unused) {
    (void)unused;
    char game[MAX_PATH], tool[SEED_PATH], wanted[SEED_PATH], root[SEED_PATH], making[SEED_PATH];
#ifdef _WIN32
    const char sep = '\\';
#else
    const char sep = '/';   /* (OOTRR is a program of its own: no part of the game's path shim turns '\\' into '/' for it) */
#endif
    if (!game_dir(game, sizeof game)) return InterlockedExchange(&seed_state, HOS_RANDO_FOLDER_FAILED), 0;
    snprintf(tool, sizeof tool, "%srandomizer-tool%c%s", game, sep,
#ifdef _WIN32
             "ootrr.exe"
#else
             "ootrr"
#endif
    );
    snprintf(wanted, sizeof wanted, "%srandomizer_seed.json", game);
    if (GetFileAttributesA(tool) == INVALID_FILE_ATTRIBUTES) {
        hos_log("randomizer: OOTRR is not in the game folder (%s): build the game again with Rust installed", tool);
        return InterlockedExchange(&seed_state, HOS_RANDO_NO_TOOL), 0;
    }
    const int given = seed_given[0] != 0;
    if (!given && GetFileAttributesA(wanted) == INVALID_FILE_ATTRIBUTES) return InterlockedExchange(&seed_state, HOS_RANDO_NO_SETTINGS), 0;
    if (!hos_save_files_mode_root(SAVE_MODE_RANDO, root, sizeof root) || !hos_romfs_dir) return InterlockedExchange(&seed_state, HOS_RANDO_FOLDER_FAILED), 0;
    CreateDirectoryA(root, NULL);
    snprintf(making, sizeof making, "%s%c.making", root, sep);
    remove_tree(making);   /* (one left by a game closed while it was made) */
    char settings[SEED_PATH], seed_file[SEED_PATH], spoiler[SEED_PATH], log[SEED_PATH], mods[SEED_PATH], seed[16], name[32];
    snprintf(settings, sizeof settings, "%s%csettings.json", making, sep);
    snprintf(seed_file, sizeof seed_file, "%s%cseed.ootrr", making, sep);
    snprintf(spoiler, sizeof spoiler, "%s%cspoiler.txt", making, sep);   /* (OOTRR writes its spoiler as text) */
    snprintf(mods, sizeof mods, "%s%cmod", making, sep);
    char hash[SEED_PATH];
    snprintf(hash, sizeof hash, "%s%chash.txt", making, sep);
    if (!CreateDirectoryA(making, NULL)) return InterlockedExchange(&seed_state, HOS_RANDO_FOLDER_FAILED), 0;
    snprintf(seed, sizeof seed, "%u", (unsigned)(((uint64_t)time(NULL) * 2654435761u) ^ (uint64_t)hos_now_ns()) % 1000000000u);
    if (given) {   /* (the file given, as it is: no settings, no spoiler; its icons from the build's words) */
        if (!CopyFileA(seed_given, seed_file, FALSE)) return InterlockedExchange(&seed_state, HOS_RANDO_FOLDER_FAILED), 0;
        hos_log("randomizer: making the seed in %s with OOTRR (%s)", seed_given, tool);
    } else {
        if (!CopyFileA(wanted, settings, FALSE)) return InterlockedExchange(&seed_state, HOS_RANDO_FOLDER_FAILED), 0;
        hos_log("randomizer: making seed %s with OOTRR (%s)", seed, tool);
        snprintf(log, sizeof log, "%s%cgenerate.log", making, sep);
        const char *gen[] = {tool, "generate", settings, seed, seed_file, "--spoiler", spoiler, NULL};
        if (!run(gen, log)) {
            hos_log("randomizer: OOTRR could not make the seed: its words are in %s", log);
            return InterlockedExchange(&seed_state, HOS_RANDO_GENERATE_FAILED), 0;
        }
        /* (its five icons, Save Select's card's: OOTRR's own hash, ootrr_patches/01-seed-hash-always.patch prints it) */
        if (!hash_keep(log, hash)) hos_log("randomizer: OOTRR named no seed hash (%s): the card has no icons", log);
    }
    char id[SAVE_FOLDER_NAME + 1], final_dir[SEED_PATH];
    if (!seed_id(seed_file, id, sizeof id)) return InterlockedExchange(&seed_state, HOS_RANDO_GENERATE_FAILED), 0;
    snprintf(final_dir, sizeof final_dir, "%s%c%s", root, sep, id);
    if (GetFileAttributesA(final_dir) == INVALID_FILE_ATTRIBUTES) {   /* (the same world made before: that file, as it is) */
        snprintf(log, sizeof log, "%s%cbuild.log", making, sep);
        snprintf(name, sizeof name, "OOTRR-%s", seed);
        /* (--coop: every location's record, for a NetPlay partner's find there: ootrr_patches/03-netplay-coop.patch) */
        const char *build[] = {tool, "build", seed_file, hos_romfs_dir, mods, name, "--host", "hookshot", "--coop", NULL};
        char made[SEED_PATH], kept[SEED_PATH];
        snprintf(made, sizeof made, "%s%c%s", mods, sep, name);
        snprintf(kept, sizeof kept, "%s%cseed", making, sep);
        if (!run(build, log) || !MoveFileA(made, kept)) {
            hos_log("randomizer: OOTRR could not build the seed's game files: its words are in %s", log);
            return InterlockedExchange(&seed_state, HOS_RANDO_BUILD_FAILED), 0;
        }
        if (given && !hash_keep(log, hash)) hos_log("randomizer: OOTRR named no seed hash (%s): the card has no icons", log);
        remove_tree(mods);   /* (its zip of the same files) */
        if (!MoveFileA(making, final_dir)) return InterlockedExchange(&seed_state, HOS_RANDO_FOLDER_FAILED), 0;
        hos_log("randomizer: seed %s made: %s", seed, final_dir);
    } else {
        remove_tree(making);
        hos_log("randomizer: seed %s is the same world as %s: that file is played", seed, final_dir);
    }
    snprintf(seed_folder, sizeof seed_folder, "%s", id);
    if (!hos_save_files_pick(SAVE_MODE_RANDO, seed_folder)) return InterlockedExchange(&seed_state, HOS_RANDO_FOLDER_FAILED), 0;
    InterlockedExchange(&seed_state, HOS_RANDO_DONE);
    return 0;
}

/* host/nvn_native.c, at each present: Generate asked for (a seed made on a thread), and what became of it told to the menu */
void hos_rando_frame(void) {
    static LONG told = HOS_RANDO_IDLE;
    const LONG now = InterlockedCompareExchange(&seed_state, 0, 0);
    if (now != told) {
        told = now;
        rx_option_set(HOS_OPT_RANDO_SAID, (int)now);
    }
    if (now == HOS_RANDO_MAKING || rx_option(HOS_OPT_RANDO_ASK, 0) != 1) return;
    InterlockedExchange(&seed_state, HOS_RANDO_MAKING);
    seed_given[0] = 0;
    HANDLE t = CreateThread(NULL, 0, make_seed, NULL, 0, NULL);
    if (!t) InterlockedExchange(&seed_state, HOS_RANDO_FOLDER_FAILED);
    else CloseHandle(t);
}

/* host/netplay_rando.c: a seed file given (a NetPlay lobby's) played: 1 when a file of that world was made before (kept as the
   next start's: the menu restarts the game on it), 2 when it is being made (the menu is told as for Generate, HOS_RANDO_*, and
   restarts on it then), 0 when it cannot be (another being made, or no folder): why in text */
int hos_rando_seed_take(const char *path, char *text, int cap) {
    char root[SEED_PATH], id[SAVE_FOLDER_NAME + 1], dir[SEED_PATH];
    const char *why = NULL;
#ifdef _WIN32
    const char sep = '\\';
#else
    const char sep = '/';
#endif
    if (InterlockedCompareExchange(&seed_state, 0, 0) == HOS_RANDO_MAKING) why = "A seed is being made already.";
    else if (!hos_save_files_mode_root(SAVE_MODE_RANDO, root, sizeof root)) why = "The randomizer's save folder was not found.";
    else if (!seed_id(path, id, sizeof id)) why = "The lobby's seed file could not be read.";
    if (why) {
        if (text && cap > 0) snprintf(text, (size_t)cap, "%s", why);
        return 0;
    }
    snprintf(dir, sizeof dir, "%s%c%s", root, sep, id);
    if (GetFileAttributesA(dir) != INVALID_FILE_ATTRIBUTES) {   /* (made before: that file, its saves as they are) */
        snprintf(seed_folder, sizeof seed_folder, "%s", id);
        if (!hos_save_files_pick(SAVE_MODE_RANDO, seed_folder)) {
            if (text && cap > 0) snprintf(text, (size_t)cap, "The seed's save file could not be chosen.");
            return 0;
        }
        hos_log("randomizer: the seed given is %s's world: that file is played", id);
        if (text && cap > 0) snprintf(text, (size_t)cap, "Restarting on the lobby's seed...");
        return 1;
    }
    snprintf(seed_given, sizeof seed_given, "%s", path);
    InterlockedExchange(&seed_state, HOS_RANDO_MAKING);
    HANDLE t = CreateThread(NULL, 0, make_seed, NULL, 0, NULL);
    if (!t) {
        InterlockedExchange(&seed_state, HOS_RANDO_FOLDER_FAILED);
        if (text && cap > 0) snprintf(text, (size_t)cap, "The seed could not be made.");
        return 0;
    }
    CloseHandle(t);
    if (text && cap > 0) snprintf(text, (size_t)cap, "Making the lobby's seed: the game restarts on it when it is ready.");
    return 2;
}

/* host/netplay_rando.c: a seed file's five icons (OOTRR's `seed-hash`, ootrr_patches/01-seed-hash-always.patch: the game's icon
   ids, comma-separated, as hash.txt keeps them) into out, before it is built: a lobby's seed shown by its hash. Runs OOTRR, so
   not on a thread that must not wait. 1 when named */
int hos_rando_seed_hash(const char *path, char *out, size_t cap) {
    char game[MAX_PATH], tool[SEED_PATH], log[SEED_PATH], kept[SEED_PATH];
#ifdef _WIN32
    const char sep = '\\';
#else
    const char sep = '/';
#endif
    if (cap) out[0] = 0;
    if (!cap || !game_dir(game, sizeof game)) return 0;
    snprintf(tool, sizeof tool, "%srandomizer-tool%c%s", game, sep,
#ifdef _WIN32
             "ootrr.exe"
#else
             "ootrr"
#endif
    );
    snprintf(log, sizeof log, "%snetplay_seed_hash.log", game);
    snprintf(kept, sizeof kept, "%snetplay_seed_hash.txt", game);
    const char *argv[] = {tool, "seed-hash", path, NULL};
    if (GetFileAttributesA(tool) == INVALID_FILE_ATTRIBUTES || !run(argv, log) || !hash_keep(log, kept)) return 0;
    FILE *f = fopen(kept, "rb");
    if (!f) return 0;
    if (!fgets(out, (int)cap, f)) out[0] = 0;
    fclose(f);
    out[strcspn(out, "\r\n")] = 0;
    return out[0] != 0;
}

/* host/netplay_rando.c: whether a Randomizer file of a seed file's world was made before (its folder, named by the file's
   bytes, is there): hos_rando_seed_take then changes to it, nothing made */
int hos_rando_seed_had(const char *path) {
    char root[SEED_PATH], id[SAVE_FOLDER_NAME + 1], dir[SEED_PATH];
#ifdef _WIN32
    const char sep = '\\';
#else
    const char sep = '/';
#endif
    if (!hos_save_files_mode_root(SAVE_MODE_RANDO, root, sizeof root) || !seed_id(path, id, sizeof id)) return 0;
    snprintf(dir, sizeof dir, "%s%c%s", root, sep, id);
    return GetFileAttributesA(dir) != INVALID_FILE_ATTRIBUTES;
}

/* host/ap_files.c: OOTRR run as Generate runs it (its words into log): 1 when it ended well */
int hos_rando_run(const char *const *argv, const char *log) { return run(argv, log); }

/* ((Triforce) NetPlay's Randomizer co-op, host/netplay_coop.c) A file whose seed was made before co-op (no seed\coop.json):
   its seed's game files made again with --coop on a thread of their own, into the file's seed-coop, which the next start puts
   in place of seed (hos_rando_coop_swap: the files are read from disk while the game runs, so not before). Its saves are
   untouched: the same seed, the same world */
static volatile LONG coop_state;   /* (0 idle, 1 making, 2 ready for the next start, 3 failed) */
static char coop_dir[SEED_PATH];
static DWORD WINAPI coop_make(void *unused) {
    (void)unused;
#ifdef _WIN32
    const char sep = '\\';
#else
    const char sep = '/';
#endif
    char tool[SEED_PATH], seed_file[SEED_PATH], making[SEED_PATH], mods[SEED_PATH], log[SEED_PATH], made[SEED_PATH], ready[SEED_PATH];
    if (!hos_rando_tool(tool, sizeof tool) || !hos_romfs_dir) return InterlockedExchange(&coop_state, 3), 0;
    snprintf(seed_file, sizeof seed_file, "%s%cseed.ootrr", coop_dir, sep);
    snprintf(making, sizeof making, "%s%c.coop-making", coop_dir, sep);
    snprintf(mods, sizeof mods, "%s%cmod", making, sep);
    snprintf(log, sizeof log, "%s%cbuild.log", making, sep);
    snprintf(made, sizeof made, "%s%cOOTRR-coop", mods, sep);
    snprintf(ready, sizeof ready, "%s%cseed-coop", coop_dir, sep);
    remove_tree(making), remove_tree(ready);
    if (!CreateDirectoryA(making, NULL)) return InterlockedExchange(&coop_state, 3), 0;
    hos_log("randomizer: this file's seed was made before co-op: its game files made again for it (%s)", coop_dir);
    const char *build[] = {tool, "build", seed_file, hos_romfs_dir, mods, "OOTRR-coop", "--host", "hookshot", "--coop", NULL};
    if (!run(build, log) || !MoveFileA(made, ready)) {
        hos_log("randomizer: the co-op game files could not be made: OOTRR's words are in %s", log);
        return InterlockedExchange(&coop_state, 3), 0;
    }
    remove_tree(making);
    hos_log("randomizer: the co-op game files are made (%s): in place at the next start", ready);
    InterlockedExchange(&coop_state, 2);
    return 0;
}
/* host/netplay_coop.c: the running file's seed made again for co-op (dir: the file's folder). 1 started or ready already */
int hos_rando_coop_remake(const char *dir) {
    const LONG st = InterlockedCompareExchange(&coop_state, 0, 0);
    if (st == 1 || st == 2) return 1;
    snprintf(coop_dir, sizeof coop_dir, "%s", dir);
    InterlockedExchange(&coop_state, 1);
    HANDLE t = CreateThread(NULL, 0, coop_make, NULL, 0, NULL);
    if (!t) return InterlockedExchange(&coop_state, 3), 0;
    CloseHandle(t);
    return 1;
}
int hos_rando_coop_state(void) { return (int)InterlockedCompareExchange(&coop_state, 0, 0); }
/* host/mods.c, at the start before the seed's files are read: a seed made again for co-op put in place of the old one */
void hos_rando_coop_swap(const char *dir) {
    char ready[SEED_PATH], json[SEED_PATH], seed[SEED_PATH], old[SEED_PATH];
    snprintf(ready, sizeof ready, "%s\\seed-coop", dir);
    snprintf(json, sizeof json, "%s\\coop.json", ready);
    if (GetFileAttributesA(json) == INVALID_FILE_ATTRIBUTES) return;
    snprintf(seed, sizeof seed, "%s\\seed", dir);
    snprintf(old, sizeof old, "%s\\seed-old", dir);
    remove_tree(old);
    if (GetFileAttributesA(seed) != INVALID_FILE_ATTRIBUTES && !MoveFileA(seed, old)) return;
    if (!MoveFileA(ready, seed)) {
        MoveFileA(old, seed);
        return;
    }
    remove_tree(old);
    hos_log("randomizer: the seed's co-op game files are in place (%s)", seed);
}
