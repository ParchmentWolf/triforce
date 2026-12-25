"""NetPlay: a randomizer lobby's seed (host/netplay_rando.h the rules, host/netplay_rando.c the files and the restart,
host/netplay.c the network, host/netplay_proto.h NP_SEED; no game, no server).

Every game in a randomizer lobby plays the lobby's seed, its first player's: only OOTRR's seed.ootrr travels (14 KB, where
the seed's built files are 88 MB). A game whose seed is another, or that has none, fetches the lobby's, and its player is
offered to restart with it: the game plays its Randomizer file (randomizer/user-<id>, named by the seed file's bytes), made
first by the game's own OOTRR when it is new (host/rando_seed.c hos_rando_seed_take), and starts again on it. Ours is the
seed of the file being played, when it is a Randomizer file. Until its seed is the lobby's, a game sits out the lobby's save.

- The rules, compiled with Monocypher's BLAKE2b (the hash that names a seed):
  - what a game does: nothing outside a randomizer lobby or when neither has a seed, send ours when the lobby has none,
    nothing when the lobby's is ours, fetch it when it is another or we have none;
  - the save: asked for in any lobby once its rules are heard; in a randomizer lobby once its seed is heard and is ours (or
    neither has one), not while ours is on its way;
  - a seed's name read from its file ("seed": "..."), printable, cut to its room; a file that is not OOTRR's seed told apart;
  - a seed sent in parts (each NP_SEED_PART_MOST at most, in order, its size, hash and name in every head) and put together
    again from the server's parts byte for byte; a part out of order, of another seed, too large or past the end passed over;
    the ask for the next part.
- The sources: the protocol (version 9, NP_SEED, a 76-byte head, the part's size under the server's rate); the network
  keeps a join's seed from JOINED, reads ours at a randomizer lobby's rules, takes NP_SEED, sends one seed frame a network
  tick and asks for the save only when hos_np_rando_save_ok; ours is the Randomizer file's seed.ootrr; Get it hands the
  lobby's to host/rando_seed.c, which plays the file of that world made before or makes it first (no generate: the file's own
  bytes); the NetPlay tab's Status row restarts as Restart Game does on a second press (now, or once the file is made).

python -I -B tests/test_netplay_rando.py [--cc gcc]
"""
import argparse
import re
import os
import shutil
import subprocess
import tempfile
from pathlib import Path

RUN_ALL_ARGS = ["--cc", "gcc"]

ROOT = Path(__file__).resolve().parents[1]
HOST = ROOT / "host"

failures = []


def check(ok, what):
    if not ok:
        failures.append(what)
        print("FAIL:", what)


PROGRAM = r'''
#include <stdio.h>
#include <stdlib.h>
#include "monocypher.h"
#include "netplay_rando.h"
static int fails = 0;
#define CHECK(x) do { if (!(x)) { printf("FAIL:%d %s\n", __LINE__, #x); fails++; } } while (0)

int main(void) {
    uint8_t a[32], b[32];
    memset(a, 1, 32), memset(b, 2, 32);
    /* what a game does with the lobby's seed */
    CHECK(nr_decide(0, 100, a, 1, a) == NR_NONE && nr_decide(0, 0, a, 0, b) == NR_NONE);   /* (a vanilla lobby: nothing) */
    CHECK(nr_decide(1, 0, a, 1, a) == NR_SEND);    /* (none yet, ours: sent) */
    CHECK(nr_decide(1, 0, a, 0, b) == NR_NONE);    /* (none yet, nor ours) */
    CHECK(nr_decide(1, 100, a, 1, a) == NR_SAME);  /* (the lobby's is ours) */
    CHECK(nr_decide(1, 100, a, 1, b) == NR_FETCH); /* (another) */
    CHECK(nr_decide(1, 100, a, 0, a) == NR_FETCH); /* (we have none: whatever our hash's room holds) */
    /* the save */
    CHECK(!nr_save_ok(0, 0, 0, NR_NONE) && nr_save_ok(1, 0, 0, NR_NONE));   /* (any lobby: after its rules) */
    CHECK(!nr_save_ok(1, 1, 0, NR_NONE));                                    /* (a randomizer lobby: not before its seed is heard) */
    CHECK(nr_save_ok(1, 1, 1, NR_SAME) && nr_save_ok(1, 1, 1, NR_NONE));
    CHECK(!nr_save_ok(1, 1, 1, NR_SEND) && !nr_save_ok(1, 1, 1, NR_FETCH));
    /* a seed's name */
    char name[NP_NAME + 1];
    const char *real = "{\n  \"format\": \"ootrr-seed\",\n  \"version\": 1,\n  \"generator\": \"ootrr-core 0.9.0\",\n  \"seed\": \"ScoutSizeTest\",\n"
                       "  \"settings\": \"OOTRR1-EYAQCJYBAEZQCAKOAEBGSAIAQ4AQCAFTPI\" }";
    nr_seed_name(real, strlen(real), name, sizeof name);
    CHECK(!strcmp(name, "ScoutSizeTest"));
    CHECK(nr_looks_like_seed(real, strlen(real)) && !nr_looks_like_seed("{\"format\": \"other\"}", 19) && !nr_looks_like_seed("{}", 2));
    const char *odd = "{\"seeds\": 1, \"seed\"  :\t\"A \\\"B\\\" \x01\xff C\"}";
    nr_seed_name(odd, strlen(odd), name, sizeof name);
    CHECK(!strcmp(name, "A \"B\" ?? C"));
    const char *longer = "{\"seed\":\"0123456789012345678901234567890123456789\"}";
    nr_seed_name(longer, strlen(longer), name, sizeof name);
    CHECK(strlen(name) == NP_NAME && !strncmp(name, "0123456789", 10));
    nr_seed_name("{\"x\": 1}", 8, name, sizeof name);
    CHECK(name[0] == 0);
    /* a seed in parts, to the server and back */
    enum { SIZE = 5000 };
    static uint8_t file[SIZE], back[SIZE], frame[sizeof(NpSeedHead) + NP_SEED_PART_MOST];
    for (int i = 0; i < SIZE; i++) file[i] = (uint8_t)(i * 7 + i / 13);
    uint8_t hash[32];
    crypto_blake2b(hash, 32, file, SIZE);
    uint32_t sent = 0, got = 0;
    int parts = 0;
    size_t n;
    while ((n = nr_part_put(file, SIZE, hash, "Hyrule42", &sent, frame, sizeof frame))) {
        NpSeedHead h;
        memcpy(&h, frame, sizeof h);
        CHECK(h.op == NP_SEED_PUT && h.size == SIZE && !memcmp(h.hash, hash, 32) && !strcmp(h.name, "Hyrule42"));
        CHECK(n - sizeof h <= NP_SEED_PART_MOST && h.at == (uint32_t)(parts * NP_SEED_PART_MOST));
        h.op = NP_SEED_PART;   /* (the server's answer to a GET of that part carries the same) */
        if (parts == 1) {      /* (a part out of order, of another seed, too large: passed over) */
            NpSeedHead late = h;
            late.at += 1;
            CHECK(!nr_part_take(&late, frame + sizeof h, n - sizeof h, SIZE, hash, back, &got));
            NpSeedHead other = h;
            other.hash[0] ^= 1;
            CHECK(!nr_part_take(&other, frame + sizeof h, n - sizeof h, SIZE, hash, back, &got));
            CHECK(!nr_part_take(&h, frame + sizeof h, NP_SEED_PART_MOST + 1, SIZE, hash, back, &got));
            NpSeedHead put = h;
            put.op = NP_SEED_PUT;
            CHECK(!nr_part_take(&put, frame + sizeof h, n - sizeof h, SIZE, hash, back, &got));
        }
        CHECK(nr_part_take(&h, frame + sizeof h, n - sizeof h, SIZE, hash, back, &got));
        parts++;
    }
    CHECK(sent == SIZE && got == SIZE && parts == (SIZE + NP_SEED_PART_MOST - 1) / NP_SEED_PART_MOST && !memcmp(back, file, SIZE));
    {   /* (past the end: passed over) */
        NpSeedHead h;
        memset(&h, 0, sizeof h);
        h.op = NP_SEED_PART, h.size = SIZE, h.at = SIZE;
        memcpy(h.hash, hash, 32);
        CHECK(!nr_part_take(&h, file, 10, SIZE, hash, back, &got));
        uint32_t two = SIZE - 5;
        h.at = two;
        CHECK(!nr_part_take(&h, file, 10, SIZE, hash, back, &two));
    }
    {   /* the ask for a part */
        NpSeedHead h;
        CHECK(nr_part_get(SIZE, hash, 2048, frame) == sizeof h);
        memcpy(&h, frame, sizeof h);
        CHECK(h.op == NP_SEED_GET && h.size == SIZE && h.at == 2048 && !memcmp(h.hash, hash, 32));
    }
    CHECK(sizeof(NpSeedHead) == 76 && NP_SEED_MOST >= 64 * 1024 && NP_SEED_PART_MOST * NP_TICK_HZ <= 48000);
    printf("netplay rando: the lobby's seed decided, the save held back until it is ours, a seed's name and folder read, a seed "
           "sent and fetched in parts byte for byte\n");
    return fails ? 1 : 0;
}
'''


def source_checks():
    proto = (HOST / "netplay_proto.h").read_text(encoding="utf-8")
    net = (HOST / "netplay.c").read_text(encoding="utf-8")
    rando = (HOST / "netplay_rando.c").read_text(encoding="utf-8")
    relaunch = (HOST / "hos_relaunch.c").read_text(encoding="utf-8")
    update = (HOST / "hos_update.c").read_text(encoding="utf-8")
    menu = (ROOT / "gpu" / "vk" / "vk_menu.cpp").read_text(encoding="utf-8")
    api = (ROOT / "gpu" / "vk" / "vk_api.h").read_text(encoding="utf-8")
    check(int(re.search(r"#define NP_PROTO_VERSION (\d+)", proto).group(1)) >= 9 and "NP_SEED = 25," in proto, "netplay_proto.h: protocol 9 or later with NP_SEED")
    joined = net[net.index("case NP_JOINED:"):net.index("case NP_PEER_IN:")]
    check("hos_np_rando_joined();" in joined, "netplay.c: a join's seed not reset at JOINED")
    rules = net[net.index("case NP_RULES:"):net.index("case NP_SAVE_STATE:")]
    check("if (hos_np_rando_rules(rules_now.type == NP_LOBBY_RANDOMIZER)) {" in rules, "netplay.c: ours not read at a randomizer lobby's rules")
    leave = rules[rules.index("if (hos_np_rando_rules("):]
    check("auto_connect_set(0);" in leave[:600] and "InterlockedExchange(&want, 0);" in leave[:600] and "requires the Vanilla game mode" in leave[:600],
          "netplay.c: a Randomizer file does not leave a lobby of the plain game (nor stays out of it)")
    check('if (leave_why[0]) set_status(HOS_NETPLAY_OFF, "%s", leave_why)' in net, "netplay.c: the status does not say why we left")
    mk = net[net.index("case NP_CREATE_ASK:"):net.index("case NP_RULES:")]
    check("r.type = hos_np_rando_make() ? NP_LOBBY_RANDOMIZER : NP_LOBBY_VANILLA;" in mk, "netplay.c: a lobby made not of the file played's kind")
    check("int hos_np_rando_make(void) { return hos_save_files_mode() == SAVE_MODE_RANDO; }" in rando, "netplay_rando.c: the kind to make not the file's")
    check('say_notice("%s", leave_why[0] ? leave_why : "You left the lobby.");' in net, "netplay.c: the banner does not say why we left")
    check("if (field == 3) return hos_np_rando_lobby_had();" in net and "nr.had = hos_rando_seed_had(path)" in rando,
          "netplay: a Randomizer file of the lobby's seed made before not told to the menu")
    check("int hos_rando_seed_had(const char *path)" in (HOST / "rando_seed.c").read_text(encoding="utf-8"), "rando_seed.c: no check for a Randomizer file made before")
    check("which is already generated. Would you like to restart with this file now?" in menu and '"Change Now"' in menu and "seed_ask_had = host->netplay(HOS_NETPLAY_SEED, 3" in menu,
          "vk_menu.cpp: the question does not offer to change to a file of the lobby's seed made before")
    check("if (field == 1) return hos_np_rando_lobby_seed(text" in net, "netplay.c: the lobby's seed's name not given to the menu")
    check("case NP_SEED:" in rules and "hos_np_rando_frame(p, n);" in rules, "netplay.c: NP_SEED not taken")
    check("const int ask = save_ask && hos_np_rando_save_ok(rules_have)" in net and "if (ask) save_ask = 0;" in net,
          "netplay.c: the save asked for before the lobby's seed is ours")
    check("hos_np_rando_next(m, sizeof m)" in net and "send_frame(conn.fd, NP_SEED, m, sn)" in net and "1000000000LL / NP_TICK_HZ" in net,
          "netplay.c: the seed's frames not sent at the network tick")
    check("case HOS_NETPLAY_SEED:" in net and "case HOS_NETPLAY_SEED_GET: return hos_np_rando_restart(text, capacity);" in net,
          "netplay.c: the menu's seed ops")
    check("HOS_NETPLAY_SEED_GET" in api and "HOS_NETPLAY_SEED_OFFER" in api, "vk_api.h: the seed ops and states")
    rr = rando[rando.index("int hos_np_rando_rules(int rando) {"):]
    rr = rr[:rr.index("\n}\n")]
    check("if (rando || hos_save_files_mode() != SAVE_MODE_RANDO) return 0;" in rr and "return 1;" in rr,
          "netplay_rando.c: a Randomizer file in a lobby of the plain game not told to leave")
    for part in ("hos_save_files_mode() == SAVE_MODE_RANDO", "seed.ootrr", "hos_rando_seed_take(seed, said", "netplay_seed.ootrr",
                 "crypto_blake2b(", "nr_looks_like_seed(", "NP_SEED_MOST"):
        check(part in rando, "netplay_rando.c lacks " + part)
    seedc = (HOST / "rando_seed.c").read_text(encoding="utf-8")
    take = seedc[seedc.index("int hos_rando_seed_take("):]
    check("seed_id(path, id, sizeof id)" in take and "hos_save_files_pick(SAVE_MODE_RANDO, seed_folder)" in take and "return 1;" in take
          and "snprintf(seed_given, sizeof seed_given" in take and "return 2;" in take,
          "rando_seed.c: a given seed not played from its file made before, or made first")
    made = seedc[seedc.index("static DWORD WINAPI make_seed("):seedc.index("void hos_rando_frame(")]
    check("if (given) {" in made and "CopyFileA(seed_given, seed_file, FALSE)" in made and "if (given && !hash_keep(log, hash))" in made,
          "rando_seed.c: a given seed made with generate, or without its icons")
    check("seed_given[0] = 0;" in seedc[seedc.index("void hos_rando_frame("):], "rando_seed.c: Generate makes a seed given before")
    check(rando.count("AcquireSRWLock") == rando.count("ReleaseSRWLock"), "netplay_rando.c: a lock taken and not let go")
    win = relaunch[relaunch.index("#ifdef _WIN32\n#include <shellapi.h>"):relaunch.index("#else")]
    check("ShellExecuteW(NULL, L\"open\", exe, args" in win and "if (handoff()) return;" in win,
          "hos_relaunch.c: Windows does not start the launcher in the game's place")
    lin = relaunch[relaunch.index("static void relaunch(void) {", relaunch.index("#else")):]
    check(lin.index("execv(handoff_exe, argv);") < lin.index('execve("/proc/self/exe"'),
          "hos_relaunch.c: Linux does not start the launcher before the game")
    check(update.count("int hos_builder_path(char *out, size_t cap)") == 3, "hos_update.c: hos_builder_path not on each system")
    check('read_value(file, "builder_args", bargs, sizeof bargs)) return 0;' in update, "hos_update.c: the Python builder taken for the launcher")
    check('constexpr char kNetStatus[] = "Status";' in menu and "{TAB_NETPLAY, kNetStatus," in menu, "vk_menu.cpp: no Status row (the lobby's seed's Get it)")
    press = menu[menu.index("else if (press[7] && r.name == kNetStatus)"):]
    press = press[:press.index("press[7] = false, changed = true;")]
    check("else if (!net_seed_armed) net_seed_armed = true;" in press and "end_game(true);" in press and "HOS_NETPLAY_SEED_GET" in press
          and "if (got == 2) modes_making = true, modes_from_net = true" in press,
          "vk_menu.cpp: Get it does not restart as Restart Game, on a second press (or once the seed is made)")
    check("kQuestionSeed = 2" in menu and "This lobby is running a randomizer on seed " in menu and "Would you like to continue?" in menu,
          "vk_menu.cpp: no question for a randomizer lobby's seed")
    q = menu[menu.index("if (ask_kind == kQuestionSeed && (press[5] || press[7]))"):]
    q = q[:q.index("} else if (press[5] || (press[7] && ask_sel == 0))")]
    check("host->netplay(HOS_NETPLAY_DISCONNECT" in q and "HOS_NETPLAY_SEED_GET" in q and "end_game(true);" in q,
          "vk_menu.cpp: the seed's question does not leave the lobby on No, or play the seed on Continue")
    auto = menu[menu.index("seed_ask_name != name"):][:2000]
    check("page = 5, ask_kind = kQuestionSeed" in auto and "open_now = true" in auto, "vk_menu.cpp: the seed's question not asked by itself")
    check("host->netplay(HOS_NETPLAY_SEED, 2, ids" in menu and 'UI/Tex/Icon/%s.bntx.zs", seed_ask_ids[k]' in menu,
          "vk_menu.cpp: the seed's question does not show its five icons")
    check("if (field == 2) return hos_np_rando_lobby_ids(text" in net, "netplay.c: the lobby's seed's icons not given to the menu")
    check("hos_rando_seed_hash(path, ids, sizeof ids)" in rando and "CreateThread(NULL, 0, ids_thread" in rando,
          "netplay_rando.c: the lobby's seed's icons not asked of OOTRR off the network's thread")
    check('const char *argv[] = {tool, "seed-hash", path, NULL};' in seedc, "rando_seed.c: OOTRR's seed-hash not run")
    patch = (ROOT / "scripts" / "rando" / "ootrr_patches" / "01-seed-hash-always.patch").read_text(encoding="utf-8")
    check('Some("seed-hash") => slice_cmd::seed_hash' in patch and "pub fn seed_hash(" in patch, "ootrr patch: no seed-hash command")


def find_monocypher():
    for d in (ROOT / "third_party" / "monocypher", ROOT / "third_party" / "monocypher" / "src"):
        if (d / "monocypher.c").exists():
            return d
    return None


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--cc", default=os.environ.get("CC", "gcc"))
    a = p.parse_args()
    source_checks()
    mono = find_monocypher()
    check(mono is not None, "third_party/monocypher not found")
    if mono is not None:
        with tempfile.TemporaryDirectory() as d:
            src, exe, mobj = Path(d) / "rando_test.c", Path(d) / "rando_test.exe", Path(d) / "monocypher.o"
            src.write_text(PROGRAM, encoding="utf-8")
            r = subprocess.run([a.cc, "-std=gnu11", "-O1", "-w", "-c", str(mono / "monocypher.c"), "-o", str(mobj)], capture_output=True, text=True)
            if r.returncode == 0:
                r = subprocess.run([a.cc, "-std=gnu11", "-O1", "-Wall", "-Wextra", "-Werror", "-Wno-unused-function", "-I", str(HOST),
                                    "-I", str(mono), str(src), str(mobj), "-o", str(exe)], capture_output=True, text=True)
            check(r.returncode == 0, "the harness does not compile:\n" + r.stdout + r.stderr)
            if r.returncode == 0:
                run = subprocess.run([str(exe)], capture_output=True, text=True)
                print(run.stdout, end="")
                check(run.returncode == 0, "the rules' checks failed")
    if failures:
        raise SystemExit(1)
    print("PASS")


if __name__ == "__main__":
    main()
