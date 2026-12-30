"""(Triforce) NetPlay's Randomizer co-op (host/netplay_coop.c; no game): what anyone in a randomizer lobby finds, everyone gets.

The harness builds host/netplay_coop.c against stand-ins (the game data's Bools by name and its keys, the mod's mailbox: a
record asked for with Recv and Pending is had a tick later, the network's calls kept) and a seed's coop.json:
- a save from before co-op is linked as it stands: what it shows counted as had, nothing handed over for it;
- a location found here (its flag or key up in two reads in a row) has its record counted as had and is told to the lobby,
  once a session, as a save flag OOTRR.Coop.<key>.<rec>;
- another player's check is handed over (Recv, Pending), one at a time, then its place marked here (its flags and keys set)
  and a notice says who found what (none for a quiet one: rupees); one already had is not handed over again;
- the lobby's checks heard before the table is read are kept for it;
- a silver rupee room counts everyone's checks: its four flags in order, the solved ones at the fifth;
- our keys are made the keys given less the dungeon's small key doors open (merged: a partner's door takes one here too, a door
  opened by two counted once) and the lobby's uses on doors not listed: a key used here with no listed door opening is added
  to that count (NP_SV_ADD) once its door had time to show, none taken while ours wait;
- the sources: the seed built with --coop, netplay_save.c leaves the co-op's flags alone, hos_main.c ticks it.

python -I -B tests/test_netplay_coop.py [--cc gcc]
"""
import argparse
import json
import os
import subprocess
import sys
import tempfile
from pathlib import Path

RUN_ALL_ARGS = ["--cc", "gcc"]

ROOT = Path(__file__).resolve().parents[1]
HOST = ROOT / "host"
CJSON = ROOT / "third_party" / "cjson"

failures = []


def check(ok, what):
    if not ok:
        failures.append(what)
        print("FAIL:", what)


HOS = r'''
#pragma once
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#define MAX_PATH 260
typedef struct { uint64_t x[32]; } Ctx;
typedef struct { int unused; } SRWLOCK;
#define SRWLOCK_INIT {0}
static inline void AcquireSRWLockExclusive(SRWLOCK *l) { (void)l; }
static inline void ReleaseSRWLockExclusive(SRWLOCK *l) { (void)l; }
static inline void hos_log(const char *fmt, ...) { va_list a; va_start(a, fmt); vprintf(fmt, a); va_end(a); putchar('\n'); }
'''

SAVE_FILES = r'''
#pragma once
enum { SAVE_MODE_VANILLA, SAVE_MODE_RANDO, SAVE_MODE_AP };
const char *hos_save_files_dir(int *first);
int hos_save_files_mode(void);
'''

HARNESS = r'''
#include "hos.h"
#include "netplay_proto.h"
#include <stdlib.h>
void hos_netplay_coop_heard(const char *who, const uint8_t *p, size_t n);
int hos_netplay_coop_owns(int key, uint64_t v);
void hos_netplay_coop_tick(Ctx *c);

static int failures;
#define CHECK(x) do { if (!(x)) { printf("FAIL line %d: %s\n", __LINE__, #x); failures++; } } while (0)

/* the game data: Bools by name (only those the list has), keys */
static char names[96][64];
static int vals[96], nn;
static void reg(const char *n, int v) { snprintf(names[nn], 64, "%s", n), vals[nn++] = v; }
static int find(const char *n) { for (int i = 0; i < nn; i++) if (!strcmp(names[i], n)) return i; return -1; }
int hos_oot_flag_named(Ctx *c, const char *n) { (void)c; const int i = find(n); return i < 0 ? -1 : vals[i]; }
int hos_oot_flag_named_set(Ctx *c, const char *n, int on) { (void)c; const int i = find(n); if (i < 0) return 0; vals[i] = on != 0; return 1; }
static uint64_t keys[8]; static int keyv[8], nk;
int hos_oot_gamedata_bool64(uint64_t id, int *at) { (void)at; for (int i = 0; i < nk; i++) if (keys[i] == id) return keyv[i]; return -1; }
int hos_oot_gamedata_bool64_set(Ctx *c, uint64_t id) { (void)c; for (int i = 0; i < nk; i++) if (keys[i] == id) keyv[i] = 1; return 1; }
uint32_t hos_oot_name_hash(const char *s) { uint32_t h = 2166136261u; while (*s) h = (h ^ (uint8_t)*s++) * 16777619u; return h; }
static int64_t clock_ns = 1;
int64_t hos_now_ns(void) { return clock_ns; }
static int live_session = 0;
int hos_netplay_save_live(void) { return live_session; }
int hos_netplay_save_rando(void) { return 1; }
static uint32_t sent[64]; static int nsent;
static uint32_t add_hash; static int32_t add_v; static int nadd;
int hos_netplay_save_out(int s, const uint8_t *p, size_t n) {
    (void)s;
    for (size_t at = 0; at < n;) {
        if (p[at] == NP_SV_FLAG) memcpy(&sent[nsent++], p + at + 1, 4), at += 5;
        else if (p[at] == NP_SV_ADD) memcpy(&add_hash, p + at + 1, 4), memcpy(&add_v, p + at + 5, 4), nadd++, at += 9;
        else break;
    }
    return 1;
}
static int knum = 2, ktotal = 2;
int hos_oot_int_named(Ctx *c, const char *n, int *v) {
    (void)c;
    if (!strcmp(n, "DungeonInfo.ForestTemple.SmallKeyNum")) return *v = knum, 1;
    if (!strcmp(n, "DungeonInfo.ForestTemple.SmallKeyTotalNum")) return *v = ktotal, 1;
    return 0;
}
int hos_oot_int_named_set(Ctx *c, const char *n, int v) {
    (void)c;
    if (!strcmp(n, "DungeonInfo.ForestTemple.SmallKeyNum")) return knum = v, 1;
    return 0;
}
static char notes[8][200]; static int nnotes;
void hos_netplay_found_note(const char *icon, const char *who, const char *name) { snprintf(notes[nnotes++], 200, "%s|%s|%s", icon, who, name); }
void hos_netplay_found_line(const char *t) { (void)t; }
int hos_rando_coop_remake(const char *d) { (void)d; return 1; }
int hos_rando_coop_state(void) { return 0; }
static char dir[512];
const char *hos_save_files_dir(int *first) { *first = 0; return dir; }
int hos_save_files_mode(void) { return 1; }
static int silent_opt;
int rx_option(int id, int otherwise) { return id == 4123 ? silent_opt : otherwise; }

static uint32_t net(const char *rec) { char n[96]; snprintf(n, sizeof n, "OOTRR.Coop.k.%s", rec); return hos_oot_name_hash(n); }
static int was_sent(const char *rec) { for (int i = 0; i < nsent; i++) if (sent[i] == net(rec)) return 1; return 0; }
static int count_sent(const char *rec) { int n = 0; for (int i = 0; i < nsent; i++) n += sent[i] == net(rec); return n; }
static int V(const char *n) { return hos_oot_flag_named(NULL, n); }
/* the mod: an ask taken (Pending cleared, its Got set) a tick after it is made */
static void mod_step(void) {
    if (V("OOTRR.AP.Pending") != 1) return;
    for (int i = 0; i < nn; i++)
        if (!strncmp(names[i], "OOTRR.AP.Recv.", 14) && vals[i]) {
            char g[64]; snprintf(g, sizeof g, "OOTRR.AP.Got.%s", names[i] + 14);
            vals[i] = 0, hos_oot_flag_named_set(NULL, g, 1);
        }
    hos_oot_flag_named_set(NULL, "OOTRR.AP.Pending", 0);
}
static Ctx ctx;
static void tick(void) { clock_ns += 600000000LL, hos_netplay_coop_tick(&ctx); }
static void heard(const char *who, const char *rec) {
    uint8_t p[5] = {NP_SV_FLAG};
    const uint32_t h = net(rec);
    memcpy(p + 1, &h, 4), hos_netplay_coop_heard(who, p, 5);
}
static void lobby_used(int32_t v) {   /* (the server's sum of the Forest Temple's unlisted uses) */
    uint8_t p[9] = {NP_SV_COUNT};
    const uint32_t h = hos_oot_name_hash("OOTRR.Coop.k.Unlisted.ForestTemple");
    memcpy(p + 1, &h, 4), memcpy(p + 5, &v, 4), hos_netplay_coop_heard("", p, 9);
}

int main(int argc, char **argv) {
    snprintf(dir, sizeof dir, "%s", argv[argc - 1]);
    const char *recs[] = {"aaaaaaaaaaaa", "bbbbbbbbbbbb", "cccccccccccc", "dddddddddddd", "eeeeeeeeeeee"};
    for (int i = 0; i < 5; i++) {
        char n[64];
        snprintf(n, sizeof n, "OOTRR.AP.Recv.%s", recs[i]), reg(n, 0);
        snprintf(n, sizeof n, "OOTRR.AP.Got.%s", recs[i]), reg(n, 0);
        snprintf(n, sizeof n, "OOTRR.AP.Open.%s", recs[i]), reg(n, 0);
    }
    reg("OOTRR.AP.Pending", 0), reg("OOTRR.AP.Busy", 0), reg("OOTRR.Seed.k", 0);
    reg("Chest.A", 1), reg("Mark.C", 0), reg("Chest.D", 0), reg("Chest.F", 0);   /* (A: shown before co-op) */
    for (int i = 1; i <= 5; i++) { char n[16]; snprintf(n, sizeof n, "Chest.E%d", i), reg(n, 0); }
    reg("S1", 0), reg("S2", 0), reg("S3", 0), reg("S4", 0), reg("SOLVED", 0);
    reg("IsChainLockDoorOpen.1163369963105284964", 0), reg("IsChainLockDoorOpen.2293725469462648563", 0);   /* (two Forest Temple doors) */
    keys[nk] = 111, keyv[nk++] = 0;
    heard("Eden", recs[3]);   /* (before the table is read: kept for it) */
    for (int i = 0; i < 3; i++) tick();
    CHECK(V("OOTRR.Seed.k") == 1);
    CHECK(V("OOTRR.AP.Got.aaaaaaaaaaaa") == 1);   /* (linked as it stood) */
    CHECK(hos_netplay_coop_owns(0, hos_oot_name_hash("Chest.A")) && hos_netplay_coop_owns(1, 111) && !hos_netplay_coop_owns(0, 5));
    /* (D, heard early, handed over: asked, had, its place marked, Eden named) */
    for (int i = 0; i < 6; i++) tick(), mod_step();
    CHECK(V("OOTRR.AP.Got.dddddddddddd") == 1 && V("Chest.D") == 1);
    CHECK(nnotes == 1 && !strcmp(notes[0], "Item_Hookshot|Eden|Progressive Hookshot"));
    /* (B: its key up here, two reads: ours, nothing handed over) */
    keyv[0] = 1;
    tick(), tick();
    CHECK(V("OOTRR.AP.Got.bbbbbbbbbbbb") == 1 && V("OOTRR.AP.Recv.bbbbbbbbbbbb") == 0);
    /* (told once the save is in the lobby's: every location had, once a session) */
    CHECK(nsent == 0);
    live_session = 3, tick();
    CHECK(was_sent(recs[0]) && was_sent(recs[1]) && was_sent(recs[3]) && !was_sent(recs[2]));
    tick();
    CHECK(count_sent(recs[1]) == 1);
    live_session = 4, tick();
    CHECK(count_sent(recs[1]) == 2);
    /* (C, quiet, from the lobby's own: handed over, marked, no notice; A again: had, not asked) */
    heard("", recs[2]), heard("Eden", recs[0]);
    for (int i = 0; i < 6; i++) tick(), mod_step();
    CHECK(V("OOTRR.AP.Got.cccccccccccc") == 1 && V("Mark.C") == 1 && nnotes == 1);
    CHECK(V("OOTRR.AP.Recv.aaaaaaaaaaaa") == 0);
    /* (silver rupees: two of Eden's, one of ours: three counted, in order; the last two make five, solved) */
    heard("Eden", "E1"), heard("Eden", "E2");
    hos_oot_flag_named_set(NULL, "Chest.E3", 1);
    for (int i = 0; i < 4; i++) tick();
    CHECK(V("Chest.E1") == 1 && V("Chest.E2") == 1 && V("S1") == 1 && V("S2") == 1 && V("S3") == 1 && V("S4") == 0 && V("SOLVED") == 0);
    CHECK(was_sent("E3"));
    heard("", "E4"), heard("Eden", "E5");
    for (int i = 0; i < 3; i++) tick();
    CHECK(V("S4") == 1 && V("SOLVED") == 1);
    /* (keys: one used here on a listed door: shown by the door, not told; a partner's door takes one here) */
    knum = 1, hos_oot_flag_named_set(NULL, "IsChainLockDoorOpen.1163369963105284964", 1);
    tick(), tick();
    CHECK(nadd == 0 && knum == 1);
    hos_oot_flag_named_set(NULL, "IsChainLockDoorOpen.2293725469462648563", 1), tick();
    CHECK(knum == 0 && nadd == 0);
    tick();
    CHECK(knum == 0 && nadd == 0);   /* (ours set: not a use) */
    /* (a key given, then used on a door not listed: told after its wait, nothing given back meanwhile, then the sum agrees) */
    ktotal = 3, knum = 1, tick();
    CHECK(knum == 1);
    knum = 0, tick();
    CHECK(nadd == 0 && knum == 0);
    for (int i = 0; i < 6; i++) tick();
    CHECK(nadd == 1 && add_v == 1 && add_hash == hos_oot_name_hash("OOTRR.Coop.k.Unlisted.ForestTemple") && knum == 0);
    tick();
    CHECK(knum == 0);
    lobby_used(1), tick();
    CHECK(knum == 0 && nadd == 1);
    lobby_used(0), tick();   /* (were the sum lower: the key back) */
    CHECK(knum == 1);
    /* (Silent Receives, All Items: its flag set first, the next tick the item asked with no item get, the notice still shown) */
    reg("OOTRR.Coop.Silent1", 0), reg("OOTRR.Coop.Silent2", 0), reg("OOTRR.Coop.Silent3", 0);
    silent_opt = 3, heard("Eden", recs[4]);
    tick();
    CHECK(V("OOTRR.Coop.Silent3") == 1 && V("OOTRR.AP.Recv.eeeeeeeeeeee") == 0);
    tick();
    CHECK(V("OOTRR.AP.Recv.eeeeeeeeeeee") == 1 && V("OOTRR.AP.Pending") == 1);
    mod_step(), tick();
    CHECK(V("OOTRR.AP.Got.eeeeeeeeeeee") == 1 && V("Chest.F") == 1 && V("OOTRR.AP.Busy") == 0);
    CHECK(nnotes == 2 && !strcmp(notes[1], "Item_Sword_Kokiri|Eden|Kokiri Sword"));
    silent_opt = 1, tick();
    CHECK(V("OOTRR.Coop.Silent1") == 1 && V("OOTRR.Coop.Silent2") == 0 && V("OOTRR.Coop.Silent3") == 0);
    printf("COOP %d\n", failures);
    return failures != 0;
}
'''


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--cc", default=os.environ.get("CC", "gcc"))
    a = p.parse_args()
    src = (HOST / "netplay_coop.c").read_text(encoding="utf-8")
    check("hos_oot_flag_named(c, seed_flag)" in src and "counted as had" in src, "netplay_coop.c: an older save not linked as it stands")
    check('rec_set(c, "Recv", &locs[k], 1);' in src and 'hos_oot_flag_named_set(c, "OOTRR.AP.Pending", 1);' in src
          and 'hos_oot_flag_named(c, "OOTRR.AP.Busy") != 1' in src and "CUT_OFF_NS" in src, "netplay_coop.c: an item not handed over as the mod takes it")
    check('"OOTRR.Coop.%s.%s"' in src, "netplay_coop.c: the lobby's save flag of a check not named by the seed")
    sav = (HOST / "netplay_save.c").read_text(encoding="utf-8")
    check("hos_netplay_coop_owns(g >= list.nb" in sav and "if (rules.type == NP_LOBBY_RANDOMIZER) return 0;" in sav,
          "netplay_save.c: the co-op's flags or a randomizer lobby's values shared")
    check("if (loaded) hos_netplay_coop_tick(c);" in (HOST / "hos_main.c").read_text(encoding="utf-8"), "hos_main.c: the co-op not ticked")
    check("hos_netplay_coop_heard(who, p + 1, at - 1);" in (HOST / "netplay.c").read_text(encoding="utf-8"), "netplay.c: the lobby's checks not handed to the co-op")
    doors = (HOST / "netplay_key_doors.h").read_text(encoding="utf-8")
    check('{"ForestTemple", 5,' in doors and '{"GerudoTrainingGround", 9,' in doors and (ROOT / "scripts" / "netplay" / "key_doors.py").is_file(),
          "netplay_key_doors.h: the dungeons' small key doors not listed (scripts/netplay/key_doors.py)")
    rs = (HOST / "rando_seed.c").read_text(encoding="utf-8")
    check('"--host", "hookshot", "--coop", NULL};' in rs and "void hos_rando_coop_swap(" in rs, "rando_seed.c: seeds not built for co-op, or an older one not made again")
    check("hos_rando_coop_swap(dir);" in (HOST / "mods.c").read_text(encoding="utf-8"), "mods.c: a seed made again for co-op not put in place")
    patch = (ROOT / "scripts" / "rando" / "ootrr_patches" / "03-netplay-coop.patch").read_text(encoding="utf-8")
    api = (ROOT / "gpu" / "vk" / "vk_api.h").read_text(encoding="utf-8")
    check("HOS_OPT_NP_SILENT_RECEIVES = 4123" in api and "#define SILENT_OPT 4123" in src and "fn quiet_give(" in patch
          and "pub fn class(item: &str) -> u8" in patch, "Silent Receives: the option, its classes or the mod's quiet gives missing")
    check('if a[i] == "--coop" {' in patch and "ootrr_core::ap::stage(rf, outs, work, &c.key, &c.recs, &c.marks, &c.given)" in patch
          and 'key("coop", loc)' in patch, "03-netplay-coop.patch: no --coop build with a record for every location")
    with tempfile.TemporaryDirectory() as d:
        tmp = Path(d)
        (tmp / "hos.h").write_text(HOS)
        (tmp / "hos_paths.h").write_text("#pragma once\n")
        (tmp / "save_files.h").write_text(SAVE_FILES)
        (tmp / "test.c").write_text(HARNESS)
        (tmp / "netplay_coop.c").write_text(src, encoding="utf-8")   # (beside the stand-ins: its "hos.h" theirs)
        (tmp / "seed").mkdir()
        loc = lambda rec, item, icon, quiet, flags, keys: {"name": rec, "item": item, "icon": icon, "rec": rec, "quiet": quiet,
                                                          "flags": flags, "keys": keys}
        (tmp / "seed" / "coop.json").write_text(json.dumps({"seed_key": "k", "locations": [
            loc("aaaaaaaaaaaa", "Bombs (5)", "Item_Bomb", False, ["Chest.A"], []),
            loc("bbbbbbbbbbbb", "Deku Shield", "Item_Shield_Deku", False, [], ["111"]),
            loc("cccccccccccc", "Rupees (20)", "TBox_Rupee_Red", True, ["Mark.C"], []),
            loc("dddddddddddd", "Progressive Hookshot", "Item_Hookshot", False, ["Chest.D"], []),
            dict(loc("eeeeeeeeeeee", "Kokiri Sword", "Item_Sword_Kokiri", False, ["Chest.F"], []), **{"class": 3})] + [
            {"name": "E%d" % i, "item": "Silver Rupee (Bottom of the Well Basement)", "icon": "", "rec": "", "silver": 0, "quiet": True,
             "flags": ["Chest.E%d" % i], "keys": []} for i in range(1, 6)],
            "silver_rooms": [{"spare": ["S1", "S2", "S3", "S4"], "solved": ["SOLVED"]}]}))
        exe = tmp / "t"
        build = subprocess.run([a.cc, "-std=gnu11", "-Wall", "-Wextra", "-Werror", "-Wno-unused-function", "-Wno-unused-parameter",
                                "-I", str(tmp), "-I", str(HOST), "-I", str(CJSON), str(tmp / "test.c"), str(tmp / "netplay_coop.c"),
                                str(CJSON / "cJSON.c"), "-o", str(exe)], capture_output=True, text=True)
        check(build.returncode == 0, "the harness does not build:\n" + build.stderr[-3000:])
        if build.returncode == 0:
            run = subprocess.run([str(exe), str(tmp)], capture_output=True, text=True)
            print(run.stdout[-3000:])
            check(run.returncode == 0, "the co-op's run failed")
    if failures:
        sys.exit(1)
    print("netplay co-op: older saves linked as they stand, our finds told, partners' handed over and marked")
    print("PASS")


if __name__ == "__main__":
    main()
