"""FasterQuest's Skips that are copies of the game's own files, made at build time from this game's own:
python fasterquest.py <out> --romfs <romfs>

- Unlock Cutscene Skips: the one skip lock the game's events share
  (Event/EventSetting/EventSettingComponent/SkipSetting/DisableSkip.engine__event__SkipSetting.bgyml, IsDisableSkip true, named
  by eight events' component lists: the opening movie, the first credits movie and the six title screen demos), IsDisableSkip
  false: each of them can be skipped with the button as the others can. As OOTRR's Skippable cutscenes (github.com/ootrando/ootrr
  v0.9.1, MIT: qol/skip.rs).
- Faster Item Pickups: the item get and chest scenes' waits (Event/EventFlow/Dm_SY_Get, Dm_SY_Treasurebox, Dm_SY_TreasureboxSmall:
  each action's Frames of 10 or more) at PACE of their length, as OOTRR's (fast.rs, bfevfl/pace.rs). Each number is changed where
  it is: the files keep their sizes.
- Skip Tower Escape: after Ganondorf falls (Event/EventFlow/Defeat_Ganon) the map change to the collapsing tower goes to the field
  below it instead (FinalBattleField at FinalBattleField_Entrance, with the event the escape ends with), and the anchor in Ganon's
  tower that loads the next map ahead (Banc/InsideGanonCastle/InsideGanonCastle_Dynamic) loads that field. As OOTRR's
  (qol/tower_escape.rs), which calls it untested in the game.
- Faster Ocarina Minigame: the Skull Kids in the Lost Woods (Event/EventFlow/Npc_SkullKid_Child_02) play one turn of 6 notes and
  winning it gives the Heart Piece: SessionStart sets the notes to 6 and the turns to 1, the 6-note game builds its notes as the
  8-note one does (all at once), and a game won below 8 notes goes to the Heart Piece's branch. The rupee prizes of the shorter
  games are gone. As OOTRR's (qol/skull_kid_session.rs).
- Short Item Gets: an item get says only "You got X!" (Event/EventFlow/GetPouchContent: the item's description after the get line
  and the item-by-item paths cut, a Gold Skulltula token's count kept), and the pickup window the get and chest scenes open after
  it is not opened (Dm_SY_Get, Dm_SY_Get_WithoutPlayer, Dm_SY_Treasurebox, Dm_SY_TreasureboxSmall). As OOTRR's (short_get.rs).
- Big Chests Open Like Small Ones: the small chest's opening (Dm_SY_TreasureboxSmall's Success_ and every entry it calls) copied
  under BIG, the lid's animation the big chest's; the big chest's Success_ (Dm_SY_Treasurebox) calls that copy, then gives its own
  dungeon map, compass or boss key as before; every event that runs the big chest flow is given the small chest's event settings
  (RSDB/EventSetting) and may load the small chest flow (RSDB/GameAnalyzedEventInfo). As OOTRR's (qol/chest_anim.rs). Those two
  tables are read as the game starts: the row is the next start's.
- Story Scenes: the story cutscenes cut, each one's reward still given by its own scene's grant (scripts/add_anims/story_skip.py).

A file more than one row changes (the get and chest scenes: Faster Item Pickups and Short Item Gets) is made for each of its rows'
combinations, its rows' changes made in FILES' order.

Output: <out>/fasterquest/<mask>/romfs, mask the rows of FILES' list for that file that are on (bit 0 its first). host/mods.c gives
the game the file of the rows on now (fasterquest_romfs), each time it loads it: with them all off the game loads what the console
does."""
import argparse
import os
import shutil
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))   # (the build runs its tools with -I)
import add_anims as a  # noqa: E402
import bfevfl  # noqa: E402
import byml_rw as byml  # noqa: E402  (not byml.py: NetPlay's tools have one, and add_anims' folder comes first on the path)
import evfl_params  # noqa: E402
import story_skip  # noqa: E402

SKIP_LOCK = "Event/EventSetting/EventSettingComponent/SkipSetting/DisableSkip.engine__event__SkipSetting.bgyml"
FAST = ["Event/EventFlow/%s.bfevfl.zs" % f for f in ("Dm_SY_Get", "Dm_SY_Treasurebox", "Dm_SY_TreasureboxSmall")]
PACE, PACE_MIN = 0.4, 10
GANON_FLOW, GANON_ANCHORS = "Event/EventFlow/Defeat_Ganon.bfevfl.zs", "Banc/InsideGanonCastle/InsideGanonCastle_Dynamic.bcett.byml.zs"
TOWER, FIELD = "CrumblingGanonCastle", "FinalBattleField"


def tower_flow(raw):
    """Defeat_Ganon with its one map change to the collapsing tower going to the field below it"""
    bf = bfevfl.parse(raw)
    f = bfevfl.flow_named(bf, "Defeat_Ganon")
    hits = []
    for v in f["events"]:
        if v["kind"] != "action" or not v["params"]:
            continue
        actor = f["actors"][v["actor"]]
        p = dict(v["params"])
        if "%s.%s" % (actor["name"], actor["actions"][v["act"]]) == "GameSystemActor.EventReserveBancChange" and \
                p.get("NextBanc") == (5, TOWER) and p.get("BootEventName") == (5, TOWER + "_Arrive"):
            hits.append(v)
    if len(hits) != 1:
        a.fail("fasterquest: Defeat_Ganon has %d map changes to the collapsing tower, not one" % len(hits))
    new = {"NextBanc": FIELD, "NextStartPos": FIELD + "_Entrance", "BootEventName": "InsideGanonCaslte_Dungeon_Escape",
           "EventStarterName": FIELD + "_Entrance"}
    hits[0]["params"] = [(k, (5, new[k]) if k in new else v) for k, v in hits[0]["params"]]
    return bfevfl.write(bf)


def tower_anchors(raw):
    """the tower's map with its anchors that load the collapsing tower ahead loading the field: (bytes, how many)"""
    root, version, be = byml.parse(raw)
    n = 0
    for actor in byml.get(root, "Actors")[1]:
        dyn = byml.get(actor, "Dynamic")
        if byml.get(actor, "Gyaml") != (0xA0, "ChangeBancBeforehandAnchor") or byml.get(dyn, "NextBancParamName") != (0xA0, TOWER):
            continue
        items = dyn[1]
        for i, (k, v) in enumerate(items):
            if k == "NextBancParamName":
                items[i] = (k, (0xA0, FIELD))
        n += 1
    return byml.write(root, version, be), n


SKULL_FLOW = "Event/EventFlow/Npc_SkullKid_Child_02.bfevfl.zs"
GRADE, MAX_RALLY = "Minigame_SkullKidSession_CurrentGradeSoundNumForSession", "Minigame_SkullKidSession_MaxRallyCount"


def _call(f, v):
    if v["kind"] == "switch":
        a_ = f["actors"][v["actor"]]
        return "%s.%s" % (a_["name"], a_["queries"][v["query"]])
    if v["kind"] == "action":
        a_ = f["actors"][v["actor"]]
        return "%s.%s" % (a_["name"], a_["actions"][v["act"]])
    return None


def _param(v, k):
    return dict(v.get("params") or []).get(k)


def skull_flow(raw):
    """the Skull Kids' game of one 6-note turn that gives the Heart Piece"""
    bf = bfevfl.parse(raw)
    f = bfevfl.flow_named(bf, "Npc_SkullKid_Child_02")
    named = {v["name"]: i for i, v in enumerate(f["events"])}
    ev = f["events"]
    ask, way, eight, prep = (named.get(n) for n in ("Event64", "Event68", "Event10", "Event143"))
    if None in (ask, way, eight, prep):
        a.fail("fasterquest: the Skull Kids' flow lacks an event it is changed at")
    if _call(f, ev[ask]) != "GameDataActor.EventQueryIsGameDataBool" or \
            _param(ev[ask], "GameDataName") != (5, "Minigame_SkullKidSession_IsGetHeartPiece"):
        a.fail("fasterquest: Event64 no longer asks for the Heart Piece flag")
    nxt = ev[way].get("next")
    if ev[way]["kind"] != "action" or nxt is None or nxt >= len(ev) or ev[nxt].get("next") != ask:
        a.fail("fasterquest: Event68 no longer leads to the Heart Piece check")
    if _call(f, ev[eight]) != "GameDataActor.EventQueryIsGameDataInt" or _param(ev[eight], "GameDataName") != (5, GRADE) or \
            _param(ev[eight], "Value") != (2, 8):
        a.fail("fasterquest: Event10 no longer asks for the 8-note game")
    if ev[eight]["kind"] != "switch" or not any(c[0] == 0 for c in ev[eight]["cases"]):
        a.fail("fasterquest: Event10 has no below-8 case")
    ev[eight]["cases"] = [(val, way if val == 0 else to) for val, to in ev[eight]["cases"]]
    plus3 = next((to for val, to in ev[prep]["cases"] if val == 8), None) if ev[prep]["kind"] == "switch" else None
    if plus3 is None or not any(c[0] == 6 for c in ev[prep]["cases"]):
        a.fail("fasterquest: Event143 no longer branches on the 6 and 8-note games")
    ev[prep]["cases"] = [(val, plus3 if val == 6 else to) for val, to in ev[prep]["cases"]]
    n = 0
    for v in ev:
        if _param(v, "GameDataName") == (5, MAX_RALLY):
            v["params"] = [(k, (2, 1) if k == "Value" else x) for k, x in v["params"]]
            n += 1
    if n != 2:
        a.fail("fasterquest: the Skull Kids' flow sets its turns %d times, not twice" % n)
    actor, act = bfevfl.slot(f, "GameDataActor", "EventTriggerSetGameDataInt")
    entry = next((e for e in f["entries"] if e["name"] == "SessionStart"), None)
    if entry is None:
        a.fail("fasterquest: the Skull Kids' flow has no SessionStart")
    at = len(ev)

    def set_int(name, value, nxt):
        return {"name": "", "kind": "action", "next": nxt, "actor": actor, "act": act,
                "params": [("GameDataName", (5, name)), ("Index", (2, -1)), ("Value", (2, value))]}
    ev.append(dict(set_int(GRADE, 6, at + 1), name="FasterQuestSixNotes"))
    ev.append(dict(set_int(MAX_RALLY, 1, entry["main"]), name="FasterQuestOneTurn"))
    entry["main"] = at
    return bfevfl.write(bf)


# ---- Short Item Gets (OOTRR short_get.rs)

def _find(f, name):
    for i, v in enumerate(f["events"]):
        if v["name"] == name:
            return i
    a.fail("fasterquest: %s has no %s, the game files differ" % (f["name"], name))


def _cut(f, say, caption):
    """the get line say goes on past caption, the line after it"""
    s_, c = _find(f, say), _find(f, caption)
    ev = f["events"]
    if ev[s_]["kind"] != "action" or ev[c]["kind"] != "action" or ev[s_]["next"] != c:
        a.fail("fasterquest: %s no longer leads to %s" % (say, caption))
    msg = _param(ev[c], "MessageId")
    if not msg or "Caption" not in msg[1]:
        a.fail("fasterquest: %s no longer shows a caption" % caption)
    ev[s_]["next"] = ev[c]["next"]


def short_pouch(raw):
    bf = bfevfl.parse(raw)
    f = bfevfl.flow_named(bf, "GetPouchContent")
    ev = f["events"]
    for say, caption in (("Event16", "Event18"), ("Event23", "Event72"), ("Event43", "Event71")):
        _cut(f, say, caption)
    default = _find(f, "Event21")
    if ev[default]["kind"] != "sub" or ev[default]["entry"] != "DefaultGetMessage":
        a.fail("fasterquest: the get window's default path is not where it was")
    by = _find(f, "Event60")
    if ev[by]["kind"] != "switch":
        a.fail("fasterquest: the get window no longer picks a path by the item")
    ev[by]["cases"] = [(val, to if val in (0x2, 0x9, 0xA) else default) for val, to in ev[by]["cases"]]
    bottle = _find(f, "Event42")
    if ev[bottle]["kind"] != "sub" or ev[bottle]["entry"] != "DefaultGetMessage":
        a.fail("fasterquest: the bottle path's default is not where it was")
    by_bottle = _find(f, "Event73")
    if ev[by_bottle]["kind"] != "switch":
        a.fail("fasterquest: the bottle path no longer picks by the bottle")
    ev[by_bottle]["cases"] = [(val, bottle) for val, _ in ev[by_bottle]["cases"]]
    line = _find(f, "Event64")
    if _param(ev[line], "MessageId") != (5, "ActorMsg/PouchContent:Item_Token_Gold_SecondGetCaption"):
        a.fail("fasterquest: the Gold Skulltula count line is not where it was")
    count = _find(f, "Event66")
    if ev[count]["kind"] not in ("action", "sub", "join"):
        a.fail("fasterquest: the Gold Skulltula count step is not an action")
    ev[count]["next"] = line
    return bfevfl.write(bf)


def no_pickup_window(raw):
    """the flow without the pickup window's opening: whatever led to it goes on to what followed it"""
    bf = bfevfl.parse(raw)
    n = 0
    for f in bf["flows"]:
        wins = [(i, v["next"]) for i, v in enumerate(f["events"]) if v["kind"] == "action" and
                _call(f, v) == "UISystemActor.EventTriggerRequestOpenPickUpWindow"]
        for w, after in wins:
            for v in f["events"]:
                if v["kind"] in ("action", "sub", "join") and v["next"] == w:
                    v["next"] = after
                elif v["kind"] in ("switch", "subswitch"):
                    v["cases"] = [(val, after if to == w else to) for val, to in v["cases"]]
                elif v["kind"] == "fork" and w in v["forks"]:
                    a.fail("fasterquest: a fork in %s starts on the pickup window" % f["name"])
            for e in f["entries"]:
                if e["main"] == w:
                    e["main"] = after
                e["subs"] = [x for x in e["subs"] if x != w]
            n += 1
    if not n:
        a.fail("fasterquest: %s no longer opens the pickup window" % bf["name"])
    return bfevfl.write(bf)


# ---- Big chests open like small ones (OOTRR qol/chest_anim.rs)

BIG = "FasterQuestBig_"
SMALL_NAME, BIG_NAME = "Dm_SY_TreasureboxSmall", "Dm_SY_Treasurebox"
SETTING_TABLE, ANALYZED_TABLE = "RSDB/EventSetting.Product.111.rstbl.byml.zs", "RSDB/GameAnalyzedEventInfo.Product.111.rstbl.byml.zs"


def _targets(v):
    k = v["kind"]
    if k in ("action", "join", "sub"):
        return [v["next"]]
    if k in ("switch", "subswitch"):
        return [to for _, to in v["cases"]]
    if k == "fork":
        return list(v["forks"]) + [v["join"]]
    return []


def _reach(f, roots):
    seen, todo = set(), list(roots)
    while todo:
        i = todo.pop()
        if i == bfevfl.NONE or i >= len(f["events"]) or i in seen:
            continue
        seen.add(i)
        todo.extend(_targets(f["events"][i]))
    return seen


def _remap(v, m):
    f = lambda x: x if x == bfevfl.NONE else m.get(x, x)   # noqa: E731
    w = dict(v)
    if "next" in w:
        w["next"] = f(w["next"])
    if "cases" in w:
        w["cases"] = [(val, f(to)) for val, to in w["cases"]]
    if w["kind"] == "fork":
        w["join"], w["forks"] = f(w["join"]), [f(x) for x in w["forks"]]
    if w.get("params") is not None:
        w["params"] = list(w["params"])
    return w


def chest_small(raw):
    """the small chest flow with its opening copied under BIG, the lid's animation the big chest's"""
    bf = bfevfl.parse(raw)
    f = bf["flows"][0]
    entries = {e["name"]: e for e in f["entries"]}
    names, queue = set(), ["Success_"]
    while queue:
        n = queue.pop(0)
        if n in names:
            continue
        if n not in entries:
            a.fail("fasterquest: the small chest flow has no %s entry" % n)
        names.add(n)
        for i in _reach(f, [entries[n]["main"]] + entries[n]["subs"]):
            v = f["events"][i]
            if v["kind"] in ("sub", "subswitch") and not v["flow"]:
                queue.append(v["entry"])
    chosen = [e for e in f["entries"] if e["name"] in names]
    every = sorted(set().union(*(_reach(f, [e["main"]] + e["subs"]) for e in chosen)))
    base = len(f["events"])
    m = {i: base + k for k, i in enumerate(every)}
    starter = next((i for i, x in enumerate(f["actors"]) if x["name"] == "TreasureBox_EventStarter" and not x["sub"]), None)
    play = f["actors"][starter]["actions"].index("EventPlayAS") if starter is not None and \
        "EventPlayAS" in f["actors"][starter]["actions"] else None
    swapped, add = 0, []
    for i in every:
        w = _remap(f["events"][i], m)
        if w["kind"] in ("sub", "subswitch") and not w["flow"] and w["entry"] in names:
            w["entry"] = BIG + w["entry"]
        elif w["kind"] == "action" and w["actor"] == starter and w["act"] == play and w["params"]:
            new = []
            for k, x in w["params"]:
                if k == "ASName" and x == (5, "FrontOpenSmall"):
                    x, swapped = (5, "FrontOpen"), swapped + 1
                new.append((k, x))
            w["params"] = new
        w["name"] = "FasterQuestBig%d" % len(add)
        add.append(w)
    if not swapped:
        a.fail("fasterquest: the small chest flow never plays FrontOpenSmall from Success_")
    f["events"].extend(add)
    get = lambda x: m.get(x, bfevfl.NONE)   # noqa: E731
    for e in chosen:
        f["entries"].append({"name": BIG + e["name"], "subs": [get(x) for x in e["subs"]], "vars": list(e["vars"]),
                             "main": get(e["main"]), "pad": e["pad"]})
    return bfevfl.write(bf)


def chest_big(raw):
    """the big chest flow's Success_ calling the small one's copy, then its own map, compass or boss key"""
    bf = bfevfl.parse(raw)
    f = bf["flows"][0]
    at = next((i for i, e in enumerate(f["entries"]) if e["name"] == "Success_"), None)
    if at is None:
        a.fail("fasterquest: the big chest flow has no Success_ entry")
    live = _reach(f, [e["main"] for e in f["entries"]])
    params = next((v["params"] for v in f["events"] if v["kind"] == "sub" and v["params"] and len(v["params"]) == 2 and
                   all(dict(v["params"]).get(k) == (0, k) for k in ("ContentName", "IsMiniGame"))), None)
    if params is None:
        a.fail("fasterquest: the big chest flow passes no ContentName and IsMiniGame")
    sw = next((v for v in f["events"] if v["kind"] == "switch" and
               f["actors"][v["actor"]]["queries"][v["query"]] == "EventQueryTreasureBoxIsDungeonCommonItemInside"), None)
    if sw is None:
        a.fail("fasterquest: the big chest flow never asks which dungeon item is inside")
    base, cases, add = len(f["events"]), [], []
    gsa = next((i for i, x in enumerate(f["actors"]) if x["name"] == "GameSystemActor" and not x["sub"]), None)
    for val, act in ((0, "EventGetDungeonMap"), (1, "EventGetDungeonCompass"), (2, "EventGetDungeonBossKey")):
        if gsa is None or act not in f["actors"][gsa]["actions"]:
            continue
        j = f["actors"][gsa]["actions"].index(act)
        native = next((v for i, v in enumerate(f["events"]) if v["kind"] == "action" and v["actor"] == gsa and v["act"] == j and
                       i in live), None)
        if native is None:
            continue
        add.append({"name": "FasterQuestBigNative%d" % val, "kind": "action", "next": bfevfl.NONE, "actor": gsa, "act": j,
                    "params": list(native["params"]) if native["params"] else None})
        cases.append((val, base + 2 + len(add) - 1))
    call = base
    f["events"].append({"name": "FasterQuestBigCall", "kind": "sub", "next": base + 1 if cases else bfevfl.NONE,
                        "params": list(params), "flow": SMALL_NAME, "entry": BIG + "Success_"})
    if cases:
        f["events"].append({"name": "FasterQuestBigNative", "kind": "switch", "actor": sw["actor"], "query": sw["query"],
                            "cases": cases, "params": sw["params"]})
    f["events"].extend(add)
    f["entries"][at]["main"], f["entries"][at]["subs"] = call, [call]
    return bfevfl.write(bf)


def _rows(raw):
    root, version, be = byml.parse(raw)
    if root[0] != 0xC0:
        a.fail("fasterquest: an event table's root is not a list")
    return root, version, be


def _set(row, key, node):
    items = row[1]
    for i, (k, _) in enumerate(items):
        if k == key:
            items[i] = (key, node)
            return
    items.append((key, node))


def _big_rows(rows):
    return [r for r in rows if byml.get(r, "FlowchartFileName") == (0xA0, "Work/Event/EventFlow/Dm_SY_Treasurebox.evfc")]


def chest_settings(raw):
    """every event that runs the big chest flow given the small chest's event settings"""
    root, version, be = _rows(raw)
    small = next((r for r in root[1] if byml.get(r, "__RowId") == (0xA0, SMALL_NAME)), None)
    if small is None:
        a.fail("fasterquest: the event settings have no small chest row")
    big = _big_rows(root[1])
    if not any(byml.get(r, "__RowId") == (0xA0, BIG_NAME) for r in big):
        a.fail("fasterquest: no event runs the big chest flow")
    for r in big:
        for k in ("EventBaseSetting", "EventSettingComponentList", "EventSoundSetting"):
            v = byml.get(small, k)
            if v is not None:
                _set(r, k, v)
    return byml.write(root, version, be)


def chest_analyzed(raw, settings_raw):
    """the events that run or call the big chest flow allowed to load the small one"""
    big = {byml.get(r, "__RowId")[1] for r in _big_rows(_rows(settings_raw)[0][1])}
    root, version, be = _rows(raw)
    small = next((r for r in root[1] if byml.get(r, "__RowId") == (0xA0, SMALL_NAME)), None)
    subs_small = [x[1] for x in byml.get(small, "SubFlowList")[1]] if small and byml.get(small, "SubFlowList") else None
    if subs_small is None:
        a.fail("fasterquest: the analyzed events have no small chest row")
    for r in root[1]:
        rid = (byml.get(r, "__RowId") or (0, ""))[1]
        subs = byml.get(r, "SubFlowList")
        have = [x[1] for x in subs[1]] if subs else []
        mine, calls = rid in big, BIG_NAME in have
        if not mine and not calls:
            continue
        want = sorted(set(have) | set(subs_small) | {SMALL_NAME}, key=lambda x: x.encode("utf-8"))
        _set(r, "SubFlowList", (0xC0, [(0xA0, x) for x in want]))
        if mine:
            r[1][:] = [(k, v) for k, v in r[1] if k != "IsPlayerWarpFirstFrame"]
    return byml.write(root, version, be)


def paced_only(raw):
    new, n = paced(raw)
    if not n:
        a.fail("fasterquest: a get or chest scene has no waits to shorten")
    return new


def tower_anchors_only(raw):
    new, n = tower_anchors(raw)
    if not n:
        a.fail("fasterquest: Ganon's tower has no anchor that loads the collapsing tower ahead")
    return new


def murmur3(text):
    """a GameData name's hash (MurmurHash3, seed 0)"""
    d = text.encode("utf-8")
    h, n = 0, len(d)
    for i in range(0, n // 4 * 4, 4):
        k = struct.unpack_from("<I", d, i)[0]
        k = (k * 0xCC9E2D51) & 0xFFFFFFFF
        k = ((k << 15) | (k >> 17)) & 0xFFFFFFFF
        h ^= (k * 0x1B873593) & 0xFFFFFFFF
        h = ((h << 13) | (h >> 19)) & 0xFFFFFFFF
        h = (h * 5 + 0xE6546B64) & 0xFFFFFFFF
    k = 0
    for j, c in enumerate(d[n // 4 * 4:]):
        k |= c << (8 * j)
    if n & 3:
        k = (k * 0xCC9E2D51) & 0xFFFFFFFF
        k = ((k << 15) | (k >> 17)) & 0xFFFFFFFF
        h ^= (k * 0x1B873593) & 0xFFFFFFFF
    h ^= n
    h ^= h >> 16
    h = (h * 0x85EBCA6B) & 0xFFFFFFFF
    h ^= h >> 13
    h = (h * 0xC2B2AE35) & 0xFFFFFFFF
    return h ^ (h >> 16)


def put(out, mask, rel, data):
    path = os.path.join(out, "fasterquest", str(mask), "romfs", *rel.split("/"))
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "wb") as f:
        f.write(data)


def paced(b):
    """the event flow b with each parameter container's Frames (one int) of PACE_MIN or more made PACE of it: (bytes, how many)"""
    b = bytearray(b)
    dics = {}
    at = b.find(b"DIC ")
    while at >= 0:
        names = evfl_params.dic_names(bytes(b), at)
        if names and "Frames" in names:
            dics[at] = names
        at = b.find(b"DIC ", at + 4)
    done = set()
    for p in range(0, len(b) - 16, 8):
        if b[p] != 1:
            continue
        d, = struct.unpack_from("<Q", b, p + 8)
        n, = struct.unpack_from("<H", b, p + 2)
        if d not in dics or n != len(dics[d]):
            continue
        c, = struct.unpack_from("<Q", b, p + 16 + 8 * dics[d].index("Frames"))
        if c in done or c <= 0 or c + 20 > len(b) or b[c] != 2 or struct.unpack_from("<H", b, c + 2)[0] != 1:
            continue
        x, = struct.unpack_from("<i", b, c + 16)
        if x >= PACE_MIN:
            struct.pack_into("<i", b, c + 16, max(1, int(x * PACE + 0.5)))
            done.add(c)
    return bytes(b), len(done)


def unlocked(raw):
    """the skip lock with IsDisableSkip false (its size kept)"""
    root, version = a.byml_read(raw)
    if root.get("IsDisableSkip") != (0xD0, 1):
        a.fail("fasterquest: the skip lock does not say IsDisableSkip true")
    root["IsDisableSkip"] = (0xD0, 0)
    out = a.byml_write(root, version)
    if len(out) != len(raw):
        a.fail("fasterquest: the skip lock changed size")
    return out


FLOW_DIR = "Event/EventFlow/%s.bfevfl.zs"
# (each file of ours: its rows (their ini names, as host/mods.c's fasterquest_files has them, in the same order) and each one's
# change; the dictionary it is read with, None a file not packed)
FILES = {
    SKIP_LOCK: ([("skip_unlock", unlocked)], None),
    FLOW_DIR % "Dm_SY_Get": ([("fast_pickups", paced_only), ("short_gets", no_pickup_window)], b"zs.zsdic"),
    FLOW_DIR % "Dm_SY_Treasurebox": ([("fast_pickups", paced_only), ("short_gets", no_pickup_window), ("big_chests", chest_big)],
                                     b"zs.zsdic"),
    FLOW_DIR % "Dm_SY_TreasureboxSmall": ([("fast_pickups", paced_only), ("short_gets", no_pickup_window), ("big_chests", chest_small)],
                                          b"zs.zsdic"),
    SETTING_TABLE: ([("big_chests", chest_settings)], b"zs.zsdic"),
    ANALYZED_TABLE: ([("big_chests", None)], b"zs.zsdic"),   # (made with the settings table's rows: main)
    FLOW_DIR % "Dm_SY_Get_WithoutPlayer": ([("short_gets", no_pickup_window)], b"zs.zsdic"),
    FLOW_DIR % "GetPouchContent": ([("short_gets", short_pouch)], b"zs.zsdic"),
    GANON_FLOW: ([("skip_tower", tower_flow)], b"zs.zsdic"),
    GANON_ANCHORS: ([("skip_tower", tower_anchors_only)], b"bcett.byml.zsdic"),
    SKULL_FLOW: ([("fast_skull_kids", skull_flow)], b"zs.zsdic"),
}


def main():
    p = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    p.add_argument("out")
    p.add_argument("--romfs", required=True)
    args = p.parse_args()
    shutil.rmtree(os.path.join(args.out, "fasterquest"), ignore_errors=True)
    rom = a.Romfs(args.romfs)
    for rel, (rows, dic) in FILES.items():
        if dic:
            raw = rom.read(rel, dic)
        else:
            with open(os.path.join(args.romfs, *rel.split("/")), "rb") as f:
                raw = f.read()
        for mask in range(1, 1 << len(rows)):
            data = raw
            for i, (_, change) in enumerate(rows):
                if mask >> i & 1:
                    data = change(data) if change else chest_analyzed(data, rom.read(SETTING_TABLE, dic))
            put(args.out, mask, rel, a.pack(data) if dic else data)
        print("fasterquest: %s (%s)" % (rel.split("/")[-1], ", ".join(r for r, _ in rows)))
    root = byml.parse(rom.read("GameData/GameDataList.Product.110.byml.zs"))[0]
    bools = {byml.get(x, "Hash")[1] & 0xFFFFFFFF for x in byml.get(byml.get(root, "Data"), "Bool")[1]}
    story, medal = story_skip.files(rom.read("Event/EventFlow/Dm_SageRoom_0005.bfevfl.zs"), lambda n: murmur3(n) in bools)
    for rel, change in story.items():
        put(args.out, 1, rel, a.pack(change(rom.read(rel))))
    print("fasterquest: %d story flows (Rauru's gift %s)" % (len(story), medal))


if __name__ == "__main__":
    main()
