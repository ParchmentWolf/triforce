/* (Triforce) The Archipelago slot played: its checks sent to the room and its items handed over, inside the game.

   OOTRR's mod for the slot (host/ap_seed.c built it with ap-build) keeps everything as GameData flags its GameDataList adds,
   and OOTRR's own Archipelago client works them from outside the game; here the game works them itself:
     OOTRR.Seed.<key>      set at the new game on the slot's mod: this save is the room's (nothing is done in another)
     OOTRR.Goal.<key>      the slot's goal reached: the room is told (StatusUpdate, goal)
     OOTRR.AP.Recv.<rec>   set here to ask for an item: the mod plays its item get
     OOTRR.AP.Got.<rec>    the mod's: that item is had (a save keeps it, so an older save asks only for what it lacks)
     OOTRR.AP.Open.<rec>   the mod's, while that item's get plays
     OOTRR.AP.Pending      set here with Recv: the mod clears it when it takes the ask
     OOTRR.AP.Busy         the mod's, while a get plays (one left set two minutes: the get was cut off, its item offered again)
   An item's record, <rec>, is named as the mod names it: the first 12 hex digits of the SHA-256 of its parts, NUL between them
   (who sent it and from which location; "start" and its place among the starting items; or a spare record of the slot data,
   in the order the server sent such items). A location is found when one of its flags (Connected's slot data: detect, as our
   apworld lists them; one an item sets wherever it comes from, or one several locations share, is no sign) or one of its
   object keys (the save's Bool64bitKeys: hos_oot_gamedata_bool64) is set in two reads in a row (a read while a save loads may
   hold parts of two).

   The network's thread (host/ap_client.c) hands the room's data here and takes what is to be sent; the game's thread
   (hos_main.c, each frame, while the game data is loaded) reads and writes the flags, twice a second. One lock between them.
   Its rules follow OOTRR's client (archipelago/ootrr/client.py, MIT, the OOTRR team): the waits and tries below are its. */
#include "hos.h"
#include "hos_paths.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "cJSON.h"
#include "mbedtls/sha256.h"
#include "save_files.h"   /* (the room's folder: its Console's choices kept there) */

int hos_oot_flag_named(Ctx *c, const char *name);              /* hos_main.c: a Bool of GameData by its name: 1, 0, -1 none */
int hos_oot_flag_named_set(Ctx *c, const char *name, int on);
int hos_oot_gamedata_bool64(uint64_t id, int *at);             /* hos_main.c: a Bool64bitKey: 1, 0, -1 not known */
int64_t hos_now_ns(void);
void hos_ap_client_note(const char *text);   /* host/ap_client.c: a line for the Console */

enum { REC = 13, POLL_NS = 500000000, NUDGE_NS = 2000000000, RETRY_NS = 8000000000LL, TRIES = 5, ASIDE_NS = 60000000000LL,
       CUT_OFF_NS = 120000000000LL };

typedef struct {
    int64_t id;
    char **flags;
    int nf;
    uint64_t *keys;
    int *key_at;
    int nk;
    int done, seen;   /* (done: the room has it, or it is sent; seen: found in the last read) */
} Loc;
typedef struct {
    char key[REC];
    int64_t item;
    int player;
    int quiet;
    int skipped;        /* (the Console's /skip: not handed over until /unskip) */
    int got;            /* (the game's Got: 1, 0, -1 no record in this mod) */
    int64_t sent_at;    /* (when it was last asked for; 0 never) */
    int tries;
    int64_t aside_until;
} Entry;

static SRWLOCK g_lock = SRWLOCK_INIT;
static char seed_key[40];
static Loc *locs;
static int nlocs, room_on;
static Entry *ents;
static int nents;
static char **spare_keys;   /* (per spare item: its records, flattened: spare_item[i] has spare_n[i] of them from spare_first[i]) */
static int64_t *spare_item;
static int *spare_first, *spare_n, nspare, nspare_keys;
static char **quiet;
static int nquiet;
static int64_t *out_found;  /* (found, to be sent: the network's thread takes them) */
static int nout, out_cap, goal_due, goal_sent;
typedef struct { int64_t item; int player; } Got;
static Got got_events[64];
static unsigned got_w, got_r;
static int link_said;        /* (the save is not the room's: said once) */
static int64_t busy_since, last_poll;
/* (Death Link, the room's DeathLink tag: host/ap_client.c) */
static int death_on, death_due, death_out, death_down;
static int64_t death_dealt;   /* (when a death came in and Link's life was set to 0: his game over then is not told again) */
#define DEATH_ECHO_NS 20000000000LL
int oot_game_free_play(void);
int hos_oot_menu_front(void);
int hos_oot_link_life(void);
int hos_oot_death_kill(void);
/* (the Console's recovery commands, host/ap_client.c: kept in the room's folder, ap_console.txt, a choice a line; done on the
   game's thread: link_ask 1 /link, 2 /link keep; again: a record to hand over once more, /resend) */
static int paused, link_ask, handing_told;
static char again[16][REC];
static unsigned again_n;
static char handing[REC];    /* (the record being handed over: ap_console.txt keeps it till its Got, so a close in the get is seen) */

static int console_path(char *out, size_t cap) {
    char root[MAX_PATH + 32];
    return seed_key[0] && hos_save_files_mode_root(SAVE_MODE_AP, root, sizeof root) &&
           snprintf(out, cap, "%s%cuser-%s%cap_console.txt", root, strchr(root, '\\') ? '\\' : '/', seed_key,
                    strchr(root, '\\') ? '\\' : '/') < (int)cap;
}
/* the choices kept: paused, each skipped record, and the record being handed over (under g_lock) */
static void console_save(void) {
    char p[MAX_PATH + 96];
    if (!console_path(p, sizeof p)) return;
    FILE *f = fopen(p, "wb");
    if (!f) return;
    fprintf(f, "paused=%d\nhanding=%s\n", paused, handing);
    for (int i = 0; i < nents; i++) if (ents[i].skipped) fprintf(f, "skip=%s\n", ents[i].key);
    fclose(f);
}
/* read at the room's first items: a record left as being handed over is a get the game closed in (said once) */
static void console_load(void) {
    char p[MAX_PATH + 96], line[64];
    if (!console_path(p, sizeof p)) return;
    FILE *f = fopen(p, "rb");
    if (!f) return;
    while (fgets(line, sizeof line, f)) {
        line[strcspn(line, "\r\n")] = 0;
        if (!strncmp(line, "paused=", 7)) paused = atoi(line + 7);
        else if (!strncmp(line, "skip=", 5))
            for (int i = 0; i < nents; i++) ents[i].skipped |= !strcmp(ents[i].key, line + 5);
        else if (!strncmp(line, "handing=", 8) && line[8] && !handing_told) {
            handing_told = 1;
            for (int i = 0; i < nents; i++)
                if (!strcmp(ents[i].key, line + 8)) {
                    char t[200];
                    snprintf(t, sizeof t, "The game closed while handing over item %d of the queue: if it crashed, type /skip %d to set it aside.",
                             i + 1, i + 1);
                    hos_ap_client_note(t);
                }
        }
    }
    fclose(f);
}
static char asked[REC];   /* (the record last asked for, for the log) */

static void rec_key(char out[REC], const char *a, const char *b) {
    unsigned char h[32];
    char text[96];
    const int n = snprintf(text, sizeof text, "%s%c%s", a, 0, b);
    mbedtls_sha256((const unsigned char *)text, (size_t)n, h, 0);
    for (int i = 0; i < 6; i++) snprintf(out + 2 * i, 3, "%02x", h[i]);
}

static char *dup_s(const char *s) {
    char *d = (char *)malloc(strlen(s) + 1);
    if (d) strcpy(d, s);
    return d;
}

static void clear_locked(void) {
    for (int i = 0; i < nlocs; i++) {
        for (int k = 0; k < locs[i].nf; k++) free(locs[i].flags[k]);
        free(locs[i].flags), free(locs[i].keys), free(locs[i].key_at);
    }
    free(locs), locs = NULL, nlocs = 0;
    free(ents), ents = NULL, nents = 0;
    for (int i = 0; i < nspare_keys; i++) free(spare_keys[i]);
    free(spare_keys), free(spare_item), free(spare_first), free(spare_n);
    spare_keys = NULL, spare_item = NULL, spare_first = spare_n = NULL, nspare = nspare_keys = 0;
    for (int i = 0; i < nquiet; i++) free(quiet[i]);
    free(quiet), quiet = NULL, nquiet = 0;
    nout = 0, goal_due = goal_sent = 0, room_on = 0, link_said = 0, busy_since = 0, asked[0] = 0;
    death_due = death_out = death_down = 0, death_dealt = 0;
    paused = link_ask = handing_told = 0, again_n = 0, handing[0] = 0;
}

/* ---- the network's thread ---- */

/* the room's slot, at Connected: its seed key, where each location shows (detect, its names' ids), the spare records, the quiet
   items, and the locations the room has already */
void hos_ap_game_room(const char *key, const cJSON *sd, const cJSON *checked) {
    static const char *const other[] = {"HavePlayedGetEvent.", "IsGet_SmallKey_GerudoFortress.", "IsGoldSkullDead."};
    AcquireSRWLockExclusive(&g_lock);
    clear_locked();
    snprintf(seed_key, sizeof seed_key, "%s", key ? key : "");
    const cJSON *detect = cJSON_GetObjectItemCaseSensitive(sd, "detect"), *ids = cJSON_GetObjectItemCaseSensitive(sd, "ids"), *d;
    const int many = cJSON_GetArraySize(detect);
    locs = (Loc *)calloc(many > 0 ? (size_t)many : 1, sizeof *locs);
    /* (a flag several locations list is no sign of any one of them: counted first) */
    cJSON *uses = cJSON_CreateObject();
    cJSON_ArrayForEach(d, detect) {
        const cJSON *part, *x;
        for (int side = 0; side < 2; side++) {
            part = cJSON_GetArrayItem(d, side);
            cJSON_ArrayForEach(x, part) {
                if (!cJSON_IsString(x)) continue;
                cJSON *u = cJSON_GetObjectItemCaseSensitive(uses, x->valuestring);
                if (u) cJSON_SetNumberValue(u, u->valuedouble + 1);
                else cJSON_AddNumberToObject(uses, x->valuestring, 1);
            }
        }
    }
    cJSON_ArrayForEach(d, detect) {
        const cJSON *id = cJSON_GetObjectItemCaseSensitive(ids, d->string);
        if (!locs || !cJSON_IsNumber(id)) continue;
        Loc *L = &locs[nlocs];
        memset(L, 0, sizeof *L);
        L->id = (int64_t)id->valuedouble;
        const cJSON *fl = cJSON_GetArrayItem(d, 0), *ks = cJSON_GetArrayItem(d, 1), *x;
        const int skipped = !strcmp(d->string, "HC Zeldas Letter") || !strcmp(d->string, "Song from Impa");
        L->flags = (char **)calloc((size_t)cJSON_GetArraySize(fl) + 1, sizeof(char *));
        L->keys = (uint64_t *)calloc((size_t)cJSON_GetArraySize(ks) + 1, sizeof(uint64_t));
        L->key_at = (int *)calloc((size_t)cJSON_GetArraySize(ks) + 1, sizeof(int));
        if (!L->flags || !L->keys || !L->key_at) continue;
        cJSON_ArrayForEach(x, fl) {
            if (!cJSON_IsString(x)) continue;
            int bad = cJSON_GetObjectItemCaseSensitive(uses, x->valuestring)->valuedouble > 1;
            for (size_t o = 0; o < sizeof other / sizeof *other; o++) bad |= !strncmp(x->valuestring, other[o], strlen(other[o]));
            if (!bad) L->flags[L->nf++] = dup_s(x->valuestring);
        }
        if (skipped) L->flags[L->nf++] = dup_s("HavePlayedEvent.HyruleField_DoorOfTime_SendOff");   /* (Skip Zelda Meeting gives them at new game) */
        cJSON_ArrayForEach(x, ks) {
            if (!cJSON_IsString(x) || cJSON_GetObjectItemCaseSensitive(uses, x->valuestring)->valuedouble > 1) continue;
            L->key_at[L->nk] = -1, L->keys[L->nk++] = strtoull(x->valuestring, NULL, 10);
        }
        if (L->nf || L->nk) nlocs++;
    }
    cJSON_Delete(uses);
    {   /* (the spare records: per item, as the server's own sends use them) */
        const cJSON *sp = cJSON_GetObjectItemCaseSensitive(sd, "spare"), *e, *k;
        int total = 0;
        cJSON_ArrayForEach(e, sp) total += cJSON_GetArraySize(e);
        nspare = cJSON_GetArraySize(sp);
        spare_item = (int64_t *)calloc((size_t)nspare + 1, sizeof(int64_t));
        spare_first = (int *)calloc((size_t)nspare + 1, sizeof(int)), spare_n = (int *)calloc((size_t)nspare + 1, sizeof(int));
        spare_keys = (char **)calloc((size_t)total + 1, sizeof(char *));
        int i = 0;
        cJSON_ArrayForEach(e, sp) {
            if (!spare_item || !spare_first || !spare_n || !spare_keys) break;
            spare_item[i] = strtoll(e->string, NULL, 10), spare_first[i] = nspare_keys;
            cJSON_ArrayForEach(k, e) if (cJSON_IsString(k)) spare_keys[nspare_keys++] = dup_s(k->valuestring), spare_n[i]++;
            i++;
        }
    }
    {
        const cJSON *q = cJSON_GetObjectItemCaseSensitive(sd, "quiet"), *k;
        quiet = (char **)calloc((size_t)cJSON_GetArraySize(q) + 1, sizeof(char *));
        cJSON_ArrayForEach(k, q) if (quiet && cJSON_IsString(k)) quiet[nquiet++] = dup_s(k->valuestring);
    }
    const cJSON *c;
    cJSON_ArrayForEach(c, checked) {
        if (!cJSON_IsNumber(c)) continue;
        for (int i = 0; i < nlocs; i++) if (locs[i].id == (int64_t)c->valuedouble) locs[i].done = 1;
    }
    room_on = 1;
    ReleaseSRWLockExclusive(&g_lock);
    hos_log("archipelago: the room's slot: %d locations to watch, %d spare item kinds, %d quiet records", nlocs, nspare, nquiet);
}

/* ReceivedItems: the items from index on (0: all of them again); each one's record named */
void hos_ap_game_items(int index, const cJSON *items) {
    AcquireSRWLockExclusive(&g_lock);
    if (!room_on) {
        ReleaseSRWLockExclusive(&g_lock);
        return;
    }
    if (index == 0) nents = 0;
    if (index > nents) {   /* (a gap: the server is asked again by the next Sync, ap_client.c; nothing taken out of order) */
        ReleaseSRWLockExclusive(&g_lock);
        hos_log("archipelago: items from %d came, %d had: asked again", index, nents);
        return;
    }
    nents = index;
    const int more = cJSON_GetArraySize(items);
    Entry *grown = (Entry *)realloc(ents, ((size_t)nents + (size_t)more + 1) * sizeof *ents);
    if (!grown) {
        ReleaseSRWLockExclusive(&g_lock);
        return;
    }
    ents = grown;
    int start = 0;
    int *sent_of = (int *)calloc((size_t)nspare + 1, sizeof(int));   /* (the server's own sends so far, per item) */
    const cJSON *it;
    /* (the earlier entries' starting and spare counts, from their kinds: the n-th such item, the n-th record) */
    for (int i = 0; i < nents; i++) {
        if (ents[i].player == -2) start++;
        else if (ents[i].player == -1)
            for (int s = 0; s < nspare && sent_of; s++) if (spare_item[s] == ents[i].item) sent_of[s]++;
    }
    cJSON_ArrayForEach(it, items) {
        const cJSON *item = cJSON_GetObjectItemCaseSensitive(it, "item"), *loc = cJSON_GetObjectItemCaseSensitive(it, "location"),
                    *pl = cJSON_GetObjectItemCaseSensitive(it, "player");
        if (!cJSON_IsNumber(item) || !cJSON_IsNumber(loc) || !cJSON_IsNumber(pl)) continue;
        Entry *e = &ents[nents];
        memset(e, 0, sizeof *e);
        e->item = (int64_t)item->valuedouble, e->player = pl->valueint, e->got = 0;
        const int64_t where = (int64_t)loc->valuedouble;
        char a[32], b[32];
        if (where >= 0) {
            snprintf(a, sizeof a, "%d", pl->valueint), snprintf(b, sizeof b, "%lld", (long long)where);
            rec_key(e->key, a, b);
        } else if (where == -2) {   /* (a starting item) */
            snprintf(b, sizeof b, "%d", start++);
            rec_key(e->key, "start", b);
            e->player = -2;
        } else {   /* (the server's own send: its n-th spare record) */
            e->player = -1;
            int s = 0;
            while (s < nspare && spare_item[s] != e->item) s++;
            if (s == nspare || !sent_of || sent_of[s] >= spare_n[s]) {
                hos_log("archipelago: item %lld sent by the server has no spare record left in this mod", (long long)e->item);
                continue;
            }
            snprintf(e->key, sizeof e->key, "%s", spare_keys[spare_first[s] + sent_of[s]++]);
        }
        for (int q = 0; q < nquiet; q++) e->quiet |= !strcmp(quiet[q], e->key);
        nents++;
    }
    free(sent_of);
    console_load();
    ReleaseSRWLockExclusive(&g_lock);
    hos_log("archipelago: %d items received in all", nents);
}

/* RoomUpdate's checked_locations: the room has them (sent by us or by another client of the slot) */
void hos_ap_game_checked(const cJSON *checked) {
    const cJSON *c;
    AcquireSRWLockExclusive(&g_lock);
    cJSON_ArrayForEach(c, checked) {
        if (!cJSON_IsNumber(c)) continue;
        for (int i = 0; i < nlocs; i++) if (locs[i].id == (int64_t)c->valuedouble) locs[i].done = 1;
    }
    ReleaseSRWLockExclusive(&g_lock);
}

void hos_ap_game_reset(void) {
    AcquireSRWLockExclusive(&g_lock);
    clear_locked();
    ReleaseSRWLockExclusive(&g_lock);
}

/* what is to be sent: the found locations (into ids, cap of them: their count), and *goal 1 once the goal is reached */
int hos_ap_game_take(int64_t *ids, int cap, int *goal) {
    AcquireSRWLockExclusive(&g_lock);
    const int n = nout < cap ? nout : cap;
    memcpy(ids, out_found, (size_t)n * sizeof *ids);
    memmove(out_found, out_found + n, (size_t)(nout - n) * sizeof *out_found), nout -= n;
    *goal = goal_due && !goal_sent;
    if (*goal) goal_sent = 1;
    ReleaseSRWLockExclusive(&g_lock);
    return n;
}

/* ---- the Console's recovery commands (host/ap_client.c names the items and says what became of them) ---- */
/* the waiting items (asked for or not, skipped ones too): their indexes in the queue order into idx (cap), their count */
int hos_ap_game_waiting(int *idx, int cap, int *skipped_n) {
    int n = 0, sk = 0;
    AcquireSRWLockShared(&g_lock);
    for (int i = 0; i < nents; i++)
        if (ents[i].got == 0) {
            if (n < cap) idx[n] = i;
            n++, sk += ents[i].skipped;
        }
    ReleaseSRWLockShared(&g_lock);
    if (skipped_n) *skipped_n = sk;
    return n;
}
/* the last items had, newest first: their indexes (cap), their count */
int hos_ap_game_had(int *idx, int cap) {
    int n = 0;
    AcquireSRWLockShared(&g_lock);
    for (int i = nents - 1; i >= 0 && n < cap; i--) if (ents[i].got == 1) idx[n++] = i;
    ReleaseSRWLockShared(&g_lock);
    return n;
}
/* an entry's item, its sender (-2 starting, -1 the server) and whether it is skipped: 1, 0 none */
int hos_ap_game_entry(int i, int64_t *item, int *player, int *skipped) {
    AcquireSRWLockShared(&g_lock);
    const int ok = i >= 0 && i < nents;
    if (ok) *item = ents[i].item, *player = ents[i].player, *skipped = ents[i].skipped;
    ReleaseSRWLockShared(&g_lock);
    return ok;
}
int hos_ap_game_on(void) { return room_on; }

/* host/ap_client.c: the slot plays Death Link (its slot data's death_link, or the Console's /deathlink) */
void hos_ap_game_death_link(int on) {
    AcquireSRWLockExclusive(&g_lock);
    death_on = on;
    if (!on) death_due = 0, death_out = 0;
    ReleaseSRWLockExclusive(&g_lock);
}
int hos_ap_game_death_link_on(void) { return death_on; }

/* host/ap_client.c: another player's death came: Link dies once he is in control again */
void hos_ap_game_death_in(void) {
    AcquireSRWLockExclusive(&g_lock);
    if (death_on) death_due = 1;
    ReleaseSRWLockExclusive(&g_lock);
}

/* host/ap_client.c: our death to tell the room, 1 once per death */
int hos_ap_game_death_take(void) {
    AcquireSRWLockExclusive(&g_lock);
    const int d = death_out;
    death_out = 0;
    ReleaseSRWLockExclusive(&g_lock);
    return d;
}

/* host/oot_death.c, on the game's thread: Link's game over asked for and no fairy to save him (each frame while it is held) */
void hos_ap_game_died(void) {
    AcquireSRWLockExclusive(&g_lock);
    if (room_on && death_on && !death_down) {
        death_down = 1;
        if (death_dealt && hos_now_ns() - death_dealt < DEATH_ECHO_NS) hos_log("archipelago: Link died of the room's Death Link: not told again");
        else death_out = 1, hos_log("archipelago: Link died: the room's Death Link is told");
    }
    ReleaseSRWLockExclusive(&g_lock);
}
int hos_ap_game_paused(void) { return paused; }
void hos_ap_game_pause(int on) {
    AcquireSRWLockExclusive(&g_lock);
    paused = on != 0;
    console_save();
    ReleaseSRWLockExclusive(&g_lock);
}
/* /skip: entry i set aside (-1: the one being handed over, else the first waiting): its index, -1 none */
int hos_ap_game_skip(int i) {
    AcquireSRWLockExclusive(&g_lock);
    if (i < 0)
        for (int k = 0; k < nents && i < 0; k++) if (ents[k].got == 0 && (!handing[0] || !strcmp(ents[k].key, handing))) i = k;
    if (i < 0)
        for (int k = 0; k < nents && i < 0; k++) if (ents[k].got == 0 && !ents[k].skipped) i = k;
    const int ok = i >= 0 && i < nents && ents[i].got == 0;
    if (ok) {
        ents[i].skipped = 1;
        if (!strcmp(handing, ents[i].key)) handing[0] = 0;
        console_save();
    }
    ReleaseSRWLockExclusive(&g_lock);
    return ok ? i : -1;
}
/* /unskip: every skipped item offered again; their count */
int hos_ap_game_unskip(void) {
    int n = 0;
    AcquireSRWLockExclusive(&g_lock);
    for (int i = 0; i < nents; i++) n += ents[i].skipped, ents[i].skipped = 0;
    console_save();
    ReleaseSRWLockExclusive(&g_lock);
    return n;
}
/* /resend: entry i (one had) handed over once more: 1 asked */
int hos_ap_game_resend(int i) {
    AcquireSRWLockExclusive(&g_lock);
    const int ok = i >= 0 && i < nents && ents[i].got == 1 && again_n < 16;
    if (ok) snprintf(again[again_n++], REC, "%s", ents[i].key);
    ReleaseSRWLockExclusive(&g_lock);
    return ok;
}
/* /link: this save made the room's (keep: every item sent so far counted as had): 1 asked, 0 no room */
int hos_ap_game_link(int keep) {
    AcquireSRWLockExclusive(&g_lock);
    const int ok = room_on;
    if (ok) link_ask = keep ? 2 : 1;
    ReleaseSRWLockExclusive(&g_lock);
    return ok;
}

/* an item the game has taken (its Got came up), for the notice: 1 one taken */
int hos_ap_game_got(int64_t *item, int *player) {
    AcquireSRWLockExclusive(&g_lock);
    const int any = got_r != got_w;
    if (any) *item = got_events[got_r % 64].item, *player = got_events[got_r % 64].player, got_r++;
    ReleaseSRWLockExclusive(&g_lock);
    return any;
}

/* ---- the game's thread ---- */
static int flag(Ctx *c, const char *fmt, const char *arg) {
    char n[96];
    snprintf(n, sizeof n, fmt, arg);
    return hos_oot_flag_named(c, n);
}
static int flag_set(Ctx *c, const char *fmt, const char *arg, int on) {
    char n[96];
    snprintf(n, sizeof n, fmt, arg);
    return hos_oot_flag_named_set(c, n, on);
}

/* while an item get plays (Busy): 1, nothing more asked. Busy left two minutes: the get was cut off, its item offered again */
static int in_give(Ctx *c, int64_t now) {
    if (hos_oot_flag_named(c, "OOTRR.AP.Busy") != 1) {
        busy_since = 0;
        return 0;
    }
    if (!busy_since) busy_since = now;
    if (now - busy_since < CUT_OFF_NS) return 1;
    busy_since = 0;
    for (int i = 0; i < nents; i++)
        if (flag(c, "OOTRR.AP.Open.%s", ents[i].key) == 1) {   /* (Got first: the item offered twice at worst, never lost) */
            if (!flag_set(c, "OOTRR.AP.Got.%s", ents[i].key, 0) || !flag_set(c, "OOTRR.AP.Open.%s", ents[i].key, 0)) return 1;
        }
    flag_set(c, "%s", "OOTRR.AP.Busy", 0);
    hos_log("archipelago: an item get was cut off: its item offered again");
    return 1;
}

/* the next item to ask for, its index, -1 none now (OOTRR's client's order: one asked and not taken yet again after a while,
   else the first not had, each tried a few times and then set aside a minute) */
static int next_item(Ctx *c, int64_t now) {
    if (hos_oot_flag_named(c, "OOTRR.AP.Pending") == 1) return -1;
    for (int i = 0; i < nents; i++)
        if (ents[i].got == 0 && !ents[i].skipped && flag(c, "OOTRR.AP.Recv.%s", ents[i].key) == 1) {
            if (ents[i].sent_at && now - ents[i].sent_at < NUDGE_NS) return -1;
            ents[i].sent_at = now;
            return i;
        }
    for (int i = 0; i < nents; i++) {
        Entry *e = &ents[i];
        if (e->got != 0 || e->skipped || e->aside_until > now) continue;
        if (e->sent_at && now - e->sent_at < RETRY_NS) return -1;
        if (e->tries >= TRIES) {
            e->aside_until = now + ASIDE_NS, e->sent_at = 0, e->tries = 0;
            continue;
        }
        e->sent_at = now, e->tries++;
        return i;
    }
    return -1;
}

/* hos_main.c, each frame on the game's thread while the game data is loaded */
void hos_ap_game_tick(Ctx *c) {
    const int64_t now = hos_now_ns();
    if (now - last_poll < POLL_NS) return;
    last_poll = now;
    AcquireSRWLockExclusive(&g_lock);
    if (!room_on || !seed_key[0]) {
        ReleaseSRWLockExclusive(&g_lock);
        return;
    }
    if (link_ask) {   /* (the Console's /link: the seed flag set; keep: every item sent so far counted as had) */
        const int keep = link_ask == 2;
        link_ask = 0;
        if (flag(c, "OOTRR.Seed.%s", seed_key) < 0) hos_ap_client_note("This save cannot be linked: the room's file is not the one running (restart on it).");
        else {
            int marked = 0;
            for (int i = 0; keep && i < nents; i++)
                if (flag(c, "OOTRR.AP.Got.%s", ents[i].key) == 0) marked += flag_set(c, "OOTRR.AP.Got.%s", ents[i].key, 1);
            if (flag_set(c, "OOTRR.Seed.%s", seed_key, 1)) {
                char t[200];
                snprintf(t, sizeof t, keep ? "The save is linked, its %d items so far counted as had. Save the game now to keep it linked."
                                           : "The save is linked: it gets the items it lacks. Save the game now to keep it linked.", marked);
                hos_ap_client_note(t), link_said = 0;
            } else hos_ap_client_note("The save could not be linked: the game refused the room's flag.");
        }
    }
    const int linked = flag(c, "OOTRR.Seed.%s", seed_key);
    if (linked != 1) {   /* (not this room's save: nothing read, nothing handed over) */
        if (!link_said) {
            link_said = 1;
            hos_log("archipelago: %s", linked < 0 ? "the running game does not have this room's mod on: restart on the room's file"
                                                  : "this save was not started on the room's file: start a new game on it");
            hos_ap_client_note(linked < 0 ? "The running game is not this room's file: restart on it (Save Select, Archipelago)."
                                          : "This save is not linked to the room: start a new game on this file, or type /link (it gets the items it "
                                            "lacks) or /link keep (the items sent so far count as had; only new ones come).");
        }
        for (int i = 0; i < nlocs; i++) locs[i].seen = 0;
        ReleaseSRWLockExclusive(&g_lock);
        return;
    }
    link_said = 0;
    if (hos_oot_link_life() > 0) death_down = 0;   /* (alive again: his next death is a new one) */
    if (death_due && death_on && oot_game_free_play() && !hos_oot_menu_front() && hos_oot_link_life() > 0) {   /* (in control: it lands now) */
        death_due = 0;
        if (hos_oot_death_kill()) death_dealt = now, hos_log("archipelago: another player's death: Link's life set to 0");
        else hos_log("archipelago: another player's death: Link's life could not be written");
    }
    /* (the checks: found in two reads in a row) */
    for (int i = 0; i < nlocs; i++) {
        Loc *L = &locs[i];
        if (L->done) continue;
        int on = 0;
        for (int k = 0; k < L->nf && !on; k++) on = hos_oot_flag_named(c, L->flags[k]) == 1;
        for (int k = 0; k < L->nk && !on; k++) on = hos_oot_gamedata_bool64(L->keys[k], &L->key_at[k]) == 1;
        if (on && L->seen) {
            L->done = 1;
            if (nout == out_cap) {
                const int cap = out_cap ? out_cap * 2 : 64;
                int64_t *g = (int64_t *)realloc(out_found, (size_t)cap * sizeof *g);
                if (g) out_found = g, out_cap = cap;
            }
            if (nout < out_cap) out_found[nout++] = L->id;
        }
        L->seen = on;
    }
    if (!goal_due && flag(c, "OOTRR.Goal.%s", seed_key) == 1) goal_due = 1, hos_log("archipelago: the slot's goal is reached");
    /* (the items: each one's Got read; one taken is told) */
    for (int i = 0; i < nents; i++) {
        const int g = flag(c, "OOTRR.AP.Got.%s", ents[i].key);
        if (g == 1 && ents[i].got == 0 && got_w - got_r < 64)
            got_events[got_w % 64].item = ents[i].item, got_events[got_w % 64].player = ents[i].player, got_w++;
        if (g != ents[i].got && g == -1) hos_log("archipelago: item %lld has no record in this mod (%s)", (long long)ents[i].item, ents[i].key);
        ents[i].got = g;
        if (g == 1) ents[i].sent_at = 0, ents[i].tries = 0;
    }
    for (unsigned a = 0; a < again_n; a++) flag_set(c, "OOTRR.AP.Got.%s", again[a], 0);   /* (/resend: had no more, asked again) */
    again_n = 0;
    for (int i = 0; i < nents; i++)   /* (an ask left for a skipped item, or while paused: taken back) */
        if ((paused || ents[i].skipped) && ents[i].got == 0 && flag(c, "OOTRR.AP.Recv.%s", ents[i].key) == 1) flag_set(c, "OOTRR.AP.Recv.%s", ents[i].key, 0);
    if (handing[0]) {   /* (its Got came: no get to be closed in now) */
        for (int i = 0; i < nents; i++)
            if (!strcmp(ents[i].key, handing) && ents[i].got == 1) handing[0] = 0, console_save();
    }
    if (!paused && !in_give(c, now)) {
        const int k = next_item(c, now);
        if (k >= 0) {
            snprintf(asked, sizeof asked, "%s", ents[k].key);
            if (strcmp(handing, ents[k].key)) snprintf(handing, sizeof handing, "%s", ents[k].key), console_save();
            flag_set(c, "OOTRR.AP.Recv.%s", ents[k].key, 1);
            if (ents[k].quiet)   /* (the mod hands every quiet item asked for at once, with no window) */
                for (int i = 0; i < nents; i++)
                    if (i != k && ents[i].quiet && ents[i].got == 0) flag_set(c, "OOTRR.AP.Recv.%s", ents[i].key, 1);
            flag_set(c, "%s", "OOTRR.AP.Pending", 1);
        }
    }
    ReleaseSRWLockExclusive(&g_lock);
}
