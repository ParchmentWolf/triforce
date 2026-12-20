"""Timeless Equipment with Playable Linkle on (scripts/add_anims/lend_anims.py linkle_param, host/mods.c linkle_packs_make): young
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
        make = mods[mods.index("static void linkle_packs_make(void)"):]
        for name in (lend.LINKLE, lend.HOLDER % "Child", lend.HOLDER % "Adult", lend.SHOOTER["Child"], lend.SHOOTER["Adult"]):
            self.assertIn('"%s"' % name, make)
        for part in lend.PARTS:   # (a skeleton for each lent project)
            self.assertIn('"%s"' % part.lower(), make)
        body = mods[mods.index("static int timeless_romfs("):]
        self.assertLess(body.index("if (!on) return 0;"), body.index("linkle_packs[child]), 1"))   # (off: the mod's own, as the console's Link)


if __name__ == "__main__":
    unittest.main()
