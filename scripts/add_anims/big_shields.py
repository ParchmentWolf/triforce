"""Mechanics > Items' Child holds big shields: the big shields' packs without the tag that has young Link crouch behind them, made at
build time from this game's own files:
python big_shields.py <out> --romfs <romfs>

Each shield's ShieldParam lists its SubType tags. The Hylian and Mirror Shields share one the Deku Shield has not: with it, young
Link's guard is the crouched one (CrouchGuard), without it he guards standing as with the Deku Shield. Here that tag is put out of
each big shield's list, its place given the list's first tag (the one every shield has): the file keeps its size.

Output: <out>/big_shields/romfs. host/mods.c gives the game these packs only while the row is on (big_shields_romfs), each time it
loads one: with it off the game loads what the console does."""
import argparse
import os
import shutil
import struct
import sys

import zstandard

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))   # (the build runs its tools with -I)
import add_anims as a  # noqa: E402
import byml_dump  # noqa: E402

BIG = ("Weapon_Shield_Hylian", "Weapon_Shield_Mirror")
SMALL = "Weapon_Shield_Deku"


def sarc_files(d):
    """the SARC d's files by name"""
    data_at, = struct.unpack_from("<I", d, 12)
    hl, = struct.unpack_from("<H", d, 4)
    n, = struct.unpack_from("<H", d, hl + 6)
    names = hl + 12 + 16 * n + 8
    out = {}
    for i in range(n):
        _, attr, start, end = struct.unpack_from("<IIII", d, hl + 12 + 16 * i)
        o = names + (attr & 0xFFFFFF) * 4
        out[d[o:d.index(b"\0", o)].decode()] = d[data_at + start:data_at + end]
    return out


def param_name(shield):
    return "Component/ShieldParam/%s.game__component__ShieldParam.bgyml" % shield


def main():
    p = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    p.add_argument("out")
    p.add_argument("--romfs", required=True)
    args = p.parse_args()
    rom = a.Romfs(args.romfs)
    shutil.rmtree(os.path.join(args.out, "big_shields"), ignore_errors=True)
    packs, tags = {}, {}
    for shield in BIG + (SMALL,):
        packs[shield] = rom.read("Pack/Actor/%s.pack.zs" % shield, b"pack.zsdic")
        tags[shield] = byml_dump.parse(sarc_files(packs[shield])[param_name(shield)])["SubType"]
    big = set(tags[BIG[0]]) & set(tags[BIG[1]]) - set(tags[SMALL])
    if len(big) != 1:
        a.fail("big_shields: the big shields share %d tags the Deku Shield has not, not one" % len(big))
    big = big.pop()
    out = os.path.join(args.out, "big_shields", "romfs", "Pack", "Actor")
    os.makedirs(out)
    for shield in BIG:
        param = bytearray(sarc_files(packs[shield])[param_name(shield)])
        at = param.find(struct.pack("<I", big))
        if at < 0 or param.find(struct.pack("<I", big), at + 1) >= 0:
            a.fail("big_shields: %s's tag is not there once" % shield)
        param[at:at + 4] = struct.pack("<I", tags[shield][0])
        with open(os.path.join(out, shield + ".pack.zs"), "wb") as f:
            f.write(a.pack(a.sarc_rebuild(packs[shield], {param_name(shield): bytes(param)})))
    print("big_shields: %s without their tag %#x" % (", ".join(BIG), big))


if __name__ == "__main__":
    main()
