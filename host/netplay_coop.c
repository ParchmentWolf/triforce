/* ((Triforce) NetPlay: a randomizer lobby's co-op) Every player plays the lobby's seed, and what anyone finds there everyone
   gets, as Amber asked: each check is told to the lobby, and another player's is handed over in our game with the seed's own
   item get, as an Archipelago slot's items are (host/ap_game.c). The saves are merged, nothing taken back
   (host/netplay_save.c), so players can split up or play at different times; one who joins late gets every check the lobby
   has made.

   The seed is built with --coop (host/rando_seed.c, ootrr_patches/03-netplay-coop.patch): its mod has a record of the mailbox
   for every shuffled location (OOTRR's crate::ap: OOTRR.AP.Recv/Got/Open.<rec>, Pending, Busy), the marks of the checks no
   flag of the game shows (OOTRR.Check.*), and the seed flag a new game sets (OOTRR.Seed.<key>); seed\coop.json lists each
   location: its record, its item and the item's icon, and the flags and keys that show it was checked. A file whose seed was
   made before has none: its seed's files are made again for it (host/rando_seed.c hos_rando_coop_remake), in place at the
   next start.

   Ours: a location whose flags or keys are up in two reads in a row (a read while a save loads may hold parts of two) and
   whose record is not had: found here, its Got set (the game gave its item), and told. The lobby's: a save item NP_SV_FLAG,
   the name hash of OOTRR.Coop.<key>.<rec> (the server keeps it as it keeps any flag: no change there), heard on the
   network's thread with who sent it; one whose record is not had is handed over (Recv, as host/ap_game.c asks: OOTRR's
   client's waits and tries), then its flags and keys are set, so the place shows it was checked here too. Those flags and
   keys are ours alone: host/netplay_save.c shares none of them (else another's check would show here first and look like
   ours). A save loaded that is not linked yet (no seed flag: one started before co-op) is linked as it stands, every location
   it shows counted as had.

   Silver rupees have no record (no item get hands one over from outside its chest): a room's count is how many of its
   chests anyone has checked, set as the seed counts them (four flags in order, the fifth sets the room's solved flags), so
   the rupees two players find add up. Small keys are handed over as any item, and our keys are made the keys we were given
   less the keys the lobby used: each small key door's opened flag (IsChainLockDoorOpen.<door>, host/netplay_key_doors.h) is a
   world flag, merged, so the doors open here are the lobby's (one two players opened counted once, as it stands in the game).
   A key used here that opens none of those doors (its SmallKeyNum down, its SmallKeyTotalNum not, no listed door opening in
   the moments after) is added to the lobby's count of such uses (NP_SV_ADD of OOTRR.Coop.<key>.Unlisted.<dungeon>: the server
   sums any such count and tells everyone). Uses not told yet (made away from the lobby) are kept in the file's folder
   (coop_keys.txt) until they are. */
#include "hos.h"
#include "hos_paths.h"
#include "netplay_proto.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "cJSON.h"
#include "save_files.h"
#include "netplay_key_doors.h"

int hos_oot_flag_named(Ctx *c, const char *name);
int hos_oot_flag_named_set(Ctx *c, const char *name, int on);
int hos_oot_gamedata_bool64(uint64_t id, int *at);
int hos_oot_gamedata_bool64_set(Ctx *c, uint64_t id);
int hos_oot_int_named(Ctx *c, const char *name, int *v);
int hos_oot_int_named_set(Ctx *c, const char *name, int v);
uint32_t hos_oot_name_hash(const char *name);
int64_t hos_now_ns(void);
int hos_netplay_save_live(void);
int hos_netplay_save_rando(void);
int hos_netplay_save_out(int session, const uint8_t *items, size_t n);
void hos_netplay_found_note(const char *icon, const char *who, const char *name);
void hos_netplay_found_line(const char *text);
int hos_rando_coop_remake(const char *dir);
int hos_rando_coop_state(void);

enum { REC = 13, POLL_NS = 500000000, NUDGE_NS = 2000000000, TRIES = 5 };
#define RETRY_NS 8000000000LL
#define ASIDE_NS 60000000000LL
#define CUT_OFF_NS 120000000000LL
#define EARLY 4096   /* (the lobby's checks heard before the table is read) */
#define SILENT_OPT 4123   /* (HOS_OPT_NP_SILENT_RECEIVES, gpu/vk/vk_api.h: Silent Receives, 0 None to 3 All Items) */

typedef struct {
    char *item, *icon;
    char rec[REC];           /* ("" none: a silver rupee) */
    int silver;              /* (its room, -1 none) */
    int quiet;
    int cls;                 /* (its Silent Receives class: 1 ammo, 2 the lesser items, 3 the rest, 0 none) */
    char **flags;
    int nf;
    uint64_t *keys;
    int *key_at;
    int nk;
    uint32_t net;            /* (its save item: OOTRR.Coop.<key>.<rec>'s hash) */
    int got;                 /* (its Got as last read: 1, 0, -1 the mod has no record) */
    int seen, told;          /* (up in the last read; told in this session) */
    int heard;               /* (the lobby has it: its order heard, 0 not) */
    char who[NP_NAME + 1];   /* (who found it, "" the lobby's own) */
    int64_t sent_at, aside_until;
    int tries;
} Loc;

static SRWLOCK g_lock = SRWLOCK_INIT;
static int tried, ok, link_said, heard_n, told_session;
static char seed_key[40], seed_flag[64], file_dir[MAX_PATH];
static Loc *locs;
static int nlocs;
static uint32_t *by_net;   /* (each location's net hash, sorted, its index in the low bits' partner: by_net_at) */
static int *by_net_at;
static uint32_t *own_bools;
static int n_own_bools;
static uint64_t *own_keys;
static int n_own_keys;
static uint32_t early[EARLY];
static char early_who[EARLY][NP_NAME + 1];
static int n_early;
static int64_t busy_since, last_poll;
#define ROOMS 8
static char *room_flags[ROOMS][6];   /* (each silver rupee room's: four counted, then its solved ones; NULL the end) */
static int n_rooms;
/* (each dungeon with small keys: our keys, its doors open, and the lobby's count of uses no listed door shows) */
#define DUNGEONS (int)(sizeof key_doors / sizeof *key_doors)
#define dungeons(d) key_doors[d].dungeon
#define PENDING_NS 3000000000LL   /* (a use waits this long for its door's flag) */
static struct {
    uint32_t used_net;     /* (OOTRR.Coop.<key>.Unlisted.<dungeon>'s hash) */
    int used, used_known;  /* (the lobby's count of unlisted uses, as the server last said) */
    int unsent, inflight;  /* (ours not told yet; told and not summed back yet) */
    int pending;           /* (ours not matched to a door yet) */
    int64_t pending_at;
    int base, num, total, wrote, open;   /* (our keys as last read, base 0 not yet; wrote: set to, -1 none; doors open) */
} dkey[DUNGEONS];
/* (the game's changes are queued for its frame's applier, and a full queue ends the game: so many set a tick, the rest later) */
#define BUDGET 24
static int budget;

static char *dup_s(const char *s) {
    char *d = (char *)malloc(strlen(s) + 1);
    if (d) strcpy(d, s);
    return d;
}
static int cmp_u32(const void *a, const void *b) { return *(const uint32_t *)a < *(const uint32_t *)b ? -1 : *(const uint32_t *)a > *(const uint32_t *)b; }
static int cmp_u64(const void *a, const void *b) { return *(const uint64_t *)a < *(const uint64_t *)b ? -1 : *(const uint64_t *)a > *(const uint64_t *)b; }

/* the location of a save item's hash, -1 none */
static int loc_of(uint32_t h) {
    int lo = 0, hi = nlocs - 1;
    while (lo <= hi) {
        const int m = (lo + hi) / 2;
        if (by_net[m] == h) return by_net_at[m];
        if (by_net[m] < h) lo = m + 1;
        else hi = m - 1;
    }
    return -1;
}

static void hear(int i, const char *who) {
    if (i < 0 || locs[i].heard) return;
    locs[i].heard = ++heard_n;
    snprintf(locs[i].who, sizeof locs[i].who, "%s", who ? who : "");
}

/* the keys used away from the lobby, not told yet: coop_keys.txt in the file's folder, a dungeon a line */
static void keys_path(char *out, size_t cap) {
    snprintf(out, cap, "%s/coop_keys.txt", file_dir);
#ifndef _WIN32
    for (char *p = out; *p; p++) if (*p == '\\') *p = '/';
#else
    for (char *p = out; *p; p++) if (*p == '/') *p = '\\';
#endif
}
static void keys_load(void) {
    char p[MAX_PATH + 32], line[96];
    keys_path(p, sizeof p);
    FILE *f = fopen(p, "rb");
    if (!f) return;
    while (fgets(line, sizeof line, f)) {
        char name[64];
        int n;
        if (sscanf(line, "%63s %d", name, &n) != 2) continue;
        for (int d = 0; d < DUNGEONS; d++) if (!strcmp(name, dungeons(d))) dkey[d].unsent = n > 0 ? n : 0;
    }
    fclose(f);
}
static void keys_save(void) {
    char p[MAX_PATH + 32];
    keys_path(p, sizeof p);
    FILE *f = fopen(p, "wb");
    if (!f) return;
    for (int d = 0; d < DUNGEONS; d++) if (dkey[d].unsent) fprintf(f, "%s %d\n", dungeons(d), dkey[d].unsent);
    fclose(f);
}

/* the running file's seed\coop.json, read once the game data is (a Randomizer file's only) */
static int stale;   /* (the seed's co-op files made before Silent Receives: no quiet gives in them) */
static void load(void) {
    tried = 1;
    int first = 0;
    const char *dir = hos_save_files_dir(&first);
    if (!dir || hos_save_files_mode() != SAVE_MODE_RANDO) return;
    snprintf(file_dir, sizeof file_dir, "%s", dir);
    char path[MAX_PATH + 32];
    snprintf(path, sizeof path, "%s/seed/coop.json", dir);
#ifndef _WIN32
    for (char *p = path; *p; p++) if (*p == '\\') *p = '/';
#else
    for (char *p = path; *p; p++) if (*p == '/') *p = '\\';
#endif
    FILE *f = fopen(path, "rb");
    if (!f) {
        hos_log("netplay co-op: this file's seed was made before co-op (no %s)", path);
        return;
    }
    fseek(f, 0, SEEK_END);
    const long size = ftell(f);
    fseek(f, 0, SEEK_SET);
    char *text = size > 0 && size < (64L << 20) ? (char *)malloc((size_t)size + 1) : NULL;
    const size_t got = text ? fread(text, 1, (size_t)size, f) : 0;
    fclose(f);
    if (!text) return;
    text[got] = 0;
    cJSON *j = cJSON_Parse(text);
    free(text);
    const cJSON *key = cJSON_GetObjectItemCaseSensitive(j, "seed_key"), *list = cJSON_GetObjectItemCaseSensitive(j, "locations"), *e;
    if (!cJSON_IsString(key) || !cJSON_IsArray(list)) {
        hos_log("netplay co-op: %s could not be read", path);
        cJSON_Delete(j);
        return;
    }
    stale = !cJSON_IsArray(cJSON_GetObjectItemCaseSensitive(j, "silent_flags"));   /* (made before Silent Receives) */
    snprintf(seed_key, sizeof seed_key, "%s", key->valuestring);
    snprintf(seed_flag, sizeof seed_flag, "OOTRR.Seed.%s", seed_key);
    const int many = cJSON_GetArraySize(list);
    locs = (Loc *)calloc((size_t)many + 1, sizeof *locs);
    by_net = (uint32_t *)calloc((size_t)many + 1, sizeof *by_net), by_net_at = (int *)calloc((size_t)many + 1, sizeof *by_net_at);
    int fl = 0, ky = 0;
    cJSON_ArrayForEach(e, list) fl += cJSON_GetArraySize(cJSON_GetObjectItemCaseSensitive(e, "flags")), ky += cJSON_GetArraySize(cJSON_GetObjectItemCaseSensitive(e, "keys"));
    own_bools = (uint32_t *)calloc((size_t)fl + 1, sizeof *own_bools), own_keys = (uint64_t *)calloc((size_t)ky + 1, sizeof *own_keys);
    if (!locs || !by_net || !by_net_at || !own_bools || !own_keys) {
        cJSON_Delete(j);
        return;
    }
    cJSON_ArrayForEach(e, list) {
        const cJSON *item = cJSON_GetObjectItemCaseSensitive(e, "item"), *icon = cJSON_GetObjectItemCaseSensitive(e, "icon"),
                    *rec = cJSON_GetObjectItemCaseSensitive(e, "rec"), *quiet = cJSON_GetObjectItemCaseSensitive(e, "quiet"),
                    *fs = cJSON_GetObjectItemCaseSensitive(e, "flags"), *ks = cJSON_GetObjectItemCaseSensitive(e, "keys"), *x;
        const cJSON *sv = cJSON_GetObjectItemCaseSensitive(e, "silver");
        const int silver = cJSON_IsNumber(sv) ? sv->valueint : -1;
        if (!cJSON_IsString(item) || !cJSON_IsString(rec) || (strlen(rec->valuestring) != REC - 1 && silver < 0)) continue;
        Loc *L = &locs[nlocs];
        L->silver = silver;
        L->item = dup_s(item->valuestring), L->icon = dup_s(cJSON_IsString(icon) ? icon->valuestring : "");
        snprintf(L->rec, sizeof L->rec, "%s", rec->valuestring);
        L->quiet = cJSON_IsTrue(quiet);
        {
            const cJSON *cl = cJSON_GetObjectItemCaseSensitive(e, "class");
            L->cls = cJSON_IsNumber(cl) ? cl->valueint : 0;
        }
        L->flags = (char **)calloc((size_t)cJSON_GetArraySize(fs) + 1, sizeof(char *));
        L->keys = (uint64_t *)calloc((size_t)cJSON_GetArraySize(ks) + 1, sizeof(uint64_t));
        L->key_at = (int *)calloc((size_t)cJSON_GetArraySize(ks) + 1, sizeof(int));
        if (!L->item || !L->icon || !L->flags || !L->keys || !L->key_at) continue;
        cJSON_ArrayForEach(x, fs) if (cJSON_IsString(x)) L->flags[L->nf++] = dup_s(x->valuestring), own_bools[n_own_bools++] = hos_oot_name_hash(x->valuestring);
        cJSON_ArrayForEach(x, ks) if (cJSON_IsString(x)) L->key_at[L->nk] = -1, own_keys[n_own_keys++] = L->keys[L->nk++] = strtoull(x->valuestring, NULL, 10);
        char n[96];
        const cJSON *nm = cJSON_GetObjectItemCaseSensitive(e, "name");   /* (a silver rupee, with no record: by its location) */
        snprintf(n, sizeof n, "OOTRR.Coop.%s.%s", seed_key, L->rec[0] ? L->rec : cJSON_IsString(nm) ? nm->valuestring : "");
        L->net = hos_oot_name_hash(n);
        nlocs++;
    }
    {
        const cJSON *rooms = cJSON_GetObjectItemCaseSensitive(j, "silver_rooms"), *r, *x;
        cJSON_ArrayForEach(r, rooms) {
            if (n_rooms == ROOMS) break;
            int k = 0;
            const char *parts[] = {"spare", "solved"};
            for (int p = 0; p < 2; p++)
                cJSON_ArrayForEach(x, cJSON_GetObjectItemCaseSensitive(r, parts[p])) if (cJSON_IsString(x) && k < 5) room_flags[n_rooms][k++] = dup_s(x->valuestring);
            n_rooms++;
        }
    }
    cJSON_Delete(j);
    for (int d = 0; d < DUNGEONS; d++) {
        char n[96];
        snprintf(n, sizeof n, "OOTRR.Coop.%s.Unlisted.%s", seed_key, dungeons(d));
        dkey[d].used_net = hos_oot_name_hash(n), dkey[d].wrote = -1;
    }
    keys_load();
    /* (by their save items' hashes, for the network's thread) */
    uint64_t *pairs = (uint64_t *)calloc((size_t)nlocs + 1, sizeof *pairs);
    if (!pairs) return;
    for (int i = 0; i < nlocs; i++) pairs[i] = (uint64_t)locs[i].net << 32 | (uint32_t)i;
    qsort(pairs, (size_t)nlocs, sizeof *pairs, cmp_u64);
    for (int i = 0; i < nlocs; i++) by_net[i] = (uint32_t)(pairs[i] >> 32), by_net_at[i] = (int)(uint32_t)pairs[i];
    free(pairs);
    qsort(own_bools, (size_t)n_own_bools, sizeof *own_bools, cmp_u32);
    qsort(own_keys, (size_t)n_own_keys, sizeof *own_keys, cmp_u64);
    AcquireSRWLockExclusive(&g_lock);
    ok = 1;
    for (int k = 0; k < n_early; k++) hear(loc_of(early[k]), early_who[k]);
    n_early = 0;
    ReleaseSRWLockExclusive(&g_lock);
    hos_log("netplay co-op: the seed's %d locations read (%d flags, %d keys show them checked)", nlocs, n_own_bools, n_own_keys);
}

/* ---- the network's thread ---- */

/* host/netplay.c: an NP_SAVE frame's items, who sent them ("" the lobby's own, as it is when we join) */
void hos_netplay_coop_heard(const char *who, const uint8_t *p, size_t n) {
    AcquireSRWLockExclusive(&g_lock);
    for (size_t at = 0; at < n && np_sv_size(p[at]) && at + np_sv_size(p[at]) <= n; at += np_sv_size(p[at])) {
        uint32_t h;
        memcpy(&h, p + at + 1, 4);
        if (p[at] == NP_SV_COUNT && ok) {   /* (a dungeon's keys used, the lobby's sum) */
            int32_t v;
            memcpy(&v, p + at + 5, 4);
            for (int d = 0; d < DUNGEONS; d++)
                if (dkey[d].used_net == h) dkey[d].used = v, dkey[d].used_known = 1, dkey[d].inflight = 0;
            continue;
        }
        if (p[at] != NP_SV_FLAG) continue;
        if (ok) hear(loc_of(h), who);
        else if (n_early < EARLY) early[n_early] = h, snprintf(early_who[n_early], sizeof early_who[0], "%s", who ? who : ""), n_early++;
    }
    ReleaseSRWLockExclusive(&g_lock);
}

/* ---- the game's thread ---- */

/* host/netplay_save.c: whether a shared flag (key 0: a Bool's hash) or key (key 1) shows a location checked: ours, not shared
   there. key -1: whether the table is read yet */
int hos_netplay_coop_owns(int key, uint64_t v) {
    if (key < 0) return ok;
    if (!ok) return 0;
    if (!key) {
        const uint32_t h = (uint32_t)v;
        return bsearch(&h, own_bools, (size_t)n_own_bools, sizeof *own_bools, cmp_u32) != NULL;
    }
    return bsearch(&v, own_keys, (size_t)n_own_keys, sizeof *own_keys, cmp_u64) != NULL;
}

static int rec_flag(Ctx *c, const char *kind, const Loc *L) {
    char n[64];
    snprintf(n, sizeof n, "OOTRR.AP.%s.%s", kind, L->rec);
    return hos_oot_flag_named(c, n);
}
static int rec_set(Ctx *c, const char *kind, const Loc *L, int on) {
    if (budget <= 0) return 0;
    budget--;
    char n[64];
    snprintf(n, sizeof n, "OOTRR.AP.%s.%s", kind, L->rec);
    return hos_oot_flag_named_set(c, n, on);
}

static int shows(Ctx *c, Loc *L) {
    for (int k = 0; k < L->nf; k++)
        if (hos_oot_flag_named(c, L->flags[k]) == 1) return 1;
    for (int k = 0; k < L->nk; k++)
        if (hos_oot_gamedata_bool64(L->keys[k], &L->key_at[k]) == 1) return 1;
    return 0;
}

/* while an item get plays (Busy): 1. Busy left two minutes: the get was cut off, its item offered again */
static int in_give(Ctx *c, int64_t now) {
    if (hos_oot_flag_named(c, "OOTRR.AP.Busy") != 1) {
        busy_since = 0;
        return 0;
    }
    if (!busy_since) busy_since = now;
    if (now - busy_since < CUT_OFF_NS) return 1;
    busy_since = 0;
    for (int i = 0; i < nlocs; i++)
        if (rec_flag(c, "Open", &locs[i]) == 1 && (!rec_set(c, "Got", &locs[i], 0) || !rec_set(c, "Open", &locs[i], 0))) return 1;
    hos_oot_flag_named_set(c, "OOTRR.AP.Busy", 0);
    hos_log("netplay co-op: an item get was cut off: its item offered again");
    return 1;
}

/* the next one to hand over, its index, -1 none now (the lobby's order; one asked and not taken asked again after a while,
   each tried a few times and then set aside a minute) */
static int next_item(Ctx *c, int64_t now) {
    if (hos_oot_flag_named(c, "OOTRR.AP.Pending") == 1) return -1;
    int best = -1;
    for (int i = 0; i < nlocs; i++) {
        Loc *L = &locs[i];
        if (!L->heard || L->got != 0 || !L->rec[0]) continue;
        if (rec_flag(c, "Recv", L) == 1) {
            if (L->sent_at && now - L->sent_at < NUDGE_NS) return -1;
            L->sent_at = now;
            return i;
        }
        if (L->aside_until > now || (best >= 0 && locs[best].heard < L->heard)) continue;
        best = i;
    }
    if (best < 0) return -1;
    Loc *L = &locs[best];
    if (L->sent_at && now - L->sent_at < RETRY_NS) return -1;
    if (L->tries >= TRIES) {
        L->aside_until = now + ASIDE_NS, L->sent_at = 0, L->tries = 0;
        return -1;
    }
    L->sent_at = now, L->tries++;
    return best;
}

/* Silent Receives: the classes given with no item get, each its save flag (OOTRR.Coop.Silent<n>) set to match. The level
   (0 to 3), -1 while a flag was just written (a write is read the next frame: nothing asked until it is) */
static int silent_level(Ctx *c) {
    int rx_option(int id, int otherwise);
    int level = rx_option(SILENT_OPT, 0), wrote = 0;
    if (level < 0 || level > 3) level = 0;
    for (int k = 1; k <= 3; k++) {
        char n[32];
        snprintf(n, sizeof n, "OOTRR.Coop.Silent%d", k);
        const int on = hos_oot_flag_named(c, n), want = level >= k;
        if (on < 0) return level >= 1 ? 0 : level;   /* (a seed made before Silent Receives: every item its item get) */
        if (on != want) {
            if (budget <= 0) return -1;
            budget--, wrote = 1, hos_oot_flag_named_set(c, n, want);
        }
    }
    return wrote ? -1 : level;
}

/* handed over with no item get now: rupees, and the classes Silent Receives names */
static int quiet_now(const Loc *L, int level) { return L->quiet || (L->cls > 0 && L->cls <= level); }

/* the place of one handed over shows it was checked here too (after its Got: a close before never loses its item) */
static void mark(Ctx *c, Loc *L) {
    for (int k = 0; k < L->nf; k++)
        if (hos_oot_flag_named(c, L->flags[k]) == 0) hos_oot_flag_named_set(c, L->flags[k], 1), budget--;
    for (int k = 0; k < L->nk; k++)
        if (hos_oot_gamedata_bool64(L->keys[k], &L->key_at[k]) == 0) hos_oot_gamedata_bool64_set(c, L->keys[k]), budget--;
}

/* our checks the lobby has not been told of in this session */
static void tell_checks(void) {
    const int s = hos_netplay_save_live();
    if (!s || !hos_netplay_save_rando()) return;
    if (s != told_session) {
        told_session = s;
        for (int i = 0; i < nlocs; i++) locs[i].told = 0;
    }
    uint8_t out[NP_SAVE_BATCH];
    size_t n = 0;
    int first = 0;
    for (int i = 0; i <= nlocs; i++) {
        if (i == nlocs || n + 5 > sizeof out) {
            if (n && !hos_netplay_save_out(s, out, n)) return;
            for (int k = first; k < i; k++) locs[k].told |= locs[k].got == 1;
            n = 0, first = i;
            if (i == nlocs) break;
        }
        if (locs[i].got != 1 || locs[i].told) continue;
        out[n] = NP_SV_FLAG, memcpy(out + n + 1, &locs[i].net, 4), n += 5;
    }
}

/* each silver rupee room counted from everyone's checks: its flags as the seed sets them (four in order, then the solved ones
   at the fifth), only ever raised */
static void silver_tick(Ctx *c) {
    for (int r = 0; r < n_rooms; r++) {
        int n = 0;
        for (int i = 0; i < nlocs; i++) n += locs[i].silver == r && locs[i].got == 1;
        for (int k = 0; k < 6 && room_flags[r][k] && budget > 0; k++) {
            if (k < 4 ? n <= k : n < 5) break;
            if (hos_oot_flag_named(c, room_flags[r][k]) == 0) hos_oot_flag_named_set(c, room_flags[r][k], 1), budget--;
        }
    }
}

/* a dungeon's small key doors open in our game (the lobby's, merged) */
static int doors_open(Ctx *c, int d) {
    int n = 0;
    for (int k = 0; k < key_doors[d].n; k++) {
        char nm[64];
        snprintf(nm, sizeof nm, "IsChainLockDoorOpen.%llu", (unsigned long long)key_doors[d].door[k]);
        n += hos_oot_flag_named(c, nm) == 1;
    }
    return n;
}

/* each dungeon's keys: ours used told to the lobby when no listed door shows them, and ours made the keys given less its
   doors open and the lobby's other uses (not while an item get plays, nor while ours wait for a door or to be told or summed
   back: the sum would give a key just used back) */
static void keys_tick(Ctx *c, int giving, int64_t now) {
    const int s = hos_netplay_save_live(), lobby = s && hos_netplay_save_rando();
    int changed = 0;
    for (int d = 0; d < DUNGEONS; d++) {
        char nn[96], nt[96];
        int num, total;
        snprintf(nn, sizeof nn, "DungeonInfo.%s.SmallKeyNum", dungeons(d));
        snprintf(nt, sizeof nt, "DungeonInfo.%s.SmallKeyTotalNum", dungeons(d));
        if (!hos_oot_int_named(c, nn, &num) || !hos_oot_int_named(c, nt, &total)) continue;
        const int open = doors_open(c, d);
        if (dkey[d].wrote >= 0 && num == dkey[d].wrote) dkey[d].num = num, dkey[d].wrote = -1;   /* (ours set: no use) */
        if (dkey[d].base && dkey[d].wrote < 0 && total == dkey[d].total && num < dkey[d].num) {
            if (!dkey[d].pending) dkey[d].pending_at = now;
            dkey[d].pending += dkey[d].num - num;
            hos_log("netplay co-op: %d %s key(s) used here", dkey[d].num - num, dungeons(d));
        }
        if (dkey[d].base && open > dkey[d].open && dkey[d].pending) {   /* (a listed door opened: its key shown by the door) */
            const int k = open - dkey[d].open < dkey[d].pending ? open - dkey[d].open : dkey[d].pending;
            dkey[d].pending -= k;
        }
        if (dkey[d].pending && now - dkey[d].pending_at > PENDING_NS) {   /* (no listed door: told as an unlisted use) */
            dkey[d].unsent += dkey[d].pending, dkey[d].pending = 0, changed = 1;
            hos_log("netplay co-op: a %s key used on a door not listed: told to the lobby", dungeons(d));
        }
        dkey[d].base = 1, dkey[d].total = total, dkey[d].open = open;
        if (dkey[d].wrote < 0) dkey[d].num = num;
        if (!lobby) continue;
        if (dkey[d].unsent && !dkey[d].inflight && budget > 0) {
            uint8_t out[9] = {NP_SV_ADD};
            const int32_t v = dkey[d].unsent;
            memcpy(out + 1, &dkey[d].used_net, 4), memcpy(out + 5, &v, 4);
            if (hos_netplay_save_out(s, out, sizeof out)) dkey[d].unsent = 0, dkey[d].inflight = 1, changed = 1;
        }
        if (giving || dkey[d].pending || dkey[d].unsent || dkey[d].inflight || dkey[d].wrote >= 0 || budget <= 0) continue;
        const int used = open + (dkey[d].used_known ? dkey[d].used : 0), want = total - used > 0 ? total - used : 0;
        if (want != num && hos_oot_int_named_set(c, nn, want)) {
            dkey[d].wrote = want, budget--;
            hos_log("netplay co-op: %s keys %d -> %d (given %d, doors open %d, other uses %d)", dungeons(d), num, want, total, open, used - open);
        }
    }
    if (changed) keys_save();
}

/* host/hos_main.c, twice a second on the game's thread while the game data is loaded */
void hos_netplay_coop_tick(Ctx *c) {
    const int64_t now = hos_now_ns();
    if (now - last_poll < POLL_NS) return;
    last_poll = now;
    if (!tried) load();
    if (!ok) {   /* (a seed made before co-op, in a randomizer lobby: made again, for the next start) */
        static int asked;
        if (file_dir[0] && !asked && hos_netplay_save_rando() && hos_netplay_save_live()) {
            asked = 1;
            if (hos_rando_coop_remake(file_dir))
                hos_netplay_found_line("This seed was made before co-op: its files are being made again. Restart the game once they are.");
        }
        static int said;
        if (asked && !said && hos_rando_coop_state() == 2) said = 1, hos_netplay_found_line("This seed's co-op files are ready: restart the game to share what everyone finds.");
        return;
    }
    if (stale) {   /* (made before Silent Receives, the row on: made again, co-op going on meanwhile) */
        int rx_option(int id, int otherwise);
        static int asked, said;
        if (!asked && rx_option(SILENT_OPT, 0) > 0 && hos_netplay_save_rando() && hos_netplay_save_live()) {
            asked = 1;
            if (hos_rando_coop_remake(file_dir))
                hos_netplay_found_line("This seed was made before Silent Receives: its files are being made again. Restart the game once they are.");
        }
        if (asked && !said && hos_rando_coop_state() == 2) said = 1, hos_netplay_found_line("This seed's files are ready: restart the game for Silent Receives.");
    }
    AcquireSRWLockExclusive(&g_lock);
    budget = BUDGET;
    const int linked = hos_oot_flag_named(c, seed_flag);
    if (linked < 0) {   /* (the running game has not the seed's co-op records) */
        if (!link_said) link_said = 1, hos_log("netplay co-op: the running game's files have no %s: co-op is off", seed_flag);
        ReleaseSRWLockExclusive(&g_lock);
        return;
    }
    for (int i = 0; i < nlocs; i++) {   /* (each record's Got: one handed over is told, and its place marked) */
        Loc *L = &locs[i];
        if (!L->rec[0]) {   /* (a silver rupee: another's marked here at once, nothing handed over) */
            if (L->heard && L->got == 0 && budget >= L->nf + L->nk) mark(c, L), L->got = 1, hos_log("netplay co-op: %s counted (%s's find)", L->item, L->who[0] ? L->who : "the lobby");
            continue;
        }
        const int g = rec_flag(c, "Got", L);
        if (g == 1 && L->got == 0 && L->heard) {
            if (budget < L->nf + L->nk) continue;   /* (no room this tick: next) */
            mark(c, L);
            if (!L->quiet && L->who[0]) hos_netplay_found_note(L->icon, L->who, L->item);
            hos_log("netplay co-op: %s handed over (%s's find)", L->item, L->who[0] ? L->who : "the lobby");
        }
        L->got = g;
    }
    if (linked == 0) {   /* (a save from before co-op: linked as it stands, two reads agreeing) */
        int n = 0, agree = 1;
        for (int i = 0; i < nlocs; i++) {
            const int on = shows(c, &locs[i]);
            agree &= on == locs[i].seen, locs[i].seen = on;
        }
        if (agree) {
            static int linked_n;
            int left = 0;
            for (int i = 0; i < nlocs; i++)
                if (locs[i].seen && locs[i].got == 0) {
                    if (!locs[i].rec[0]) locs[i].got = 1, n++;
                    else if (rec_set(c, "Got", &locs[i], 1)) locs[i].got = 1, n++;
                    else left++;
                }
            linked_n += n;
            if (!left && budget > 0 && hos_oot_flag_named_set(c, seed_flag, 1)) {
                hos_log("netplay co-op: this save is linked to the seed's co-op, %d locations it shows counted as had", linked_n), linked_n = 0;
                for (int d = 0; d < DUNGEONS; d++) {   /* (the keys it used before: told to the lobby) */
                    char nm[96];
                    int num, total;
                    snprintf(nm, sizeof nm, "DungeonInfo.%s.SmallKeyNum", dungeons(d));
                    const int has = hos_oot_int_named(c, nm, &num);
                    snprintf(nm, sizeof nm, "DungeonInfo.%s.SmallKeyTotalNum", dungeons(d));
                    const int open = doors_open(c, d);
                    if (has && hos_oot_int_named(c, nm, &total) && total - num > open) dkey[d].unsent += total - num - open;
                }
                keys_save();
            }
        }
        ReleaseSRWLockExclusive(&g_lock);
        return;
    }
    for (int i = 0; i < nlocs; i++) {   /* (ours: up in two reads in a row, its record not had, not the lobby's to hand over) */
        Loc *L = &locs[i];
        if (L->got != 0 || L->heard) {
            L->seen = 0;
            continue;
        }
        const int on = shows(c, L);
        if (on && L->seen && (!L->rec[0] || rec_set(c, "Got", L, 1))) L->got = 1, hos_log("netplay co-op: found %s here", L->item);
        L->seen = on;
    }
    silver_tick(c);
    for (int i = 0; i < nlocs; i++)   /* (an ask left by one had already: taken back) */
        if (locs[i].rec[0] && locs[i].got == 1 && rec_flag(c, "Recv", &locs[i]) == 1) rec_set(c, "Recv", &locs[i], 0);
    const int giving = in_give(c, now), level = silent_level(c);
    if (!giving && level >= 0) {
        int k = -1;
        if (hos_oot_flag_named(c, "OOTRR.AP.Pending") != 1)   /* (the quiet ones first, all at once: no item get to wait on) */
            for (int i = 0; i < nlocs && k < 0; i++)
                if (locs[i].rec[0] && locs[i].heard && locs[i].got == 0 && quiet_now(&locs[i], level) &&
                    (!locs[i].sent_at || now - locs[i].sent_at >= NUDGE_NS))
                    k = i;
        if (k < 0) k = next_item(c, now);
        if (k >= 0) {
            rec_set(c, "Recv", &locs[k], 1);
            if (quiet_now(&locs[k], level)) {   /* (the mod hands every quiet item asked for at once, with no window) */
                locs[k].sent_at = now;
                for (int i = 0; i < nlocs; i++)
                    if (i != k && locs[i].rec[0] && quiet_now(&locs[i], level) && locs[i].heard && locs[i].got == 0 && rec_set(c, "Recv", &locs[i], 1))
                        locs[i].sent_at = now;
            }
            hos_oot_flag_named_set(c, "OOTRR.AP.Pending", 1);
        }
    }
    keys_tick(c, giving, now);
    tell_checks();
    ReleaseSRWLockExclusive(&g_lock);
}
