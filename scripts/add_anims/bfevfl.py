"""The game's event flows (Event/EventFlow/<name>.bfevfl.zs, BFEVFL): read whole and written again, for the build's tools that
change one (scripts/add_anims/fasterquest.py). Ported from OOTRR's (github.com/ootrando/ootrr v0.9.1, MIT:
randomizer/game/src/bfevfl: rd.rs, dic.rs, cont.rs, actor.rs, flow.rs, tl.rs, wr.rs, bfevfl.rs). Every one of the game's flow
files is written again byte for byte as it was read.

A file: its flows, each with its actors (their actions and queries by name), its events and its entry points. An event is a
dict {"name", "kind", ...}: kind "action" (next, actor, act, params), "switch" (actor, query, cases, params), "fork" (join,
forks), "join" (next), "sub" (next, params, flow, entry), "subswitch" (cases, params, flow, entry) or "label" (hash). Events
point at each other by index, NONE none. Parameters are a list of (name, value) pairs, a value a (type, data) pair as the file
types it: 0 an argument's name, 2 an int, 3 a bool (its raw word), 4 a float, 5 a string, 7 ints, 8 bools, 9 floats, 10
strings, 12 an actor (name, sub name), 13 a key (two strings). Pointers are offsets from the file's start; the strings are a
pool after the data; a relocation table lists every pointer."""
import struct

NONE = 0xFFFF
MAGIC = b"BFEVFL\0\0"


class Error(Exception):
    pass


# ---- reading

class Rd:
    def __init__(self, b):
        self.b = b

    def bytes(self, o, n):
        if o < 0 or o + n > len(self.b):
            raise Error("bfevfl: truncated or out of range")
        return self.b[o:o + n]

    def u8(self, o):
        return self.bytes(o, 1)[0]

    def u16(self, o):
        return struct.unpack("<H", self.bytes(o, 2))[0]

    def u32(self, o):
        return struct.unpack("<I", self.bytes(o, 4))[0]

    def f32(self, o):
        return struct.unpack("<f", self.bytes(o, 4))[0]

    def ptr(self, o):
        return struct.unpack("<Q", self.bytes(o, 8))[0]

    def pstr(self, o):
        n = self.u16(o)
        return self.bytes(o + 2, n).decode("utf-8")

    def sref(self, o):
        p = self.ptr(o)
        if not p:
            raise Error("bfevfl: null string pointer")
        return self.pstr(p)


def dic_read(r, o):
    if r.bytes(o, 4) != b"DIC ":
        raise Error("bfevfl: missing DIC magic")
    return [r.sref(o + 8 + 16 * i + 8) for i in range(1, r.u32(o + 4) + 1)]


def item_read(r, o):
    t, n, d = r.u8(o), r.u16(o + 2), o + 0x10
    if t == 0:
        return (0, r.sref(d))
    if t == 2:
        return (2, struct.unpack("<i", r.bytes(d, 4))[0])
    if t == 3:
        return (3, r.u32(d))
    if t == 4:
        return (4, r.f32(d))
    if t == 5:
        return (5, r.sref(d))
    if t == 7:
        return (7, list(struct.unpack("<%di" % n, r.bytes(d, 4 * n))))
    if t == 8:
        return (8, [r.u32(d + 4 * i) for i in range(n)])
    if t == 9:
        return (9, [r.f32(d + 4 * i) for i in range(n)])
    if t == 10:
        return (10, [r.sref(d + 8 * i) for i in range(n)])
    if t in (12, 13):
        return (t, (r.sref(d), r.sref(d + 8)))
    raise Error("bfevfl: unsupported container item type %d" % t)


def cont_read(r, o):
    if not o:
        return None
    if r.u8(o) != 1:
        raise Error("bfevfl: params block is not a container")
    keys = dic_read(r, r.ptr(o + 8))
    if len(keys) != r.u16(o + 2):
        raise Error("bfevfl: container key count mismatch")
    return [(k, item_read(r, r.ptr(o + 0x10 + 8 * i))) for i, k in enumerate(keys)]


def actor_read(r, o):
    ap, qp, pp, ac, qc = r.ptr(o + 0x18), r.ptr(o + 0x20), r.ptr(o + 0x28), r.u16(o + 0x30), r.u16(o + 0x32)
    return {"name": r.sref(o), "sub": r.sref(o + 8), "arg": r.sref(o + 16), "actions": [r.sref(ap + 8 * i) for i in range(ac)],
            "queries": [r.sref(qp + 8 * i) for i in range(qc)], "params": cont_read(r, pp), "ep": r.u16(o + 0x34),
            "cut": r.u16(o + 0x36)}


def cases_read(r, p, n):
    return [] if not p else [(r.u32(p + 8 * i), r.u16(p + 8 * i + 4)) for i in range(n)]


def event_read(r, e):
    t, w0, w1, w2 = r.u8(e + 8), r.u16(e + 0x0A), r.u16(e + 0x0C), r.u16(e + 0x0E)
    p10, p18 = r.ptr(e + 0x10), r.ptr(e + 0x18)
    if t == 0:
        v = {"kind": "action", "next": w0, "actor": w1, "act": w2, "params": cont_read(r, p10)}
    elif t == 1:
        v = {"kind": "switch", "actor": w1, "query": w2, "cases": cases_read(r, p18, w0), "params": cont_read(r, p10)}
    elif t == 2:
        v = {"kind": "fork", "join": w1, "forks": [r.u16(p10 + 2 * i) for i in range(w0)]}
    elif t == 3:
        v = {"kind": "join", "next": w0}
    elif t == 4:
        v = {"kind": "sub", "next": w0, "params": cont_read(r, p10), "flow": r.sref(e + 0x18), "entry": r.sref(e + 0x20)}
    elif t == 5:
        v = {"kind": "subswitch", "cases": cases_read(r, p18, w0), "params": cont_read(r, p10), "flow": r.sref(e + 0x20),
             "entry": r.sref(e + 0x28)}
    elif t == 6:
        v = {"kind": "label", "hash": r.u32(e + 0x0C)}
    else:
        raise Error("bfevfl: unknown event kind %d" % t)
    v["name"] = r.sref(e)
    return v


def entry_read(r, e, name):
    sp, dp, vp, sc, vc = r.ptr(e), r.ptr(e + 8), r.ptr(e + 0x10), r.u16(e + 0x18), r.u16(e + 0x1A)
    vars_ = []
    if vc:
        names = dic_read(r, dp)
        if len(names) != vc:
            raise Error("bfevfl: variable definition count mismatch")
        vars_ = [(n, r.bytes(vp + 16 * i, 16)) for i, n in enumerate(names)]
    return {"name": name, "subs": [r.u16(sp + 2 * i) for i in range(sc)], "vars": vars_, "main": r.u16(e + 0x1C),
            "pad": r.u16(e + 0x1E)}


def flow_read(r, o):
    if r.bytes(o, 4) != b"EVFL":
        raise Error("bfevfl: missing EVFL magic")
    na, ne, nep = r.u16(o + 0x10), r.u16(o + 0x16), r.u16(o + 0x18)
    ap, ep, dp, xp = r.ptr(o + 0x28), r.ptr(o + 0x30), r.ptr(o + 0x38), r.ptr(o + 0x40)
    names = dic_read(r, dp) if dp else []
    if len(names) != nep:
        raise Error("bfevfl: entry point count mismatch")
    return {"name": r.sref(o + 0x20), "actors": [actor_read(r, ap + 0x38 * i) for i in range(na)],
            "events": [event_read(r, ep + 0x30 * i) for i in range(ne)],
            "entries": [entry_read(r, xp + 0x20 * i, n) for i, n in enumerate(names)]}


def tl_read(r, o):
    """a timeline (TLIN): its actors, clips (start, dur, actor, act, flags, params), one-shots (time, actor, act, params), triggers
    (clip, kind, pad: two a clip), subtimelines' names, cuts (start, x4, name, params) and its own params"""
    if r.bytes(o, 4) != b"TLIN":
        raise Error("bfevfl: missing TLIN magic")
    na, ncl, nos, nsub, ncut = r.u16(o + 0x14), r.u16(o + 0x18), r.u16(o + 0x1A), r.u16(o + 0x1C), r.u16(o + 0x1E)
    ap, clp, osp, trp, sp, cp = (r.ptr(o + x) for x in (0x28, 0x30, 0x38, 0x40, 0x48, 0x50))
    clips = [{"start": r.f32(c), "dur": r.f32(c + 4), "actor": r.u16(c + 8), "act": r.u16(c + 10), "flags": r.u32(c + 12),
              "params": cont_read(r, r.ptr(c + 0x10))} for c in (clp + 0x18 * i for i in range(ncl))]
    shots = [{"time": r.f32(c), "actor": r.u16(c + 4), "act": r.u16(c + 6), "params": cont_read(r, r.ptr(c + 0x10))}
             for c in (osp + 0x18 * i for i in range(nos))]
    trigs = [(r.u16(trp + 4 * i), r.u8(trp + 4 * i + 2), r.u8(trp + 4 * i + 3)) for i in range(ncl * 2)] if trp else []
    cuts = [{"start": r.f32(c), "x4": r.u32(c + 4), "name": r.sref(c + 8), "params": cont_read(r, r.ptr(c + 0x10))}
            for c in (cp + 0x18 * i for i in range(ncut))]
    return {"name": r.sref(o + 0x20), "dur": r.f32(o + 0x10), "actors": [actor_read(r, ap + 0x38 * i) for i in range(na)],
            "clips": clips, "shots": shots, "trigs": trigs, "subs": [r.sref(sp + 8 * i) for i in range(nsub)], "cuts": cuts,
            "params": cont_read(r, r.ptr(o + 0x58))}


def parse(b):
    """a BFEVFL's bytes as a dict {ver, bom, shift, pad, name, flows, tls}"""
    r = Rd(b)
    if r.bytes(0, 8) != MAGIC:
        raise Error("bfevfl: bad magic")
    nf, nt, fp, tp = r.u16(0x20), r.u16(0x22), r.ptr(0x28), r.ptr(0x38)
    name_at = r.u32(0x10)
    return {"ver": r.bytes(8, 4), "bom": r.u16(12), "shift": r.u8(14), "pad": r.u8(15), "name": r.pstr(name_at - 2),
            "flows": [flow_read(r, r.ptr(fp + 8 * i)) for i in range(nf)], "tls": [tl_read(r, r.ptr(tp + 8 * i)) for i in range(nt)]}


# ---- writing

def skey(s):
    """the string pool's order: by the string's bits from its end"""
    v = []
    for c in reversed(s.encode("utf-8")):
        v.extend((c >> i) & 1 for i in range(8))
    while v and v[-1] == 0:
        v.pop()
    return v or [0]


class Wr:
    def __init__(self):
        self.b = bytearray()
        self.slots = []
        self.refs = []   # (place, string, 1 a 32-bit header reference to its text)

    def pos(self):
        return len(self.b)

    def align(self, n):
        self.b += b"\0" * (-len(self.b) % n)

    def zeros(self, n):
        self.b += b"\0" * n

    def raw(self, d):
        self.b += d

    def u8(self, v):
        self.b.append(v & 0xFF)

    def u16(self, v):
        if not 0 <= v <= 0xFFFF:
            raise Error("bfevfl: count does not fit in 16 bits")
        self.b += struct.pack("<H", v)

    def u32(self, v):
        self.b += struct.pack("<I", v & 0xFFFFFFFF)

    def u64(self, v):
        self.b += struct.pack("<Q", v)

    def f32(self, v):
        self.b += struct.pack("<f", v)

    def set16(self, at, v):
        struct.pack_into("<H", self.b, at, v)

    def set32(self, at, v):
        struct.pack_into("<I", self.b, at, v)

    def ptr(self, reg):
        s = self.pos()
        self.u64(0)
        if reg:
            self.slots.append(s)
        return s

    def set_ptr(self, slot, target):
        struct.pack_into("<Q", self.b, slot, target)

    def here(self, slot):
        self.set_ptr(slot, self.pos())

    def sref(self, s):
        self.refs.append((self.ptr(True), s, False))

    def href(self, s):
        at = self.pos()
        self.u32(0)
        self.refs.append((at, s, True))

    def pstr(self, s):
        d = s.encode("utf-8")
        self.u16(len(d))
        self.raw(d)
        self.u8(0)
        self.align(2)

    def pool(self):
        order = {"": skey("")}
        m = {"": []}
        for at, s, h in self.refs:
            m.setdefault(s, []).append((at, h))
            order[s] = skey(s)
        start = self.pos()
        self.raw(b"STR ")
        self.u32(0)
        self.u64(0)
        self.u32(len(m) - 1)
        for s in sorted(m, key=lambda k: (order[k], k)):
            off = self.pos()
            for at, h in m[s]:
                if h:
                    self.set32(at, off + 2)
                else:
                    self.set_ptr(at, off)
            self.pstr(s)
        return start

    def reloc(self, data_end):
        self.align(8)
        t = self.pos()
        s = sorted(set(self.slots))
        e, i = [], 0
        while i < len(s):
            base, bits = s[i], 0
            while i < len(s) and s[i] < base + 256:
                if (s[i] - base) % 8:
                    raise Error("bfevfl: unaligned pointer slot")
                bits |= 1 << ((s[i] - base) // 8)
                i += 1
            e.append((base, bits))
        self.raw(b"RELT")
        self.u32(t)
        self.u32(1)
        self.u32(0)
        self.u64(0)
        self.u32(0)
        self.u32(data_end)
        self.u32(0)
        self.u32(len(e))
        for o, bits in e:
            self.u32(o)
            self.u32(bits)
        return t


def _bit(k, i):
    if i < 0:
        return 0
    j = i >> 3
    return (k[len(k) - 1 - j] if j < len(k) else 0) >> (i & 7) & 1


def _first_diff(a, b):
    for j in range(max(len(a), len(b))):
        x = (a[len(a) - 1 - j] if j < len(a) else 0) ^ (b[len(b) - 1 - j] if j < len(b) else 0)
        if x:
            return j * 8 + ((x & -x).bit_length() - 1)
    return None


def dic_tree(keys):
    v = [{"key": b"", "bit": -1, "ch": [0, 0]}]
    for k in keys:
        kb = k.encode("utf-8")
        p, x = 0, v[0]["ch"][0]
        while v[p]["bit"] < v[x]["bit"]:
            p, x = x, v[x]["ch"][_bit(kb, v[x]["bit"])]
        b = _first_diff(kb, v[x]["key"])
        if b is None:
            raise Error("bfevfl: duplicate dictionary key")
        p, x = 0, v[0]["ch"][0]
        while v[p]["bit"] < v[x]["bit"] < b:
            p, x = x, v[x]["ch"][_bit(kb, v[x]["bit"])]
        nid, d = len(v), _bit(kb, b)
        ch = [0, 0]
        ch[d], ch[1 - d] = nid, x
        direction = _bit(kb, v[p]["bit"])
        v.append({"key": kb, "bit": b, "ch": ch})
        v[p]["ch"][direction] = nid
    return [(0xFFFFFFFF if n["bit"] < 0 else n["bit"], n["ch"][0], n["ch"][1]) for n in v]


def dic_write(w, keys):
    w.raw(b"DIC ")
    w.u32(len(keys))
    for i, (b, l, r) in enumerate(dic_tree(keys)):
        w.u32(b)
        w.u16(l)
        w.u16(r)
        w.sref("" if i == 0 else keys[i - 1])


def item_write(w, v):
    t, d = v
    n = len(d) if t in (7, 8, 9, 10) else 2 if t in (12, 13) else 1
    w.u8(t)
    w.u8(0)
    w.u16(n)
    w.u32(0)
    w.u64(0)
    if t == 2:
        w.u32(d & 0xFFFFFFFF)
    elif t == 3:
        w.u32(d)
    elif t == 4:
        w.f32(d)
    elif t in (0, 5):
        at = w.ptr(True)
        w.here(at)
        w.pstr(d)
    elif t == 7:
        for x in d:
            w.u32(x & 0xFFFFFFFF)
    elif t == 8:
        for x in d:
            w.u32(x)
    elif t == 9:
        for x in d:
            w.f32(x)
    elif t == 10:
        at = [w.ptr(True) for _ in d]
        for s, p in zip(d, at):
            w.align(8)
            w.here(p)
            w.pstr(s)
    elif t in (12, 13):
        p0, p1 = w.ptr(True), w.ptr(True)
        w.here(p0)
        w.pstr(d[0])
        w.here(p1)
        w.pstr(d[1])
    else:
        raise Error("bfevfl: unsupported container item type %d" % t)


def cont_write(w, c):
    w.align(8)
    w.u8(1)
    w.u8(0)
    w.u16(len(c))
    w.u32(0)
    dp = w.ptr(True)
    ips = [w.ptr(True) for _ in c]
    w.here(dp)
    dic_write(w, [k for k, _ in c])
    for (_, v), p in zip(c, ips):
        w.align(8)
        w.here(p)
        item_write(w, v)


def event_write(w, v):
    w.sref(v["name"])
    at = w.pos()
    s = [at + 8, at + 16, at + 24, at + 32]
    k = v["kind"]
    if k == "action":
        w.u8(0), w.u8(0), w.u16(v["next"]), w.u16(v["actor"]), w.u16(v["act"])
        w.ptr(v["params"] is not None), w.ptr(False), w.ptr(False), w.ptr(False)
    elif k == "switch":
        w.u8(1), w.u8(0), w.u16(len(v["cases"])), w.u16(v["actor"]), w.u16(v["query"])
        w.ptr(v["params"] is not None), w.ptr(True), w.ptr(False), w.ptr(False)
    elif k == "fork":
        w.u8(2), w.u8(0), w.u16(len(v["forks"])), w.u16(v["join"]), w.u16(0)
        w.ptr(True), w.ptr(False), w.ptr(False), w.ptr(False)
    elif k == "join":
        w.u8(3), w.u8(0), w.u16(v["next"]), w.u16(0), w.u16(0)
        w.ptr(False), w.ptr(False), w.ptr(False), w.ptr(False)
    elif k == "sub":
        w.u8(4), w.u8(0), w.u16(v["next"]), w.u16(0), w.u16(0)
        w.ptr(v["params"] is not None), w.sref(v["flow"]), w.sref(v["entry"]), w.ptr(False)
    elif k == "subswitch":
        w.u8(5), w.u8(0), w.u16(len(v["cases"])), w.u16(0), w.u16(0)
        w.ptr(v["params"] is not None), w.ptr(True), w.sref(v["flow"]), w.sref(v["entry"])
    elif k == "label":
        w.u8(6), w.u8(0), w.u16(0), w.u32(v["hash"])
        w.ptr(False), w.ptr(False), w.ptr(False), w.ptr(False)
    else:
        raise Error("bfevfl: unknown event kind %s" % k)
    return s


def event_write_extra(w, v, s):
    k = v["kind"]
    if k == "fork":
        w.align(8)
        w.here(s[0])
        for f in v["forks"]:
            w.u16(f)
        return
    if k in ("switch", "subswitch") and v["cases"]:
        w.align(8)
        w.here(s[1])
        for val, ev in v["cases"]:
            w.u32(val)
            w.u16(ev)
            w.u16(0)
    if k in ("action", "switch", "sub", "subswitch") and v["params"] is not None:
        w.align(8)
        w.here(s[0])
        cont_write(w, v["params"])


def actor_write_head(w, a):
    w.sref(a["name"]), w.sref(a["sub"]), w.sref(a["arg"])
    s = [w.ptr(True), w.ptr(True), w.ptr(a["params"] is not None)]
    w.u16(len(a["actions"])), w.u16(len(a["queries"])), w.u16(a["ep"]), w.u16(a["cut"])
    return s


def actor_write_extra(w, a):
    off = [0, 0, 0]
    if a["params"] is not None:
        w.align(8)
        off[2] = w.pos()
        cont_write(w, a["params"])
    for names, k in ((a["actions"], 0), (a["queries"], 1)):
        if names:
            w.align(8)
            off[k] = w.pos()
            for x in names:
                w.sref(x)
    return off


def actor_patch(w, s, off):
    for k in range(3):
        if off[k]:
            w.set_ptr(s[k], off[k])


def tl_write(w, t):
    offs = [actor_write_extra(w, a) for a in t["actors"]]
    po = 0
    if t["params"] is not None:
        w.align(8)
        po = w.pos()
        cont_write(w, t["params"])
    w.align(8)
    o = w.pos()
    w.raw(b"TLIN")
    w.u32(0)
    w.u64(0)
    w.f32(t["dur"])
    w.u16(len(t["actors"]))
    w.u16(sum(len(a["actions"]) for a in t["actors"]))
    for n in (len(t["clips"]), len(t["shots"]), len(t["subs"]), len(t["cuts"])):
        w.u16(n)
    w.sref(t["name"])
    hs = [w.ptr(True) for _ in range(6)] + [w.ptr(t["params"] is not None)]
    if po:
        w.set_ptr(hs[6], po)
    if t["actors"]:
        w.align(8)
        w.here(hs[0])
    ah = [actor_write_head(w, a) for a in t["actors"]]
    for s, f in zip(ah, offs):
        actor_patch(w, s, f)
    if t["clips"]:
        w.align(8)
        w.here(hs[1])
    cs = []
    for c in t["clips"]:
        w.f32(c["start"]), w.f32(c["dur"]), w.u16(c["actor"]), w.u16(c["act"]), w.u32(c["flags"])
        cs.append(w.ptr(c["params"] is not None))
    if t["shots"]:
        w.align(8)
        w.here(hs[2])
    ss = []
    for c in t["shots"]:
        w.f32(c["time"]), w.u16(c["actor"]), w.u16(c["act"]), w.u64(0)
        ss.append(w.ptr(c["params"] is not None))
    if t["subs"]:
        w.align(8)
        w.here(hs[4])
        for x in t["subs"]:
            w.sref(x)
    if t["trigs"]:
        w.align(8)
        w.here(hs[3])
        for clip, kind, pad in t["trigs"]:
            w.u16(clip), w.u8(kind), w.u8(pad)
    if t["cuts"]:
        w.align(8)
        w.here(hs[5])
    ks = []
    for c in t["cuts"]:
        w.f32(c["start"]), w.u32(c["x4"]), w.sref(c["name"])
        ks.append(w.ptr(c["params"] is not None))
    for slots, items in ((cs, t["clips"]), (ss, t["shots"]), (ks, t["cuts"])):
        for s, c in zip(slots, items):
            if c["params"] is not None:
                w.align(8)
                w.here(s)
                cont_write(w, c["params"])
    return o


def flow_write(w, f):
    w.align(8)
    o = w.pos()
    w.raw(b"EVFL")
    w.u32(0)
    w.u64(0)
    w.u16(len(f["actors"]))
    w.u16(sum(len(a["actions"]) for a in f["actors"]))
    w.u16(sum(len(a["queries"]) for a in f["actors"]))
    w.u16(len(f["events"]))
    w.u16(len(f["entries"]))
    w.u16(0), w.u16(0), w.u16(0)
    w.sref(f["name"])
    hs = [w.ptr(True) for _ in range(4)]
    if f["actors"]:
        w.align(8)
        w.here(hs[0])
    ah = [actor_write_head(w, a) for a in f["actors"]]
    if f["events"]:
        w.align(8)
        w.here(hs[1])
    eh = [event_write(w, v) for v in f["events"]]
    w.align(8)
    w.here(hs[2])
    dic_write(w, [e["name"] for e in f["entries"]])
    if f["entries"]:
        w.align(8)
        w.here(hs[3])
    xh = []
    for e in f["entries"]:
        xh.append([w.ptr(True), w.ptr(bool(e["vars"])), w.ptr(True)])
        w.u16(len(e["subs"])), w.u16(len(e["vars"])), w.u16(e["main"]), w.u16(e["pad"])
    for v, s in zip(f["events"], eh):
        event_write_extra(w, v, s)
    for a, s in zip(f["actors"], ah):
        actor_patch(w, s, actor_write_extra(w, a))
    for e, s in zip(f["entries"], xh):
        if e["subs"]:
            w.align(8)
            w.here(s[0])
            for x in e["subs"]:
                w.u16(x)
        w.align(8)
        if not e["vars"]:
            w.zeros(24)
            continue
        w.here(s[1])
        dic_write(w, [n for n, _ in e["vars"]])
        w.here(s[2])
        for _, raw in e["vars"]:
            w.raw(raw)
    return o


def write(bf):
    """the file's bytes (as the game's own are laid out)"""
    w = Wr()
    w.raw(MAGIC)
    w.raw(bf["ver"])
    w.u16(bf["bom"])
    w.u8(bf["shift"])
    w.u8(bf["pad"])
    w.href(bf["name"])
    w.u16(0), w.u16(0), w.u32(0), w.u32(0)
    w.u16(len(bf["flows"]))
    w.u16(len(bf["tls"]))
    w.u32(0)
    hs = [w.ptr(True) for _ in range(4)]
    fs = []
    if bf["flows"]:
        w.align(8)
        w.here(hs[0])
        fs = [w.ptr(True) for _ in bf["flows"]]
    w.align(8)
    w.here(hs[1])
    dic_write(w, [f["name"] for f in bf["flows"]])
    ts = []
    if bf["tls"]:
        w.align(8)
        w.here(hs[2])
        ts = [w.ptr(True) for _ in bf["tls"]]
    w.align(8)
    w.here(hs[3])
    dic_write(w, [t["name"] for t in bf["tls"]])
    blocks = []
    for t, s in zip(bf["tls"], ts):
        o = tl_write(w, t)
        w.set_ptr(s, o)
        blocks.append(o)
    for f, s in zip(bf["flows"], fs):
        o = flow_write(w, f)
        w.set_ptr(s, o)
        blocks.append(o)
    w.align(8)
    pool = w.pool()
    for o in blocks:
        w.set32(o + 4, pool - o)
    end = w.pos()
    rel = w.reloc(end)
    w.set16(0x16, blocks[0] if blocks else 0)
    w.set32(0x18, rel)
    w.set32(0x1C, w.pos())
    return bytes(w.b)


# ---- editing helpers

def flow_named(bf, name):
    for f in bf["flows"]:
        if f["name"] == name:
            return f
    raise Error("bfevfl: no flow %s" % name)


def slot(f, actor, name, query=False):
    """(actor index, action or query index) of an actor's action (query), added to the actor (or the actor to the flow) when not there"""
    for i, a in enumerate(f["actors"]):
        if a["name"] == actor and not a["sub"]:
            names = a["queries" if query else "actions"]
            if name not in names:
                names.append(name)
            return i, names.index(name)
    raise Error("bfevfl: flow %s has no actor %s" % (f["name"], actor))
