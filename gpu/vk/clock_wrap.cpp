// (Triforce, 12-31) The renderer's clock_gettime(CLOCK_MONOTONIC) by the game's clock (Linux; triforce_vk.so links with
// -Wl,--wrap=clock_gettime: nx2/build.py). Its C++ runtime is linked in, and std::chrono::steady_clock::now() calls
// clock_gettime: on a laptop whose kernel reads HPET (host/posix/win32_posix.c: the cores' TSCs started seconds apart) the
// recorder thread read it ~224,000 times a second and the replay thread ~61,000, at 1,170 ns a read. The game's
// hos_posix_mono_ns reads the cores' own counter there, CLOCK_MONOTONIC to within microseconds and never back; elsewhere, and
// before its measure is done, it is clock_gettime itself. Every other clock, and a game without it: clock_gettime as before
#if defined(__linux__)
#include <dlfcn.h>
#include <stdint.h>
#include <time.h>

extern "C" int __real_clock_gettime(clockid_t id, struct timespec* ts);
extern "C" int64_t hos_posix_mono_ns(void);   // (this library's own copy of host/posix/win32_posix.c's: never this one)

extern "C" int __wrap_clock_gettime(clockid_t id, struct timespec* ts) {
    if (id == CLOCK_MONOTONIC && ts) {
        static int64_t (*game_clock)(void) = nullptr;
        static int looked = 0;
        if (!__atomic_load_n(&looked, __ATOMIC_ACQUIRE)) {
            // (the game's; not this library's own copy, whose kernel read is a clock_gettime, wrapped to here again: a load
            // outside the game found that one, and the two called each other until the stack ran out)
            game_clock = (int64_t (*)(void))dlsym(RTLD_DEFAULT, "hos_posix_mono_ns");
            if (game_clock == &hos_posix_mono_ns) game_clock = nullptr;
            __atomic_store_n(&looked, 1, __ATOMIC_RELEASE);
        }
        if (game_clock) {
            const int64_t v = game_clock();
            ts->tv_sec = (time_t)(v / 1000000000LL);
            ts->tv_nsec = (long)(v % 1000000000LL);
            return 0;
        }
    }
    return __real_clock_gettime(id, ts);
}
#endif
