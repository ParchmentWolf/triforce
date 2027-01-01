/* (Triforce) The Ledge Jump row (0 Off, the game's own; 1 Auto): running off a ledge jumps, as on the N64; a slow walk or a
   roll off one still drops (a roll keeps a long drop of one's own choosing).
   Link's AI switches a node's child through f_8076cf90 (x0 the node, w1 the child); when he leaves the ground the falls'
   setter (f_80822000, returning to 0x80822044) asks for the node's Fall child. Link's nodes: [[node +8] +8] +0x1f0 his actor.
   Move's node (Fall at +0x33): its Jump child (+0x32) asked for in its place, the one the game's Jump button takes, with the
   stick past a walk (component 107's [+0xa0] tilt, 0 to 1). Not by a hole he is meant to drop into (a grotto's, a grave's:
   one of holes' actors at his feet): the game's own fall. */
#include "oot_body.h"
#include "../gpu/vk/vk_api.h"
#include <string.h>

int rx_option(int id, int otherwise);
int hos_ini_option(const char *key, int otherwise);
uint64_t oot_link_c107(void);
uint64_t oot_link_actor(void);
int oot_game_rd(uint64_t a, void *out, size_t n);
int oot_link_pos(float xyz[3]);

#define FALL_SETTER_RET 0x80822044ULL
#define WALK_TILT 0.35f
#define HOLE_ACROSS 1.2f
#define HOLE_UPDOWN 1.5f

static const char *const holes[] = {"LookAttentionActor_HidingHoleEntrance", "FldObj_AirWall_HidingHoleCover", "Obj_Fairy_HidingHole",
                                    "Obj_Graveyard_DiggingHoleSoil", "Obj_Heart_Piece_Digging_Hole"};

/* a hole's actor at his feet (the game's list, as host/oot_no_clip.c walks it) */
static int by_hole(Ctx *c, const float feet[3]) {
    const uint64_t manager = recomp_load64(c, 0x84eb1888ULL), lists = plausible(manager, 0x120) ? recomp_load64(c, manager + 0x118) : 0;
    if (!plausible(lists, 0x680)) return 0;
    uint64_t node = recomp_load64(c, lists + 0x670);
    for (int walked = 0; node != lists + 0x670 && plausible(node, 0x18) && walked < 8192; walked++, node = recomp_load64(c, node)) {
        const uint64_t actor = recomp_load64(c, node + 0x10);
        char name[48];
        if (actor + 0x538 != node || !plausible(actor, 0x548) || !actor_name(c, actor, name)) continue;
        const float dx = ld_f(c, actor + 0x31c) - feet[0], dy = ld_f(c, actor + 0x320) - feet[1], dz = ld_f(c, actor + 0x324) - feet[2];
        if (!(dx * dx + dz * dz < HOLE_ACROSS * HOLE_ACROSS) || !(fabsf(dy) < HOLE_UPDOWN)) continue;
        for (unsigned i = 0; i < sizeof holes / sizeof holes[0]; i++)
            if (!strncmp(name, holes[i], strlen(holes[i]))) return 1;
    }
    return 0;
}

static int setting(void) {
    static int file = -1;
    if (file < 0) file = hos_ini_option("ledge_jump", 0);
    return rx_option(HOS_OPT_LEDGE_JUMP, file) == 1;
}

int hos_oot_ledge_jump(Ctx *c) {
    if (c->x[30] != FALL_SETTER_RET || !setting()) return 0;
    const uint64_t actor = oot_link_actor(), c107 = oot_link_c107(), node = c->x[0];
    uint64_t p = 0, q = 0, a = 0, tp = 0;
    if (!actor || !c107 || !oot_game_rd(node + 8, &p, 8) || !p || !oot_game_rd(p + 8, &q, 8) || !q ||
        !oot_game_rd(q + 0x1f0, &a, 8) || a != actor)
        return 0;
    char st[48] = "";
    if (!oot_game_rd(c107 + 0x244, st, 47) || strcmp(st, "Move")) return 0;
    uint8_t fall = 0xff, jump = 0xff;
    float tilt = 0;
    if (!oot_game_rd(node + 0x33, &fall, 1) || fall == 0xff || ((unsigned)c->x[1] & 0xff) != fall) return 0;
    if (!oot_game_rd(c107 + 0xa0, &tp, 8) || !tp || !oot_game_rd(tp, &tilt, 4) || tilt < WALK_TILT) return 0;
    if (!oot_game_rd(node + 0x32, &jump, 1) || jump == 0xff) return 0;
    float feet[3];
    if (oot_link_pos(feet) && by_hole(c, feet)) return 0;
    c->x[1] = (c->x[1] & ~0xffull) | jump;
    return 0;
}
