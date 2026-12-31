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
   wearer is young Link when his hips rest lower than the adult's, so the pause menu's figure is dressed the same.

   Playable Linkle's tunics (her mod on) are the grown one whole, which no child can wear: young Linkle keeps her own clothes,
   coloured for the tunic (hos_oot_timeless_tunic, host/oot_cosmetics.c), and what it keeps off her is set (linkle_tunic_update).
   That is so without the row too, where a glitch has the game itself put one on the child (hos_oot_linkle_tunic): she then has
   what it gives on the console, no more, and the game does not fall over her model. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "oot_body.h"
#include "../gpu/vk/vk_api.h"
#include "../gpu/vk/oot_game_data.h"

int rx_option(int id, int otherwise);
/* (everything here asks it first: with the row off each answer is the game's own, so a tunic or boots a glitch puts on the child
   do what they do on the console: nothing) */
static int timeless_on(void) { return rx_option(HOS_OPT_TIMELESS, 0) > 0; }

/* f_82e16c80, f_81033f20: 1 when this slot is dressed though he is the child */
int hos_oot_cosmetics_linkle(void);   /* host/oot_cosmetics.c: 1 with Playable Linkle on */
int hos_oot_timeless_slot(uint32_t slot) { return slot >= 8 && slot <= 10 && timeless_on() && !(slot == 8 && hos_oot_cosmetics_linkle()); }
static int tunic_named(const char *name) { return !strcmp(name, "Armor_Adult_Goron") ? 1 : !strcmp(name, "Armor_Adult_Zora") ? 2 : 0; }
/* f_81033f20, which makes a piece's actor (x19 who wears it, +0x18 the actor; x26 its name's text), past the game's own refusals:
   1 when it is a tunic for young Linkle, which is then not made. The row is not asked: what comes here is being put on her */
static SRWLOCK given_lock = SRWLOCK_INIT;
static struct { uint64_t actor; int tunic; } given;   /* (the last one kept from her, and from which of her) */
static int given_now;                                 /* (the one she is in, at her last update) */
int hos_oot_linkle_tunic(Ctx *c) {
    if (!hos_oot_cosmetics_linkle()) return 0;
    const uint64_t actor = plausible(c->x[19], 0x20) ? recomp_load64(c, c->x[19] + 0x18) : 0;
    const uint64_t text = plausible(c->x[26], 8) ? recomp_load64(c, c->x[26]) : 0;
    char name[48] = "", who[48];
    for (int n = 0; plausible(text, 48) && n < 47 && (name[n] = (char)recomp_load8(c, text + n)); n++) name[n + 1] = 0;
    const int tunic = tunic_named(name);
    if (!tunic || !actor || !actor_name(c, actor, who) || (strcmp(who, "Player_Child") && strcmp(who, "PouchPlayer_Child"))) return 0;
    static uint64_t told;
    AcquireSRWLockExclusive(&given_lock);
    if (who[1] == 'l') given.actor = actor, given.tunic = tunic;   /* (the pause menu's is not her) */
    const int again = told == actor + (uint64_t)tunic;
    told = actor + (uint64_t)tunic;
    ReleaseSRWLockExclusive(&given_lock);
    if (!again) hos_log("timeless: %s is not made for young Linkle (%s): her own clothes in its colour", name, who);
    return 1;
}
/* the tunic young Linkle is in, by the row as the save has it: 0 her own (or the adult, Link), 1 the Goron Tunic, 2 the Zora Tunic */
int hos_oot_timeless_tunic(void) {
    const int glitched = __atomic_load_n(&given_now, __ATOMIC_RELAXED);
    if (!timeless_on() || !hos_oot_cosmetics_linkle()) return glitched;
    const OotDataMem m = oot_data_host_mem();
    char worn[64] = "";
    int child = 0;
    if (!oot_data_flag(&m, "Sequence_IsChildhood", &child) || !child || !oot_data_text(&m, "PlayerStatus.EquipArmor", worn)) return glitched;
    return tunic_named(worn);
}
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

/* (young Linkle's tunic is no piece she wears: its bit kept set as Super Tunic keeps both) */
static void given_update(uint64_t actor) {   /* (one the game put on her stays until the save has another, or she is made anew) */
    static char save[64];
    static uint64_t seen;
    char now[64] = "";
    AcquireSRWLockExclusive(&given_lock);
    if (given.tunic && given.actor == actor) {
        const OotDataMem m = oot_data_host_mem();
        oot_data_text(&m, "PlayerStatus.EquipArmor", now);
        if (seen != actor) seen = actor, memcpy(save, now, sizeof save);
        else if (strcmp(save, now)) given.tunic = 0, seen = 0;
    } else if (given.tunic && seen == given.actor) given.tunic = 0, seen = 0;
    __atomic_store_n(&given_now, given.tunic && given.actor == actor ? given.tunic : 0, __ATOMIC_RELAXED);
    ReleaseSRWLockExclusive(&given_lock);
}
static void linkle_tunic_update(Ctx *c, uint64_t actor) {
    static int was;
    given_update(actor);
    const int tunic = hos_oot_timeless_tunic();
    if (!tunic && !was) return;
    const uint64_t components = recomp_load64(c, actor + 0x270);
    const uint64_t worn = plausible(components, 0x208) ? recomp_load64(c, components + 0x200) : 0;
    if (!plausible(worn, 0x13a8) || recomp_load64(c, worn + 0x18) != actor) return;
    if (tunic != was) {
        oot_call(c, 0x80398360ULL, worn, 0, 0, 0);   /* (counted again without the last one's) */
        hos_log("timeless: young Linkle's tunic: %s", tunic == 1 ? "the Goron Tunic's colour" : tunic ? "the Zora Tunic's colour" : "her own");
    }
    was = tunic;
    const uint8_t bits = (uint8_t)recomp_load8(c, worn + 0x12cc), its = tunic == 1 ? 2 : tunic ? 4 : 0;
    if ((bits & its) != its) recomp_store8(c, worn + 0x12cc, bits | its);
}

/* Cheats' Fireproof Deku Shield: the shield's own "does not burn" (its equipment component, +0x1d8, +0x170 bit 1), which the game
   sets in the places where the Deku Shield may not burn (DisableShieldDekuBurning) and f_804c1920 gives to what burns it at each of
   its updates. Link's gear is in what he wears: +0x20 the places, 0x18 each: +8 the actor's link (+0x40 the actor, +0x48 its
   number), +0x10 the number it had. Off again, the bit is as the game had it */
static void fireproof_update(Ctx *c, uint64_t actor) {
    static uint64_t shield;   /* (the one kept from burning, and whether the game had it so) */
    static int was, the_games;
    const int on = rx_option(HOS_OPT_FIREPROOF_SHIELD, 0) > 0;
    if (!on && !was) return;
    const uint64_t components = recomp_load64(c, actor + 0x270);
    const uint64_t worn = plausible(components, 0x208) ? recomp_load64(c, components + 0x200) : 0;
    if (!plausible(worn, 0x13a8) || recomp_load64(c, worn + 0x18) != actor) return;
    for (int i = 0; i < 6; i++) {   /* (the sword, the second one, the shield, the bow and the tools) */
        const uint64_t place = worn + 0x20 + 0x18ULL * i, link = recomp_load64(c, place + 8);
        if (!plausible(link, 0x50) || recomp_load32(c, link + 0x48) != recomp_load32(c, place + 0x10)) continue;
        const uint64_t it = recomp_load64(c, link + 0x40);
        char name[48];
        if (!plausible(it, 0x278) || !actor_name(c, it, name) || strcmp(name, "Weapon_Shield_Deku")) continue;
        const uint64_t its = recomp_load64(c, it + 0x270), equipment = plausible(its, 0x1e0) ? recomp_load64(c, its + 0x1d8) : 0;
        if (!plausible(equipment, 0x178) || recomp_load64(c, equipment + 0x18) != it) continue;
        const uint8_t flags = (uint8_t)recomp_load8(c, equipment + 0x170);
        if (on) {
            if (it != shield) {
                shield = it, the_games = flags >> 1 & 1;
                hos_log("cheats: Fireproof Deku Shield: his shield does not burn%s", the_games ? " (nor in the game, here)" : "");
            }
            if (!(flags & 2)) the_games = 0, recomp_store8(c, equipment + 0x170, flags | 2);
        } else if (it == shield && !the_games) recomp_store8(c, equipment + 0x170, flags & ~2);
        break;
    }
    if (on != was) hos_log("cheats: Fireproof Deku Shield %s", on ? "on" : "off");
    if (!on) shield = 0;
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
    {"Ph_Collar", 0.78f}, {"Ph_Eri", 0.78f}, {"Arm_2", 1.1f}, {"Wrist", 1.1f}, {"Ph_Sleeve_Back_2", 1.1f}, {"Ph_Sleeve_Down_2", 1.1f},
    {"Ph_Sleeve_Front_2", 1.1f}, {"Ph_Sleeve_Up_2", 1.1f}, {"Ph_Sleeve", 1.05f}, {"Arm", 0.95f}, {"Clav", 0.95f}, {"Ph_Shl", 0.95f},
    {"Shoulder", 0.95f}, {"Leg_1", 0.85f}, {"Ph_Elbow", 0.7f}, {"Leg", 1.4f}, {"Knee", 1.4f}, {"Ankle", 1.4f}, {"Waist", 0.86f},
    {"Skl_Root", 0.86f}, {"Ph_Skirt", 0.86f}, {"Pod", 0.86f}, {"Ph_Porch", 0.86f},
};
#define FIT_REST 0.82f   /* (the torso, and what is not named above) */
/* (the torso's spine a little shorter than FIT_REST along it (its x), and it and its belts set down TORSO_DROP (the model's y),
   their belts at the height of his own tunic's) */
#define TORSO_LONG 0.92f
/* (and some in the model's own axes, about the bone's place: x across him, y up, z front to back (Blender's x, z, y)) */
static const struct { const char *start; float k[3]; } fit_model[] = {
    {"Ph_SkirtAdult_3", {1.6f, 1, 1.5f}}, {"Ph_SkirtAdult_4", {1.6f, 1, 1.5f}},   /* (the skirt's flare, its lower two rows, wider) */
};
static void model_scale(float m[12], const float k[3]) {   /* (each row of the turn: the model's axis) */
    for (int r = 0; r < 3; r++)
        for (int j = 0; j < 3; j++) m[4 * r + j] *= k[r];
}
static const float *model_k(const char *name) {
    for (unsigned i = 0; i < sizeof fit_model / sizeof *fit_model; i++)
        if (!strncmp(name, fit_model[i].start, strlen(fit_model[i].start))) return fit_model[i].k;
    return NULL;
}
#define TORSO_DEPTH 0.88f   /* (and front to back: depth, the spine's axis that is not along it nor toward his collarbones) */
#define CLAVICLE_OUT 1.15f   /* (the collarbones longer than his: the sleeves' seams out at his shoulders, not in over the torso) */
#define TORSO_DROP 0.015f
static int torso_dropped(const char *name) {
    static const char *const kDrop[] = {"Spine_", "Waist", "Ph_Belt", "Ph_WaistBelt", "Ph_Porch", "Pod_"};
    for (unsigned i = 0; i < sizeof kDrop / sizeof *kDrop; i++)
        if (!strncmp(name, kDrop[i], strlen(kDrop[i]))) return 1;
    return 0;
}
/* The tunics' bones young Link has none of (the skirt's, which his own names otherwise, the collar's and the shoulders' edges, the
   pouch): nothing binds them, so they are placed here too. from: his bone, a skirt's own one or the parent's, or -1: the parent is
   another of these (parent); rest: the bone's place in its parent's (3 rows of 4), a skirt bone has none */
#define OWN_BONES 96
typedef struct { int16_t bone, from, parent, skirt, drop; float size, rest[12], k[3]; } OwnBone;
/* (the legs', the collarbones' and the arms': along each bone (axis, the one its next bone lies along; -1 none) it is made his
   length (len, his next bone's distance over the tunic's), so the thigh ends at his knee and the shoulder where his arm comes
   out; across it, size) */
static struct {
    uint64_t tunic, wearer;
    int child, n, owns;
    float size[FIT_BONES], len[FIT_BONES];
    int8_t axis[FIT_BONES], drop[FIT_BONES], depth[FIT_BONES];
    float k[FIT_BONES][3];
    OwnBone own[OWN_BONES];
} fits[4];   /* (by the two skeletons' resources) */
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
#define BODY_BONES 512
static uint32_t name_hash(const char *name) {
    uint32_t h = 2166136261u;
    for (; *name; name++) h = (h ^ (uint8_t)*name) * 16777619u;
    return h;
}
/* a bone's rest in its parent's: the turn at +0x3c (angles with the skeleton's +4 bit 12, else a quaternion), the place at +0x4c */
static void bone_rest(Ctx *c, uint64_t res, int i, float m[12]) {
    const uint64_t bone = recomp_load64(c, res + 0x10) + 0x58ULL * i;
    float r[3][3];
    if (recomp_load32(c, res + 4) & 0x1000) {
        const double x = ld_f(c, bone + 0x3c), y = ld_f(c, bone + 0x40), z = ld_f(c, bone + 0x44);
        const double cx = cos(x), sx = sin(x), cy = cos(y), sy = sin(y), cz = cos(z), sz = sin(z);
        r[0][0] = (float)(cz * cy), r[0][1] = (float)(cz * sy * sx - sz * cx), r[0][2] = (float)(cz * sy * cx + sz * sx);
        r[1][0] = (float)(sz * cy), r[1][1] = (float)(sz * sy * sx + cz * cx), r[1][2] = (float)(sz * sy * cx - cz * sx);
        r[2][0] = (float)-sy, r[2][1] = (float)(cy * sx), r[2][2] = (float)(cy * cx);
    } else {
        const double x = ld_f(c, bone + 0x3c), y = ld_f(c, bone + 0x40), z = ld_f(c, bone + 0x44), w = ld_f(c, bone + 0x48);
        r[0][0] = (float)(1 - 2 * (y * y + z * z)), r[0][1] = (float)(2 * (x * y - z * w)), r[0][2] = (float)(2 * (x * z + y * w));
        r[1][0] = (float)(2 * (x * y + z * w)), r[1][1] = (float)(1 - 2 * (x * x + z * z)), r[1][2] = (float)(2 * (y * z - x * w));
        r[2][0] = (float)(2 * (x * z - y * w)), r[2][1] = (float)(2 * (y * z + x * w)), r[2][2] = (float)(1 - 2 * (x * x + y * y));
    }
    for (int row = 0; row < 3; row++) {
        for (int k = 0; k < 3; k++) m[4 * row + k] = r[row][k];
        m[4 * row + 3] = (float)ld_f(c, bone + 0x4c + 4ULL * row);
    }
}
static void own_bones_find(Ctx *c, int at) {   /* (under fit_lock) */
    static uint32_t body[BODY_BONES];   /* (his bones' names) */
    const uint64_t tunic = fits[at].tunic, wearer = fits[at].wearer;
    const int bodies = recomp_load16(c, wearer + 0x38) < BODY_BONES ? recomp_load16(c, wearer + 0x38) : BODY_BONES;
    int16_t his[FIT_BONES], own[FIT_BONES];   /* (each of the tunic's bones: his of the name, its place in the list; -1 none) */
    char name[48];
    for (int i = 0; i < bodies; i++) body[i] = bone_named(c, wearer, i, name) ? name_hash(name) : 0;
    for (int i = 0; i < fits[at].n; i++) {
        his[i] = own[i] = -1;
        if (!bone_named(c, tunic, i, name)) continue;
        for (int k = 0, h = (int)name_hash(name); k < bodies && his[i] < 0; k++)
            if (body[k] == (uint32_t)h) his[i] = (int16_t)k;
        if (his[i] >= 0 || fits[at].owns == OWN_BONES) continue;
        OwnBone *const b = &fits[at].own[fits[at].owns];
        memset(b, 0, sizeof *b);
        b->bone = (int16_t)i, b->from = b->parent = -1, b->size = fits[at].size[i], b->drop = (int16_t)torso_dropped(name);
        b->k[0] = b->k[1] = b->k[2] = 1;
        const float *mk = model_k(name);
        if (mk) memcpy(b->k, mk, sizeof b->k);
        if (!strncmp(name, "Ph_SkirtAdult_", 14)) {   /* (his: Ph_Skirt_2_Back; the third of each row has _1 at its end) */
            char mine[56];
            for (int last = 0; last < 2 && b->from < 0; last++) {
                snprintf(mine, sizeof mine, "Ph_Skirt_%s%s", name + 14, last ? "_1" : "");
                for (int k = 0; k < bodies && b->from < 0; k++)
                    if (body[k] == name_hash(mine)) b->from = (int16_t)k, b->skirt = 1;
            }
        }
        if (b->from < 0) {
            const int up = (int16_t)recomp_load16(c, recomp_load64(c, tunic + 0x10) + 0x58ULL * i + 0x22);
            if (up < 0 || up >= i || (his[up] < 0 && own[up] < 0)) continue;
            if (his[up] >= 0) b->from = his[up], b->size = fits[at].size[up];
            else b->parent = own[up];
            bone_rest(c, tunic, i, b->rest);
        }
        own[i] = (int16_t)fits[at].owns++;
    }
}
static int bone_index(Ctx *c, uint64_t res, const char *want) {
    char name[48];
    for (int i = 0, n = recomp_load16(c, res + 0x38); i < n && i < BODY_BONES; i++)
        if (bone_named(c, res, i, name) && !strcmp(name, want)) return i;
    return -1;
}
static void legs_find(Ctx *c, int at) {   /* (under fit_lock) */
    const uint64_t tunic = fits[at].tunic, wearer = fits[at].wearer;
    char name[48], next[48];
    for (int i = 0; i < fits[at].n; i++) {
        static const char *const kLong[] = {"Leg", "Knee", "Clav", "Shoulder", "Arm", "Elbow"};   /* (the legs, the collarbones, the arms) */
        int is_long = 0;
        if (!bone_named(c, tunic, i, name)) continue;
        for (unsigned l = 0; l < sizeof kLong / sizeof *kLong; l++) is_long |= !strncmp(name, kLong[l], strlen(kLong[l]));
        if (!is_long) continue;
        for (int k = i + 1; k < fits[at].n; k++) {
            if ((int16_t)recomp_load16(c, recomp_load64(c, tunic + 0x10) + 0x58ULL * k + 0x22) != i || !bone_named(c, tunic, k, next) ||
                !strncmp(next, "Ph_", 3))   /* (a helper bone's place is no length of it) */
                continue;
            const int his = bone_index(c, wearer, next);
            if (his < 0) continue;
            float t[3], b[3], tl = 0, bl = 0;
            int axis = 0;
            for (int j = 0; j < 3; j++) {
                t[j] = (float)ld_f(c, recomp_load64(c, tunic + 0x10) + 0x58ULL * k + 0x4c + 4ULL * j);
                b[j] = (float)ld_f(c, recomp_load64(c, wearer + 0x10) + 0x58ULL * his + 0x4c + 4ULL * j);
                tl += t[j] * t[j], bl += b[j] * b[j];
                if (fabsf(t[j]) > fabsf(t[axis])) axis = j;
            }
            if (tl < 1e-8f || bl < 1e-8f) break;
            fits[at].axis[i] = (int8_t)axis, fits[at].len[i] = sqrtf(bl / tl) * (!strncmp(name, "Clav", 4) ? CLAVICLE_OUT : 1.0f);
            hos_log("timeless: the tunic's %s made his length along %c: %.2f (to %s)", name, 'x' + axis, fits[at].len[i], next);
            break;
        }
    }
}
static void depth_find(Ctx *c, int at) {   /* (under fit_lock: the spine's depth axis, by where its collarbone lies) */
    const uint64_t tunic = fits[at].tunic;
    const int clav = bone_index(c, tunic, "Clavicle_L");
    if (clav < 0) return;
    const uint64_t b = recomp_load64(c, tunic + 0x10) + 0x58ULL * clav;
    const float y = (float)ld_f(c, b + 0x4c + 4), z = (float)ld_f(c, b + 0x4c + 8);
    const int depth = fabsf(y) > fabsf(z) ? 2 : 1;
    char name[48];
    for (int i = 0; i < fits[at].n; i++)
        if (bone_named(c, tunic, i, name) && !strncmp(name, "Spine_", 6)) fits[at].depth[i] = (int8_t)depth;
    hos_log("timeless: the tunic's torso made thinner front to back along %c", 'x' + depth);
}
#define SLEEVE_LONG FIT_REST   /* (the outer sleeves' length as it was: only thicker) */
static void sleeves_find(Ctx *c, int at) {   /* (under fit_lock) */
    const uint64_t tunic = fits[at].tunic;
    char name[48];
    for (int i = 0; i < fits[at].n; i++) {
        if (!bone_named(c, tunic, i, name) || strncmp(name, "Ph_Sleeve", 9) || fits[at].axis[i] >= 0) continue;
        for (int k = i + 1; k < fits[at].n; k++) {
            if ((int16_t)recomp_load16(c, recomp_load64(c, tunic + 0x10) + 0x58ULL * k + 0x22) != i) continue;
            const uint64_t b = recomp_load64(c, tunic + 0x10) + 0x58ULL * k + 0x4c;
            int axis = 0;
            float t[3];
            for (int j = 0; j < 3; j++) t[j] = (float)ld_f(c, b + 4ULL * j);
            for (int j = 1; j < 3; j++)
                if (fabsf(t[j]) > fabsf(t[axis])) axis = j;
            if (fabsf(t[axis]) < 1e-5f) continue;
            fits[at].axis[i] = (int8_t)axis, fits[at].len[i] = SLEEVE_LONG;
            break;
        }
    }
}
static int fit_find(Ctx *c, uint64_t tunic, uint64_t wearer) {   /* (under fit_lock: which fit, made the first time) */
    for (int i = 0; i < 4; i++)
        if (fits[i].tunic == tunic && fits[i].wearer == wearer) return i;
    const int at = fit_next++ & 3;
    char name[48];
    fits[at].tunic = tunic, fits[at].wearer = wearer, fits[at].child = fits[at].owns = 0;
    for (int i = 0, n = recomp_load16(c, wearer + 0x38); i < n && i < 16; i++)
        if (bone_named(c, wearer, i, name) && !strcmp(name, "Skl_Root"))
            fits[at].child = ld_f(c, recomp_load64(c, wearer + 0x10) + 0x58ULL * i + 0x50) < CHILD_HIPS;
    const int n = recomp_load16(c, tunic + 0x38);
    fits[at].n = n < FIT_BONES ? n : FIT_BONES;
    for (int i = 0; i < fits[at].n; i++) {
        fits[at].size[i] = FIT_REST, fits[at].axis[i] = -1, fits[at].drop[i] = 0, fits[at].depth[i] = -1;
        fits[at].k[i][0] = fits[at].k[i][1] = fits[at].k[i][2] = 1;
        if (!bone_named(c, tunic, i, name)) continue;
        const float *mk = model_k(name);
        if (mk) memcpy(fits[at].k[i], mk, sizeof fits[at].k[i]);
        fits[at].drop[i] = (int8_t)torso_dropped(name);
        if (!strncmp(name, "Spine_", 6)) fits[at].axis[i] = 0, fits[at].len[i] = FIT_REST * TORSO_LONG;
        for (unsigned k = 0; k < sizeof fit_parts / sizeof fit_parts[0]; k++)
            if (!strncmp(name, fit_parts[k].start, strlen(fit_parts[k].start))) {
                fits[at].size[i] = fit_parts[k].size;
                break;
            }
    }
    if (fits[at].child) own_bones_find(c, at), legs_find(c, at), depth_find(c, at), sleeves_find(c, at);
    hos_log("timeless: a tunic's fit: %d bones, %d placed by their own, worn by %s", fits[at].n, fits[at].owns, fits[at].child ? "young Link (sized to him)" : "the adult (as it is)");
    return at;
}

/* ---- his own clothes under it */
static const char *const own_clothes[] = {"Mt_Cloth", "Mt_Band", "Mt_Cloth_Parts", "Mt_Cloth_Parts_AlphaMask", "Mt_Feather",
                                          "Mt_ShoulderBelt", "Mt_Vest", "Mt_Metal"};
/* the models whose clothes are hidden: Link's update and the time then, and what the model was (its skeleton's resource and its
   first part's class), so that one that is gone, its memory another thing's, is never called */
static struct { uint64_t model, res, vt; int64_t ns; uint32_t seen; } dressed[4];
static uint32_t updates;
static uint64_t link_model;   /* (the Link of the game's own, at his last update; another is the pause menu's) */
static uint64_t first_part_class(Ctx *c, uint64_t model) {
    const uint64_t parts = plausible(model, 0x30) && recomp_load32(c, model + 0x20) ? recomp_load64(c, model + 0x28) : 0;
    const uint64_t p = plausible(parts, 8) ? recomp_load64(c, parts) : 0, inst = plausible(p, 8) ? recomp_load64(c, p) : 0;
    return plausible(inst, 0x300) ? recomp_load64(c, inst) : 0;
}

/* each shown or hidden on every part of the model (a part's instance: its find at +0xd0, its set at +0x1c8). Playable Malon's hair
   is on young Link's feather: hers is kept */
int hos_oot_cosmetics(int op, int which, const char *part, unsigned *rgb);   /* host/oot_cosmetics.c */
static void own_clothes_show(Ctx *c, uint64_t model, int show) {
    if (!plausible(model, 0x30)) return;
    const int malon = hos_oot_cosmetics(HOS_COSMETICS_HERO, 0, NULL, NULL) == 4;   /* (link_parts.h HERO_MALON) */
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
            if (malon && !strcmp(own_clothes[i], "Mt_Feather")) continue;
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

/* each placed from his bones as they are now (a part's instance: a bone's place read by its +0x78; f_835aeee0 sets one of a model's) */
static void own_bones_place(Ctx *c, uint64_t tunic, uint64_t wearer, int part, const OwnBone *own, int n) {
    const uint64_t parts = recomp_load64(c, wearer + 0x28), p = plausible(parts, 8) ? recomp_load64(c, parts) : 0;
    const uint64_t inst = plausible(p, 8) ? recomp_load64(c, p) : 0, vt = plausible(inst, 0x300) ? recomp_load64(c, inst) : 0;
    const uint64_t read = vt >= hos_image_base && vt < hos_image_end ? recomp_load64(c, vt + 0x78) : 0, sp = (c->x[31] - 256) & ~15ULL;
    float at[OWN_BONES][12];
    if (read < hos_image_base || read >= hos_image_end) return;
    for (int i = 0; i < n; i++) {
        float from[12];
        if (own[i].from >= 0) {
            Ctx call = *c;
            call.x[31] = sp - 64;
            oot_call(&call, read, inst, sp, (uint64_t)own[i].from, 0);
            for (int k = 0; k < 12; k++) from[k] = (float)ld_f(c, sp + 4ULL * k) * (k % 4 < 3 ? own[i].size : 1.0f);
        } else memcpy(from, at[own[i].parent], sizeof from);
        if (own[i].skirt) memcpy(at[i], from, sizeof from);
        else
            for (int row = 0; row < 3; row++)
                for (int k = 0; k < 4; k++)
                    at[i][4 * row + k] = from[4 * row] * own[i].rest[k] + from[4 * row + 1] * own[i].rest[4 + k] +
                                         from[4 * row + 2] * own[i].rest[8 + k] + (k == 3 ? from[4 * row + 3] : 0);
        float put[12];   /* (at[i] kept as it is: the bones under it are placed from it) */
        memcpy(put, at[i], sizeof put);
        model_scale(put, own[i].k);
        if (own[i].drop) put[7] -= TORSO_DROP;   /* (the second row's place: the model's y) */
        for (int k = 0; k < 12; k++) {
            union { float f; uint32_t u; } m = {.f = put[k]};
            recomp_store32_sp(c, sp + 4ULL * k, m.u);
        }
        recomp_store32_sp(c, sp + 64, (uint32_t)(uint16_t)part | (uint32_t)(uint16_t)own[i].bone << 16);
        Ctx call = *c;
        call.x[31] = sp - 64;
        oot_call(&call, 0x835aeee0ULL, tunic, sp + 64, sp, 0);
    }
}

/* f_82ec2050, before it gives a piece's bone the wearer's place: x19 the binding (+0x1f0 the piece's actor), x20 the wearer's
   model, x21 the piece's, x22 which bone of the two's, x1 the piece's bone (its part, its index: s16s), x2 the place (3 rows of 4) */
/* the boots on young Link: the adult's, their bones bound to his as the tunics' are (hos_oot_timeless_bind_on). The shoe (his ankle and
   toe) as it is but BOOT_IRON_SHOE and BOOT_HOVER_SHOE; the leg above it (the adult's reaches half way up his shin, his own barely
   above his ankle) built up from his ankle as the adult's rest has it, BOOT_SHAFT_HIGH as high and BOOT_SHAFT across, its leather
   fold (Ph_Boots_*, no bones of his) BOOT_FOLD again, the Iron Boots' ring BOOT_RING, the Hover Boots' wings BOOT_WING (nothing of his hidden) */
static int body_child(Ctx *c, uint64_t body);   /* (below) */
/* (the shoes, the model's x, y, z: the ankle's bone the heel, the toe's the front) */
static const float BOOT_IRON_SHOE[3] = {1, 0.85f, 1.15f}, BOOT_HOVER_HEEL[3] = {0.8f, 1, 0.9f}, BOOT_HOVER_TOE[3] = {0.9f, 1, 0.9f};
#define BOOT_WING 0.75f   /* (the Hover Boots' wings, Wing_*, no bones of his: where the leg puts them, their own shape this size) */
#define BOOT_RING 0.8f   /* (the Iron Boots' ring about the ankle, Ph_Ankle_Acs, no bone of his: placed from his ankle, this across) */
#define BOOT_SHAFT 0.5f
#define BOOT_SHAFT_HIGH 0.3f
#define BOOT_FOLD 0.5f
#define BOOT_BONES 48
static void m34_mul(const float a[12], const float b[12], float out[12]) {   /* (3 rows of 4: a then b's place in a's) */
    for (int r = 0; r < 3; r++)
        for (int k = 0; k < 4; k++)
            out[4 * r + k] = a[4 * r] * b[k] + a[4 * r + 1] * b[4 + k] + a[4 * r + 2] * b[8 + k] + (k == 3 ? a[4 * r + 3] : 0);
}
static void m34_inv(const float a[12], float out[12]) {   /* (a turn and a place) */
    for (int r = 0; r < 3; r++)
        for (int k = 0; k < 3; k++) out[4 * r + k] = a[4 * k + r];
    for (int r = 0; r < 3; r++) out[4 * r + 3] = -(out[4 * r] * a[3] + out[4 * r + 1] * a[7] + out[4 * r + 2] * a[11]);
}
/* each boot's bones: which are the leg's (shaft: 1, the fold 2), the ankle of its side (his, its), and its rest in that ankle's */
static struct {
    uint64_t res, wearer;
    int n, up;
    int8_t shaft[BOOT_BONES];
    int16_t his_ankle[BOOT_BONES], his[BOOT_BONES];
    float rel[BOOT_BONES][12];
} boot_fits[4];
static int boot_next;
static SRWLOCK boot_lock = SRWLOCK_INIT;
static int boot_fit_find(Ctx *c, uint64_t res, uint64_t wearer) {   /* (under boot_lock) */
    for (int i = 0; i < 4; i++)
        if (boot_fits[i].res == res && boot_fits[i].wearer == wearer) return i;
    const int at = boot_next++ & 3, n0 = recomp_load16(c, res + 0x38), n = n0 < BOOT_BONES ? n0 : BOOT_BONES;
    static float world[BOOT_BONES][12];
    char name[48];
    boot_fits[at].res = res, boot_fits[at].wearer = wearer, boot_fits[at].n = n, boot_fits[at].up = 0;
    for (int i = 0; i < n; i++) {
        float local[12];
        bone_rest(c, res, i, local);
        const int up = (int16_t)recomp_load16(c, recomp_load64(c, res + 0x10) + 0x58ULL * i + 0x22);
        if (up >= 0 && up < i) m34_mul(world[up], local, world[i]);
        else memcpy(world[i], local, sizeof local);
    }
    for (int i = 0; i < n; i++) {
        boot_fits[at].shaft[i] = 0, boot_fits[at].his_ankle[i] = boot_fits[at].his[i] = -1;
        if (!bone_named(c, res, i, name)) continue;
        boot_fits[at].his[i] = (int16_t)bone_index(c, wearer, name);
        const size_t len = strlen(name);
        if (!strncmp(name, "Ankle", 5) || !strncmp(name, "Toe", 3) || !strncmp(name, "Leg_1", 5) || len < 2 || name[len - 2] != '_' ||
            (name[len - 1] != 'L' && name[len - 1] != 'R'))
            continue;
        char ankle[16];
        snprintf(ankle, sizeof ankle, "Ankle_%c", name[len - 1]);
        const int mine = bone_index(c, res, ankle), his = bone_index(c, wearer, ankle);
        if (mine < 0 || mine >= n || his < 0) continue;
        float inv[12];
        m34_inv(world[mine], inv);
        m34_mul(inv, world[i], boot_fits[at].rel[i]);
        boot_fits[at].shaft[i] = (int8_t)(!strncmp(name, "Ph_Boots", 8) ? 2 : !strncmp(name, "Ph_Ankle_Acs", 12) ? 3 : !strncmp(name, "Wing_", 5) ? 4 : 1);
        boot_fits[at].his_ankle[i] = (int16_t)his;
        if (!strncmp(name, "Leg_2_L", 7)) {   /* (up his leg: the ankle's axis the knee lies along) */
            const float *p = &boot_fits[at].rel[i][0];
            const float x = fabsf(p[3]), y = fabsf(p[7]), z = fabsf(p[11]);
            boot_fits[at].up = x >= y && x >= z ? 0 : y >= z ? 1 : 2;
        }
    }
    hos_log("timeless: the boots' leg built up from his ankle, up its %c", 'x' + boot_fits[at].up);
    return at;
}
/* a leg bone's place: his ankle's, then its rest there made BOOT_SHAFT_HIGH up and BOOT_SHAFT across (the fold BOOT_FOLD more) */
static void boot_shaft_place(const float ankle[12], const float rel[12], int up, int kind, float out[12]) {
    float scaled[12];
    const int fold = kind == 2;
    for (int r = 0; r < 3; r++) {
        const float k = kind == 3 ? (r == up ? 1.0f : BOOT_RING) : r == up ? BOOT_SHAFT_HIGH : BOOT_SHAFT;
        for (int j = 0; j < 4; j++) scaled[4 * r + j] = rel[4 * r + j] * k;
    }
    if (kind == 4)   /* (the wing: its turn as it is, made BOOT_WING; only its place the leg's) */
        for (int r = 0; r < 3; r++)
            for (int j = 0; j < 3; j++) scaled[4 * r + j] = rel[4 * r + j] * BOOT_WING;
    m34_mul(ankle, scaled, out);
    if (fold)
        for (int r = 0; r < 3; r++)
            for (int j = 0; j < 3; j++) out[4 * r + j] *= BOOT_FOLD;
}
static int his_place(Ctx *c, uint64_t wearer, int bone, float out[12]) {   /* (his bone's place now: own_bones_place's read) */
    const uint64_t parts = recomp_load64(c, wearer + 0x28), p = plausible(parts, 8) ? recomp_load64(c, parts) : 0;
    const uint64_t inst = plausible(p, 8) ? recomp_load64(c, p) : 0, vt = plausible(inst, 0x300) ? recomp_load64(c, inst) : 0;
    const uint64_t read = vt >= hos_image_base && vt < hos_image_end ? recomp_load64(c, vt + 0x78) : 0, sp = (c->x[31] - 256) & ~15ULL;
    if (read < hos_image_base || read >= hos_image_end) return 0;
    Ctx call = *c;
    call.x[31] = sp - 64;
    oot_call(&call, read, inst, sp, (uint64_t)bone, 0);
    for (int k = 0; k < 12; k++) out[k] = (float)ld_f(c, sp + 4ULL * k);
    return 1;
}
static void boot_bone(Ctx *c, const char *name) {
    const uint64_t body = skeleton_res(c, c->x[20], 0);
    const int part = (int16_t)recomp_load16(c, c->x[1]), bone = (int16_t)recomp_load16(c, c->x[1] + 2);
    const uint64_t res = skeleton_res(c, c->x[21], part);
    if (!body || !res || !body_child(c, body)) return;
    static uint32_t told;
    const uint32_t h = name_hash(name);
    if (__atomic_exchange_n(&told, h, __ATOMIC_RELAXED) != h) hos_log("timeless: %s bound to young Link's bones, sized to him", name);
    AcquireSRWLockExclusive(&boot_lock);
    const int at = boot_fit_find(c, res, body), n = boot_fits[at].n, up = boot_fits[at].up;
    static int8_t shaft[BOOT_BONES];
    static int16_t his_ankle[BOOT_BONES], his[BOOT_BONES];
    static float rel[BOOT_BONES][12];
    memcpy(shaft, boot_fits[at].shaft, sizeof shaft), memcpy(his_ankle, boot_fits[at].his_ankle, sizeof his_ankle);
    memcpy(his, boot_fits[at].his, sizeof his), memcpy(rel, boot_fits[at].rel, sizeof rel);
    if (!c->x[22]) {   /* (the first bone: the fold's, no bones of his, placed now) */
        const uint64_t sp = (c->x[31] - 512) & ~15ULL;
        for (int i = 0; i < n; i++) {
            float ankle[12], out[12];
            if (!shaft[i] || his[i] >= 0 || !his_place(c, c->x[20], his_ankle[i], ankle)) continue;
            boot_shaft_place(ankle, rel[i], up, shaft[i], out);
            for (int k = 0; k < 12; k++) {
                union { float f; uint32_t u; } m = {.f = out[k]};
                recomp_store32_sp(c, sp + 4ULL * k, m.u);
            }
            recomp_store32_sp(c, sp + 64, (uint32_t)(uint16_t)part | (uint32_t)(uint16_t)i << 16);
            Ctx call = *c;
            call.x[31] = sp - 64;
            oot_call(&call, 0x835aeee0ULL, c->x[21], sp + 64, sp, 0);
        }
    }
    ReleaseSRWLockExclusive(&boot_lock);
    if (bone < 0 || bone >= n) return;
    float m[12];
    for (int k = 0; k < 12; k++) {
        union { float f; uint32_t u; } v = {.u = recomp_load32(c, c->x[2] + 16ULL * (k / 4) + 4ULL * (k % 4))};
        m[k] = v.f;
    }
    if (shaft[bone]) {
        float ankle[12];
        if (!his_place(c, c->x[20], his_ankle[bone], ankle)) return;
        boot_shaft_place(ankle, rel[bone], up, shaft[bone], m);
    } else if (his[bone] >= 0) {   /* (the shoe) */
        char b[48];
        const int heel = bone_named(c, res, bone, b) && !strncmp(b, "Ankle", 5);
        model_scale(m, name[13] == 'e' ? BOOT_IRON_SHOE : heel ? BOOT_HOVER_HEEL : BOOT_HOVER_TOE);
    }
    else return;
    for (int k = 0; k < 12; k++) {
        union { float f; uint32_t u; } v = {.f = m[k]};
        recomp_store32_sp(c, c->x[2] + 16ULL * (k / 4) + 4ULL * (k % 4), v.u);
    }
}
static int boots_named(const char *name) { return !strcmp(name, "Armor_Adult_HeavyBoot") || !strcmp(name, "Armor_Adult_HoverBoot"); }
/* f_82ec2050: on, the piece's setting that binds its bones to its wearer's (the tunics have it; the boots not, made for the adult's
   legs): on for the boots on young Link with the row */
uint64_t hos_oot_timeless_bind_on(Ctx *c, uint64_t on) {
    if (on || !timeless_on()) return on;
    const uint64_t actor = plausible(c->x[19], 0x210) ? recomp_load64(c, c->x[19] + 0x1f0) : 0;
    char name[48];
    if (!actor || !actor_name(c, actor, name) || !boots_named(name)) return on;
    const OotDataMem m = oot_data_host_mem();
    int child = 0;
    return oot_data_flag(&m, "Sequence_IsChildhood", &child) && child ? 1 : on;
}
static int body_child(Ctx *c, uint64_t body) {   /* (his hips rest lower than the adult's: fit_find's) */
    static uint64_t last;
    static int last_child;
    if (body == __atomic_load_n(&last, __ATOMIC_RELAXED)) return __atomic_load_n(&last_child, __ATOMIC_RELAXED);
    char name[48];
    int child = 0;
    for (int i = 0, n = recomp_load16(c, body + 0x38); i < n && i < 16; i++)
        if (bone_named(c, body, i, name) && !strcmp(name, "Skl_Root"))
            child = ld_f(c, recomp_load64(c, body + 0x10) + 0x58ULL * i + 0x50) < CHILD_HIPS;
    __atomic_store_n(&last_child, child, __ATOMIC_RELAXED), __atomic_store_n(&last, body, __ATOMIC_RELAXED);
    return child;
}
void hos_oot_timeless_bone(Ctx *c) {
    if (!timeless_on()) return;
    const uint64_t actor = plausible(c->x[19], 0x210) ? recomp_load64(c, c->x[19] + 0x1f0) : 0, wearer = c->x[20];
    char name[48];
    if (!actor || !actor_name(c, actor, name)) return;
    if (strncmp(name, "Armor_Adult_", 12)) return;
    if (boots_named(name)) {
        boot_bone(c, name);
        return;
    }
    if (strcmp(name + 12, "Goron") && strcmp(name + 12, "Zora")) return;
    const uint64_t tunic = skeleton_res(c, c->x[21], (int16_t)recomp_load16(c, c->x[1])), body = skeleton_res(c, wearer, 0);
    const int bone = (int16_t)recomp_load16(c, c->x[1] + 2);
    if (!tunic || !body) return;
    AcquireSRWLockExclusive(&fit_lock);
    const int at = fit_find(c, tunic, body), child = fits[at].child;
    const float size = bone >= 0 && bone < fits[at].n ? fits[at].size[bone] : FIT_REST;
    const int axis = bone >= 0 && bone < fits[at].n ? fits[at].axis[bone] : -1;
    const float len = axis >= 0 ? fits[at].len[bone] : size;
    const int drop = bone >= 0 && bone < fits[at].n && fits[at].drop[bone];
    const int depth = bone >= 0 && bone < fits[at].n ? fits[at].depth[bone] : -1;
    float mk[3] = {1, 1, 1};
    if (bone >= 0 && bone < fits[at].n) memcpy(mk, fits[at].k[bone], sizeof mk);
    if (child && !c->x[22]) {
        int i = 0;
        while (i < 4 && dressed[i].model != wearer) i++;
        if (i == 4) {   /* (a free place, or the one longest not seen) */
            i = 0;
            for (int k = 1; k < 4; k++)
                if (dressed[i].model && (!dressed[k].model || dressed[k].ns < dressed[i].ns)) i = k;
        }
        dressed[i].model = wearer, dressed[i].res = body, dressed[i].vt = first_part_class(c, wearer);
        dressed[i].seen = updates, dressed[i].ns = hos_now_ns();
    }
    OwnBone own[OWN_BONES];
    const int owns = child && !c->x[22] ? fits[at].owns : 0;
    if (owns) memcpy(own, fits[at].own, sizeof own[0] * owns);
    ReleaseSRWLockExclusive(&fit_lock);
    if (!child) return;
    if (owns) own_bones_place(c, c->x[21], wearer, (int16_t)recomp_load16(c, c->x[1]), own, owns);
    for (int row = 0; row < 3; row++)
        for (int k = 0; k < 3; k++) {   /* (the fourth of a row is the place itself) */
            const uint64_t v = c->x[2] + 16ULL * row + 4ULL * k;
            union { float f; uint32_t u; } m = {.u = recomp_load32(c, v)};
            m.f *= (k == axis ? len : size) * (k == depth ? TORSO_DEPTH : 1.0f) * mk[row];   /* (a column: the bone's own axis k; a row: the model's) */
            recomp_store32_sp(c, v, m.u);
        }
    if (drop) {
        union { float f; uint32_t u; } m = {.u = recomp_load32(c, c->x[2] + 16 + 12)};
        m.f -= TORSO_DROP;
        recomp_store32_sp(c, c->x[2] + 16 + 12, m.u);
    }
    if (!c->x[22]) own_clothes_show(c, wearer, 0);   /* (each time: the game may show them again) */
}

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
/* the pause menu's Link, from the menus' update (hos_oot_menu_tick), which goes on while the game's own Link has none: his own
   clothes shown again once no tunic was put on him for 200 ms (the green one is no piece: the others are only taken off) */
void hos_oot_timeless_menu(Ctx *c) {
    uint64_t gone = 0, res = 0, vt = 0;
    const int64_t now = hos_now_ns();
    AcquireSRWLockExclusive(&fit_lock);
    for (int i = 0; i < 4 && !gone; i++)
        if (dressed[i].model && dressed[i].model != link_model && now - dressed[i].ns > 200000000LL)
            gone = dressed[i].model, res = dressed[i].res, vt = dressed[i].vt, dressed[i].model = 0;
    ReleaseSRWLockExclusive(&fit_lock);
    if (gone && vt && first_part_class(c, gone) == vt && skeleton_res(c, gone, 0) == res) own_clothes_show(c, gone, 1);
}
/* Link's update: his own clothes shown again once he wears no tunic over them (its bones not bound for a few updates) */
void hos_oot_timeless_update(Ctx *c, uint64_t actor) {
    int gone = 0;
    dress_at_change(c, actor);
    super_tunic_update(c, actor);
    linkle_tunic_update(c, actor);
    fireproof_update(c, actor);
    effects_told(c, actor);
    const uint64_t model = timeless_on() || link_model ? oot_call(c, 0x80994de0ULL, actor, 0, 0, 0) : 0;
    AcquireSRWLockExclusive(&fit_lock);
    updates++;
    link_model = model;
    for (int i = 0; i < 4; i++)
        if (model && dressed[i].model == model && updates - dressed[i].seen > 10) dressed[i].model = 0, gone = 1;
    ReleaseSRWLockExclusive(&fit_lock);
    if (gone) own_clothes_show(c, model, 1);
}
