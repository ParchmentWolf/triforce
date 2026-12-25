"""(Triforce) An Archipelago slot played (host/ap_game.c, host/ap_client.c, host/hos_main.c): its checks and its items.

- an item's record named as OOTRR's mod names it: the first 12 hex digits of the SHA-256 of its parts, NUL between them
  (compiled against Mbed TLS's SHA-256 and checked against Python's hashlib);
- nothing read or handed over unless the save carries the room's seed flag; a location found in two reads in a row, from its
  flags (none an item sets anywhere, none several locations share) or its object keys; the goal's flag sent once;
- items asked for one at a time (Recv, then Pending), none while a get plays (Busy), a cut-off get's item offered again;
- the connector hands the room's data over at Connected, ReceivedItems and RoomUpdate, sends LocationChecks and the goal's
  StatusUpdate, and tells each item taken; the game's thread ticks it while the game data is loaded.

python -I -B tests/test_ap_game.py [--cc gcc]
"""
import argparse
import hashlib
import os
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
fails = []


def check(cond, what):
    if not cond:
        fails.append(what)
        print("FAIL: " + what)


def rec_keys(cc):
    src = (ROOT / "host" / "ap_game.c").read_text(encoding="utf-8")
    body = src[src.index("static void rec_key("):src.index("static char *dup_s(")]
    mb = ROOT / "third_party" / "mbedtls"
    with tempfile.TemporaryDirectory() as d:
        c = Path(d) / "r.c"
        c.write_text('#include <stdio.h>\n#include "mbedtls/sha256.h"\nenum { REC = 13 };\n' + body +
                     "int main(int n, char **v) { char o[REC]; rec_key(o, v[1], v[2]); puts(o); return 0; }\n")
        exe = Path(d) / "r"
        subprocess.run([cc, "-O1", "-w", "-I" + str(mb / "include"), "-I" + str(mb / "library"), str(c),
                        str(mb / "library" / "sha256.c"), str(mb / "library" / "platform_util.c"), "-o", str(exe)], check=True)
        for a, b in (("1", "4407790333565980"), ("start", "0"), ("7", "12")):
            got = subprocess.run([str(exe), a, b], capture_output=True, text=True).stdout.strip()
            want = hashlib.sha256("\0".join((a, b)).encode()).hexdigest()[:12]
            check(got == want, "rec_key(%s, %s) is %s, OOTRR's is %s" % (a, b, got, want))


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--cc", default=os.environ.get("CC", "gcc"))
    a = p.parse_args()
    rec_keys(a.cc)
    g = (ROOT / "host" / "ap_game.c").read_text(encoding="utf-8")
    check('flag(c, "OOTRR.Seed.%s", seed_key)' in g and "if (linked != 1) {" in g, "ap_game.c: not kept to the room's save")
    check("if (on && L->seen) {" in g and "hos_oot_gamedata_bool64(L->keys[k], &L->key_at[k]) == 1" in g, "ap_game.c: a location not found in two reads, or its keys not read")
    check('"HavePlayedGetEvent."' in g and "valuedouble > 1" in g, "ap_game.c: a flag that is no sign of a location taken as one")
    check('flag(c, "OOTRR.Goal.%s", seed_key) == 1' in g, "ap_game.c: the goal not read")
    check('flag_set(c, "OOTRR.AP.Recv.%s", ents[k].key, 1);' in g and 'flag_set(c, "%s", "OOTRR.AP.Pending", 1);' in g
          and 'hos_oot_flag_named(c, "OOTRR.AP.Pending") == 1' in g, "ap_game.c: an item not asked for as the mod takes it")
    check('hos_oot_flag_named(c, "OOTRR.AP.Busy") != 1' in g and "CUT_OFF_NS" in g and 'flag_set(c, "OOTRR.AP.Got.%s", ents[i].key, 0)' in g,
          "ap_game.c: a get playing not waited for, or a cut-off one not offered again")
    client = (ROOT / "host" / "ap_client.c").read_text(encoding="utf-8")
    check('!strcmp(name->valuestring, "ReceivedItems")' in client and "hos_ap_game_items(" in client and "hos_ap_game_room(" in client
          and '!strcmp(name->valuestring, "RoomUpdate")' in client and "hos_ap_game_reset();" in client, "ap_client.c: the room's data not handed over")
    check('"LocationChecks"' in client and 'cJSON_AddNumberToObject(cmd, "status", 30);' in client and '"Received %s from %s"' in client,
          "ap_client.c: checks, the goal or the items taken not sent or told")
    check("if (loaded) hos_ap_game_tick(c);" in (ROOT / "host" / "hos_main.c").read_text(encoding="utf-8"), "hos_main.c: the slot's tick not run")
    for c in ('"queue"', '"pause"', '"resume"', '"skip"', '"unskip"', '"resend"', '"link"'):
        check('!strcmp(cmd, %s)' % c in client, "ap_client.c: no Console command " + c)
    check('if (strcmp(cmd, "help")) ap_note("Not a command: %s", t);' in client, "ap_client.c: no /help")
    check("if (console_command(t)) continue;" in client, "ap_client.c: a '/' line sent to the room instead of done")
    check("if (link_ask) {" in g and 'flag_set(c, "OOTRR.Seed.%s", seed_key, 1)' in g and 'flag_set(c, "OOTRR.AP.Got.%s", ents[i].key, 1)' in g,
          "ap_game.c: /link does not set the room's flag, or /link keep not count the items had")
    check("if (!paused && !in_give(c, now))" in g and "e->skipped" in g and 'flag_set(c, "OOTRR.AP.Got.%s", again[a], 0)' in g,
          "ap_game.c: /pause, /skip or /resend not done")
    check("ap_console.txt" in g and "The game closed while handing over item" in g, "ap_game.c: the Console's choices not kept, or a get closed in not said")
    if fails:
        sys.exit(1)
    print("archipelago slot: records named as the mod's, checks found and sent, items handed over one at a time")
    print("PASS")


if __name__ == "__main__":
    main()
