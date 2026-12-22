"""Cheats' Timeless Equipment: each Link's missing animations and items lent by the other, made at build time from this game's own clips:
python lend_anims.py <out> --romfs <romfs>

The two Links run the same command graph, but each one's animation files hold his own age's clips alone: young Link has none of
the boots', bow's, Hookshot's, hammer's or long sword's, the adult none of the slingshot's, boomerang's or Deku Stick's, and an
action with no clip ends at once (a walk with no clip does not move him). Here each clip one has and the other lacks is written
into Model/Triforce_Lent_<from>_<part>.anim.bfres.zs with its lengths made the borrower's: a bone's place times his bone's length
over the lender's, the turns as they are (the two skeletons' bones point the same way). Its project is registered first in the
borrower's AnimationParam: of clips with one name the last project's plays, so his own are never replaced. The events (an arrow let
go, a footstep) are the lender's file under the lent project's name.

Playable Linkle's mod brings young Link's pack with clips of its own names, fitted from his skeleton to hers. For her the lent projects
are fitted so too: LINKLE's AnimationParam, hers with them first, is made here from the names alone, and host/mods.c puts it into
her pack while her mod is on (linkle_packs_make).

Output: <out>/timeless/romfs. host/mods.c gives the game Link's pack here only while the row is on (timeless_romfs), each time it
loads one: with it off the game loads what the console does."""
import argparse
import concurrent.futures
import os
import re
import shutil
import struct
import sys

import zstandard

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))   # (the build runs its tools with -I)
import add_anims as a  # noqa: E402

PARTS = ("01", "02", "02_H", "03", "04", "Cba")   # (02_H the adult's alone: the Hover Boots, the Hookshot, the hammer and riding)
# (not lent: riding, songs, scenes, doors and stairs sized to one Link, and idling: nothing he wears or uses asks for them)
KEPT = re.compile(r"Horse|Ocarina|^Evt_|^Demo_|^Dm_|^Door|^Stair_|^Wait_Service|^Fishing_|^Voice_|_Facial|^Pose_Ruto")
# ((Triforce) the bow's and the slingshot's are lent too: Mechanics > Items' Bow as Child, Slingshot as Adult has each age wield the
# other's; with it off each draws his own for the other's as before (host/radial_menu_game.c timeless_ranged) and they go unplayed)
# young Link holds the long sword as the N64's did a grown man's: upside down, turned over between his two hands on its handle (the N64
# menu's figure has it so too: gpu/vk/link_preview.cpp)
UPENDED = {"Child": ("LSword", "Weapon_L", -0.1)}
ROOT_STEP = {"Child": 0.83, "Adult": 1.2}   # (the borrower's own run over the lender's, a frame: Move_Run)


LINKLE = "Component/AnimationParam/Player_Linkle_Child.engine__component__AnimationParam.bgyml"
LINKLE_CLIPS = ("Demo", "01", "02", "03", "04", "Cba")


def linkle_param(projects, version):
    """young Linkle's AnimationParam: the lent projects, then her own, each fitted to her from its skeleton file"""
    names = projects + ["Linkl__Child_%s_Animation" % c for c in LINKLE_CLIPS]
    return a.byml_write({"AnimationResources": [{"IsRetarget": (0xD0, 1), "ModelProjectName": n, "RetargetModel": "Skeleton"} for n in names]}, version)


def rest_lengths(rom, age):
    """Link's bones' rest places' lengths (his model's skeleton: +0x10 its bones, 0x58 each: the name, +0x4c the place)"""
    d = rom.read("Model/Player_%s.Player_%s.bfres.zs" % (age, age))
    sk = d.index(b"FSKL")
    at, n = struct.unpack_from("<Q", d, sk + 0x10)[0], struct.unpack_from("<H", d, sk + 0x38)[0]
    out = {}
    for i in range(n):
        s, = struct.unpack_from("<Q", d, at + 0x58 * i)
        x, y, z = struct.unpack_from("<3f", d, at + 0x58 * i + 0x4C)
        out[d[s + 2:s + 2 + struct.unpack_from("<H", d, s)[0]].decode()] = (x * x + y * y + z * z) ** 0.5
    return out


# What Link keeps ready to draw (his ActorHolderParam) and what he throws or shoots (his ShooterParam), by age: an item whose actor is
# not among them is never drawn. The other age's are put in: {borrower: (the holder's entries, the shooter's actors)}
# ((Triforce) and each age's ranged weapon and its shot: the bow and its arrow for young Link, the slingshot and its seed for the adult)
HELD = {"Child": (("Item_Hammer", "Item_Hookshot", "Item_Longshot", "Weapon_Range_Bow"),
                  ("Shootable_Hook", "Shootable_HookLong", "PlayerShockWave", "NormalArrow")),
        "Adult": (("Item_DekuStick", "Weapon_Range_SlingShot"), ("Weapon_Boomerang", "Shootable_DekuSeed"))}
HOLDER = "Component/ActorHolderParam/Player_%s.game__component__ActorHolderParam.bgyml"
SHOOTER = {"Child": "Component/ShooterParam/Player_Child.game__component__ShooterParam.bgyml",
           "Adult": "Component/ShooterParam/Player.game__component__ShooterParam.bgyml"}


def pack_file(b, name):
    """a file of the SARC b"""
    hl, = struct.unpack_from("<H", b, 4)
    data_at, = struct.unpack_from("<I", b, 12)
    n, = struct.unpack_from("<H", b, hl + 6)
    names = hl + 12 + 16 * n + 8
    for i in range(n):
        _, attr, start, end = struct.unpack_from("<IIII", b, hl + 12 + 16 * i)
        o = names + (attr & 0xFFFFFF) * 4
        if b[o:b.index(b"\0", o)] == name.encode():
            return b[data_at + start:data_at + end]
    a.fail("Link's pack has no " + name)


def hold(lender_pack, pack_bytes, lender, borrower):
    """the borrower's pack with the lender's items in his holder and his shooter, and {file: the bytes it grew}"""
    held, shot = HELD[borrower]
    actor = "Work/Actor/%s.engine__actor__ActorParam.gyml"
    new, grown = {}, {}
    for name, theirs in ((HOLDER % borrower, HOLDER % lender), (SHOOTER[borrower], SHOOTER[lender])):
        old = pack_file(pack_bytes, name)
        (root, version), (other, _) = a.byml_read(old), a.byml_read(pack_file(lender_pack, theirs))
        if "ActorHoldSettings" in root:
            for k in held:
                root["ActorHoldSettings"][k] = other["ActorHoldSettings"][k]
        else:
            have = {e["Actor"] for e in root["ShootableActorSettings"]}
            lent = {e["Actor"]: e for e in other["ShootableActorSettings"]}
            root["ShootableActorSettings"] += [lent[actor % s] for s in shot if actor % s not in have]
        new[name] = a.byml_write(root, version)
        if a.byml_read(new[name])[0] != root:
            a.fail(name + " did not read back as written")
        grown[name] = len(new[name]) - len(old)
    return a.sarc_rebuild(pack_bytes, new), grown


def lengths(lender, borrower, step):
    """{bone: how much longer the borrower's is}, the whole body's for a bone with no length of its own or not his"""
    body = borrower["Skl_Root"] / lender["Skl_Root"]
    out = {b: borrower[b] / n if n > 1e-3 and borrower.get(b, 0) > 1e-3 else body for b, n in lender.items()}
    out["Root"] = step
    return out


def lend(rom, romfs, lender, borrower):
    """({file: bytes}, the borrower's pack's growth {its AnimationParam: bytes}, what was lent) """
    scale = lengths(rest_lengths(rom, lender), rest_lengths(rom, borrower), ROOT_STEP[borrower])
    name = "Model/Player_%s_%s_Animation.anim.bfres.zs"
    def parts(age, names):
        return {p: a.Bfres(rom.read(name % (age, p))) for p in names if os.path.exists(os.path.join(romfs, name % (age, p)))}
    src = parts(lender, PARTS)
    own = {c for f in parts(borrower, PARTS + ("Demo",)).values() for c in f.clips}
    files, projects, told = {}, [], 0
    for p in src:
        clips = [(c, src[p], at, {}) for c, at in sorted(src[p].clips.items()) if c not in own and not KEPT.search(c)]
        if not clips:
            continue
        project = "Triforce_Lent_%s_%s" % (lender, p)
        files["Model/%s.anim.bfres.zs" % project] = a.build_bfres(project, clips, scale, {c[0]: UPENDED[borrower][1:] for c in clips if borrower in UPENDED and UPENDED[borrower][0] in c[0]})
        files["AnimationEvent/Animation/%s.anim.baev.zs" % project] = rom.read(
            "AnimationEvent/Animation/Player_%s_%s_Animation.anim.baev.zs" % (lender, p))
        projects.append(project)
        told += len(clips)
    return files, projects, told


def main():
    p = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    p.add_argument("out")
    p.add_argument("--romfs", required=True)
    args = p.parse_args()
    rom = a.Romfs(args.romfs)
    out = os.path.join(args.out, "timeless", "romfs")
    shutil.rmtree(os.path.join(args.out, "timeless"), ignore_errors=True)
    under = [os.path.join(args.out, f, "romfs") for f in ("netplay", "add_anims")]   # (their size tables and Link's pack under ours)
    files, grown = {}, {}
    for lender, borrower in (("Adult", "Child"), ("Child", "Adult")):
        new, projects, told = lend(rom, args.romfs, lender, borrower)
        files.update(new)
        rel = "Pack/Actor/Player_%s.pack.zs" % borrower
        made = next((os.path.join(u, *rel.split("/")) for u in under if os.path.exists(os.path.join(u, *rel.split("/")))), None)
        if made:
            with open(made, "rb") as f:
                pack_bytes = zstandard.ZstdDecompressor().decompressobj().decompress(f.read())
        else:
            pack_bytes = rom.read(rel, b"pack.zsdic")
        growth = 0
        for project in reversed(projects):   # (each put first)
            pack_bytes, param, more = a.register(pack_bytes, project, borrower, first=True)
            growth += more
        grown[param] = growth
        files[rel], more = hold(rom.read("Pack/Actor/Player_%s.pack.zs" % lender, b"pack.zsdic"), pack_bytes, lender, borrower)
        grown.update(more)
        if borrower == "Child":
            files[LINKLE + ".zs"] = linkle_param(projects, a.byml_read(pack_file(pack_bytes, param))[1])
        print("lend_anims: %s: %d of the %s's clips" % (borrower, told, lender.lower()), flush=True)
    sizes = {(rel[:-3] if rel.endswith(".zs") else rel): a.room(len(data)) for rel, data in files.items()}
    sizes[LINKLE] = 32 << 10   # (read from her pack into a heap of its own: not a file's room)
    name, table = a.size_table_base(args.out, args.romfs, under)
    files["System/Resource/" + name] = a.restbl_raise(table, sizes, grown)

    def write(item):
        rel, data = item
        dst = os.path.join(out, *rel.split("/"))
        os.makedirs(os.path.dirname(dst), exist_ok=True)
        with open(dst, "wb") as f:
            f.write(zstandard.ZstdCompressor(level=9, write_content_size=True).compress(bytes(data)))
    with concurrent.futures.ThreadPoolExecutor(4) as pool:
        list(pool.map(write, files.items()))


if __name__ == "__main__":
    main()
