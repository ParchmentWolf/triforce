/* (Triforce) Cheats' Misc rows, No Clip and Moon Jump, for both of Link's ages.

   No Clip: his body is a Havok one, its speed set by the game and every contact solved by the physics step. f_8023fd40 looks at each
   contact each step and decides whether it pushes back (bit 0x40 of the contact's cache, +0x30, says it does not), then tells it to
   the bodies' controllers: his slows down against a wall told as solid. hos_oot_no_clip_contact (nx2/oot_patches.py patch_no_clip),
   asked first, sets the bit and has the rest left out for a contact of his with a surface that stands up: a wall's, a door's, a block's, the red ice's, a chest's, the barrier's. His controller has three bodies (the main one, a
   slimmer and heavier WeightBody inside it, and the climbing one): all of them pass. Floors, slopes and ceilings stay. A cave's
   walls lean: what is too steep for him to stand on (50 degrees, his controller's own limit) is a wall while he walks into it, and
   solid when he comes down it or lands on it; one that curves in over his head is a wall too, but not from below (a jump, Moon
   Jump). What only reaches his shins is a step, solid, or he would walk into the stairs; a floor above them or a ceiling below his
   chest has him inside it and lets go. A solid thing he
   walked into would push him up or down once he is deeper in it than its side is away: its contacts stay off while he is in it.
   What hurts him for being there has an attack area beside its body: the barrier's and the falling icicles' are switched off
   (f_8017b800, as the game's own OneShotSensorHitAtSensorOff does) while the row is on, and those back on after it.

   Moon Jump: while the game's Jump is held (host/nn_hid.c hos_jump_input) his speed upwards is kept, through the controller's own
   set-speed (its table's +0x138, "next_linear_velocity"), and the left stick steers; let go, he falls as the game has him fall. A
   short press is the game's jump alone. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "oot_body.h"
#include "../gpu/vk/vk_api.h"

int rx_option(int id, int otherwise);
uint64_t hos_jump_input(void);                  /* host/nn_hid.c */
uint64_t hos_oot_gameplay_view(Ctx *c);         /* host/hos_main.c */
int64_t hos_now_ns(void);

#define CONTROLLER_VTABLE 0x84c54f10ULL
#define CHANGE_POSITION 0x806d2530ULL /* (the controller's +0xe8: x1 the place, 4 floats; OneShotPhysicsCctChangePosition's) */
#define SET_SPEED 0x80149940ULL      /* (the controller's +0x138: x1 the speed, 3 floats) */
#define ATTACK_BODY 0x80236670ULL    /* (x0 an actor's hit component, x1 a kind of its areas: that area's body) */
#define ATTACK_SWITCH 0x8017b800ULL  /* (x0 a body, x1 0 off, 1 on; off reads bit 0x40 of its +0x70) */
#define WALL_STANDS 0.35f            /* (the contact's way up or down at most: about 70 degrees and steeper) */
#define WALL_LEANS 0.64f             /* (steeper than 50 degrees: Player.phive__CharacterControllerParam's LimitAngleDeg) */
#define CEILING_FLAT 0.98f           /* (a ceiling within about 11 degrees of level is never a wall) */
#define STEP_HEIGHT 0.40f            /* (metres over his feet: Player_cct_step's HeightStep is 0.45, the child's 0.35) */
#define CHEST_HEIGHT 0.70f
#define RISING 0.5f                  /* (metres a second) */
#define INSIDE_DEPTH (-0.25f)
#define INSIDE_NS 150000000LL

#define LINK_BODIES 6
static uint64_t link_bodies[LINK_BODIES];   /* (his controller's bodies while No Clip is on, else 0: read by the physics' threads) */
static int told, told_floors;   /* (the contacts still to be told in the log, HOS_NO_CLIP_TRACE: those passed, those left) */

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

/* the way the left stick points as the camera sees it (x and z, 1 at most): 0 while it rests */
static int stick_way(Ctx *c, uint64_t input, float *x, float *z) {
    const float right = (int16_t)input / 32767.0f, ahead = (int16_t)(input >> 16) / 32767.0f;
    float rx = 1, rz = 0;
    *x = *z = 0;
    if (hypotf(right, ahead) <= 0.15f) return 0;
    const uint64_t view = hos_oot_gameplay_view(c);
    if (view && recomp_load64(c, view) == 0x84c18a88ULL) {
        const float vx = ld_f(c, view + 8), vz = ld_f(c, view + 16), length = hypotf(vx, vz);
        if (length > 0.01f) rx = vx / length, rz = vz / length;
    }
    *x = rx * right + rz * ahead, *z = rz * right - rx * ahead;
    return 1;
}
/* the same for the physics' threads, both in one word; 0 at rest */
static uint64_t walk_way;
typedef union { uint64_t u; float f[2]; } Way;
/* the last wall he was let through: the way it pushes (as walk_way), and when */
static uint64_t wall_way;
static int64_t wall_ns;
static int64_t floor_ns;   /* (the last floor under his feet that stayed) */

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
/* f_8023fd40's start, on the physics' threads (1: he passes, the game is not to look at it): contact (+0x40 its first point, 3 doubles, the
   others from it 4 floats each from +0; +0x30 how far apart each of its points, +0x58 how many, +0x60 the way it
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
    /* how high over his feet its points are (his body's place: +0x8c, +0x9c, +0xac), and how fast he rises */
    const uint64_t mine = his_a ? ba : bb;
    union { uint64_t u; double d; } first = {.u = recomp_load64(c, contact + 0x48)};
    const float at = (float)(first.d - ld_f(c, mine + 0x9c)), rising = ld_f(c, mine + 0xe4);
    float low = at, top = at;
    for (uint32_t i = 1; i < points; i++) {
        const float h = at + ld_f(c, contact + 16ULL * (i - 1) + 4);
        low = fminf(low, h), top = fmaxf(top, h);
    }
    const int64_t now = hos_now_ns();
    /* (the heights count once a level floor was where his feet should be: were his place another, floors would let go) */
    static int feet;
    if (y > 0.95f && fabsf(depth) < 0.06f && fabsf(low) < 0.15f && !__atomic_exchange_n(&feet, 1, __ATOMIC_RELAXED))
        hos_log("cheats: No Clip: his feet found, the floor %.2f m from them", low);
    const int placed = __atomic_load_n(&feet, __ATOMIC_RELAXED);
    /* (a step for his main body alone: the slim one touches a wall at his shins. And not the foot of a wall he is passing) */
    const Way last = {.u = __atomic_load_n(&wall_way, __ATOMIC_RELAXED)};
    const int foot = now - __atomic_load_n(&wall_ns, __ATOMIC_RELAXED) < INSIDE_NS && last.f[0] * x + last.f[1] * z > 0.7f * hypotf(x, z);
    const int step = placed && (his_a ? his_a : his_b) == 1 && y > -WALL_STANDS && top < STEP_HEIGHT && !(foot && fabsf(y) < WALL_STANDS);
    int wall = !step && fabsf(y) < WALL_STANDS;
    if (!step && !wall && (y > 0 ? y < WALL_LEANS : y > -CEILING_FLAT && rising < RISING)) {
        const Way way = {.u = __atomic_load_n(&walk_way, __ATOMIC_RELAXED)};
        wall = way.f[0] * x + way.f[1] * z < -0.2f * hypotf(x, z) || passing_look(other, part, now, 0);
    }
    const int within = placed && (y >= WALL_LEANS ? low > STEP_HEIGHT : y <= -WALL_LEANS && low < CHEST_HEIGHT);
    const int off = wall ? (passing_look(other, part, now, 1), 1) : within || (!step && depth < INSIDE_DEPTH && passing_look(other, part, now, 0));
    if (wall && depth < 0.05f) {
        const float flat = hypotf(x, z);
        const Way to = {.f = {x / flat, z / flat}};
        __atomic_store_n(&wall_way, to.u, __ATOMIC_RELAXED);
        __atomic_store_n(&wall_ns, now, __ATOMIC_RELAXED);
    }
    if (!off && y >= WALL_LEANS && low < STEP_HEIGHT && depth < 0.05f) __atomic_store_n(&floor_ns, now, __ATOMIC_RELAXED);
    int *const left = off ? &told : &told_floors;   /* (a flat floor he stands on says nothing) */
    if ((off || y < 0.95f || depth < -0.05f) && __atomic_load_n(left, __ATOMIC_RELAXED) > 0 && __atomic_fetch_sub(left, 1, __ATOMIC_RELAXED) > 0)
        hos_log("cheats: No Clip: his body %d%s: pushes %.2f %.2f %.2f, %.3f m apart, %.2f to %.2f m up, layer %u: %s", his_a ? his_a : his_b, his_a ? "" : "b", x, y, z, depth, low, top, layer_of(c, other),
                !off ? step ? "a step" : "left" : wall ? "a wall: off" : "inside: off");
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

/* the controller's next speed, after the game's own for this update */
static void set_speed(Ctx *c, uint64_t controller, const float v[3]) {
    const uint64_t sp = (c->x[31] - 64) & ~15ULL;
    for (int i = 0; i < 3; i++) {
        union { float f; uint32_t u; } bits = {.f = v[i]};
        recomp_store32_sp(c, sp + 4ULL * i, bits.u);
    }
    Ctx call = *c;
    call.x[31] = sp;
    oot_call(&call, SET_SPEED, controller, sp, 0, 0);
}

/* ---- walking through a wall. With its contacts off as well the game puts him back out of one once he is about 20 cm in (his slim
   body reaches it). So from the push into a wall he is carried at his running speed through the controller's own change of
   position, from a place kept here: being put back does not undo it. In a thick wall there is nothing to touch and often no
   floor: he goes on, level, until he stands on a floor with no wall about him, the stick is let go, or ALONE_NS have passed */
#define THROUGH 5.0f         /* (metres a second) */
#define ALONE_NS 2500000000LL
static void walk_through(Ctx *c, uint64_t controller, float x, float z, int64_t now) {
    static float tx, ty, tz;
    static int64_t last, told_at;
    static int carried;
    const Way wall = {.u = __atomic_load_n(&wall_way, __ATOMIC_RELAXED)};
    const float push = hypotf(x, z), into = -(wall.f[0] * x + wall.f[1] * z);
    const int64_t alone = now - __atomic_load_n(&wall_ns, __ATOMIC_RELAXED);
    const int floor = now - __atomic_load_n(&floor_ns, __ATOMIC_RELAXED) < 60000000LL;
    const uint64_t body = controller ? recomp_load64(c, controller + 0x20) : 0;
    const int can = push >= 0.3f && plausible(body, 0xf0) && recomp_load64(c, CONTROLLER_VTABLE + 0xe8) == CHANGE_POSITION;
    const float dt = last && now > last ? fminf((float)(now - last) * 1e-9f, 0.05f) : 0.0f;
    last = now;
    if (carried && (!can || alone > ALONE_NS || (floor && alone > INSIDE_NS))) {
        hos_log("cheats: No Clip: let go: %s", !can ? "the stick" : floor ? "through" : "no wall and no floor");
        carried = 0;
    }
    if (!can) return;
    const float bx = ld_f(c, body + 0x8c), by = ld_f(c, body + 0x9c), bz = ld_f(c, body + 0xac);
    if (!carried) {
        if (alone > 50000000LL || into < 0.5f * push) return;   /* (pushed into it, within 60 degrees of straight) */
        carried = 1, tx = bx, ty = by, tz = bz, told_at = 0;
    }
    const float off = hypotf(bx - tx, bz - tz);
    if (off > 3.0f) { carried = 0; return; }   /* (a warp, a door's event) */
    if (floor || by > ty || (hos_jump_input() >> 32 & 1)) ty = by;
    if (now - told_at > 1000000000LL) {
        hos_log("cheats: No Clip: carried: put back %.2f m, %.2f m lower, the last wall %.2f s ago, %s", off, ty - by, (float)alone * 1e-9f,
                floor ? "on a floor" : "no floor");
        told_at = now;
    }
    const float step = THROUGH * fminf(push, 1.0f) * dt;
    tx += x / push * step, tz += z / push * step;
    const float place[4] = {tx, ty, tz, 0};
    const uint64_t sp = (c->x[31] - 64) & ~15ULL;
    for (int i = 0; i < 4; i++) {
        union { float f; uint32_t u; } bits = {.f = place[i]};
        recomp_store32_sp(c, sp + 4ULL * i, bits.u);
    }
    Ctx call = *c;
    call.x[31] = sp;
    oot_call(&call, CHANGE_POSITION, controller, sp, 0, 0);
}

/* ---- Moon Jump */
#define RISE 5.0f            /* (metres a second) */
#define STEER 6.0f
#define HELD_NS 120000000LL  /* (held this long: the game's own jump is off by then) */
static void moon_jump(Ctx *c, uint64_t controller, int event, int64_t now) {
    static int64_t since, last;
    static float own[2];   /* (his speed across while he flies, ours: the game's own each frame is the jump's, which would keep him on its way) */
    static int flying;     /* (own taken from his speed at the flight's start) */
    const uint64_t input = hos_jump_input();
    const int held = !event && rx_option(HOS_OPT_MOON_JUMP, 0) > 0 && (input >> 32 & 1);
    const float dt = last && now > last ? fminf((float)(now - last) * 1e-9f, 0.05f) : 0.0f;
    last = now;
    if (!held || !controller) { since = 0, flying = 0; return; }
    if (!since) since = now;
    if (now - since < HELD_NS) return;
    const uint64_t body = recomp_load64(c, controller + 0x20), set = recomp_load64(c, CONTROLLER_VTABLE + 0x138);
    if (!plausible(body, 0xf0) || set != SET_SPEED) return;
    float v[3];
    for (int i = 0; i < 3; i++) v[i] = ld_f(c, body + 0xe0 + 4ULL * i);
    static float put[2];     /* (the speed across set the frame before: still there, the game kept it) */
    static int64_t told_at;
    if (!flying) own[0] = v[0], own[1] = v[2], put[0] = v[0], put[1] = v[2], flying = 1, told_at = 0;   /* (from the jump's own way) */
    const int kept = fabsf(v[0] - put[0]) < 0.3f && fabsf(v[2] - put[1]) < 0.3f;
    const float blend = 1.0f - expf(-10.0f * dt), turn = 1.0f - expf(-8.0f * dt);   /* (a quarter of a second to the stick's way) */
    float wx = 0, wz = 0;
    v[1] += (RISE - v[1]) * blend;
    stick_way(c, input, &wx, &wz);   /* (none: he slows to hang where he is) */
    own[0] += (wx * STEER - own[0]) * turn, own[1] += (wz * STEER - own[1]) * turn;
    const float gx = v[0], gz = v[2];
    if (!kept && dt > 0 && recomp_load64(c, CONTROLLER_VTABLE + 0xe8) == CHANGE_POSITION) {
        /* (the game sets his speed across again each frame, the jump's: he is moved the rest of the way to ours, as No Clip carries him) */
        const float place[4] = {ld_f(c, body + 0x8c) + (own[0] - gx) * dt, ld_f(c, body + 0x9c), ld_f(c, body + 0xac) + (own[1] - gz) * dt, 0};
        const uint64_t sp = (c->x[31] - 64) & ~15ULL;
        for (int i = 0; i < 4; i++) {
            union { float f; uint32_t u; } bits = {.f = place[i]};
            recomp_store32_sp(c, sp + 4ULL * i, bits.u);
        }
        Ctx call = *c;
        call.x[31] = sp;
        oot_call(&call, CHANGE_POSITION, controller, sp, 0, 0);
    }
    if (now - told_at > 1000000000LL) {
        hos_log("cheats: Moon Jump: his speed across %.2f %.2f, the game's %.2f %.2f: %s", own[0], own[1], gx, gz,
                kept ? "kept as set" : "set again by the game: he is moved to ours");
        told_at = now;
    }
    v[0] = own[0], v[2] = own[1], put[0] = own[0], put[1] = own[1];
    set_speed(c, controller, v);
}

/* Link's update (host/hos_main.c), the game's thread; event: 1 while an event plays */
void hos_oot_no_clip_update(Ctx *c, uint64_t components, int event) {
    static int was;
    static int64_t found_at;
    const int64_t now = hos_now_ns();
    const int on = rx_option(HOS_OPT_NO_CLIP, 0) > 0;
    const uint64_t controller = on || rx_option(HOS_OPT_MOON_JUMP, 0) > 0 ? link_controller(c, components) : 0;
    static int64_t told_next;   /* (HOS_NO_CLIP_TRACE: the contacts in the log, 6 of each kind every half second) */
    static int trace = -1;
    if (trace < 0) trace = getenv("HOS_NO_CLIP_TRACE") != NULL;
    if (trace && on && now > told_next)
        told_next = now + 500000000LL, __atomic_store_n(&told, 6, __ATOMIC_RELAXED), __atomic_store_n(&told_floors, 6, __ATOMIC_RELAXED);
    link_bodies_set(c, controller, on);
    Way way = {0};
    if (on && !event) stick_way(c, hos_jump_input(), &way.f[0], &way.f[1]);
    __atomic_store_n(&walk_way, way.u, __ATOMIC_RELAXED);
    if (on != was) hos_log("cheats: No Clip %s", on ? "on" : "off");
    if (on) {
        if (!was || now - found_at > 250000000LL) areas_find(c), found_at = now;
        areas_off(c);
    } else if (was) areas_back(c);
    was = on;
    if (on && !event) walk_through(c, controller, way.f[0], way.f[1], now);
    moon_jump(c, controller, event, now);
}
