/* (Triforce) An Archipelago slot's save file: the Archipelago game mode (host/save_files.h SAVE_MODE_AP).

   When the connector is let into a room (host/ap_client.c, Connected) and its slot data has the slot's patch (our apworld's
   02-triforce-archipelago.patch), the slot's file is made here, on a thread of its own, while the game plays on:
     archipelago\.making-ap\   patch.json (the patch as the slot data has it), then OOTRR's mod from it (`ootrr ap-build
                              patch.json <romfs> mod <name> --host hookshot`: the same mod the room's .aptriforce builds),
                              its words in build.log; the mod's files become seed\romfs, as a Randomizer seed's
   and the whole folder becomes user-<seed key>, the key the room's world names the slot by (the same room and slot, the same
   key: made again, the one there is kept, its saves with it). host/mods.c serves its seed\romfs over every mod's while that
   file is played.

   The menu asks what became of it (host/netplay.c HOS_NETPLAY_AP_FILE: hos_ap_seed_state) and, once it is made and is not
   the file played now, offers to restart with it (HOS_NETPLAY_AP_PLAY: hos_ap_seed_play keeps it as the next start's file). */
#include "hos.h"
#include "hos_paths.h"
#include "save_files.h"
#include "../gpu/vk/vk_api.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

int hos_rando_run(const char *const *argv, const char *log);   /* host/rando_seed.c: OOTRR run, its words into log */
void hos_ap_client_note(const char *text);                      /* host/ap_client.c: a line for the Console's log */
void hos_save_share_say(int row, const char *text);             /* host/save_share.c: the line at the foot of the screen */

/* the player told: the line at the foot of the screen, and the Console's log */
static void ap_tell(const char *shown, const char *logged) {
    if (shown) hos_save_share_say(HOS_SHARE_NOTICE, shown);
    hos_ap_client_note(logged ? logged : shown);
}
/* OOTRR's last line in log (why it stopped), for the Console */
static void ap_tell_failed(const char *log) {
    char line[256] = "", last[256] = "";
    FILE *f = fopen(log, "rb");
    if (f) {
        while (fgets(line, sizeof line, f))
            if (line[0] != '\n' && line[0] != '\r') snprintf(last, sizeof last, "%s", line);
        fclose(f);
    }
    last[strcspn(last, "\r\n")] = 0;
    char t[320];
    snprintf(t, sizeof t, "The multiworld save could not be made: %s", last[0] ? last : "OOTRR stopped (the game's log has its words).");
    ap_tell("The multiworld save could not be made (see the Console)", t);
}
extern const char *hos_romfs_dir;

enum { AP_PATH = MAX_PATH + 96, AP_KEY = 33 };
static volatile LONG file_state;      /* (HOS_AP_SLOT_*) */
static SRWLOCK key_lock = SRWLOCK_INIT;
static char key_now[AP_KEY];          /* (the room's slot's seed key: under key_lock) */
static char *patch_now;               /* (its patch's JSON, for the thread: under key_lock) */

#ifdef _WIN32
static const char sep = '\\';
#else
static const char sep = '/';   /* (OOTRR is a program of its own: the game's path shim does not reach it) */
#endif

static void remove_tree(const char *dir) {
    char pat[AP_PATH];
    WIN32_FIND_DATAA fd;
    snprintf(pat, sizeof pat, "%s\\*", dir);
    HANDLE h = FindFirstFileA(pat, &fd);
    if (h != INVALID_HANDLE_VALUE) {
        do {
            if (!strcmp(fd.cFileName, ".") || !strcmp(fd.cFileName, "..")) continue;
            char path[AP_PATH];
            snprintf(path, sizeof path, "%s\\%s", dir, fd.cFileName);
            if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && !(fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)) remove_tree(path);
            else if (!DeleteFileA(path)) RemoveDirectoryA(path);
        } while (FindNextFileA(h, &fd));
        FindClose(h);
    }
    RemoveDirectoryA(dir);
}

/* a seed key as a folder may be named by it: letters and digits, 32 at most */
static int key_ok(const char *k) {
    size_t n = 0;
    for (; k[n]; n++)
        if (!((k[n] >= '0' && k[n] <= '9') || (k[n] >= 'a' && k[n] <= 'z') || (k[n] >= 'A' && k[n] <= 'Z'))) return 0;
    return n > 0 && n < AP_KEY;
}

/* the slot's folder (archipelago\user-<key>), 1 when it fits */
static int slot_dir(const char *key, char *out, size_t cap) {
    char root[AP_PATH];
    return hos_save_files_mode_root(SAVE_MODE_AP, root, sizeof root) && snprintf(out, cap, "%s%cuser-%s", root, sep, key) < (int)cap;
}

/* whether the file played now is this key's */
static int playing(const char *key) {
    int first = 0;
    const char *dir = hos_save_files_mode() == SAVE_MODE_AP ? hos_save_files_dir(&first) : NULL;
    char want[AP_KEY + 8];
    snprintf(want, sizeof want, "user-%s", key);
    if (!dir) return 0;
    const size_t n = strlen(dir), w = strlen(want);
    return n >= w && !strcmp(dir + n - w, want) && (n == w || dir[n - w - 1] == '\\' || dir[n - w - 1] == '/');
}

static DWORD WINAPI make_file(void *unused) {
    (void)unused;
    char key[AP_KEY], game[MAX_PATH], tool[AP_PATH], root[AP_PATH], making[AP_PATH], patch[AP_PATH], log[AP_PATH], mods[AP_PATH];
    char made[AP_PATH], kept[AP_PATH], final_dir[AP_PATH];
    AcquireSRWLockExclusive(&key_lock);
    snprintf(key, sizeof key, "%s", key_now);
    char *text = patch_now;
    patch_now = NULL;
    ReleaseSRWLockExclusive(&key_lock);
    DWORD n = hos_game_path_a(game, MAX_PATH);
    char *slash = n ? (strrchr(game, '\\') ? strrchr(game, '\\') : strrchr(game, '/')) : NULL;
    if (!slash || !text || !hos_romfs_dir || !hos_save_files_mode_root(SAVE_MODE_AP, root, sizeof root)) {
        free(text);
        return InterlockedExchange(&file_state, HOS_AP_SLOT_FAILED), 0;
    }
    slash[1] = 0;
    snprintf(tool, sizeof tool, "%srandomizer-tool%c%s", game, sep,
#ifdef _WIN32
             "ootrr.exe"
#else
             "ootrr"
#endif
    );
    if (GetFileAttributesA(tool) == INVALID_FILE_ATTRIBUTES) {
        free(text);
        hos_log("archipelago: OOTRR is not in the game folder (%s): the slot's file cannot be made", tool);
        ap_tell("The multiworld save could not be made (see the Console)", "The multiworld save could not be made: OOTRR is not in this game folder (build the game again with Rust installed).");
        return InterlockedExchange(&file_state, HOS_AP_SLOT_NO_TOOL), 0;
    }
    CreateDirectoryA(root, NULL);
    snprintf(making, sizeof making, "%s%c.making-ap", root, sep);
    remove_tree(making);
    snprintf(patch, sizeof patch, "%s%cpatch.json", making, sep);
    snprintf(log, sizeof log, "%s%cbuild.log", making, sep);
    snprintf(mods, sizeof mods, "%s%cmod", making, sep);
    FILE *f = CreateDirectoryA(making, NULL) ? fopen(patch, "wb") : NULL;
    const size_t len = strlen(text);
    const int written = f && fwrite(text, 1, len, f) == len;
    if (f) fclose(f);
    free(text);
    if (!written) return InterlockedExchange(&file_state, HOS_AP_SLOT_FAILED), 0;
    hos_log("archipelago: making the slot's file (seed key %s) with OOTRR (%s)", key, tool);
    const char *argv[] = {tool, "ap-build", patch, hos_romfs_dir, mods, "Triforce-AP", "--host", "hookshot", NULL};
    snprintf(made, sizeof made, "%s%cTriforce-AP", mods, sep);
    snprintf(kept, sizeof kept, "%s%cseed", making, sep);
    if (!hos_rando_run(argv, log) || !MoveFileA(made, kept)) {
        hos_log("archipelago: OOTRR could not build the slot's mod: its words are in %s", log);
        ap_tell_failed(log);
        return InterlockedExchange(&file_state, HOS_AP_SLOT_FAILED), 0;
    }
    remove_tree(mods);
    {   /* (its five icons, Save Select's card's: OOTRR's seed-hash of the patch, from its seed key; the 02 patch) */
        char hlog[AP_PATH], hash[AP_PATH], line[256], ids[200] = "";
        snprintf(hlog, sizeof hlog, "%s%chash.log", making, sep);
        snprintf(hash, sizeof hash, "%s%chash.txt", making, sep);
        const char *hv[] = {tool, "seed-hash", patch, NULL};
        FILE *h = hos_rando_run(hv, hlog) ? fopen(hlog, "rb") : NULL;
        if (h) {
            while (fgets(line, sizeof line, h))
                if (!strncmp(line, "seed hash ids: ", 15)) {
                    size_t n = 0;
                    for (const char *p = line + 15; *p && *p != '\n' && *p != '\r' && n + 1 < sizeof ids; p++) if (*p != ' ') ids[n++] = *p;
                    ids[n] = 0;
                }
            fclose(h);
        }
        DeleteFileA(hlog);
        if (ids[0] && (h = fopen(hash, "wb"))) fprintf(h, "%s\n", ids), fclose(h);
        else hos_log("archipelago: OOTRR named no hash for the slot's file: its card has no icons");
    }
    if (!slot_dir(key, final_dir, sizeof final_dir) || !MoveFileA(making, final_dir)) {
        hos_log("archipelago: the slot's file could not be kept (%s)", final_dir);
        ap_tell("The multiworld save could not be made (see the Console)", "The multiworld save was made but could not be kept in the archipelago folder.");
        return InterlockedExchange(&file_state, HOS_AP_SLOT_FAILED), 0;
    }
    hos_log("archipelago: the slot's file is made: %s", final_dir);
    ap_tell("Multiworld save ready.", "Multiworld save ready: this room's file is made.");
    InterlockedExchange(&file_state, HOS_AP_SLOT_READY);
    return 0;
}

/* host/ap_client.c, at Connected: the room's slot (its seed key) and its patch (JSON). Its file made when there is none (on a
   thread); told as READY when there is one and it is not the file played, PLAYING when it is */
void hos_ap_seed_offer(const char *key, const char *patch_json) {
    if (!key || !key_ok(key) || !patch_json) {
        hos_log("archipelago: the slot's data has no seed key a folder can be named by: no file made");
        InterlockedExchange(&file_state, HOS_AP_SLOT_FAILED);
        return;
    }
    if (InterlockedCompareExchange(&file_state, 0, 0) == HOS_AP_SLOT_MAKING) return;
    AcquireSRWLockExclusive(&key_lock);
    snprintf(key_now, sizeof key_now, "%s", key);
    ReleaseSRWLockExclusive(&key_lock);
    char dir[AP_PATH];
    if (playing(key)) {
        InterlockedExchange(&file_state, HOS_AP_SLOT_PLAYING);
        return;
    }
    if (slot_dir(key, dir, sizeof dir) && GetFileAttributesA(dir) != INVALID_FILE_ATTRIBUTES) {
        hos_log("archipelago: the room's file was made before: %s", dir);
        ap_tell(NULL, "This room's multiworld save was made before: it is played as it is.");
        InterlockedExchange(&file_state, HOS_AP_SLOT_READY);
        return;
    }
    char *copy = strdup(patch_json);
    if (!copy) return;
    AcquireSRWLockExclusive(&key_lock);
    free(patch_now), patch_now = copy;
    ReleaseSRWLockExclusive(&key_lock);
    InterlockedExchange(&file_state, HOS_AP_SLOT_MAKING);
    ap_tell("Generating multiworld save...", "Generating multiworld save: this room's file is made with OOTRR (a few seconds)...");
    HANDLE t = CreateThread(NULL, 0, make_file, NULL, 0, NULL);
    if (!t) InterlockedExchange(&file_state, HOS_AP_SLOT_FAILED);
    else CloseHandle(t);
}

/* host/ap_client.c, when the connection ends: nothing more to offer */
void hos_ap_seed_forget(void) {
    const LONG st = InterlockedCompareExchange(&file_state, 0, 0);
    if (st != HOS_AP_SLOT_MAKING) InterlockedExchange(&file_state, HOS_AP_SLOT_NONE);
}

/* host/netplay.c HOS_NETPLAY_AP_FILE: the room's file, a HOS_AP_SLOT_* */
int hos_ap_seed_state(void) { return (int)InterlockedCompareExchange(&file_state, 0, 0); }

/* host/netplay.c HOS_NETPLAY_AP_PLAY: the room's file kept as the next start's (the menu restarts the game): 1, else 0 and why */
int hos_ap_seed_play(char *text, int cap) {
    char key[AP_KEY], folder[SAVE_FOLDER_NAME + 1];
    AcquireSRWLockShared(&key_lock);
    snprintf(key, sizeof key, "%s", key_now);
    ReleaseSRWLockShared(&key_lock);
    const char *why = NULL;
    if (InterlockedCompareExchange(&file_state, 0, 0) != HOS_AP_SLOT_READY) why = "The room's file is not made yet.";
    else if (snprintf(folder, sizeof folder, "user-%s", key) >= (int)sizeof folder || !hos_save_files_pick(SAVE_MODE_AP, folder))
        why = "The room's file could not be chosen.";
    if (text && cap > 0) snprintf(text, (size_t)cap, "%s", why ? why : "Restarting with the room's file...");
    if (why) return 0;
    hos_log("archipelago: the room's file (%s) is the next start's", folder);
    return 1;
}

/* host/save_files.c, Save Select's Delete: an Archipelago file deleted. When it is the connected room's, its file is forgotten
   (not offered to restart with: it is gone), and made again at that room's next connect */
void hos_ap_seed_deleted(const char *folder) {
    char want[AP_KEY + 8];
    AcquireSRWLockShared(&key_lock);
    snprintf(want, sizeof want, "user-%s", key_now);
    ReleaseSRWLockShared(&key_lock);
    if (!folder || strcmp(folder, want)) return;
    const LONG st = InterlockedCompareExchange(&file_state, 0, 0);
    if (st == HOS_AP_SLOT_READY) InterlockedExchange(&file_state, HOS_AP_SLOT_NONE);
    hos_log("archipelago: the connected room's file (%s) was deleted: it is made again at its next connect", folder);
}
