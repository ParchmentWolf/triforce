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
    {"Ph_Collar", 0.85f}, {"Ph_Eri", 0.85f}, {"Arm", 0.95f}, {"Clav", 0.95f}, {"Ph_Shl", 0.95f}, {"Wrist", 0.95f},
    {"Elbow", 0.95f}, {"Shoulder", 0.95f}, {"Leg", 1.05f}, {"Knee", 1.05f}, {"Ankle", 1.05f}, {"Waist", 0.86f},
    {"Skl_Root", 0.86f}, {"Ph_Skirt", 0.86f}, {"Pod", 0.86f}, {"Ph_Porch", 0.86f},
};
#define FIT_REST 0.82f   /* (the torso, and what is not named above) */
/* The tunics' bones young Link has none of (the skirt's, which his own names otherwise, the collar's and the shoulders' edges, the
   pouch): nothing binds them, so they are placed here too. from: his bone, a skirt's own one or the parent's, or -1: the parent is
   another of these (parent); rest: the bone's place in its parent's (3 rows of 4), a skirt bone has none */
#define OWN_BONES 96
typedef struct { int16_t bone, from, parent, skirt; float size, rest[12]; } OwnBone;
static struct { uint64_t tunic, wearer; int child, n, owns; float size[FIT_BONES]; OwnBone own[OWN_BONES]; } fits[4];   /* (by the two skeletons' resources) */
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
        b->bone = (int16_t)i, b->from = b->parent = -1, b->size = fits[at].size[i];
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
        fits[at].size[i] = FIT_REST;
        if (!bone_named(c, tunic, i, name)) continue;
        for (unsigned k = 0; k < sizeof fit_parts / sizeof fit_parts[0]; k++)
            if (!strncmp(name, fit_parts[k].start, strlen(fit_parts[k].start))) {
                fits[at].size[i] = fit_parts[k].size;
                break;
            }
    }
    if (fits[at].child) own_bones_find(c, at);
    hos_log("timeless: a tunic's fit: %d bones, %d placed by their own, worn by %s", fits[at].n, fits[at].owns, fits[at].child ? "young Link (sized to him)" : "the adult (as it is)");
    return at;
}

/* ---- his own clothes under it */
static const char *const own_clothes[] = {"Mt_Cloth", "Mt_Cloth_Parts", "Mt_Cloth_Parts_AlphaMask", "Mt_Feather",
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
        for (int k = 0; k < 12; k++) {
            union { float f; uint32_t u; } m = {.f = at[i][k]};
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
            m.f *= size;
            recomp_store32_sp(c, v, m.u);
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
