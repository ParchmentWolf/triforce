"""The game's BYML files (version 7, either byte order) read whole and written again, for the build's tools that change one
(scripts/add_anims/fasterquest.py). Ported from OOTRR's (github.com/ootrando/ootrr v0.9.1, MIT: randomizer/game/src/byml.rs):
identical containers are written once and shared, as the game's are, and a map's entries in the game's order.

A node is a (type, value) pair, the type the file's: 0xA0 a string, 0xA1 binary data (bytes), 0xC0 an array (a list of nodes),
0xC1 a map (a list of (key, node) pairs, in the file's order), 0xD0 a bool, 0xD1 an int, 0xD2 a float, 0xD3 a uint, 0xD4 an
int64, 0xD5 a uint64, 0xD6 a double, 0xFF null. parse gives (root, version, big endian)."""
import functools
import struct

MAX_DEPTH = 64


class Error(Exception):
    pass


def parse(b):
    if b[:2] == b"YB":
        be = False
    elif b[:2] == b"BY":
        be = True
    else:
        raise Error("byml: bad magic")
    e = ">" if be else "<"

    def num(o, n=4):
        if o < 0 or o + n > len(b):
            raise Error("byml: truncated or out of range")
        if n == 3:
            x = b[o:o + 3]
            return int.from_bytes(x, "big" if be else "little")
        return struct.unpack_from(e + ("I" if n == 4 else "H"), b, o)[0]

    def wide(o):
        return struct.unpack_from(e + "Q", b, o)[0]

    def table(o):
        if b[o] != 0xC2:
            raise Error("byml: bad table")
        out = []
        for i in range(num(o + 1, 3)):
            a = o + num(o + 4 + 4 * i)
            out.append(b[a:b.index(b"\0", a)].decode("utf-8"))
        return out

    version = num(2, 2)
    ko, so, ro = num(4), num(8), num(12)
    keys = table(ko) if ko else []
    strs = table(so) if so else []

    def node(t, v, d):
        if d > MAX_DEPTH:
            raise Error("byml: nesting too deep")
        if t == 0xA0:
            return (t, strs[v])
        if t == 0xA1:
            return (t, b[v + 4:v + 4 + num(v)])
        if t == 0xC0:
            if b[v] != 0xC0:
                raise Error("byml: bad array")
            n = num(v + 1, 3)
            tys = b[v + 4:v + 4 + n]
            vo = (v + 4 + n + 3) & ~3
            return (t, [node(tys[i], num(vo + 4 * i), d + 1) for i in range(n)])
        if t == 0xC1:
            if b[v] != 0xC1:
                raise Error("byml: bad map")
            out = []
            for i in range(num(v + 1, 3)):
                p = v + 4 + 8 * i
                out.append((keys[num(p, 3)], node(b[p + 3], num(p + 4), d + 1)))
            return (t, out)
        if t == 0xD0:
            return (t, v != 0)
        if t == 0xD1:
            return (t, struct.unpack("<i", struct.pack("<I", v))[0])
        if t == 0xD2:
            return (t, struct.unpack("<f", struct.pack("<I", v))[0])
        if t == 0xD3:
            return (t, v)
        if t == 0xD4:
            return (t, struct.unpack("<q", struct.pack("<Q", wide(v)))[0])
        if t == 0xD5:
            return (t, wide(v))
        if t == 0xD6:
            return (t, struct.unpack("<d", struct.pack("<Q", wide(v)))[0])
        if t == 0xFF:
            return (t, None)
        raise Error("byml: unsupported node type %#x" % t)

    if not ro:
        return None, version, be
    if b[ro] not in (0xC0, 0xC1):
        raise Error("byml: root is not a container")
    return node(b[ro], ro, 0), version, be


def _fold(s):
    return [(2 if c.isalpha() else 1 if c in "0123456789" else 0, c.lower()) for c in s]


def _order(m):
    def cmp(a, b):
        fa, fb = _fold(m[a][0]), _fold(m[b][0])
        if fa != fb:
            return -1 if fa < fb else 1
        ka, kb = m[a][0], m[b][0]
        return 0 if ka == kb else (1 if ka < kb else -1)   # (then the key, last first)
    return sorted(range(len(m)), key=functools.cmp_to_key(cmp))


def _wide_bits(t, x):
    if t == 0xD4:
        return struct.unpack("<Q", struct.pack("<q", x))[0]
    if t == 0xD6:
        return struct.unpack("<Q", struct.pack("<d", x))[0]
    return x


def write(root, version=7, be=False):
    e = ">" if be else "<"
    keys, strs = set(), set()

    def collect(n):
        t, v = n
        if t == 0xA0:
            strs.add(v)
        elif t == 0xC0:
            for x in v:
                collect(x)
        elif t == 0xC1:
            for k, x in v:
                keys.add(k)
                collect(x)

    if root is not None:
        collect(root)
    keys, strs = sorted(keys, key=lambda s: s.encode("utf-8")), sorted(strs, key=lambda s: s.encode("utf-8"))
    key_at, str_at = {k: i for i, k in enumerate(keys)}, {s: i for i, s in enumerate(strs)}
    ids, shapes = {}, {}

    def ident(n):   # (a container's shape: identical ones share an id)
        t, v = n
        if t == 0xC0:
            key = (0xC0, tuple(ident(x) for x in v))
        elif t == 0xC1:
            key = (0xC1, tuple((k, ident(x)) for k, x in v))
        else:
            return (t, v if not isinstance(v, float) else struct.pack("<d", v))
        nid = shapes.setdefault(key, len(shapes))
        ids[id(n)] = nid
        return (t, nid)

    out = bytearray()

    def p32(v):
        out.extend(struct.pack(e + "I", v & 0xFFFFFFFF))

    def p24(v):
        out.extend(v.to_bytes(4, "big" if be else "little")[1:] if be else v.to_bytes(4, "little")[:3])

    def set32(at, v):
        struct.pack_into(e + "I", out, at, v & 0xFFFFFFFF)

    def pad4():
        out.extend(b"\0" * (-len(out) % 4))

    def table(v):
        at = len(out)
        out.append(0xC2)
        p24(len(v))
        offs = len(out)
        for _ in range(len(v) + 1):
            p32(0)
        for i, s in enumerate(v):
            set32(offs + 4 * i, len(out) - at)
            out.extend(s.encode("utf-8") + b"\0")
        set32(offs + 4 * len(v), len(out) - at)
        pad4()

    if root is not None:
        ident(root)
    out.extend(b"BY" if be else b"YB")
    out.extend(struct.pack(e + "H", version))
    for _ in range(3):
        p32(0)
    ko = so = 0
    if keys:
        ko = len(out)
        table(keys)
    if strs:
        so = len(out)
        table(strs)
    wides = {}

    def gather(n):
        t, v = n
        if t in (0xD4, 0xD5, 0xD6):
            k = (t, _wide_bits(t, v))
            if k not in wides:
                wides[k] = None
        elif t == 0xC0:
            for x in v:
                gather(x)
        elif t == 0xC1:
            for i in _order(v):
                gather(v[i][1])

    if root is not None:
        gather(root)
    pad4()
    for k in list(wides):
        wides[k] = len(out)
        out.extend(struct.pack(e + "Q", k[1]))
    seen = {}

    def emit(n):
        t, v = n
        if t == 0xFF:
            return t, 0
        if t == 0xD0:
            return t, int(bool(v))
        if t in (0xD1, 0xD3):
            return t, v & 0xFFFFFFFF
        if t == 0xD2:
            return t, struct.unpack("<I", struct.pack("<f", v))[0]
        if t in (0xD4, 0xD5, 0xD6):
            return t, wides[(t, _wide_bits(t, v))]
        if t == 0xA0:
            return t, str_at[v]
        if t == 0xA1:
            pad4()
            at = len(out)
            p32(len(v))
            out.extend(v)
            pad4()
            return t, at
        nid = ids[id(n)]
        if nid in seen:
            return t, seen[nid]
        pad4()
        at = len(out)
        seen[nid] = at
        out.append(t)
        p24(len(v))
        if t == 0xC0:
            tys = len(out)
            out.extend(b"\0" * len(v))
            pad4()
            slots = len(out)
            for _ in v:
                p32(0)
            for i, x in enumerate(v):
                xt, xv = emit(x)
                out[tys + i] = xt
                set32(slots + 4 * i, xv)
            return t, at
        if len({k for k, _ in v}) != len(v):
            raise Error("byml: duplicate map key")
        slots = len(out)
        for _ in v:
            p32(0)
            p32(0)
        for i in _order(v):
            k, x = v[i]
            xt, xv = emit(x)
            kb = key_at[k]
            out[slots + 8 * i:slots + 8 * i + 4] = bytes([kb >> 16 & 0xFF, kb >> 8 & 0xFF, kb & 0xFF, xt]) if be else \
                bytes([kb & 0xFF, kb >> 8 & 0xFF, kb >> 16 & 0xFF, xt])
            set32(slots + 8 * i + 4, xv)
        return t, at

    ro = 0
    if root is not None:
        if root[0] not in (0xC0, 0xC1):
            raise Error("byml: root must be a container")
        ro = emit(root)[1]
    set32(4, ko)
    set32(8, so)
    set32(12, ro)
    return bytes(out)


def get(node, key):
    """a map's value by its key, None none"""
    if node and node[0] == 0xC1:
        for k, v in node[1]:
            if k == key:
                return v
    return None
