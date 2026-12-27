"""Timeless Equipment with Playable Linkle on (scripts/add_anims/lend_anims.py linkle_param, host/mods.c lent_packs_make): young
Linkle's AnimationParam lists the lent projects first, each fitted to her, then her mod's own; her packs are given while the row is on
alone; and what is taken into them is what lend_anims.py puts into Link's."""
import pathlib
import sys
import unittest

ROOT = pathlib.Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "scripts" / "add_anims"))
import add_anims as a  # noqa: E402
import lend_anims as lend  # noqa: E402


class LendLinkle(unittest.TestCase):
    def test_param(self):
        root, version = a.byml_read(lend.linkle_param(["Triforce_Lent_Adult_02"], 7))
        self.assertEqual(version, 7)
        res = root["AnimationResources"]
        self.assertEqual([r["ModelProjectName"] for r in res],
                         ["Triforce_Lent_Adult_02"] + ["Linkl__Child_%s_Animation" % c for c in ("Demo", "01", "02", "03", "04", "Cba")])
        for r in res:
            self.assertEqual((r["IsRetarget"], r["RetargetModel"]), ((0xD0, 1), "Skeleton"))

    def test_host(self):
        mods = (ROOT / "host" / "mods.c").read_text(encoding="utf-8")
        make = mods[mods.index("static void lent_packs_make(void)"):]
        make = make[:make.index("\n}\n")]
        self.assertIn('"%s"' % lend.LINKLE, mods)   # (young Linkle's AnimationParam: the one lend_anims.py made for her)
        self.assertIn("memcmp(gd, td, tdn)", make)   # (each file lend_anims.py changed from the game's own, taken from timeless/)
        for part in lend.PARTS:   # (a skeleton for each lent project)
            self.assertIn('"%s"' % part.lower(), mods[mods.index("static void lent_packs_make(void)"):])
        self.assertIn('strstr(e->host, "add_anims")', make)   # (the game's own Link or add_anims': timeless/'s own pack)
        self.assertNotIn("e->seed) continue", make)   # (a seed's pack is one below too)
        body = mods[mods.index("static int timeless_romfs("):]
        self.assertLess(body.index("if (!on) return 0;"), body.index("lent_packs[child]), 1"))   # (off: the pack below, as the console's Link)

    def test_shields_and_dictionaries(self):
        mods = (ROOT / "host" / "mods.c").read_text(encoding="utf-8")
        body = mods[mods.index("static int big_shields_romfs("):]
        body = body[:body.index("\n}\n")]
        self.assertIn("shield_packs[k]", body)   # (a pack below: the one made over it)
        self.assertLess(body.index("HOS_OPT_CHILD_BIG_SHIELD"), body.index("shield_packs[k]), 1"))
        self.assertIn("shield_packs_make();", mods)
        un = mods[mods.index("static uint8_t *unzs_file("):]
        self.assertIn("ZSTD_getDictID_fromFrame", un[:un.index("\n}\n")])   # (the game's packs, a mod's or a seed's: its dictionaries)
        serve = mods[mods.index("int hos_mods_romfs("):]
        for f in ("timeless_romfs(rel, key, e,", "big_shields_romfs(rel, key, e,", "fasterquest_romfs(rel, key, e,"):
            self.assertIn(f, serve)

if __name__ == "__main__":
    unittest.main()
