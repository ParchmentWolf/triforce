"""FasterQuest's Story Scenes: the event flows whose story cutscenes are cut, each scene's own reward kept where the scene gives it
(scripts/add_anims/fasterquest.py serves them; host/oot_skips.c sets the flags the plain cuts are). Ported from OOTRR's story skip
(github.com/ootrando/ootrr v0.9.1, MIT: randomizer/core/src/story_skip.rs), its parts that every game has (not a seed's own):

- Saria's bridge (Goto_HyruleCastle): the long scene Dm_Kokiri_0150 becomes its played flag; the short gift scene (Dm_Kokiri_0155)
  is only its own item get window and grant. The first field owl (Dm_HrlField_0005, 0010) becomes its played flags.
- The owls that stop Link at Zora's River (Get_StoneOfWater) and in the Lost Woods (Dm_SY_BancChangeArrive): their played flags.
- The burning village and Sheik's flashback before the Nocturne (Dm_SY_BancChangeArrive): their played flags, the village loaded
  as the game does into the Nocturne scene, the Master Sword no longer taken out.
- The first Master Sword draw (DoorOfTime): the flags of the scenes it skips, the sword and Rauru's gift (read from his own scene,
  Dm_SageRoom_0005: what it gives, the Light Medallion in a game of the console's), the quest steps, then the short scene of a later
  draw. Zelda's escape at the drawbridge (Dm_HrlField_0060): its played flag.
- The Light Arrows (AllSage): the Sheik-is-Zelda scenes their played flags, the scene that gives the arrows kept.
- Sheik's six song scenes (Dm_MelodyGet_*): from the placement straight to the song's own grant, then the departure."""
import bfevfl

NONE = bfevfl.NONE
TRUE = 0x80000001


class Error(Exception):
    pass


def find(f, name):
    for i, v in enumerate(f["events"]):
        if v["name"] == name:
            return i
    raise Error("story skip: %s has no event %s, the game files differ" % (f["name"], name))


def text(v, k):
    x = dict(v.get("params") or []).get(k)
    return x[1] if x and x[0] == 5 else None


def action(f, i):
    v = f["events"][i]
    if v["kind"] != "action":
        return None
    a = f["actors"][v["actor"]]
    return "%s.%s" % (a["name"], a["actions"][v["act"]])


def next_of(v):
    return v["next"] if v["kind"] in ("action", "sub", "join") else None


def set_next(v, to):
    if v["kind"] not in ("action", "sub", "join"):
        raise Error("story skip: the event %s has no single next" % v["name"])
    v["next"] = to


def slot(f, actor, act):
    """(actor, action) indices, the action (or the actor, after the flow's first one's fashion) added when not there"""
    for i, a in enumerate(f["actors"]):
        if a["name"] == actor and not a["sub"]:
            if act not in a["actions"]:
                a["actions"].append(act)
            return i, a["actions"].index(act)
    base = f["actors"][0]
    f["actors"].append({"name": actor, "sub": "", "arg": "", "actions": [act], "queries": [], "params": base["params"],
                        "ep": base["ep"], "cut": base["cut"]})
    return len(f["actors"]) - 1, 0


def act(f, actor, name, params):
    a, x = slot(f, actor, name)
    return {"name": "", "kind": "action", "next": NONE, "actor": a, "act": x, "params": params}


def set_bool(f, name, on=True):
    return act(f, "GameDataActor", "EventTriggerSetGameDataBool",
               [("Index", (2, -1)), ("GameDataName", (5, name)), ("Value", (3, TRUE if on else 0))])


def step(f, quest, name):
    return act(f, "ChallengeSystemActor", "EventExecuteProgressChallengeStep",
               [("ChallengeName", (5, quest)), ("StepName", (5, name)), ("IsIgnoreCompletedChallenge", (3, 0)),
                ("IsIgnoreChallengeProgressUI", (3, TRUE)), ("IsWaitEnd", (3, TRUE))])


def fade_in(f):
    return act(f, "UISystemActor", "EventEventFadeIn",
               [("Color", (2, 0)), ("IsNoPlayAnime", (3, 0)), ("Length", (2, 1)), ("IsWaitEnd", (3, 1))])


def loading_wait(f):
    return act(f, "UISystemActor", "EventWaitCloseLoadingFade", [("IsWaitEnd", (3, 1))])


def chain(f, prefix, events, then):
    """the events appended in a row, the last going on to then: the first's index"""
    base = len(f["events"])
    for i, v in enumerate(events):
        v = dict(v)
        set_next(v, base + i + 1 if i + 1 < len(events) else then)
        v["name"] = "%s%d" % (prefix, base + i)
        f["events"].append(v)
    if len(f["events"]) >= NONE:
        raise Error("story skip: too many events in the flow")
    return base


def guard(f, prefix):
    if any(v["name"].startswith(prefix) for v in f["events"]):
        raise Error("story skip: %s was already changed" % f["name"])


def find_action(f, name, want):
    i = find(f, name)
    if action(f, i) != want:
        raise Error("story skip: %s in %s is not %s, the game files differ" % (name, f["name"], want))
    return i


def set_param(v, key, value):
    params = v.get("params")
    if not params or not any(k == key for k, _ in params):
        raise Error("story skip: the event %s has no %s" % (v["name"], key))
    v["params"] = [(k, value if k == key else x) for k, x in params]


def transition_to_flag(f, prefix, name, scene, to=None):
    """the transition name (checked to play scene) made a write of the scene's played flag"""
    i = find_action(f, name, "EventSystemActor.EventTransition")
    if text(f["events"][i], "EventName") != scene:
        raise Error("story skip: %s in %s does not play %s, the game files differ" % (name, f["name"], scene))
    nxt = to if to is not None else next_of(f["events"][i])
    v = set_bool(f, "HavePlayedEvent." + scene)
    v["next"], v["name"] = nxt, "%s%d" % (prefix, i)
    f["events"][i] = v
    return i


# ---- Saria's bridge and gift, the field owl

def patch_bridge(f):
    p = "FasterQuestSaria"
    guard(f, p)
    duck, long_, release, gift = (find(f, n) for n in ("Event58", "Event43", "Event115", "Event44"))
    ev = f["events"]
    if text(ev[long_], "EventName") != "Dm_Kokiri_0150" or text(ev[gift], "EventName") != "Dm_Kokiri_0155":
        raise Error("story skip: the bridge scenes are not where they were, the game files differ")
    if next_of(ev[duck]) != long_ or next_of(ev[release]) != gift:
        raise Error("story skip: the bridge flow no longer runs ducking -> 0150 and release -> 0155")
    first = chain(f, p, [set_bool(f, "HavePlayedEvent.Dm_Kokiri_0150")], release)
    set_next(ev[duck], first)


def _ends(f, start):
    seen, todo = [], [start]
    while todo:
        i = todo.pop()
        v = f["events"][i]
        if v["kind"] == "switch":
            todo.extend(to for _, to in v["cases"])
            continue
        n = next_of(v)
        if n is None:
            raise Error("story skip: a gift event has no single next")
        if n not in seen:
            seen.append(n)
    if len(seen) != 1:
        raise Error("story skip: the gift event %s does not end on one next" % f["events"][start]["name"])
    return seen[0]


def _retarget(f, start, frm, to):
    todo = [start]
    while todo:
        i = todo.pop()
        v = f["events"][i]
        if v["kind"] == "switch":
            todo.extend(t for _, t in v["cases"])
        elif next_of(v) == frm:
            set_next(v, to)


def patch_gift(f):
    """the short gift scene only its own get window, then its grant"""
    grant, show = find(f, "Event68"), find(f, "Event77")
    ev = f["events"]
    if action(f, grant) != "PouchSystemActor.EventTriggerAddOrRemovePouchContent" and ev[grant]["kind"] != "switch":
        raise Error("story skip: the gift scene's grant is not a pouch add, the game files differ")
    if ev[show]["kind"] != "switch" and not (ev[show]["kind"] == "sub" and ev[show]["flow"] == "GetPouchContent" and
                                            ev[show]["entry"] == "DisplayGetByActorName"):
        raise Error("story skip: the gift scene's get window is not GetPouchContent:DisplayGetByActorName")
    c01 = next((e for e in f["entries"] if e["name"] == "C01"), None)
    entry = next((e for e in f["entries"] if e["name"] == "EntryPoint0"), None)
    if c01 is None or entry is None:
        raise Error("story skip: the gift scene has no C01 cut or EntryPoint0")
    if entry["main"] == show:
        raise Error("story skip: the gift scene was already changed")
    entry["main"], entry["subs"] = show, list(c01["subs"])
    _retarget(f, show, _ends(f, show), grant)
    _retarget(f, grant, _ends(f, grant), NONE)


def cut_owls(f, cuts):
    p = "FasterQuestOwl"
    guard(f, p)
    for name, scene in cuts:
        transition_to_flag(f, p, name, scene)


# ---- the burning village

def patch_burning(f):
    p = "FasterQuestBurn"
    guard(f, p)
    if not any(e["name"] == "KakarikoVillage_MelodyGet_Shadow" for e in f["entries"]):
        raise Error("story skip: the Nocturne boot entry is missing, the game files differ")
    sword = find_action(f, "Event37", "Player_Event.EventTriggerEquipmentUserRequestCreateStaticEquipment")
    log = find_action(f, "Event484", "UISystemActor.EventTriggerSetIsNotClearMessageLog")
    find_action(f, "Event327", "GameSystemActor.EventTriggerBancRequestBeforehandLoad")
    change = find_action(f, "Event329", "GameSystemActor.EventReserveBancChange")
    ev = f["events"]
    if text(ev[change], "BootEventName") != "KakarikoVillage_FlashbackScenes" or \
            text(ev[change], "NextBanc") == "KakarikoVillage_Adult_Alternative":
        raise Error("story skip: the burning village no longer changes to the plain village for the flashback")
    onward = find_action(f, "Event379", "GameSystemActor.EventReserveBancChange")
    if text(ev[onward], "BootEventName") != "KakarikoVillage_MelodyGet_Shadow":
        raise Error("story skip: the flashback no longer boots the Nocturne scene")
    v = set_bool(f, "HavePlayedEvent.Dm_Kakariko_0030")
    v["next"], v["name"] = next_of(ev[sword]), "%s%d" % (p, sword)
    ev[sword] = v
    scene = transition_to_flag(f, p, "Event70", "Dm_Kakariko_0030")
    set_param(ev[scene], "GameDataName", (5, "HavePlayedEvent.Dm_Kakariko_0040"))
    set_next(ev[log], scene)
    flashback = transition_to_flag(f, p, "Event50", "Dm_Kakariko_0040")
    first = chain(f, p + "Fade", [loading_wait(f), fade_in(f)], onward)
    set_next(ev[flashback], first)


# ---- the first Master Sword draw, Zelda's escape

DRAW_FLAGS = ("HavePlayedEvent.Dm_TimeTemple_0030", "HavePlayedEvent.Dm_TimeTemple_0040", "HavePlayedEvent.Dm_SageRoom_0000",
              "HavePlayedEvent.Dm_SageRoom_0005", "HavePlayedEvent.Dm_TimeTemple_0050", "HavePlayedEvent.Dm_TimeTemple_0055",
              "HavePlayedEvent.Dm_TimeTemple_0065", "Market_Child_Firsttime_GotoAdult", "HavePlayedEvent.NaviHint_Shield_Hylian")
DRAW_STEPS = (("SageOfLight", "Complete"), ("AllSage", "Step01"), ("SageOfForest", "Step01"))


def rauru_gift(raw):
    """what Rauru's own scene gives (Dm_SageRoom_0005's Event48, its ActorName)"""
    f = bfevfl.parse(raw)["flows"][0]
    v = f["events"][182] if len(f["events"]) > 182 else None
    if not v or v["name"] != "Event48" or not text(v, "ActorName"):
        raise Error("story skip: Rauru's gift is not where it was, the game files differ")
    return text(v, "ActorName")


def patch_draw(f, medal, got):
    p = "FasterQuestDraw"
    guard(f, p)
    ev = f["events"]
    sw = find(f, "Event23")
    if ev[sw]["kind"] != "switch" or dict(ev[sw]["params"] or []).get("EventName") != (5, "Dm_TimeTemple_0040") or \
            len(ev[sw]["cases"]) != 2:
        raise Error("story skip: the draw check does not test Dm_TimeTemple_0040, the game files differ")
    later = find(f, "Event22")
    if text(ev[later], "EventName") != "Market_Child_Field_ChildToAdult" or action(f, later) != "EventSystemActor.EventTransition":
        raise Error("story skip: the later draw no longer goes to Market_Child_Field_ChildToAdult")
    events = [set_bool(f, n) for n in DRAW_FLAGS]
    give = find_action(f, "Event115", "PouchSystemActor.EventTriggerAddOrRemovePouchContent")
    if text(ev[give], "Actor") != "Weapon_Sword_Master":
        raise Error("story skip: the Ganondorf path no longer gives the Master Sword")
    sword = dict(ev[give])
    set_param(sword, "IsEquipDIrect", (3, 0))
    gift = dict(sword)
    set_param(gift, "Actor", (5, medal))
    events += [sword, gift] + ([set_bool(f, got)] if got else []) + [step(f, q, s) for q, s in DRAW_STEPS]
    go = dict(ev[later])
    go["next"] = NONE
    t = chain(f, p, [go], NONE)
    rec = find(f, "Event102")
    if ev[rec]["kind"] != "sub" or ev[rec]["entry"] != "Recovery":
        raise Error("story skip: Event102 is not the Recovery call, the game files differ")
    after = next_of(ev[rec])
    a_ = ev[after] if after != NONE else None
    complete = lambda v: text(v, "ChallengeName") == "DoorOfTime" and text(v, "StepName") == "Complete"   # noqa: E731
    if a_ and a_["kind"] == "switch":
        yes = next((to for val, to in a_["cases"] if val == 0), None)
        if yes is None or not complete(ev[yes]):
            raise Error("story skip: the quest guard does not lead to the DoorOfTime Complete request")
        done = dict(ev[yes])
        c = chain(f, p, [done], t)
        g = dict(a_)
        g["cases"] = [(val, c if val == 0 else t) for val, _ in a_["cases"]]
        g["name"] = "%s%d" % (p, len(ev))
        ev.append(g)
        tail = len(ev) - 1
    elif a_ and a_["kind"] == "action" and complete(a_):
        tail = chain(f, p, [dict(a_)], t)
    else:
        raise Error("story skip: Recovery is not followed by the DoorOfTime Complete request")
    first = chain(f, p, events, tail)
    ev[sw]["cases"] = [(val, first if val == 1 else to) for val, to in ev[sw]["cases"]]
    if not any(val == 1 for val, _ in ev[sw]["cases"]):
        raise Error("story skip: the draw check has no false case")


def patch_escape(f):
    p = "FasterQuestEscape"
    guard(f, p)
    transition_to_flag(f, p, "Event13", "Dm_HrlField_0060")
    i = find_action(f, "Event12", "ChallengeSystemActor.EventExecuteProgressChallengeStep")
    if text(f["events"][i], "ChallengeName") != "DoorOfTime" or text(f["events"][i], "StepName") != "Step04":
        raise Error("story skip: Event12 is not the DoorOfTime Step04 request, the game files differ")
    set_param(f["events"][i], "StepName", (5, "Step05"))


# ---- the Light Arrows

def patch_light_arrows(f):
    p = "FasterQuestArrows"
    guard(f, p)
    ev = f["events"]
    grant = find_action(f, "Event17", "EventSystemActor.EventTransition")
    if text(ev[grant], "EventName") != "Dm_TimeTemple_0130":
        raise Error("story skip: AllSage no longer plays the Light Arrows scene")
    reset = find(f, "Event116")
    if ev[reset]["kind"] != "fork":
        raise Error("story skip: the Light Arrows reset is not a fork, the game files differ")
    unequip = find_action(f, "Event179", "Player_Event.EventPlayerUnequip")
    fade = find_action(f, "Event97", "UISystemActor.EventEventFadeIn")
    done = find_action(f, "Event10", "ChallengeSystemActor.EventExecuteProgressChallengeStep")
    sword = find_action(f, "Event175", "Player_Event.EventTriggerEquipmentUserRequestCreateStaticEquipment")
    v = set_bool(f, "HavePlayedEvent.Dm_TimeTemple_0090")
    v["next"], v["name"] = next_of(ev[sword]), "%s%d" % (p, sword)
    ev[sword] = v
    for name, scene in (("Event12", "Dm_TimeTemple_0090"), ("Event13", "Dm_TimeTemple_0095"), ("Event14", "Dm_TimeTemple_0110"),
                        ("Event16", "Dm_TimeTemple_0115"), ("Event63", "Dm_TimeTemple_0125"), ("Event42", "Dm_TimeTemple_0135")):
        transition_to_flag(f, p, name, scene, reset if scene == "Dm_TimeTemple_0135" else None)
    set_next(ev[unequip], fade)
    set_next(ev[fade], done)


# ---- Sheik's song scenes

SHEIK_CUTS = (
    ("Dm_MelodyGet_Forest", "Event307", ("Event318",), "Event22", "Event17", ("Event60", "Event167"), "Event330", ()),
    ("Dm_MelodyGet_Fire", "Event0", (), "Event192", "Event204", ("Event38", "Event43", "Event244", "Event152"), "Event301", ()),
    ("Dm_MelodyGet_Water", "Event44", (), "Event29", "Event26", ("Event18", "Event66", "Event47", "Event69", "Event19", "Event74",
                                                                 "Event282"), "Event123", ()),
    ("Dm_MelodyGet_Shadow", "Event119", (), "Event21", "Event18", ("Event76", "Event36"), None, ("Event45",)),
    ("Dm_MelodyGet_Spilit", "Event253", (), "Event17", "Event14", ("Event112", "Event153", "Event63"), "Event282", ()),
    ("Dm_MelodyGet_Shine", "Event253", (), "Event53", "Event220", ("Event133", "Event100", "Event46", "Event103", "Event129",
                                                                   "Event116", "Event189"), None, ("Event5",)),
)


def _copy(f, name):
    v = dict(f["events"][find(f, name)])
    if next_of(v) is None:
        raise Error("story skip: %s in %s has no single next, the game files differ" % (name, f["name"]))
    return v


def patch_sheik(f, cut):
    _, start, before, grant_n, close_n, tail, end_n, stops = cut
    p = "FasterQuestSheik"
    guard(f, p)
    grant = find(f, grant_n)
    close = find_action(f, close_n, "GameSystemActor.EventCloseMessageDialog")
    seen, todo, reached = set(), [grant], False
    while todo:
        i = todo.pop()
        if i == NONE or i in seen or len(seen) > 256:
            continue
        if i == close:
            reached = True
            continue
        seen.add(i)
        v = f["events"][i]
        if v["kind"] in ("switch", "subswitch"):
            todo.extend(to for _, to in v["cases"])
        elif v["kind"] == "fork":
            todo.extend(v["forks"] + [v["join"]])
        elif next_of(v) is not None:
            todo.append(next_of(v))
    if not reached:
        raise Error("story skip: the song grant of %s is not followed by its message close" % f["name"])
    s = find(f, start)
    end = find(f, end_n) if end_n else NONE
    stop_i = [find(f, n) for n in stops]
    pre = [_copy(f, n) for n in before]
    post = [_copy(f, n) for n in tail]
    to_grant = chain(f, p, pre, grant) if pre else grant
    set_next(f["events"][s], to_grant)
    set_next(f["events"][close], chain(f, p, post, end) if post else end)
    for i in stop_i:
        set_next(f["events"][i], NONE)
    f["events"][s]["name"] = "%s%d" % (p, s)


# ---- the files, each changed whole

def _flow(bf, name):
    return bfevfl.flow_named(bf, name)


def written_flags(bf):
    """every flag a flow writes (its GameDataActor bool writes' names)"""
    out = set()
    for f in bf["flows"]:
        for i, v in enumerate(f["events"]):
            if action(f, i) == "GameDataActor.EventTriggerSetGameDataBool":
                n = text(v, "GameDataName")
                if n:
                    out.add(n)
    return out


def files(rauru_raw, is_flag):
    """{file: change(raw) -> bytes} of every flow the Story Scenes row changes. is_flag(name): the game's save data has the
    Bool (each flag a change writes is checked by it)"""
    medal = rauru_gift(rauru_raw)
    got = "IsGet." + medal if is_flag("IsGet." + medal) else None

    def edit(raw, change):
        bf = bfevfl.parse(raw)
        before = written_flags(bf)
        change(bf)
        out = bfevfl.write(bf)
        if bfevfl.parse(out) != bf:
            raise Error("story skip: a changed flow does not read back as it was written")
        missing = sorted(n for n in written_flags(bf) - before if not is_flag(n))
        if missing:
            raise Error("story skip: %s would write flags the game has none of: %s" % (bf["name"], ", ".join(missing)))
        return out
    d = "Event/EventFlow/%s.bfevfl.zs"
    out = {
        d % "Goto_HyruleCastle": lambda raw: edit(raw, lambda bf: (patch_bridge(_flow(bf, "Goto_HyruleCastle")),
                                                                   cut_owls(_flow(bf, "Goto_HyruleCastle"),
                                                                            (("Event59", "Dm_HrlField_0005"),
                                                                             ("Event12", "Dm_HrlField_0010"))))),
        d % "Dm_Kokiri_0155": lambda raw: edit(raw, lambda bf: patch_gift(_flow(bf, "Dm_Kokiri_0155"))),
        d % "Get_StoneOfWater": lambda raw: edit(raw, lambda bf: cut_owls(_flow(bf, "Get_StoneOfWater"),
                                                                          (("Event81", "Dm_ZoraRiver_0000"),))),
        d % "Dm_SY_BancChangeArrive": lambda raw: edit(raw, lambda bf: (
            cut_owls(_flow(bf, "Dm_SY_BancChangeArrive"), (("Event214", "Dm_LostWood_0000"),
                                                            ("Event209", "Dm_LostWood_0000_GoronCity"),
                                                            ("Event211", "Dm_LostWood_0010"))),
            patch_burning(_flow(bf, "Dm_SY_BancChangeArrive")))),
        d % "DoorOfTime": lambda raw: edit(raw, lambda bf: (patch_draw(_flow(bf, "DoorOfTime"), medal, got),
                                                            patch_escape(_flow(bf, "DoorOfTime")))),
        d % "AllSage": lambda raw: edit(raw, lambda bf: patch_light_arrows(_flow(bf, "AllSage"))),
    }
    for cut in SHEIK_CUTS:
        out[d % cut[0]] = (lambda c: lambda raw: edit(raw, lambda bf: patch_sheik(_flow(bf, c[0]), c)))(cut)
    return out, medal
