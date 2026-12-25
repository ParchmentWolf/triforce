/* ((Triforce) NetPlay: a randomizer lobby's seed (NP_SEED, netplay_proto.h; the rules in host/netplay_rando.h), asked for by
   Amber: every game in a randomizer lobby plays the lobby's seed, its first player's.

   - Ours: the seed of the file being played, when it is a Randomizer file (randomizer\user-<id>\seed.ootrr, host/rando_seed.c:
     OOTRR's file, where the items are; 14 KB with its default settings, where the seed's built game files are 88 MB, so only
     this file travels). A Vanilla file has none. Read when a randomizer lobby says its rules, and named by its BLAKE2b-256.
   - The lobby has none yet: ours is sent, a part each network tick (host/netplay.c), and is the lobby's once the server says
     so (NP_SEED_HAVE with its hash). The lobby's is ours: nothing to do.
   - The lobby's is another, or we have none: it is fetched a part at a time, checked against its hash and written beside the
     game (netplay_seed.ootrr), and the player is told (the line at the foot of the screen, the NetPlay tab's Status row).
     Get it there (pressed twice) plays it (host/rando_seed.c hos_rando_seed_take): the Randomizer file of that world when
     one was made before (the seed file's bytes name its folder), else that file made first, by the game's own OOTRR, as
     Generate makes one. The game then restarts on that file as Restart Game does, and joins the lobby again by itself
     (netplay.txt's connected=1), its seed the lobby's now.
   - Until our seed is the lobby's we sit out the lobby's save (host/netplay.c asks for it only when hos_np_rando_save_ok):
     a save of another seed, or of the plain game, would give the lobby items from other places.
   The network's thread calls the hos_np_rando_* of a join (joined, rules, frame, next, save_ok); the menu the status and the
   restart. Everything under one lock. */
#include "hos_paths.h"   /* (hos_game_path_a, and windows.h) */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../gpu/vk/vk_api.h"   /* (HOS_SHARE_NOTICE, HOS_NETPLAY_SEED_*) */
#include "netplay_rando.h"
#include "save_files.h"   /* (this run's file: its mode and folder) */
#include "monocypher.h"

void hos_log(const char *fmt, ...);
int64_t hos_now_ns(void);
void hos_save_share_say(int row, const char *text);   /* host/save_share.c: HOS_SHARE_NOTICE, the line at the foot of the screen */
int hos_rando_seed_take(const char *path, char *text, int cap);   /* host/rando_seed.c: a seed file given, played */
int hos_rando_seed_hash(const char *path, char *out, size_t cap);   /* host/rando_seed.c: a seed file's five icons (OOTRR's) */
int hos_rando_seed_had(const char *path);                        /* host/rando_seed.c: a Randomizer file of that seed made before */

#ifdef _WIN32
#define NR_SEP '\\'
#else
#define NR_SEP '/'
#endif

static SRWLOCK nr_lock = SRWLOCK_INIT;
static struct {
    int rando, heard, decision;                 /* (this join's: a randomizer lobby; its HAVE heard; nr_decide's answer) */
    uint32_t lobby_size;
    uint8_t lobby_hash[32];
    char lobby_name[NP_NAME + 1];
    uint8_t *mine;                              /* (our seed's bytes, read at the rules) */
    uint32_t mine_n, sent;
    uint8_t my_hash[32];
    char my_name[NP_NAME + 1];
    uint8_t *fetch;                             /* (the lobby's, as it comes: got bytes of lobby_size) */
    uint32_t got;
    int64_t asked_at;                           /* (when the last GET went; 0 none out) */
    int offered;                                /* (the lobby's fetched whole and written beside the game) */
    char lobby_ids[200];                        /* (its five icons, OOTRR's seed hash: the game's icon ids, comma-separated; "" not yet) */
    uint32_t ids_for;                           /* (which fetch they were asked for: nr.fetches when asked) */
    uint32_t fetches;                           /* (counts the lobby's seeds written beside the game) */
    int had;                                    /* (a Randomizer file of the lobby's seed made before: Get it changes to it) */
} nr;

/* the game folder, without a separator at its end */
static int game_dir(char *out, size_t cap) {
    char root[MAX_PATH];
    if (!hos_game_path_a(root, sizeof root)) return 0;
    char *b = strrchr(root, '\\'), *f = strrchr(root, '/'), *s = b > f ? b : f;
    if (!s) return 0;
    *s = 0;
    return snprintf(out, cap, "%s", root) < (int)cap;
}
static FILE *open_native(const char *path, const char *mode) {   /* (host/mods.c host_fopen's: Windows' separators made Linux's) */
#ifdef _WIN32
    return fopen(path, mode);
#else
    char p[MAX_PATH * 2];
    size_t i = 0;
    for (; path[i] && i + 1 < sizeof p; i++) p[i] = path[i] == '\\' ? '/' : path[i];
    p[i] = 0;
    return fopen(p, mode);
#endif
}
static uint8_t *read_file(const char *path, uint32_t most, uint32_t *n) {
    FILE *f = open_native(path, "rb");
    if (!f) return NULL;
    uint8_t *b = (uint8_t *)malloc((size_t)most + 1);
    const size_t got = b ? fread(b, 1, (size_t)most + 1, f) : 0;
    fclose(f);
    if (!b || !got || got > most) {   /* (empty, or larger than a lobby takes) */
        free(b);
        return NULL;
    }
    *n = (uint32_t)got;
    return b;
}
static void seed_path(char *out, size_t cap, const char *dir) { snprintf(out, cap, "%s%cnetplay_seed.ootrr", dir, NR_SEP); }

/* the lobby's seed's five icons, on a thread of its own (OOTRR is run): kept when they are still that seed's */
static DWORD WINAPI ids_thread(void *arg) {
    const uint32_t which = (uint32_t)(uintptr_t)arg;
    char dir[MAX_PATH], path[MAX_PATH + 32], ids[200] = "";
    if (game_dir(dir, sizeof dir)) seed_path(path, sizeof path, dir), hos_rando_seed_hash(path, ids, sizeof ids);
    AcquireSRWLockExclusive(&nr_lock);
    if (which == nr.fetches) snprintf(nr.lobby_ids, sizeof nr.lobby_ids, "%s", ids), nr.ids_for = which;
    ReleaseSRWLockExclusive(&nr_lock);
    hos_log("netplay: seed: the lobby's seed's hash: %s", ids[0] ? ids : "not named (OOTRR not run)");
    return 0;
}

/* our seed: the file being played's, when it is a Randomizer file (its folder's seed.ootrr) */
static void read_mine(void) {
    free(nr.mine), nr.mine = NULL, nr.mine_n = 0, nr.my_name[0] = 0;
    int first = 0;
    const char *dir = hos_save_files_mode() == SAVE_MODE_RANDO ? hos_save_files_dir(&first) : NULL;
    if (!dir) {
        hos_log("netplay: seed: none of ours: the file played is not a Randomizer file");
        return;
    }
    char path[MAX_PATH * 2];
    snprintf(path, sizeof path, "%s%cseed.ootrr", dir, NR_SEP);
    uint32_t n = 0;
    uint8_t *b = read_file(path, NP_SEED_MOST, &n);
    if (!b || !nr_looks_like_seed((const char *)b, n)) {
        free(b);
        hos_log("netplay: seed: none of ours: %s is not OOTRR's seed", path);
        return;
    }
    nr.mine = b, nr.mine_n = n;
    crypto_blake2b(nr.my_hash, 32, nr.mine, nr.mine_n);
    nr_seed_name((const char *)nr.mine, nr.mine_n, nr.my_name, sizeof nr.my_name);
    hos_log("netplay: seed: ours is '%s' (%s, %u bytes)", nr.my_name, path, nr.mine_n);
}

/* ---- the network's thread ---- */
void hos_np_rando_joined(void) {
    AcquireSRWLockExclusive(&nr_lock);
    free(nr.fetch), nr.fetch = NULL;
    nr.rando = nr.heard = nr.decision = 0, nr.lobby_size = 0, nr.lobby_name[0] = 0, nr.sent = 0, nr.got = 0, nr.asked_at = 0;
    nr.offered = 0;
    ReleaseSRWLockExclusive(&nr_lock);
}

/* a lobby we make: 1 a randomizer lobby (the file played is a Randomizer file: its seed the lobby's), 0 the plain game's */
int hos_np_rando_make(void) { return hos_save_files_mode() == SAVE_MODE_RANDO; }

/* the lobby's rules heard: 1 when this game cannot play there (a Randomizer file in a lobby of the plain game: it leaves, and is
   told to choose a Vanilla file) */
int hos_np_rando_rules(int rando) {
    AcquireSRWLockExclusive(&nr_lock);
    nr.rando = rando;
    if (rando) read_mine();
    ReleaseSRWLockExclusive(&nr_lock);
    if (rando || hos_save_files_mode() != SAVE_MODE_RANDO) return 0;
    hos_log("netplay: seed: a Randomizer file in a lobby of the plain game: we leave it");
    return 1;   /* (host/netplay.c says why, its banner and the status) */
}

/* NP_SEED from the server */
void hos_np_rando_frame(const uint8_t *p, size_t n) {
    NpSeedHead h;
    if (n < sizeof h) return;
    memcpy(&h, p, sizeof h);
    char notice[72] = "";
    AcquireSRWLockExclusive(&nr_lock);
    if (h.op == NP_SEED_HAVE && nr.rando && h.size <= NP_SEED_MOST) {
        const int was = nr.heard ? nr.decision : -1, same_seed = nr.heard && h.size == nr.lobby_size && !memcmp(h.hash, nr.lobby_hash, 32);
        nr.heard = 1, nr.lobby_size = h.size, memcpy(nr.lobby_hash, h.hash, 32);
        memcpy(nr.lobby_name, h.name, NP_NAME), nr.lobby_name[NP_NAME] = 0;
        for (char *c = nr.lobby_name; *c; c++) if ((unsigned char)*c < 0x20 || (unsigned char)*c > 0x7e) *c = '?';
        nr.decision = nr_decide(1, h.size, h.hash, nr.mine != NULL, nr.my_hash);
        if (nr.decision == NR_FETCH && !(same_seed && (nr.fetch || nr.offered))) {   /* (another seed than the one fetched: again) */
            free(nr.fetch), nr.fetch = (uint8_t *)malloc(h.size), nr.got = 0, nr.asked_at = 0, nr.offered = 0;
            if (!nr.fetch) nr.decision = NR_NONE;
        }
        if (nr.decision == NR_SEND && was != NR_SEND) nr.sent = 0;
        if (nr.decision != was)
            hos_log("netplay: seed: the lobby's is %s%s%s: %s", h.size ? "'" : "none yet", h.size ? nr.lobby_name : "", h.size ? "'" : "",
                    nr.decision == NR_SAME ? "ours, so we play on" : nr.decision == NR_SEND ? "ours is sent"
                    : nr.decision == NR_FETCH ? (nr.mine ? "not ours: fetched, and offered" : "we have none: fetched, and offered")
                    : "neither has one: the plain game");
    } else if (h.op == NP_SEED_PART && nr.fetch && !nr.offered &&
               nr_part_take(&h, p + sizeof h, n - sizeof h, nr.lobby_size, nr.lobby_hash, nr.fetch, &nr.got)) {
        nr.asked_at = 0;
        if (nr.got == nr.lobby_size) {
            uint8_t check[32];
            crypto_blake2b(check, 32, nr.fetch, nr.got);
            char dir[MAX_PATH], path[MAX_PATH + 32];
            FILE *f = NULL;
            if (memcmp(check, nr.lobby_hash, 32)) hos_log("netplay: seed: the lobby's came in changed (its hash): fetched again"), nr.got = 0;
            else if (!game_dir(dir, sizeof dir) || (seed_path(path, sizeof path, dir), !(f = open_native(path, "wb"))))
                hos_log("netplay: seed: the lobby's could not be written beside the game"), nr.decision = NR_NONE;
            else {
                const int whole = fwrite(nr.fetch, 1, nr.got, f) == nr.got;
                if (fclose(f) || !whole) hos_log("netplay: seed: the lobby's could not be written beside the game"), nr.decision = NR_NONE;
                else {
                    nr.offered = 1, nr.fetches++, nr.lobby_ids[0] = 0, nr.had = hos_rando_seed_had(path);
                    HANDLE t = CreateThread(NULL, 0, ids_thread, (void *)(uintptr_t)nr.fetches, 0, NULL);
                    if (t) CloseHandle(t);
                    else nr.ids_for = nr.fetches;   /* (none to wait for) */
                    hos_log("netplay: seed: the lobby's, '%s' (%u bytes), is in %s: the NetPlay tab offers it", nr.lobby_name, nr.got, path);
                    snprintf(notice, sizeof notice, "Lobby seed %.24s: get it on the NetPlay tab", nr.lobby_name);
                }
            }
        }
    }
    ReleaseSRWLockExclusive(&nr_lock);
    if (notice[0]) hos_save_share_say(HOS_SHARE_NOTICE, notice);
}

/* at the network tick: the NP_SEED to send now (a part of ours, or an ask for the lobby's next part) into out; 0 none */
size_t hos_np_rando_next(uint8_t *out, size_t cap) {
    size_t n = 0;
    AcquireSRWLockExclusive(&nr_lock);
    if (nr.heard && nr.decision == NR_SEND && nr.mine) n = nr_part_put(nr.mine, nr.mine_n, nr.my_hash, nr.my_name, &nr.sent, out, cap);
    else if (nr.heard && nr.decision == NR_FETCH && nr.fetch && !nr.offered && nr.got < nr.lobby_size && cap >= sizeof(NpSeedHead)) {
        const int64_t now = hos_now_ns();
        if (!nr.asked_at || now - nr.asked_at > 3000000000LL) n = nr_part_get(nr.lobby_size, nr.lobby_hash, nr.got, out), nr.asked_at = now;
    }
    ReleaseSRWLockExclusive(&nr_lock);
    return n;
}

int hos_np_rando_save_ok(int rules_heard) {
    AcquireSRWLockShared(&nr_lock);
    const int ok = nr_save_ok(rules_heard, nr.rando, nr.heard, nr.decision);
    ReleaseSRWLockShared(&nr_lock);
    return ok;
}

/* ---- the menu ---- */
/* the status's (host/netplay.c lobby_line): the lobby's seed's name, 0 none heard yet */
int hos_np_rando_lobby_seed(char *out, size_t cap) {
    AcquireSRWLockShared(&nr_lock);
    const int has = nr.rando && nr.heard && nr.lobby_name[0];
    if (has && cap) snprintf(out, cap, "%s", nr.lobby_name);
    ReleaseSRWLockShared(&nr_lock);
    return has;
}
/* the question's (the menu): 1 when a Randomizer file of the lobby's seed was made before (it is changed to, not made) */
int hos_np_rando_lobby_had(void) {
    AcquireSRWLockShared(&nr_lock);
    const int had = nr.offered && nr.had;
    ReleaseSRWLockShared(&nr_lock);
    return had;
}
/* the question's (the menu): the lobby's seed's five icons into out; 1 named, 0 not yet, -1 never (OOTRR could not name them) */
int hos_np_rando_lobby_ids(char *out, size_t cap) {
    AcquireSRWLockShared(&nr_lock);
    const int done = nr.offered && nr.ids_for == nr.fetches;
    const int r = !done ? 0 : nr.lobby_ids[0] ? 1 : -1;
    if (cap) snprintf(out, cap, "%s", r == 1 ? nr.lobby_ids : "");
    ReleaseSRWLockShared(&nr_lock);
    return r;
}
/* the Lobby's seed row: its state (HOS_NETPLAY_SEED_*) and its line into text */
int hos_np_rando_status(int in_lobby, char *text, int cap) {
    char t[192];
    int st = HOS_NETPLAY_SEED_NONE;
    AcquireSRWLockShared(&nr_lock);
    if (!in_lobby || !nr.rando) snprintf(t, sizeof t, "Only a randomizer lobby has a seed.");
    else if (!nr.heard) snprintf(t, sizeof t, "Asking the lobby for its seed..."), st = HOS_NETPLAY_SEED_BUSY;
    else if (nr.decision == NR_SAME) snprintf(t, sizeof t, "The lobby plays seed %s: yours too.", nr.lobby_name), st = HOS_NETPLAY_SEED_SAME;
    else if (nr.decision == NR_SEND)
        snprintf(t, sizeof t, "The lobby has no seed yet: sending yours, %s (%u%%)...", nr.my_name, nr.mine_n ? nr.sent * 100 / nr.mine_n : 0),
            st = HOS_NETPLAY_SEED_BUSY;
    else if (nr.decision == NR_FETCH && nr.offered)
        snprintf(t, sizeof t, "The lobby plays seed %s%s%s. Get it: the game restarts on its Randomizer file, made first if it is new.", nr.lobby_name,
                 nr.mine ? ", not yours, " : "", nr.mine ? nr.my_name : ""),
            st = HOS_NETPLAY_SEED_OFFER;
    else if (nr.decision == NR_FETCH)
        snprintf(t, sizeof t, "The lobby plays seed %s: fetching it (%u%%)...", nr.lobby_name, nr.lobby_size ? nr.got * 100 / nr.lobby_size : 0),
            st = HOS_NETPLAY_SEED_BUSY;
    else snprintf(t, sizeof t, "The lobby has no seed, nor have you: the plain game.");
    ReleaseSRWLockShared(&nr_lock);
    if (text && cap > 0) snprintf(text, (size_t)cap, "%s", t);
    return st;
}

/* Get it: the lobby's seed played (host/rando_seed.c hos_rando_seed_take): 1 its file was made before (the menu restarts the
   game now), 2 it is being made (the menu restarts once it is), 0 and why in text */
int hos_np_rando_restart(char *text, int cap) {
    char dir[MAX_PATH], seed[MAX_PATH + 32];
    AcquireSRWLockShared(&nr_lock);
    const int offered = nr.offered;
    ReleaseSRWLockShared(&nr_lock);
    const char *why = NULL;
    if (!offered) why = "The lobby's seed is not here yet.";
    else if (!game_dir(dir, sizeof dir)) why = "The game's folder was not found.";
    if (why) {
        if (text && cap > 0) snprintf(text, (size_t)cap, "%s", why);
        hos_log("netplay: seed: the lobby's not played: %s", why);
        return 0;
    }
    seed_path(seed, sizeof seed, dir);
    char said[192] = "";
    const int r = hos_rando_seed_take(seed, said, (int)sizeof said);
    hos_log("netplay: seed: the lobby's: %s", said);
    if (text && cap > 0) snprintf(text, (size_t)cap, "%s", said);
    return r;
}
