"""The Randomizer page's rows (gpu/vk/rando_rows.h, scripts/rando/rando_rows.py; no game).

- rando_rows.h is what the script makes of the OOTRR settings list kept beside it (made, not edited by hand);
- every row's key is rr_ and an OOTRR id, each once, and none is a key of the game's own rows (randomizer_options.ini holds
  them: vk_menu.cpp rando_row); each row's value starts in its range;
- the settings' ids for the host are past NetPlay's: HOS_OPT_RANDO_BASE 16384, and kCount of them under 32768;
- the menu: the Randomizer page (TAB_RANDO) opened by Gameplay's Game Modes row, hidden while there are no rows; the rows in
  their own file, read and written apart from triforce_options.ini.

    python -I -B tests/test_rando_rows.py
"""
import json
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "scripts" / "rando"))
import rando_rows  # noqa: E402


def check(cond, what):
    if not cond:
        raise SystemExit("FAIL: " + what)


def main():
    schema = json.loads((ROOT / "scripts" / "rando" / "ootrr_settings.json").read_text(encoding="utf-8"))
    version = (ROOT / "scripts" / "rando" / "ootrr_version.txt").read_text(encoding="utf-8").split()[0]
    made, n = rando_rows.header(schema, version)
    kept = (ROOT / "gpu" / "vk" / "rando_rows.h").read_text(encoding="utf-8")
    check(made == kept, "gpu/vk/rando_rows.h is not what scripts/rando/rando_rows.py makes of ootrr_settings.json: run the script")
    keys = re.findall(r'"(rr_[a-z0-9_]+)"\}, \\', kept)
    check(len(keys) == n and len(set(keys)) == n and n > 0, "the rows' keys are not one rr_ key each, once")
    ids = {s["id"] for s in schema["settings"]}
    check(all(k[3:] in ids for k in keys), "a row's key is no OOTRR setting's")
    menu = (ROOT / "gpu" / "vk" / "vk_menu.cpp").read_text(encoding="utf-8")
    check(not any('"%s"' % k in menu for k in keys), "a key of the Randomizer page is a key of the game's own rows too")
    defaults = [int(v) for v in re.search(r"inline int values\[[^\]]*\] = \{([^}]*)\};", kept).group(1).split(", ")]
    ranges = re.findall(r"&rando_rows::values\[(\d+)\], (-?\d+), (-?\d+), 1,", kept)
    check(len(defaults) == n == len(ranges) and all(int(lo) <= defaults[int(i)] <= int(hi) for i, lo, hi in ranges),
          "a row's value does not start in its range")
    api = (ROOT / "gpu" / "vk" / "vk_api.h").read_text(encoding="utf-8")
    check("enum { HOS_OPT_RANDO_BASE = 16384 };" in api and 16384 + n < 32768, "the Randomizer's ids are not 16384 on")
    check("{TAB_RANDO, TAB_GAMEPLAY, kRandoRow, kRandoRow}," in menu and 'MENU_HEADING(TAB_GAMEPLAY, "Game Modes"),' in menu
          and "rando_rows::kCount == 0) return false;" in menu, "the Randomizer page is not Gameplay's Game Modes row's, shown once it has rows")
    check(re.search(r"if \(ini_row\(r\)(?: && !np_row\(r\))? && !rando_row\(r\)\) put\(ini_key\(r\), std::to_string\(\*r\.value\)\);", menu)
          and "if (ini_row(r) && rando_row(r)) rando +=" in menu and '"randomizer_options.ini"' in menu,
          "the Randomizer page's rows are not kept in their own file")
    replay = (ROOT / "gpu" / "vk" / "vk_replay.cpp").read_text(encoding="utf-8")
    check("if (id >= HOS_OPT_RANDO_BASE && id < HOS_OPT_RANDO_BASE + rando_rows::kCount)" in replay, "the host is not told the Randomizer's settings")
    # ((Triforce) the skips the game has rows of its own for (FasterQuest's): no rows here, and each seed says them off
    check(not any(k[3:] in rando_rows.GAME_OWN for k in keys), "a skip FasterQuest does is a Randomizer row again")
    check(all(k in ids for k in rando_rows.GAME_OWN), "a skip FasterQuest does is no longer one of OOTRR's settings")
    check("rando_rows::kGameOwn[i][0]" in menu and "for (int i = 0; i < rando_rows::kGameOwnCount; i++)" in menu,
          "the seed's settings do not say FasterQuest's skips off")
    print("PASS: the Randomizer page: %d rows from OOTRR %s's settings, their own keys, file and ids" % (n, version))


if __name__ == "__main__":
    main()
