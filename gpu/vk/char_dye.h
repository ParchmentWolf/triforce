// ((Triforce) Characters' own colours) A texture the host marks is tinted as it is uploaded: a dyed character's own copy of a texture
// (host/netplay_chars.c) whose last level's first block is the mark, an ASTC void-extent block of the colour 'NP' 'TI' <id> 1.0
// (the 1 x 1 level, seen from afar alone). Such a texture is made RGBA8 and decoded on the CPU (not kept as BC3, not the GPU's
// decoder: vk_texture.cpp), and its texels after the decode are dyed by the entry's parts (apply). Not on a GPU that samples ASTC itself: nothing is decoded there.
// A BC1 or BC3 texture is marked in its last level's first colour block (id_of_bc), a BC7 one in its first block (id_of_bc7): it
// is made RGBA8, its blocks decoded on the CPU (decode_bc) and tinted the same.
// The host names an entry over option_set: HOS_OPT_DYE_BYTE its bytes (its parts: each one's colour, band and areas: parse),
// then HOS_OPT_DYE_SAID its id. The dye is the launcher's (launcher TextureRecolor.cs Weight and Dye), so a puppet looks as
// its player's own Link does.
#pragma once
#include <algorithm>
#include <atomic>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <string>
#include <unordered_map>
#include <chrono>
#include <deque>
#include <utility>
#include <vector>

#include "vk_bc_decoder.h"   // (BC7: Skyline's decoder, as the Salesman's)

namespace char_dye {

struct Part {
    float lin[3];                   // (its colour, linear)
    float hue_lo, hue_hi, min_sat, min_val, max_val;
    int nrects = 0;
    float rects[4][4];
    float ym = 0.1f;                // (the band's median luminance, from level 0)
    bool keep = false;              // (its texels stay as they are: one not dyed within a texture whose rest is)
    int speed = 0;                  // (Rainbow: its colour runs through the hues, 1 slow to 100 fast; 0 not)
    float sat = 0, value = 0;       // (its colour's, kept as the hue runs)
};
struct Entry { std::vector<Part> parts; bool measured = false; uint32_t version = 0; };   // (version: a new one each time it is named, so its copies are dyed again)
constexpr size_t kBytes = 512;   // (host/netplay_chars.c NP_TINT_BYTES)
constexpr uint32_t kPartMin = 1000;   // (a mark from here up: a character's part texture, drawn as it is; a dyed character's draws dye a copy)
constexpr uint32_t kPalette = 0x40000000u;   // (an id with this bit: a dyed character's skinning palette's place, its slot in the low byte)
constexpr int kSlots = 32, kPalettes = 48;   // (a model's parts' palettes, two each; our own Link's slots have his gear's and the pause menu's Link's too)
inline uint64_t palettes[kSlots][kPalettes];   // (each puppet's last palettes seen: they take turns a frame, and the renderer runs
inline int palette_at[kSlots];                 //  frames behind the game)
inline std::atomic<int> palettes_any{0};
inline std::atomic<uint32_t> version_now{0};   // (moves with every colour named or taken away)
struct Seen { uint64_t at; int slot; };
inline std::vector<Seen> seen_now;   // (the palettes in use, for wearer_of: rebuilt when one changes)
inline std::mutex mu;
// ((Triforce, 12-31) moves when wearer_of could answer otherwise: seen_now rebuilt, a place learnt, its slot changed, one forgotten)
inline std::atomic<uint64_t> wearer_gen{1};
inline std::string in;
inline std::unordered_map<uint32_t, Entry> entries;

inline float to_lin(int v) {
    static const auto table = [] {
        std::array<float, 256> t{};
        for (int i = 0; i < 256; i++) { const float x = i / 255.0f; t[i] = x <= 0.04045f ? x / 12.92f : std::pow((x + 0.055f) / 1.055f, 2.4f); }
        return t;
    }();
    return table[v];
}
inline uint8_t to_srgb(float x) {   // (a table: a texture's every texel goes through it three times, again at each step of a colour)
    static const auto table = [] {
        std::vector<uint8_t> t(65537);
        for (int i = 0; i <= 65536; i++) {
            const float v = i / 65536.0f, s = v <= 0.0031308f ? v * 12.92f : 1.055f * std::pow(v, 1 / 2.4f) - 0.055f;
            t[i] = (uint8_t)std::clamp((int)(s * 255 + 0.5f), 0, 255);
        }
        return t;
    }();
    return table[(int)(std::clamp(x, 0.0f, 1.0f) * 65536.0f + 0.5f)];
}

/// the host's bytes for a tint (host/netplay_chars.c tint_say): u8 parts, each r g b, u16 hues x 10, u8 saturation and values x 250,
/// u8 areas, each four u16 x 10000; with 0x80 a Rainbow's speed (u8) before them; with 0x40 the part stays as it is
inline bool parse(const std::string& b, Entry& e) {
    size_t k = 1;
    auto u8 = [&](float d) { return k < b.size() ? (uint8_t)b[k++] / d : 0.0f; };
    auto u16 = [&](float d) { if (k + 2 > b.size()) return 0.0f; const unsigned v = (uint8_t)b[k] | (uint8_t)b[k + 1] << 8; k += 2; return v / d; };
    const int n = b.empty() ? 0 : (uint8_t)b[0];
    for (int i = 0; i < n; i++) {
        if (k + 11 > b.size()) return false;
        Part p;
        const size_t at = k;
        for (int c = 0; c < 3; c++) p.lin[c] = to_lin((uint8_t)b[k++]);
        p.hue_lo = u16(10), p.hue_hi = u16(10), p.min_sat = u8(250), p.min_val = u8(250), p.max_val = u8(250);
        const int areas = (int)u8(1);
        p.nrects = std::min(4, areas & 0x3f), p.keep = areas & 0x40;
        if (areas & 0x80) {
            p.speed = std::clamp((int)u8(1), 1, 100);
            const uint8_t* const c = (const uint8_t*)b.data() + at;
            const float mx = std::max(c[0], std::max(c[1], c[2])) / 255.0f, mn = std::min(c[0], std::min(c[1], c[2])) / 255.0f;
            p.value = mx, p.sat = mx > 0 ? (mx - mn) / mx : 0;
        }
        for (int r = 0; r < p.nrects; r++)
            for (int x = 0; x < 4; x++) p.rects[r][x] = u16(10000);
        if (k > b.size()) return false;
        e.parts.push_back(p);
    }
    return true;
}

inline void option(int id, int value, int byte_id, int said_id) {
    std::lock_guard lk(mu);
    if (id == byte_id) {
        if (in.size() < kBytes) in += (char)(value & 0xff);
    } else if (id == said_id && ((uint32_t)value & kPalette)) {   // (a dyed character's palette: its place's 8 bytes; 0 its puppet gone)
        const int slot = value & 0xff;
        if (slot < kSlots && in.size() >= 8) {
            uint64_t a = 0;
            for (int i = 0; i < 8; i++) a |= (uint64_t)(uint8_t)in[i] << (8 * i);
            bool seen = false;
            for (int i = 0; i < kPalettes; i++) seen |= palettes[slot][i] == a;
            if (!a) std::memset(palettes[slot], 0, sizeof palettes[slot]);
            else if (!seen) {   // (a place another puppet had before is this one's now)
                for (int k = 0; k < kSlots; k++)
                    for (int i = 0; k != slot && i < kPalettes; i++)
                        if (palettes[k][i] == a) palettes[k][i] = 0;
                palettes[slot][palette_at[slot]++ % kPalettes] = a;
            }
            seen_now.clear();
            for (int k = 0; k < kSlots; k++)
                for (int i = 0; i < kPalettes; i++)
                    if (palettes[k][i]) seen_now.push_back({palettes[k][i], k});
            palettes_any.store(!seen_now.empty(), std::memory_order_relaxed);
            wearer_gen.fetch_add(1, std::memory_order_release);
        }
        in.clear();
    } else if (id == said_id) {
        Entry e;
        if (parse(in, e)) {   // (no parts: its own colours again)
            e.version = version_now.fetch_add(1, std::memory_order_relaxed) + 1;
            if (e.parts.empty()) entries.erase((uint32_t)value);
            else entries[(uint32_t)value] = std::move(e);
        }
        in.clear();
    }
}

/// the id a texture's last level's first block marks, 0 none
inline uint32_t id_of(const uint8_t b[16]) {
    static const uint8_t head[8] = {0xfc, 0xfd, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff};
    if (std::memcmp(b, head, 8) || b[8] != 0x4e || b[9] != 0x50 || b[10] != 0x49 || b[11] != 0x54) return 0;
    return (uint32_t)(b[12] | b[13] << 8);
}

/// the id a BC1 block (or BC3's colour half) marks: colours 'NP' and 'TI' (4 colours: the first the greater), then the id and A5 5A
inline uint32_t id_of_bc(const uint8_t b[8]) {
    if (b[0] != 0x50 || b[1] != 0x4e || b[2] != 0x54 || b[3] != 0x49 || b[6] != 0xa5 || b[7] != 0x5a) return 0;
    return (uint32_t)(b[4] | b[5] << 8);
}

/// the id a BC7 block marks: a first byte of 0 (BC7's reserved mode, no texture's block), 'N' 'P' 'T' 'I', the id, A5 5A
inline uint32_t id_of_bc7(const uint8_t b[16]) {
    if (b[0] != 0 || b[1] != 0x4e || b[2] != 0x50 || b[3] != 0x54 || b[4] != 0x49 || b[7] != 0xa5 || b[8] != 0x5a) return 0;
    return (uint32_t)(b[5] | b[6] << 8);
}

/// BC1 (kind 1), BC3 (3) or BC7 (7) blocks, tw x th of them in rows, decoded into w x h RGBA8 texels
inline void decode_bc(int kind, const uint8_t* blocks, uint32_t tw, uint32_t th, uint8_t* out, uint32_t w, uint32_t h) {
    if (kind == 8) {   // (plain texels)
        for (uint32_t y = 0; y < h; y++) std::memcpy(out + (size_t)y * w * 4, blocks + (size_t)y * tw * 4, (size_t)w * 4);
        return;
    }
    if (kind == 7) {
        for (uint32_t by = 0; by < th; by++)
            for (uint32_t bx = 0; bx < tw; bx++)
                bcn::DecodeBc7(blocks + ((size_t)by * tw + bx) * 16, out + ((size_t)by * 4 * w + bx * 4) * 4, bx * 4, by * 4, w, h);
        return;
    }
    const uint32_t bpb = kind == 3 ? 16 : 8;
    for (uint32_t by = 0; by < th; by++)
        for (uint32_t bx = 0; bx < tw; bx++) {
            const uint8_t* b = blocks + ((size_t)by * tw + bx) * bpb;
            uint8_t alpha[16];
            if (kind == 3) {   // (the alpha half: two ends and 3-bit indices)
                uint8_t a[8] = {b[0], b[1]};
                if (a[0] > a[1]) for (int i = 1; i < 7; i++) a[i + 1] = (uint8_t)(((7 - i) * a[0] + i * a[1]) / 7);
                else {
                    for (int i = 1; i < 5; i++) a[i + 1] = (uint8_t)(((5 - i) * a[0] + i * a[1]) / 5);
                    a[6] = 0, a[7] = 255;
                }
                uint64_t bits = 0;
                for (int i = 0; i < 6; i++) bits |= (uint64_t)b[2 + i] << (8 * i);
                for (int i = 0; i < 16; i++) alpha[i] = a[bits >> (3 * i) & 7];
                b += 8;
            }
            const uint16_t c0 = (uint16_t)(b[0] | b[1] << 8), c1 = (uint16_t)(b[2] | b[3] << 8);
            uint8_t c[4][4];
            auto rgb = [](uint16_t v, uint8_t* o) {
                o[0] = (uint8_t)((v >> 11 & 31) * 255 / 31), o[1] = (uint8_t)((v >> 5 & 63) * 255 / 63), o[2] = (uint8_t)((v & 31) * 255 / 31), o[3] = 255;
            };
            rgb(c0, c[0]), rgb(c1, c[1]);
            for (int k = 0; k < 3; k++) {
                if (c0 > c1 || kind == 3) c[2][k] = (uint8_t)((2 * c[0][k] + c[1][k]) / 3), c[3][k] = (uint8_t)((c[0][k] + 2 * c[1][k]) / 3);
                else c[2][k] = (uint8_t)((c[0][k] + c[1][k]) / 2), c[3][k] = 0;
            }
            c[2][3] = 255, c[3][3] = c0 > c1 || kind == 3 ? 255 : 0;
            const uint32_t idx = (uint32_t)(b[4] | b[5] << 8 | b[6] << 16 | (uint32_t)b[7] << 24);
            for (int i = 0; i < 16; i++) {
                const uint32_t x = bx * 4 + (i & 3), y = by * 4 + (i >> 2);
                if (x >= w || y >= h) continue;
                uint8_t* p = out + ((size_t)y * w + x) * 4;
                std::memcpy(p, c[idx >> (2 * i) & 3], 4);
                if (kind == 3) p[3] = alpha[i];
            }
        }
}

// ((Triforce) Link's own colours, host/oot_cosmetics.c) A texture only he wears is dyed wherever it is drawn (kAnyone's dye), but on a
// character of another slot (a NetPlay puppet: its own colours or none). And its draws tell whose palettes they read: so the textures
// he shares with others (the Kokiri cloth, the iris) are dyed on his model alone, by his age's slot
constexpr int kAnyone = 29, kChild = 30, kAdult = 31;
constexpr uint32_t kChildPart = 4000, kAdultPart = 5000;   // (the marks of the textures only the child, only the adult wears, from these up)
constexpr int64_t kLearntNs = 1000000000;   // (one not seen for a second is forgotten: its place can be another's then)
struct Learnt { uint64_t at; int slot; int64_t ns; };
inline int64_t now_ns() { return std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
inline std::vector<Learnt> learnt;
inline bool in_use() { return palettes_any.load(std::memory_order_relaxed) || version_now.load(std::memory_order_relaxed); }
inline int own_slot(uint32_t part) { return part >= kAdultPart ? kAdult : part >= kChildPart ? kChild : -1; }
inline void learn(uint64_t a, uint64_t b, int slot) {
    const int64_t now = now_ns();
    std::lock_guard lk(mu);
    for (const uint64_t at : {a, b}) {
        if (!at) continue;
        size_t i = 0;
        while (i < learnt.size() && learnt[i].at != at) i++;
        if (i == learnt.size()) {
            std::erase_if(learnt, [&](const Learnt& l) { return now - l.ns > kLearntNs; });
            learnt.push_back({at, slot, now});
            wearer_gen.fetch_add(1, std::memory_order_release);
        } else {
            if (learnt[i].slot != slot || now - learnt[i].ns > kLearntNs) wearer_gen.fetch_add(1, std::memory_order_release);   // (a memo said none for a forgotten one)
            learnt[i].slot = slot, learnt[i].ns = now;
        }
    }
}

/// the character whose skinning palette a draw reads (its vertex stage's uniform buffers a and b, their sizes), -1 none. The game keeps
/// two palettes an instance, side by side, and draws from each in turn: the one told, or its neighbour (its size, to 256 bytes)
// ((Triforce, 12-31) the thread's last answer kept while wearer_gen stands and the draw reads the same palettes: an answer of
// seen_now's, or none. One of learnt's is asked again each time (its second can pass). It was a lock and often a clock read at
// every skinned draw: 0.8% of the render thread)
inline int wearer_of(uint64_t a, uint32_t sa, uint64_t b, uint32_t sb) {
    if (!in_use() || (!a && !b)) return -1;
    struct Memo { uint64_t a = 0, b = 0, gen = 0; uint32_t sa = 0, sb = 0; int slot = -1; };
    static thread_local Memo m;
    const uint64_t gen = wearer_gen.load(std::memory_order_acquire);
    if (m.gen == gen && m.a == a && m.b == b && m.sa == sa && m.sb == sb) return m.slot;
    const auto keep = [&](int slot) {
        m = Memo{a, b, gen, sa, sb, slot};
        return slot;
    };
    const uint64_t na = ((uint64_t)sa + 255) & ~255ull, nb = ((uint64_t)sb + 255) & ~255ull;
    std::lock_guard lk(mu);
    for (const Seen& s : seen_now)   // (its own first: two characters' palettes can lie side by side)
        if ((a && a == s.at) || (b && b == s.at)) return keep(s.slot);
    for (const Seen& s : seen_now)
        if ((a && na && (a == s.at + na || a + na == s.at)) || (b && nb && (b == s.at + nb || b + nb == s.at))) return keep(s.slot);
    if (learnt.empty()) return keep(-1);
    const int64_t now = now_ns();
    for (const Learnt& l : learnt)
        if ((l.at == a || l.at == b) && now - l.ns <= kLearntNs) return l.slot;
    return keep(-1);
}
/// a dyed character's dye of a part texture: its entry's id (the slot in the high half), 0 none
inline uint32_t entry_for(int slot, uint32_t part) {
    if (slot < 0 || part < kPartMin) return 0;
    const uint32_t id = (uint32_t)slot << 16 | part;
    std::lock_guard lk(mu);
    return entries.count(id) ? id : 0;
}
/// a dye's version, 0 none: a copy made with another is dyed again (vk_texture.cpp texture_variant)
inline uint32_t version_of(uint32_t id) {
    std::lock_guard lk(mu);
    const auto it = entries.find(id);
    return it == entries.end() ? 0 : it->second.version;
}

/// how much a texel (RGBA8 at p, place x, y of w x h) belongs to a part's band, 0-1 (launcher TextureRecolor.Weight)
inline float weight(const Part& b, const uint8_t* p, uint32_t x, uint32_t y, uint32_t w, uint32_t h) {
    if (b.nrects) {
        const float u = (x + 0.5f) / w, v = (y + 0.5f) / h;
        bool in_rect = false;
        for (int r = 0; r < b.nrects && !in_rect; r++)
            in_rect = u >= b.rects[r][0] && u < b.rects[r][2] && v >= b.rects[r][1] && v < b.rects[r][3];
        if (!in_rect) return 0;
    }
    if (b.hue_lo == 0 && b.hue_hi >= 360 && b.min_sat <= 0 && b.min_val <= 0) return 1;
    const float r = p[0] / 255.0f, g = p[1] / 255.0f, bl = p[2] / 255.0f;
    const float mx = std::max(r, std::max(g, bl)), mn = std::min(r, std::min(g, bl)), d = mx - mn;
    if (mx <= 0) return 0;
    const float s = d / mx;
    const float hue = d <= 0 ? 0 : mx == r ? 60 * std::fmod((g - bl) / d + 6, 6.0f) : mx == g ? 60 * ((bl - r) / d + 2) : 60 * ((r - g) / d + 4);
    float inside;
    if (b.hue_hi - b.hue_lo >= 360) inside = 1;
    else {
        const float span = std::fmod(b.hue_hi - b.hue_lo + 360, 360.0f), off = std::fmod(hue - b.hue_lo + 360, 360.0f);
        const float dist = off <= span ? 0 : std::min(off - span, 360 - off);
        inside = std::clamp(1 - dist / 10.0f, 0.0f, 1.0f);
    }
    const float sat = b.min_sat <= 0 ? 1 : std::clamp((s - b.min_sat) / 0.06f + 0.5f, 0.0f, 1.0f);
    const float val = std::clamp((mx - b.min_val) / 0.04f + 0.5f, 0.0f, 1.0f) * std::clamp((b.max_val - mx) / 0.04f + 0.5f, 0.0f, 1.0f);
    return inside * sat * val;
}
inline float lum(const uint8_t* p) { return 0.2126f * to_lin(p[0]) + 0.7152f * to_lin(p[1]) + 0.0722f * to_lin(p[2]); }

/// Rainbow: how far round the hues a colour of this speed is now, 0 to 1 (the game's dye and the Cosmetics page alike: once round in 25 s
/// at the slowest, in 1 s at the fastest), and a part's colour there, linear
inline float turn_of(int speed) {
    const double s = (double)now_ns() * 1e-9 * 0.04 * std::pow(25.0, speed / 100.0);
    return (float)(s - std::floor(s));
}
inline void rainbow(const Part& p, float lin[3]) {
    const float h = turn_of(p.speed) * 6;
    for (int c = 0; c < 3; c++) {
        const float k = std::fmod((c == 0 ? 5.0f : c == 1 ? 3.0f : 1.0f) + h, 6.0f), v = p.value - p.value * p.sat * std::clamp(std::min(k, 4 - k), 0.0f, 1.0f);
        lin[c] = to_lin((int)(std::clamp(v, 0.0f, 1.0f) * 255 + 0.5f));
    }
}
/// what a part's colour is multiplied by beside a texel's luminance: its own over the band's brightness
inline float carry_of(const Part& p, const float lin[3]) {
    const float ty = std::max(0.2126f * lin[0] + 0.7152f * lin[1] + 0.0722f * lin[2], 1e-4f);
    return p.ym * std::pow(ty / p.ym, 0.62f) / ty / p.ym;
}
/// a half float's bits (the GPU's dye takes its numbers so: shaders/char_dye.comp); from 0 up
inline uint16_t half(float x) {
    if (!(x > 0)) return 0;
    int e;
    const float m = std::frexp(std::min(x, 65000.0f), &e);   // (x = m 2^e, m from 0.5)
    if (e < -13) return (uint16_t)std::lround(std::ldexp(x, 24));
    const int bits = (int)std::lround((m * 2 - 1) * 1024);
    return (uint16_t)(((e + 14) << 10) + bits);
}
/// whether a dye has a colour that runs, and its parts once they are measured (apply's level 0)
inline bool runs(uint32_t id) {
    std::lock_guard lk(mu);
    const auto it = entries.find(id);
    return it != entries.end() && std::any_of(it->second.parts.begin(), it->second.parts.end(), [](const Part& p) { return p.speed > 0; });
}
inline bool parts_of(uint32_t id, std::vector<Part>& out) {
    std::lock_guard lk(mu);
    const auto it = entries.find(id);
    if (it == entries.end() || !it->second.measured) return false;
    out = it->second.parts;
    return true;
}

/// a texture's texels (RGBA8, w x h, one level) dyed as the launcher dyes them (TextureRecolor.Dye): each part's texels keep
/// their luminance against the band's median (measured on level 0, or the first level seen), carried onto its colour
inline void apply(uint32_t id, uint8_t* px, uint32_t w, uint32_t h, bool level0) {
    Entry e;
    {
        std::lock_guard lk(mu);
        auto it = entries.find(id);
        if (it == entries.end()) return;
        e = it->second;
    }
    if (level0 || !e.measured) {   // (measured with the lock let go: the draws ask for their dyes meanwhile)
        for (Part& p : e.parts) {
            std::vector<float> ys;
            for (uint32_t y = 0; y < h; y++)
                for (uint32_t x = 0; x < w; x++) {
                    const uint8_t* t = px + ((size_t)y * w + x) * 4;
                    if (weight(p, t, x, y, w, h) > 0.5f) ys.push_back(lum(t));
                }
            if (!ys.empty()) std::nth_element(ys.begin(), ys.begin() + ys.size() / 2, ys.end());
            p.ym = ys.empty() ? 0.1f : std::max(ys[ys.size() / 2], 1e-4f);
        }
        e.measured = true;
        std::lock_guard lk(mu);
        auto it = entries.find(id);
        if (it != entries.end() && it->second.version == e.version) {   // (not named again meanwhile)
            for (size_t i = 0; i < e.parts.size() && i < it->second.parts.size(); i++) it->second.parts[i].ym = e.parts[i].ym;
            it->second.measured = true;
        }
    }
    std::vector<float> carry;   // (a part's colour over the band's brightness, the same for all its texels)
    for (const Part& p : e.parts) carry.push_back(carry_of(p, p.lin));
    for (uint32_t y = 0; y < h; y++)
        for (uint32_t x = 0; x < w; x++) {
            uint8_t* t = px + ((size_t)y * w + x) * 4;
            for (size_t i = 0; i < e.parts.size(); i++) {
                const Part& p = e.parts[i];
                const float wt = weight(p, t, x, y, w, h);
                if (wt <= (p.keep ? 0.5f : 0.0f)) continue;
                if (p.keep) break;
                const float k = carry[i] * lum(t);
                for (int c = 0; c < 3; c++) {
                    const float o = to_lin(t[c]);
                    t[c] = to_srgb(o + (p.lin[c] * k - o) * wt);
                }
                break;
            }
        }
}

/// A dyed texture's texels as they came out, kept by what made them (its blocks, its dye and that dye's version, its size and
/// level): a texture made anew (let go over the VRAM allowed, its memory moved) takes them again at once, not decoded and dyed
/// once more, and is never drawn undyed meanwhile. The oldest go first past kKeptBytes
struct Kept { uint64_t key; std::vector<uint8_t> px; };
inline std::mutex kept_mu;
inline std::deque<Kept> kept;
inline size_t kept_bytes = 0;
inline std::atomic<uint64_t> kept_hits{0}, kept_misses{0};
constexpr size_t kKeptBytes = 96ull << 20;
inline uint64_t kept_key(uint64_t blocks, uint32_t id, uint32_t version, uint32_t w, uint32_t h, uint32_t y0, bool level0) {
    uint64_t k = blocks ^ 0x9E3779B97F4A7C15ull;
    for (const uint64_t v : {(uint64_t)id, (uint64_t)version, (uint64_t)w << 32 | h, (uint64_t)y0 << 1 | level0})
        k = (k ^ v) * 0xBF58476D1CE4E5B9ull, k ^= k >> 31;
    return k;
}
inline bool take(uint64_t key, uint8_t* out, size_t n) {
    std::lock_guard lk(kept_mu);
    for (const Kept& k : kept)
        if (k.key == key && k.px.size() == n) {
            std::memcpy(out, k.px.data(), n);
            kept_hits.fetch_add(1, std::memory_order_relaxed);
            return true;
        }
    kept_misses.fetch_add(1, std::memory_order_relaxed);
    return false;
}
inline void keep(uint64_t key, const uint8_t* px, size_t n) {
    if (n > kKeptBytes / 4) return;
    std::lock_guard lk(kept_mu);
    for (const Kept& k : kept) if (k.key == key) return;
    kept.push_back({key, std::vector<uint8_t>(px, px + n)});
    kept_bytes += n;
    while (kept_bytes > kKeptBytes && !kept.empty()) kept_bytes -= kept.front().px.size(), kept.pop_front();
}

}  // namespace char_dye
