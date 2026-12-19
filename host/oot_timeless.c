/* (Triforce) Cheats' Timeless Equipment, young Link's side. The menus' side is host/hos_main.c oot_timeless_tick and
   gpu/vk/radial_menu.cpp wearable_now.

   The game leaves young Link's tunic, boots and gauntlets slots (8, 9, 10) empty whatever the save says he wears: f_82e16c80,
   which dresses him from it, and f_81033f20, which makes a piece's actor, both ask f_804d6db0 (is he the child) first.
   hos_oot_timeless_slot has both go on (nx2/oot_patches.py patch_timeless). The gauntlets are worn whenever they are got; what
   he can lift is the save's LiftGrade, held by f_82ea78d0 to the most his own model is set to (+0x2f8: young Link's the
   bracelet's), and hos_oot_timeless_lift lets him have the save's. They fit him as they are: his hands are nearly the adult's.

   The Goron and Zora tunics are the adult's: bound to his bones by name with their own size, and they hide his own clothes by
   names young Link's model does not have. hos_oot_timeless_bone, at f_82ec2050's copy of each of the wearer's bones to the
   tunic's, scales the copy to young Link's build (his bones are about 0.64 of the adult's, but he is stockier and his head is
   nearly as large: a size for each part of the body), and his own tunic, cap and belts are hidden while he wears one. The
   wearer is young Link when his hips rest lower than the adult's, so the pause menu's figure is dressed the same. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include "oot_body.h"
#include "../gpu/vk/vk_api.h"

int rx_option(int id, int otherwise);
/* (everything here asks it first: with the row off each answer is the game's own, so a tunic or boots a glitch puts on the child
   do what they do on the console: nothing) */
static int timeless_on(void) { return rx_option(HOS_OPT_TIMELESS, 0) > 0; }

/* f_82e16c80, f_81033f20: 1 when this slot is dressed though he is the child */
int hos_oot_timeless_slot(uint32_t slot) { return slot >= 8 && slot <= 10 && timeless_on(); }
/* f_804d6eb0, which finds what the boots he wears do (the Iron Boots' weight, the Hover Boots' float): 1 when it goes on for the child */
int hos_oot_timeless_boots(void) { return timeless_on(); }
/* f_82ea78d0: the most Link can lift (0 nothing more, 1 the bracelet's, 2 the silver gauntlets', 3 the golden ones') */
uint32_t hos_oot_timeless_lift(uint32_t most) { return timeless_on() ? 3 : most; }

/* Cheats' Super Tunic: what Link wears (+0x18 he) has the bits of what it keeps off him at +0x12cc, 2 the heat and 4 drowning.
   f_80398360 gathers them from each piece, but only when his gear changes: so both are kept set at each of his updates while the
   row is on (super_tunic_update), and from its start in f_80398360 too; when it is switched off the game gathers them again */
static int super_on(void) { return rx_option(HOS_OPT_SUPER_TUNIC, 0) > 0; }
static uint64_t link_now;   /* (the Link of the last update) */
void hos_oot_super_tunic(Ctx *c) {
    if (!super_on()) return;
    const uint64_t worn = c->x[19], actor = plausible(worn, 0x13a8) ? recomp_load64(c, worn + 0x18) : 0;
    if (actor && actor == __atomic_load_n(&link_now, __ATOMIC_RELAXED)) recomp_store8(c, worn + 0x12cc, 6);
}
static void super_tunic_update(Ctx *c, uint64_t actor) {
    static int was;
    const int on = super_on();
    __atomic_store_n(&link_now, actor, __ATOMIC_RELAXED);
    if (!on && !was) return;
    const uint64_t components = recomp_load64(c, actor + 0x270);
    const uint64_t worn = plausible(components, 0x208) ? recomp_load64(c, components + 0x200) : 0;
    if (!plausible(worn, 0x13a8) || recomp_load64(c, worn + 0x18) != actor) return;
    if (on) {
        const uint8_t bits = (uint8_t)recomp_load8(c, worn + 0x12cc);
        if ((bits & 6) != 6) recomp_store8(c, worn + 0x12cc, bits | 6);
    } else oot_call(c, 0x80398360ULL, worn, 0, 0, 0);
    if (on != was) hos_log("cheats: Super Tunic %s", on ? "on" : "off: what he wears counted again");
    was = on;
}

/* f_830350a0, which has Link draw an item, has looked for it among what he keeps ready (found: 0 not there; key: its name's hash).
   The lent items stay in his list until the game is started again, so with the row off since they are not there, as in the game.
   Whose list it is shows by the bow, the adult's alone */
static int held_has(Ctx *c, uint64_t holder, uint32_t key) {   /* (f_82dd7f60's look: +0x28 the places, 0x20 each, +0x34 how many) */
    const uint32_t n = plausible(holder, 0x38) ? recomp_load32(c, holder + 0x34) : 0;
    const uint64_t places = n && n <= 4096 ? recomp_load64(c, holder + 0x28) : 0;
    if (!plausible(places, 32ULL * n)) return 0;
    for (uint32_t i = 0, at = key % n; i < n; i++, at = at + 1 < n ? at + 1 : 0) {
        const uint32_t k = recomp_load32(c, places + 32ULL * at);
        if (k == key) return 1;
        if (!k) return 0;
    }
    return 0;
}
uint64_t hos_oot_timeless_draw(Ctx *c, uint64_t found, uint32_t key, uint64_t holder) {
    if (!found || timeless_on()) return found;
    enum { BOW = 0xeda9b3d8u, STICK = 0x24b40603u, HAMMER = 0x12fbfee8u, HOOKSHOT = 0x0f30765cu, LONGSHOT = 0x276ba478u };
    const int adults = key == HAMMER || key == HOOKSHOT || key == LONGSHOT;
    if (!adults && key != STICK) return found;
    return held_has(c, holder, BOW) == adults ? found : 0;
}

/* ---- the tunic's fit */
#define FIT_BONES 256
#define CHILD_HIPS 0.75f   /* (Skl_Root's rest height: young Link's 0.58, the adult's 0.91) */
static const struct { const char *start; float size; } fit_parts[] = {
    {"Head", 1.06f}, {"Face", 1.06f}, {"Ear", 1.06f}, {"Eye", 1.06f},  {"Ph_Ear", 1.06f},  {"Ph_Cap", 0.90f}, {"Neck", 0.85f},
    {"Ph_Collar", 0.85f}, {"Ph_Eri", 0.85f}, {"Arm", 0.95f}, {"Clav", 0.95f}, {"Ph_Shl", 0.95f}, {"Wrist", 0.95f},
    {"Elbow", 0.95f}, {"Shoulder", 0.95f}, {"Leg", 1.05f}, {"Knee", 1.05f}, {"Ankle", 1.05f}, {"Waist", 0.86f},
    {"Skl_Root", 0.86f}, {"Ph_Skirt", 0.86f}, {"Pod", 0.86f}, {"Ph_Porch", 0.86f},
};
#define FIT_REST 0.82f   /* (the torso, and what is not named above) */
static struct { uint64_t tunic, wearer; int child, n; float size[FIT_BONES]; } fits[4];   /* (by the two skeletons' resources) */
static int fit_next;
static SRWLOCK fit_lock = SRWLOCK_INIT;

/* a part of a model's skeleton's resource (+0x10 its bones, 0x58 each: +0 the name, +0x4c the rest's place; +0x38 how many) */
static uint64_t skeleton_res(Ctx *c, uint64_t model, int part) {
    if (!plausible(model, 0x30) || part < 0 || part >= (int)recomp_load32(c, model + 0x20)) return 0;
    const uint64_t parts = recomp_load64(c, model + 0x28), p = plausible(parts, 8ULL * (part + 1)) ? recomp_load64(c, parts + 8ULL * part) : 0;
    const uint64_t inst = plausible(p, 8) ? recomp_load64(c, p) : 0;
    const uint64_t bones = plausible(inst, 0x300) ? recomp_load64(c, inst + 0xf8) : 0;
    const uint64_t res = plausible(bones, 0x28) ? recomp_load64(c, bones) : 0;
    return plausible(res, 0x40) ? res : 0;
}
static int bone_named(Ctx *c, uint64_t res, int i, char out[48]) {
    const uint64_t bone = recomp_load64(c, res + 0x10) + 0x58ULL * i, name = plausible(bone, 0x58) ? recomp_load64(c, bone) : 0;
    const int n = plausible(name, 2) ? recomp_load16(c, name) : 0;
    if (n <= 0 || n > 47 || !plausible(name + 2, (uint64_t)n)) return 0;
    for (int k = 0; k < n; k++) out[k] = (char)recomp_load8(c, name + 2 + k);
    out[n] = 0;
    return 1;
}
static int fit_find(Ctx *c, uint64_t tunic, uint64_t wearer) {   /* (under fit_lock: which fit, made the first time) */
    for (int i = 0; i < 4; i++)
        if (fits[i].tunic == tunic && fits[i].wearer == wearer) return i;
    const int at = fit_next++ & 3;
    char name[48];
    fits[at].tunic = tunic, fits[at].wearer = wearer, fits[at].child = 0;
    for (int i = 0, n = recomp_load16(c, wearer + 0x38); i < n && i < 16; i++)
        if (bone_named(c, wearer, i, name) && !strcmp(name, "Skl_Root"))
            fits[at].child = ld_f(c, recomp_load64(c, wearer + 0x10) + 0x58ULL * i + 0x50) < CHILD_HIPS;
    const int n = recomp_load16(c, tunic + 0x38);
    fits[at].n = n < FIT_BONES ? n : FIT_BONES;
    for (int i = 0; i < fits[at].n; i++) {
        fits[at].size[i] = FIT_REST;
        if (!bone_named(c, tunic, i, name)) continue;
        for (unsigned k = 0; k < sizeof fit_parts / sizeof fit_parts[0]; k++)
            if (!strncmp(name, fit_parts[k].start, strlen(fit_parts[k].start))) {
                fits[at].size[i] = fit_parts[k].size;
                break;
            }
    }
    hos_log("timeless: a tunic's fit: %d bones, worn by %s", fits[at].n, fits[at].child ? "young Link (sized to him)" : "the adult (as it is)");
    return at;
}

/* ---- his own clothes under it */
static const char *const own_clothes[] = {"Mt_Cloth", "Mt_Cloth_Parts", "Mt_Cloth_Parts_AlphaMask", "Mt_Feather",
                                          "Mt_ShoulderBelt", "Mt_Vest", "Mt_Metal"};
static struct { uint64_t model; uint32_t seen; } dressed[4];   /* (the models whose clothes are hidden, and Link's update then) */
static uint32_t updates;

/* each shown or hidden on every part of the model (a part's instance: its find at +0xd0, its set at +0x1c8) */
static void own_clothes_show(Ctx *c, uint64_t model, int show) {
    if (!plausible(model, 0x30)) return;
    const uint64_t parts = recomp_load64(c, model + 0x28), sp = (c->x[31] - 256) & ~15ULL;
    const uint32_t n = recomp_load32(c, model + 0x20);
    if (!n || n > 16 || !plausible(parts, 8ULL * n)) return;
    for (uint32_t part = 0; part < n; part++) {
        const uint64_t p = recomp_load64(c, parts + 8ULL * part), inst = plausible(p, 8) ? recomp_load64(c, p) : 0;
        const uint64_t vt = plausible(inst, 0x300) ? recomp_load64(c, inst) : 0;
        if (vt < hos_image_base || vt >= hos_image_end) continue;
        const uint64_t find = recomp_load64(c, vt + 0xd0), set = recomp_load64(c, vt + 0x1c8);
        if (find < hos_image_base || find >= hos_image_end || set < hos_image_base || set >= hos_image_end) continue;
        for (unsigned i = 0; i < sizeof own_clothes / sizeof own_clothes[0]; i++) {
            const size_t len = strlen(own_clothes[i]);
            for (size_t k = 0; k <= len; k++) recomp_store8_sp(c, sp + 16 + k, (uint8_t)own_clothes[i][k]);
            recomp_store64_sp(c, sp, sp + 16);
            Ctx call = *c;
            call.x[31] = sp - 64;
            const int32_t at = (int32_t)oot_call(&call, find, inst, sp, 0, 0);
            if (at < 0 || at > 4096) continue;
            call = *c, call.x[31] = sp - 64;
            oot_call(&call, set, inst, (uint64_t)at, show != 0, 0);
        }
    }
}

/* f_82ec2050, before it gives a piece's bone the wearer's place: x19 the binding (+0x1f0 the piece's actor), x20 the wearer's
   model, x21 the piece's, x22 which bone of the two's, x1 the piece's bone (its part, its index: s16s), x2 the place (3 rows of 4) */
void hos_oot_timeless_bone(Ctx *c) {
    if (!timeless_on()) return;
    const uint64_t actor = plausible(c->x[19], 0x210) ? recomp_load64(c, c->x[19] + 0x1f0) : 0, wearer = c->x[20];
    char name[48];
    if (!actor || !actor_name(c, actor, name) || strncmp(name, "Armor_Adult_", 12) || (strcmp(name + 12, "Goron") && strcmp(name + 12, "Zora")))
        return;
    const uint64_t tunic = skeleton_res(c, c->x[21], (int16_t)recomp_load16(c, c->x[1])), body = skeleton_res(c, wearer, 0);
    const int bone = (int16_t)recomp_load16(c, c->x[1] + 2);
    if (!tunic || !body) return;
    AcquireSRWLockExclusive(&fit_lock);
    const int at = fit_find(c, tunic, body), child = fits[at].child;
    const float size = bone >= 0 && bone < fits[at].n ? fits[at].size[bone] : FIT_REST;
    if (child && !c->x[22]) {
        int i = 0;
        while (i < 4 && dressed[i].model != wearer) i++;
        for (int k = 0; i == 4 && k < 4; k++)
            if (!dressed[k].model) i = k;
        if (i < 4) dressed[i].model = wearer, dressed[i].seen = updates;
    }
    ReleaseSRWLockExclusive(&fit_lock);
    if (!child) return;
    for (int row = 0; row < 3; row++)
        for (int k = 0; k < 3; k++) {   /* (the fourth of a row is the place itself) */
            const uint64_t v = c->x[2] + 16ULL * row + 4ULL * k;
            union { float f; uint32_t u; } m = {.u = recomp_load32(c, v)};
            m.f *= size;
            recomp_store32_sp(c, v, m.u);
        }
    if (!c->x[22]) own_clothes_show(c, wearer, 0);   /* (each time: the game may show them again) */
}

/* Link's update: his own clothes shown again once he wears no tunic over them (its bones not bound for a few updates; a model
   that is not his now is only forgotten) */
static void dress_at_change(Ctx *c, uint64_t actor) {   /* (the row switched: young Link dressed by it at once; the adult's slots were never shut) */
    static int was = -1;
    const int on = timeless_on();
    if (on == was) return;
    const int first = was < 0;
    was = on;
    if (first || !(oot_call(c, 0x804d6db0ULL, actor, 0, 0, 0) & 1)) return;   /* (made with the row as it is; the adult) */
    const uint64_t slot = recomp_load64(c, 0x84c9e0d0ULL), pouch = slot ? recomp_load64(c, slot) : 0;
    const uint64_t worn = plausible(pouch, 0x478) ? recomp_load64(c, pouch + 0x470) : 0;   /* (what f_82e16290 made him wear) */
    if (!plausible(worn, 0x20) || recomp_load64(c, worn + 0x18) != actor) return;
    for (int i = 0; i < 3; i++) {
        if (on) oot_call(c, 0x82e16c80ULL, worn, 8 + i, 0, 0);   /* (a slot from the save) */
        else oot_call(c, 0x810cceb0ULL, worn, 1 + i, 0, 0);      /* (the piece taken off) */
    }
    hos_log("timeless: young Link's tunic, boots and gauntlets %s", on ? "put on as the save has them" : "taken off");
}
/* (the log: what his clothes keep off him, the bits f_80398360 makes from what he wears when it changes (+0x12cc): 2 the heat, 4 drowning) */
static void effects_told(Ctx *c, uint64_t actor) {
    static int was = -1;
    const uint64_t components = timeless_on() || super_on() ? recomp_load64(c, actor + 0x270) : 0;
    const uint64_t worn = plausible(components, 0x208) ? recomp_load64(c, components + 0x200) : 0;
    const int bits = plausible(worn, 0x12d0) ? recomp_load8(c, worn + 0x12cc) & 6 : -1;
    if (bits == was || bits < 0) return;
    was = bits;
    hos_log("timeless: his clothes keep off him: %s%s%s", bits & 2 ? "the heat" : "", bits == 6 ? ", " : "",
            bits & 4 ? "drowning" : bits ? "" : "nothing");
}
void hos_oot_timeless_update(Ctx *c, uint64_t actor) {
    uint64_t gone = 0;
    dress_at_change(c, actor);
    super_tunic_update(c, actor);
    effects_told(c, actor);
    AcquireSRWLockExclusive(&fit_lock);
    updates++;
    for (int i = 0; i < 4; i++)
        if (dressed[i].model && updates - dressed[i].seen > 10) {
            if (!gone) gone = dressed[i].model;
            else if (dressed[i].model != gone) continue;   /* (the next, at the next update) */
            dressed[i].model = 0;
        }
    ReleaseSRWLockExclusive(&fit_lock);
    if (gone && oot_call(c, 0x80994de0ULL, actor, 0, 0, 0) == gone) own_clothes_show(c, gone, 1);
}
