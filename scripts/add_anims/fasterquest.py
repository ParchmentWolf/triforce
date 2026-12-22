"""FasterQuest's Skips that are copies of the game's own files, made at build time from this game's own:
python fasterquest.py <out> --romfs <romfs>

- Unlock Cutscene Skips: the one skip lock the game's events share
  (Event/EventSetting/EventSettingComponent/SkipSetting/DisableSkip.engine__event__SkipSetting.bgyml, IsDisableSkip true, named
  by eight events' component lists: the opening movie, the first credits movie and the six title screen demos), IsDisableSkip
  false: each of them can be skipped with the button as the others can. As OOTRR's Skippable cutscenes (github.com/ootrando/ootrr
  v0.9.1, MIT: qol/skip.rs).
- Faster Item Pickups: the item get and chest scenes' waits (Event/EventFlow/Dm_SY_Get, Dm_SY_Treasurebox, Dm_SY_TreasureboxSmall:
  each action's Frames of 10 or more) at PACE of their length, as OOTRR's (fast.rs, bfevfl/pace.rs). Each number is changed where
  it is: the files keep their sizes.

Output: <out>/fasterquest/romfs. host/mods.c gives the game each file only while its row is on (fasterquest_romfs), each time it
loads it: with the row off the game loads what the console does."""
import argparse
import os
import shutil
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))   # (the build runs its tools with -I)
import add_anims as a  # noqa: E402
import evfl_params  # noqa: E402

SKIP_LOCK = "Event/EventSetting/EventSettingComponent/SkipSetting/DisableSkip.engine__event__SkipSetting.bgyml"
FAST = ["Event/EventFlow/%s.bfevfl.zs" % f for f in ("Dm_SY_Get", "Dm_SY_Treasurebox", "Dm_SY_TreasureboxSmall")]
PACE, PACE_MIN = 0.4, 10


def paced(b):
    """the event flow b with each parameter container's Frames (one int) of PACE_MIN or more made PACE of it: (bytes, how many)"""
    b = bytearray(b)
    dics = {}
    at = b.find(b"DIC ")
    while at >= 0:
        names = evfl_params.dic_names(bytes(b), at)
        if names and "Frames" in names:
            dics[at] = names
        at = b.find(b"DIC ", at + 4)
    done = set()
    for p in range(0, len(b) - 16, 8):
        if b[p] != 1:
            continue
        d, = struct.unpack_from("<Q", b, p + 8)
        n, = struct.unpack_from("<H", b, p + 2)
        if d not in dics or n != len(dics[d]):
            continue
        c, = struct.unpack_from("<Q", b, p + 16 + 8 * dics[d].index("Frames"))
        if c in done or c <= 0 or c + 20 > len(b) or b[c] != 2 or struct.unpack_from("<H", b, c + 2)[0] != 1:
            continue
        x, = struct.unpack_from("<i", b, c + 16)
        if x >= PACE_MIN:
            struct.pack_into("<i", b, c + 16, max(1, int(x * PACE + 0.5)))
            done.add(c)
    return bytes(b), len(done)


def unlocked(raw):
    """the skip lock with IsDisableSkip false (its size kept)"""
    root, version = a.byml_read(raw)
    if root.get("IsDisableSkip") != (0xD0, 1):
        a.fail("fasterquest: the skip lock does not say IsDisableSkip true")
    root["IsDisableSkip"] = (0xD0, 0)
    out = a.byml_write(root, version)
    if len(out) != len(raw):
        a.fail("fasterquest: the skip lock changed size")
    return out


def main():
    p = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    p.add_argument("out")
    p.add_argument("--romfs", required=True)
    args = p.parse_args()
    shutil.rmtree(os.path.join(args.out, "fasterquest"), ignore_errors=True)
    with open(os.path.join(args.romfs, *SKIP_LOCK.split("/")), "rb") as f:
        raw = f.read()
    path = os.path.join(args.out, "fasterquest", "romfs", *SKIP_LOCK.split("/"))
    os.makedirs(os.path.dirname(path))
    with open(path, "wb") as f:
        f.write(unlocked(raw))
    print("fasterquest: the cutscene skip lock unlocked")
    rom = a.Romfs(args.romfs)
    for rel in FAST:
        new, n = paced(rom.read(rel))
        if not n:
            a.fail("fasterquest: %s has no waits to shorten" % rel)
        path = os.path.join(args.out, "fasterquest", "romfs", *rel.split("/"))
        os.makedirs(os.path.dirname(path), exist_ok=True)
        with open(path, "wb") as f:
            f.write(a.pack(new))
        print("fasterquest: %s: %d waits shortened" % (rel.split("/")[-1], n))


if __name__ == "__main__":
    main()
