"""Timeless Equipment's long sword on young Link (scripts/add_anims/lend_anims.py): in each lent long sword clip what Weapon_L
holds is turned end for end about the point between his hands, in its base and its curves; nothing else of the clip changes."""
import math
import os
import struct
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "scripts", "add_anims"))
import add_anims as a  # noqa: E402


def turn(x, y, z):   # (rows: each axis where it points; x first)
    cx, sx, cy, sy, cz, sz = math.cos(x), math.sin(x), math.cos(y), math.sin(y), math.cos(z), math.sin(z)
    return ((cy * cz, cy * sz, -sy), (sx * sy * cz - cx * sz, sx * sy * sz + cx * cz, sx * cy), (cx * sy * cz + sx * sz, cx * sy * sz - sx * cz, cx * cy))


def put(p, r, t):
    return [sum(p[i] * r[i][k] for i in range(3)) + t[k] for k in range(3)]


def bone(f, clip, name):
    at = f.clips[clip]
    for i in range(struct.unpack_from("<H", f.d, at + 0x4C)[0]):
        o = f.q(at + 0x28) + 0x38 * i
        if f.text(f.q(o)) == name:
            base = struct.unpack_from("<10f", f.d, f.q(o + 0x10))
            curves = {}
            for k in range(f.d[o + 0x2E]):
                s = f.q(o + 8) + 0x30 * k
                curves[struct.unpack_from("<I", f.d, s + 0x14)[0]] = struct.unpack_from("<2f", f.d, s + 0x24)
            return base, curves
    return None


def main():
    romfs = sys.argv[1] if len(sys.argv) > 1 else os.path.expanduser("~/.app/pc_port/Triforce/romfs")
    if not os.path.exists(os.path.join(romfs, "Model")):
        print("SKIP: no game files")
        return
    f = a.Bfres(a.Romfs(romfs).read("Model/Player_Adult_02_Animation.anim.bfres.zs"))
    names = [c for c in sorted(f.clips) if "LSword" in c]
    along = -0.1
    clips = [(c, f, f.clips[c], {}) for c in names]
    was = a.Bfres(a.build_bfres("T", clips))
    new = a.Bfres(a.build_bfres("T", clips, None, {c: ("Weapon_L", along) for c in names}))
    assert len(names) > 40
    for c in names:
        for other in ("Wrist_L", "Weapon_R", "Arm_1_L"):
            assert bone(was, c, other) == bone(new, c, other), (c, other)
        (b0, c0), (b1, c1) = bone(was, c, "Weapon_L"), bone(new, c, "Weapon_L")
        r0, r1 = turn(*b0[3:6]), turn(*b1[3:6])
        for p in ((0, 0, 0), (0, 0, 1.5), (0.2, 0.1, -0.5)):
            want = put((p[0], -p[1], 2 * along - p[2]), r0, b0[7:10])
            got = put(p, r1, b1[7:10])
            assert max(abs(x - y) for x, y in zip(want, got)) < 1e-4, (c, p, want, got)
        assert c0.keys() == c1.keys()
        for t in c0:
            more = math.pi if t == 0x20 else b1[7 + (t - 0x10) // 4] - b0[7 + (t - 0x10) // 4] if t in (0x10, 0x14, 0x18) else 0
            assert c0[t][0] == c1[t][0] and abs(c1[t][1] - c0[t][1] - more) < 1e-4, (c, hex(t))
    print("ok: %d long sword clips upended" % len(names))


if __name__ == "__main__":
    main()
