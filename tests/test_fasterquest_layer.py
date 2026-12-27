"""FasterQuest's Skips over a file below them (host/mods.c fasterquest_layer, our OOTRR patch's fq-layer: 02-fasterquest-layer):
the program makes each file's rows in the order the game asks for them (host/mods.c's fasterquest_files, scripts/add_anims/
fasterquest.py's FILES), the game gives a copy made over the file below first, and the file below as it is where none was made."""
import pathlib
import re
import sys
import unittest

ROOT = pathlib.Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "scripts" / "add_anims"))
import fasterquest  # noqa: E402

PATCH = ROOT / "scripts" / "rando" / "ootrr_patches" / "02-fasterquest-layer.patch"


def c_rows():
    mods = (ROOT / "host" / "mods.c").read_text(encoding="utf-8")
    body = mods[mods.index("fasterquest_files[] = {"):]
    body = body[:body.index("};")]
    return {k: len(re.findall(r"HOS_OPT_\w+", rest)) for k, rest in re.findall(r'\{"([^"]+)", \{([^}]*)\}', body)}


def rust_rows():
    added = "\n".join(l[1:] for l in PATCH.read_text(encoding="utf-8").splitlines() if l.startswith("+"))
    files = added[added.index("fn files()"):]
    files = files[:files.index("\n}\n")]
    consts = dict(re.findall(r'const (\w+): &str = "([^"]+)"', added))
    out = {}
    for name, rows in re.findall(r'\((\w+|"[^"]+"), vec!\[([^\]]*)\]\)', files):
        rel = name.strip('"') if name.startswith('"') else consts[name]
        out[rel.lower()] = len([r for r in rows.split(",") if r.strip()])
    return out, added


class FasterQuestLayer(unittest.TestCase):
    def test_rows_agree(self):
        c = c_rows()
        rust, added = rust_rows()
        py = {rel.lower(): len(rows) for rel, (rows, _) in fasterquest.FILES.items()}
        self.assertEqual(rust, py)   # (each file's rows, in FILES' order: one mask means one thing to both)
        for rel, n in py.items():
            self.assertEqual(c.get(rel), n, rel)
        story = {k for k in c if k not in py}
        self.assertEqual(len(story), 12)
        self.assertEqual(sum(1 for k in story if "melodyget" in k), 6)   # (OOTRR's SHEIK_CUTS: the six song scenes)
        for name in ("BRIDGE_FILE", "GIFT_FILE", "RIVER_FILE", "ARRIVE_FILE", "ARROWS_FILE", "DOOR_FILE"):
            self.assertIn("ss::%s" % name, added)

    def test_game_side(self):
        mods = (ROOT / "host" / "mods.c").read_text(encoding="utf-8")
        body = mods[mods.index("static int fasterquest_romfs("):]
        body = body[:body.index("\n}\n")]
        self.assertLess(body.index("fasterquest_over[0]"), body.index("if (e) return 0;"))   # (made over the file below: first)
        self.assertLess(body.index("if (e) return 0;"), body.index("fasterquest_root, mask, rel"))   # (none made: the file below)
        self.assertIn('"fq-layer"', mods)
        self.assertIn("fasterquest_layer();", mods)
        self.assertIn('Some("fq-layer") => fq_layer::run', PATCH.read_text(encoding="utf-8"))
        seed = (ROOT / "host" / "rando_seed.c").read_text(encoding="utf-8")
        for f in ("int hos_rando_run(", "int hos_rando_tool("):
            self.assertIn(f, seed)


if __name__ == "__main__":
    unittest.main()
