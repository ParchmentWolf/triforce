"""The Randomizer page's rows (gpu/vk/rando_rows.h) from OOTRR's settings list (scripts/rando/ootrr_settings.json).

OOTRR (github.com/ootrando/ootrr, GPL-3.0-or-later) describes its settings and its own app's menu in one list, which its
command line prints: `ootrr settings-dump`. A stable release's list is kept here as ootrr_settings.json, with the release
it came from (ootrr_version.txt), so the game builds without OOTRR; for another release, dump its list over that file and
run this again:

    target/ci/ootrr settings-dump > <triforce>/scripts/rando/ootrr_settings.json   (in OOTRR's folder, at its release tag)
    python -I -B scripts/rando/rando_rows.py

The page follows OOTRR's app: its pages and their sections as headings, each setting as the app shows it (a view's own
words and choices where the menu has one). Left out: the choices OOTRR marks as not working yet (and a setting left with
one choice), its stubs (settings to come), a setting it marks unsupported, the settings that are lists (starting items and
songs, character hints, excluded locations: pages of their own, later), and its Cosmetics and Debug pages (the game has its
own), and the skips the game has of its own (FasterQuest's: GAME_OWN, written to OOTRR as off, so a seed leaves them to the
game's rows). Each row's value is an index: an On/Off's 0 or 1, a choice's place among those shown, a number's own value; the
setting's value OOTRR takes for it is in kSettings, to write a seed's settings from. Saved in randomizer_options.ini as
rr_<id> (vk_menu.cpp rando_row: an id of OOTRR's is a key of the game's too, damage_taken).
"""
import json
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
SKIP_PAGES = {"cosmetics", "debug"}
SKIP_KINDS = {"multi", "list"}
# ((Triforce) OOTRR's skips the game has rows of its own for (Options > Gameplay > FasterQuest: Opening, Unlock Cutscene Skips, Item
# Pickups and Big Chests, First Pickup Text, Area Intros, Tower Escape): not on the Randomizer page, and written to every seed's
# settings as off (their value as OOTRR's settings file writes it), so the seed leaves them to the game's own rows
GAME_OWN = {"skip_intro": "false", "skip_cutscenes": '"off"', "faster_chests": "false", "skip_first_pickup_text": "false",
            "skip_area_intros": "false", "skip_tower_escape": "false"}


def c_str(text):
    out = []
    for ch in text:
        if ch == "\\":
            out.append("\\\\")
        elif ch == '"':
            out.append('\\"')
        elif ch == "\n":
            out.append("\\n")
        elif ord(ch) < 32:
            out.append("\\x%02x" % ord(ch))
        else:
            out.append(ch)
    return '"' + "".join(out) + '"'


def ours_text(v):
    return "true" if v is True else "false" if v is False else str(v)


def row_of(setting, view):
    """(label, tip, kind, choices [(label, ours, tip)], lo, hi, default index or value), or None when there is nothing to choose"""
    label, tip = setting["label"], setting.get("tip", "")
    if view:
        label, tip = view.get("label") or label, view.get("tip") or tip
        if view["kind"] == "number":
            if not view.get("live", True):
                return None
            lo, hi = int(view["min"]), int(view["max"])
            return label, tip, "number", [], lo, hi, max(lo, min(hi, int(setting["default"])))
        opts = [(o["label"], o["ours"], "") for o in view.get("opts", []) if o.get("live", True)]
        if len(opts) < 2:
            return None
        default = ours_text(setting["default"])
        at = next((i for i, o in enumerate(opts) if o[1] == default), 0)
        return label, tip, "choice", opts, 0, len(opts) - 1, at
    kind = setting["kind"]
    if kind == "toggle":
        return label, tip, "choice", [("Off", "false", ""), ("On", "true", "")], 0, 1, 1 if setting["default"] else 0
    if kind == "choice":
        opts = [(c["label"], c["id"], c.get("tip", "")) for c in setting["choices"] if not c.get("unsupported")]
        if len(opts) < 2:
            return None
        at = next((i for i, o in enumerate(opts) if o[1] == setting["default"]), 0)
        return label, tip, "choice", opts, 0, len(opts) - 1, at
    if kind == "number":
        lo, hi = int(setting["min"]), int(setting["max"])
        return label, tip, "number", [], lo, hi, max(lo, min(hi, int(setting["default"])))
    return None


def json_type(setting):
    """How OOTRR's settings file holds the setting's value: 'b' true or false, 's' a choice's id, 'n' a number"""
    return {"toggle": "b", "number": "n"}.get(setting["kind"], "s")


def rows_of(schema):
    settings = {s["id"]: s for s in schema["settings"]}
    out = []   # (heading or None, row or None, id)
    for page in schema["menu"]:
        if page["id"] in SKIP_PAGES:
            continue
        for sec in page["sections"]:
            views = {it["id"]: it.get("view") for it in sec.get("items", []) if "id" in it}
            made = []
            for sid in sec.get("ids", []):
                s = settings.get(sid)
                if not s or s.get("unsupported") or s["kind"] in SKIP_KINDS or sid in GAME_OWN:
                    continue
                r = row_of(s, views.get(sid))
                if r:
                    made.append((sid, r + (json_type(s),)))
            if not made:
                continue
            title = page["label"] if sec["label"] in ("", page["label"]) else "%s: %s" % (page["label"], sec["label"])
            out.append((title, None, None))
            out.extend((None, r, sid) for sid, r in made)
    return out


def header(schema, version):
    rows = rows_of(schema)
    settings = [(sid, r) for _, r, sid in rows if r]
    n = len(settings)
    h = ["// (Triforce) The Randomizer page's rows (Options > Gameplay > Game Modes > Randomizer): OOTRR's own settings, by their ids,",
         "// made from OOTRR's settings list (scripts/rando/ootrr_settings.json, OOTRR %s) by scripts/rando/rando_rows.py: do not" % version,
         "// edit, run that again. Kept in randomizer_options.ini beside triforce_options.ini (vk_menu.cpp rando_ini_path, rr_<id>),",
         "// told to the host as vk_api.h HOS_OPT_RANDO_BASE + their index. OOTRR: github.com/ootrando/ootrr, GPL-3.0-or-later.",
         "#pragma once", "#include <cstdio>", "", "namespace rando_rows {",
         "constexpr char kOotrrVersion[] = %s;" % c_str(version),
         "constexpr int kCount = %d;   // (the rows below; HOS_OPT_RANDO_BASE + 0 to kCount - 1)" % n,
         "enum Kind { kChoice, kNumber };",
         "/// A row's setting: its id, how its value is kept (a choice: its index among `ours`, the setting's values as OOTRR writes them;",
         "/// a number: itself), its default",
         "/// a number: itself), its default, and how OOTRR's settings file writes its value: 'b' true or false, 's' text, 'n' a number",
         "struct Setting { const char* id; Kind kind; int n; const char* const* ours; int fallback; char json; };"]
    for i, (sid, (label, tip, kind, opts, lo, hi, default, jt)) in enumerate(settings):
        if kind == "choice":
            h.append("inline const char* const ours%d[] = {%s};" % (i, ", ".join(c_str(o[1]) for o in opts)))
            h.append("inline const char* tx%d(int v) { static const char* const t[] = {%s}; return t[v < 0 ? 0 : v > %d ? %d : v]; }"
                     % (i, ", ".join(c_str(o[0]) for o in opts), len(opts) - 1, len(opts) - 1))
            if any(o[2] for o in opts):
                h.append("inline const char* hn%d(int v, int variant) { static const char* const t[] = {%s}; return variant <= 0 && v >= 0 && v < %d && t[v][0] ? t[v] : nullptr; }"
                         % (i, ", ".join(c_str(o[2]) for o in opts), len(opts)))
    h.append("inline const char* tx_number(int v) { static thread_local char b[16]; snprintf(b, sizeof b, \"%d\", v); return b; }")
    h.append("inline int values[kCount > 0 ? kCount : 1] = {%s};" % ", ".join(str(r[6]) for _, r in settings))
    h.append("inline const Setting kSettings[kCount > 0 ? kCount : 1] = {")
    for i, (sid, (label, tip, kind, opts, lo, hi, default, jt)) in enumerate(settings):
        h.append("    {%s, %s, %d, %s, %d, '%s'}," % (c_str(sid), "kChoice" if kind == "choice" else "kNumber", len(opts),
                                                  "ours%d" % i if kind == "choice" else "nullptr", default, jt))
    h.append("};")
    h.append("/// ((Triforce) OOTRR's skips the game has rows of its own for (FasterQuest's): each seed's settings say them off, OOTRR's text")
    ids = [k for k in GAME_OWN if k in {s["id"] for s in schema["settings"]}]
    h.append("inline const char* const kGameOwn[][2] = {%s};" % ", ".join("{%s, %s}" % (c_str(k), c_str(GAME_OWN[k])) for k in ids))
    h.append("constexpr int kGameOwnCount = %d;" % len(ids))
    h += ["}   // namespace rando_rows", "",
          "// (the rows themselves, vk_menu.cpp's rows[]: its MENU_HEADING, tx_onoff, TAB_RANDO)", "#define RANDO_ROWS \\"]
    i = 0
    for title, r, sid in rows:
        if title:
            h.append("    MENU_HEADING(TAB_RANDO, %s), \\" % c_str(title))
            continue
        label, tip, kind, opts, lo, hi, default, jt = r
        if kind == "number":
            text, hint = "rando_rows::tx_number", "nullptr"
        else:
            text = "tx_onoff" if [o[0] for o in opts] == ["Off", "On"] else "rando_rows::tx%d" % i
            hint = "rando_rows::hn%d" % i if any(o[2] for o in opts) else "nullptr"
        h.append("    {TAB_RANDO, %s, &rando_rows::values[%d], %d, %d, 1, %s, %s, %s, false, true, -1, false, %s}, \\"
                 % (c_str(label), i, lo, hi, text, c_str(tip), hint, c_str("rr_" + sid)))
        i += 1
    h.append("")
    return "\n".join(h) + "\n", n


def main():
    schema = json.loads((HERE / "ootrr_settings.json").read_text(encoding="utf-8"))
    version = (HERE / "ootrr_version.txt").read_text(encoding="utf-8").split()[0]   # (its tag; the commit after it: ootrr_tool.py)
    text, n = header(schema, version)
    out = ROOT / "gpu" / "vk" / "rando_rows.h"
    out.write_text(text, encoding="utf-8")
    print("rando_rows.h: %d rows from OOTRR %s's settings" % (n, version))


if __name__ == "__main__":
    sys.exit(main())
