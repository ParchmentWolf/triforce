/* (Triforce) Cheats' Misc rows, No Clip and Moon Jump, for both of Link's ages.

   No Clip: his body is a Havok one, its speed set by the game and every contact solved by the physics step. f_8023fd40 looks at each
   contact each step and decides whether it pushes back (bit 0x40 of the contact's cache, +0x30, says it does not), then tells it to
   the bodies' controllers: his slows down against a wall told as solid. hos_oot_no_clip_contact (nx2/oot_patches.py patch_no_clip),
   asked first, sets the bit and has the rest left out for a contact of his with a surface that stands up: a wall's, a door's, a block's, the red ice's, a chest's, the barrier's. His controller has three bodies (the main one, a
   slimmer and heavier WeightBody inside it, and the climbing one): all of them pass. Floors, slopes and ceilings stay. A solid thing he
   walked into would push him up or down once he is deeper in it than its side is away: its contacts stay off while he is in it.
   What hurts him for being there has an attack area beside its body: the barrier's and the falling icicles' are switched off
   (f_8017b800, as the game's own OneShotSensorHitAtSensorOff does) while the row is on, and those back on after it.

   Moon Jump: while the game's Jump is held (host/nn_hid.c hos_jump_input) his speed upwards is kept, through the controller's own
   set-speed (its table's +0x138, "next_linear_velocity"), and the left stick steers; let go, he falls as the game has him fall. A
   short press is the game's jump alone. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <math.h>
#include <string.h>

#include "oot_body.h"
#include "../gpu/vk/vk_api.h"

int rx_option(int id, int otherwise);
uint64_t hos_jump_input(void);                  /* host/nn_hid.c */
uint64_t hos_oot_gameplay_view(Ctx *c);         /* host/hos_main.c */
int64_t hos_now_ns(void);

#define CONTROLLER_VTABLE 0x84c54f10ULL
#define SET_SPEED 0x80149940ULL      /* (the controller's +0x138: x1 the speed, 3 floats) */
#define ATTACK_BODY 0x80236670ULL    /* (x0 an actor's hit component, x1 a kind of its areas: that area's body) */
#define ATTACK_SWITCH 0x8017b800ULL  /* (x0 a body, x1 0 off, 1 on; off reads bit 0x40 of its +0x70) */
#define WALL_STANDS 0.35f            /* (the contact's way up or down at most: about 70 degrees and steeper) */
#define INSIDE_DEPTH (-0.25f)
#define INSIDE_NS 150000000LL

#define LINK_BODIES 6
static uint64_t link_bodies[LINK_BODIES];   /* (his controller's bodies while No Clip is on, else 0: read by the physics' threads) */
static int told, told_floors;   /* (the contacts still to be told in the log since it was switched on: those passed, those left) */

/* Link's controller, as OneShotPhysicsCctChangePosition finds it */
static uint64_t link_controller(Ctx *c, uint64_t components) {
    static const unsigned offsets[] = {80, 32, 16, 8};
    uint64_t at = components;
    for (unsigned i = 0; i < 4; i++) {
        if (!plausible(at, offsets[i] + 8)) return 0;
        at = recomp_load64(c, at + offsets[i]);
    }
    return plausible(at, 0x30) && recomp_load64(c, at) == CONTROLLER_VTABLE ? at : 0;
}

/* his controller's bodies (its +0x58: +0x10 how many, +0x18 the list); on 0: none of them */
static void link_bodies_set(Ctx *c, uint64_t controller, int on) {
    uint64_t bodies[LINK_BODIES] = {0};
    const uint64_t list = on && plausible(controller, 0x60) ? recomp_load64(c, controller + 0x58) : 0;
    const uint32_t count = plausible(list, 0x20) ? recomp_load32(c, list + 0x10) : 0;
    const uint64_t at = count && count <= LINK_BODIES ? recomp_load64(c, list + 0x18) : 0;
    if (plausible(at, 8ULL * LINK_BODIES))
        for (uint32_t i = 0; i < count; i++) bodies[i] = recomp_load64(c, at + 8ULL * i);
    else if (on && plausible(controller, 0x28)) bodies[0] = recomp_load64(c, controller + 0x20);
    for (int i = 0; i < LINK_BODIES; i++) __atomic_store_n(&link_bodies[i], bodies[i], __ATOMIC_RELAXED);
}
static int link_body(uint64_t body) {   /* (which of his, from 1; 0: not his) */
    for (int i = 0; i < LINK_BODIES; i++)
        if (body && __atomic_load_n(&link_bodies[i], __ATOMIC_RELAXED) == body) return i + 1;
    return 0;
}

/* ---- the contacts. What he is passing through: the body and which part of its shape */
static struct { uint64_t body; uint32_t part; int64_t ns; } passing[32];
static SRWLOCK passing_lock = SRWLOCK_INIT;
static int passing_look(uint64_t body, uint32_t part, int64_t now, int note) {
    int found = -1, old = 0;
    AcquireSRWLockExclusive(&passing_lock);
    for (int i = 0; i < 32; i++) {
        if (passing[i].body == body && passing[i].part == part && now - passing[i].ns < INSIDE_NS) found = i;
        if (passing[i].ns < passing[old].ns) old = i;
    }
    if (found >= 0) passing[found].ns = now;
    else if (note) passing[old].body = body, passing[old].part = part, passing[old].ns = now;
    ReleaseSRWLockExclusive(&passing_lock);
    return found >= 0;
}
static uint32_t layer_of(Ctx *c, uint64_t body) {
    const uint64_t info = plausible(body, 0x158) ? recomp_load64(c, body + 0x150) : 0;
    return plausible(info, 0x10) ? recomp_load32(c, info + 8) & 0x3f : 0xff;
}
/* f_8023fd40's start, on the physics' threads (1: he passes, the game is not to look at it): contact (+0x30 how far apart each of its points, +0x58 how many, +0x60 the way it
   pushes, +0xa0 its cache, +0xa8 and +0xac which part of a's and b's shape), a and b the two bodies' (+0: Havok's, its +0xb8 the
   game's) */
int hos_oot_no_clip_contact(Ctx *c, uint64_t contact, uint64_t a, uint64_t b) {
    if (!__atomic_load_n(&link_bodies[0], __ATOMIC_RELAXED) || !plausible(contact, 0xb0) || !plausible(a, 8) || !plausible(b, 8)) return 0;
    const uint64_t ha = recomp_load64(c, a), hb = recomp_load64(c, b);
    if (!plausible(ha, 0xc0) || !plausible(hb, 0xc0)) return 0;
    const uint64_t ba = recomp_load64(c, ha + 0xb8), bb = recomp_load64(c, hb + 0xb8);
    const int his_a = link_body(ba), his_b = link_body(bb);
    if (!his_a == !his_b) return 0;
    const uint64_t cache = recomp_load64(c, contact + 0xa0);
    const uint32_t points = recomp_load32(c, contact + 0x58);
    if (!plausible(cache, 0x38) || points < 1 || points > 4) return 0;
    const float x = ld_f(c, contact + 0x60), y = ld_f(c, contact + 0x64), z = ld_f(c, contact + 0x68), one = x * x + y * y + z * z;
    if (!(one > 0.9f && one < 1.1f)) return 0;
    float depth = 1.0f;
    for (uint32_t i = 0; i < points; i++) depth = fminf(depth, ld_f(c, contact + 0x30 + 4ULL * i));
    const uint64_t other = his_a ? bb : ba;
    const uint32_t part = recomp_load32(c, contact + (his_a ? 0xac : 0xa8));
    const int wall = fabsf(y) < WALL_STANDS;
    const int off = wall ? (passing_look(other, part, hos_now_ns(), 1), 1) : depth < INSIDE_DEPTH && passing_look(other, part, hos_now_ns(), 0);
    int *const left = off ? &told : &told_floors;   /* (a flat floor he stands on says nothing) */
    if ((off || y < 0.95f || depth < -0.05f) && __atomic_load_n(left, __ATOMIC_RELAXED) > 0 && __atomic_fetch_sub(left, 1, __ATOMIC_RELAXED) > 0)
        hos_log("cheats: No Clip: his body %d: pushes %.2f %.2f %.2f, %.3f m apart, layer %u: %s", his_a ? his_a : his_b, x, y, z, depth, layer_of(c, other),
                !off ? "left" : wall ? "a wall: off" : "inside: off");
    if (off) recomp_store64(c, cache + 0x30, recomp_load64(c, cache + 0x30) | 0x40);
    return off;
}

/* ---- the attack areas of what he may stand in */
static const char *const hurting[] = {"Obj_GanonCastle_Barrier_", "Obj_FallingIcicle_"};
typedef struct { uint64_t actor, body; int ours; } Area;
static Area areas[64];
static int n_areas;
static int there(Ctx *c, uint64_t actor) {   /* (present or asleep, an actor's table) */
    if (!plausible(actor, 0x548) || recomp_load64(c, actor) != 0x84b45e18ULL || recomp_load64(c, actor + 0x538 + 0x10) != actor) return 0;
    const uint32_t state = recomp_load32(c, actor + 0x2c);
    return state == 4 || state == 6;
}
static int attacks(Ctx *c, uint64_t body) { return plausible(body, 0x78) && !(recomp_load64(c, body + 0x70) & 0x40); }
/* every actor of the game's list (as host/oot_difficulty.c walks it) with one of the names: its areas' bodies */
static void areas_find(Ctx *c) {
    const uint64_t manager = recomp_load64(c, 0x84eb1888ULL), lists = plausible(manager, 0x120) ? recomp_load64(c, manager + 0x118) : 0;
    if (!plausible(lists, 0x680)) return;
    Area now[64];
    int n = 0;
    uint64_t node = recomp_load64(c, lists + 0x670);
    for (int walked = 0; node != lists + 0x670 && plausible(node, 0x18) && walked < 8192 && n < 64; walked++, node = recomp_load64(c, node)) {
        const uint64_t actor = recomp_load64(c, node + 0x10);
        char name[48];
        int known = 0;
        if (actor + 0x538 != node || !there(c, actor) || !actor_name(c, actor, name)) continue;
        for (unsigned i = 0; i < sizeof hurting / sizeof hurting[0]; i++) known |= !strncmp(name, hurting[i], strlen(hurting[i]));
        const uint64_t components = known ? recomp_load64(c, actor + 0x270) : 0;
        const uint64_t hits = plausible(components, 0x3c0) ? recomp_load64(c, components + 0x3b8) : 0;
        if (!plausible(hits, 0xa0) || recomp_load64(c, hits + 0x18) != actor) continue;
        for (int kind = 0; kind < 0x22 && n < 64; kind++) {
            const uint64_t body = kind == 0x12 ? 0 : oot_call(c, ATTACK_BODY, hits, (uint64_t)kind, 0, 0);
            int again = !plausible(body, 0x78);
            for (int i = 0; i < n && !again; i++) again = now[i].body == body;
            if (again) continue;
            now[n].actor = actor, now[n].body = body, now[n].ours = 0;
            for (int i = 0; i < n_areas; i++)
                if (areas[i].body == body && areas[i].actor == actor) now[n].ours = areas[i].ours;
            n++;
        }
    }
    if (n != n_areas) hos_log("cheats: No Clip: %d attack areas of the barrier and the falling ice here", n);
    memcpy(areas, now, sizeof now[0] * (size_t)n);
    n_areas = n;
}
static void areas_off(Ctx *c) {
    for (int i = 0; i < n_areas; i++)
        if (there(c, areas[i].actor) && attacks(c, areas[i].body)) oot_call(c, ATTACK_SWITCH, areas[i].body, 0, 0, 0), areas[i].ours = 1;
}
static void areas_back(Ctx *c) {   /* (those switched off here, where they still are) */
    areas_find(c);
    for (int i = 0; i < n_areas; i++)
        if (areas[i].ours && there(c, areas[i].actor) && !attacks(c, areas[i].body)) oot_call(c, ATTACK_SWITCH, areas[i].body, 1, 0, 0);
    n_areas = 0;
}

/* ---- Moon Jump */
#define RISE 5.0f            /* (metres a second) */
#define STEER 6.0f
#define HELD_NS 120000000LL  /* (held this long: the game's own jump is off by then) */
static void moon_jump(Ctx *c, uint64_t controller, int event, int64_t now) {
    static int64_t since, last;
    const uint64_t input = hos_jump_input();
    const int held = !event && rx_option(HOS_OPT_MOON_JUMP, 0) > 0 && (input >> 32 & 1);
    const float dt = last && now > last ? fminf((float)(now - last) * 1e-9f, 0.05f) : 0.0f;
    last = now;
    if (!held || !controller) { since = 0; return; }
    if (!since) since = now;
    if (now - since < HELD_NS) return;
    const uint64_t body = recomp_load64(c, controller + 0x20), set = recomp_load64(c, CONTROLLER_VTABLE + 0x138);
    if (!plausible(body, 0xf0) || set != SET_SPEED) return;
    float v[3];
    for (int i = 0; i < 3; i++) v[i] = ld_f(c, body + 0xe0 + 4ULL * i);
    const float blend = 1.0f - expf(-10.0f * dt), right = (int16_t)input / 32767.0f, ahead = (int16_t)(input >> 16) / 32767.0f;
    v[1] += (RISE - v[1]) * blend;
    if (hypotf(right, ahead) > 0.15f) {   /* (the stick's way as the camera sees it) */
        const uint64_t view = hos_oot_gameplay_view(c);
        float rx = 1, rz = 0;
        if (view && recomp_load64(c, view) == 0x84c18a88ULL) {
            const float vx = ld_f(c, view + 8), vz = ld_f(c, view + 16), length = hypotf(vx, vz);
            if (length > 0.01f) rx = vx / length, rz = vz / length;
        }
        v[0] += ((rx * right + rz * ahead) * STEER - v[0]) * blend * 0.5f;
        v[2] += ((rz * right - rx * ahead) * STEER - v[2]) * blend * 0.5f;
    }
    const uint64_t sp = (c->x[31] - 64) & ~15ULL;
    for (int i = 0; i < 3; i++) {
        union { float f; uint32_t u; } bits = {.f = v[i]};
        recomp_store32_sp(c, sp + 4ULL * i, bits.u);
    }
    Ctx call = *c;
    call.x[31] = sp;
    oot_call(&call, SET_SPEED, controller, sp, 0, 0);
}

/* Link's update (host/hos_main.c), the game's thread; event: 1 while an event plays */
void hos_oot_no_clip_update(Ctx *c, uint64_t components, int event) {
    static int was;
    static int64_t found_at;
    const int64_t now = hos_now_ns();
    const int on = rx_option(HOS_OPT_NO_CLIP, 0) > 0;
    const uint64_t controller = on || rx_option(HOS_OPT_MOON_JUMP, 0) > 0 ? link_controller(c, components) : 0;
    if (on && !was) __atomic_store_n(&told, 40, __ATOMIC_RELAXED), __atomic_store_n(&told_floors, 40, __ATOMIC_RELAXED);
    link_bodies_set(c, controller, on);
    if (on != was) hos_log("cheats: No Clip %s", on ? "on" : "off");
    if (on) {
        if (!was || now - found_at > 250000000LL) areas_find(c), found_at = now;
        areas_off(c);
    } else if (was) areas_back(c);
    was = on;
    moon_jump(c, controller, event, now);
}
