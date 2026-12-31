// ((Triforce) Enhancements' Cosmetics page) Link drawn for the page (link_preview.h). The game's models are read as the launcher's
// Character page reads them (launcher Bfres.cs, Fska.cs, Bntx.cs, LinkScene.cs): the body's and a tunic's shapes, posed by the first
// frame of his own "Wait", skinned here once. Then drawn by the CPU, at twice the size and halved: a depth buffer, one light, and each
// texel dyed by char_dye.h's rule with link_parts.h's parts, as the game's own textures are, so that the page and the game agree.
#include "link_preview.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstring>
#include <map>
#include <memory>
#include <mutex>
#include <span>
#include <stdexcept>
#include <thread>
#include <unordered_map>

#include "char_dye.h"
#include "cpu_count.h"   // (the threads to size by: HOS_SIM_CPU)
#include "link_parts.h"
#include "video_core/textures/astc.h"

namespace mkwvk {
void logf(const char* fmt, ...);
namespace ui { bool game_file(const char* path, std::vector<unsigned char>& bytes, bool mods); }   // (vk_imgui.cpp: a file of the player's romfs, or a mod's of it, unpacked)
}   // namespace mkwvk

namespace link_preview {
namespace {
using Bytes = std::vector<unsigned char>;
struct Bad : std::runtime_error { using std::runtime_error::runtime_error; };

// ---- vectors and matrices (a row vector times a matrix, its translation the fourth row)
struct V3 { float x = 0, y = 0, z = 0; };
V3 operator+(V3 a, V3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
V3 operator*(V3 a, float k) { return {a.x * k, a.y * k, a.z * k}; }
float dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
V3 unit(V3 a, V3 otherwise) { const float n = std::sqrt(dot(a, a)); return n > 1e-6f ? a * (1 / n) : otherwise; }
struct M { float m[4][3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}, {0, 0, 0}}; };
M operator*(const M& a, const M& b) {
    M o;
    for (int r = 0; r < 4; r++)
        for (int c = 0; c < 3; c++) o.m[r][c] = a.m[r][0] * b.m[0][c] + a.m[r][1] * b.m[1][c] + a.m[r][2] * b.m[2][c] + (r == 3 ? b.m[3][c] : 0);
    return o;
}
V3 turn(V3 v, const M& a) {
    return {v.x * a.m[0][0] + v.y * a.m[1][0] + v.z * a.m[2][0], v.x * a.m[0][1] + v.y * a.m[1][1] + v.z * a.m[2][1], v.x * a.m[0][2] + v.y * a.m[1][2] + v.z * a.m[2][2]};
}
V3 place(V3 v, const M& a) { return turn(v, a) + V3{a.m[3][0], a.m[3][1], a.m[3][2]}; }
M inverse(const M& a) {
    const auto& m = a.m;
    const float c00 = m[1][1] * m[2][2] - m[1][2] * m[2][1], c01 = m[1][2] * m[2][0] - m[1][0] * m[2][2], c02 = m[1][0] * m[2][1] - m[1][1] * m[2][0];
    const float det = m[0][0] * c00 + m[0][1] * c01 + m[0][2] * c02, k = std::fabs(det) > 1e-12f ? 1 / det : 0;
    M o;
    o.m[0][0] = c00 * k, o.m[0][1] = (m[0][2] * m[2][1] - m[0][1] * m[2][2]) * k, o.m[0][2] = (m[0][1] * m[1][2] - m[0][2] * m[1][1]) * k;
    o.m[1][0] = c01 * k, o.m[1][1] = (m[0][0] * m[2][2] - m[0][2] * m[2][0]) * k, o.m[1][2] = (m[0][2] * m[1][0] - m[0][0] * m[1][2]) * k;
    o.m[2][0] = c02 * k, o.m[2][1] = (m[0][1] * m[2][0] - m[0][0] * m[2][1]) * k, o.m[2][2] = (m[0][0] * m[1][1] - m[0][1] * m[1][0]) * k;
    const V3 t = turn({-m[3][0], -m[3][1], -m[3][2]}, o);
    o.m[3][0] = t.x, o.m[3][1] = t.y, o.m[3][2] = t.z;
    return o;
}
/// scale, then rotation (Euler XYZ, X first, or a quaternion), then translation
M local(V3 s, const float r[4], bool euler, V3 t) {
    float q[4];
    if (euler) {
        const float cx = std::cos(r[0] / 2), sx = std::sin(r[0] / 2), cy = std::cos(r[1] / 2), sy = std::sin(r[1] / 2), cz = std::cos(r[2] / 2), sz = std::sin(r[2] / 2);
        q[0] = sx * cy * cz - cx * sy * sz, q[1] = cx * sy * cz + sx * cy * sz, q[2] = cx * cy * sz - sx * sy * cz, q[3] = cx * cy * cz + sx * sy * sz;
    } else std::copy(r, r + 4, q);
    const float n = std::sqrt(q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3]);
    for (float& v : q) v = n > 1e-9f ? v / n : 0;
    if (n <= 1e-9f) q[3] = 1;
    const float x = q[0], y = q[1], z = q[2], w = q[3];
    M o;
    const float R[3][3] = {{1 - 2 * (y * y + z * z), 2 * (x * y + w * z), 2 * (x * z - w * y)},
                           {2 * (x * y - w * z), 1 - 2 * (x * x + z * z), 2 * (y * z + w * x)},
                           {2 * (x * z + w * y), 2 * (y * z - w * x), 1 - 2 * (x * x + y * y)}};
    const float k[3] = {s.x, s.y, s.z};
    for (int i = 0; i < 3; i++)
        for (int c = 0; c < 3; c++) o.m[i][c] = R[i][c] * k[i];
    o.m[3][0] = t.x, o.m[3][1] = t.y, o.m[3][2] = t.z;
    return o;
}

// ---- the files
struct File {
    Bytes b;
    void need(uint64_t at, uint64_t n) const { if (at > b.size() || n > b.size() - at) throw Bad("a part lies outside its file"); }
    template <class T> T get(uint64_t at) const { need(at, sizeof(T)); T v; memcpy(&v, b.data() + at, sizeof v); return v; }
    uint8_t u8(uint64_t at) const { return get<uint8_t>(at); }
    uint16_t u16(uint64_t at) const { return get<uint16_t>(at); }
    uint32_t u32(uint64_t at) const { return get<uint32_t>(at); }
    uint64_t u64(uint64_t at) const { return get<uint64_t>(at); }
    float f(uint64_t at) const { return get<float>(at); }
    V3 v3(uint64_t at) const { return {f(at), f(at + 4), f(at + 8)}; }
    std::string str(uint64_t at) const {
        if (!at || at + 2 > b.size()) return {};
        const uint16_t n = u16(at);
        return at + 2 + n <= b.size() ? std::string((const char*)b.data() + at + 2, n) : std::string();
    }
};
bool with_mods = true;   // (the mods' models and textures, as the game has him; not while a look of theirs could not be read: work)
bool read(const std::string& path, File& f) { return mkwvk::ui::game_file(path.c_str(), f.b, with_mods); }

// ---- what an actor's pack says of it: its model's file and its animations' (a mod may have others than Link's own: Playable Linkle's child
// and Zora Tunic). A BYML's dictionaries, arrays, strings and booleans; any other value is passed by
struct Byml {
    File f;
    uint32_t keys = 0, strings = 0, root = 0;
    explicit Byml(Bytes b) {
        f.b = std::move(b);
        if (f.b.size() < 16 || memcmp(f.b.data(), "YB", 2)) throw Bad("not a BYML");
        keys = f.u32(4), strings = f.u32(8), root = f.u32(12);
    }
    std::string text(uint32_t table, uint32_t i) const {
        if (!table || i >= f.u32(table) >> 8) return {};
        const uint64_t at = table + (uint64_t)f.u32(table + 4 + 4ull * i);
        f.need(at, 1);
        return std::string((const char*)f.b.data() + at, strnlen((const char*)f.b.data() + at, f.b.size() - at));
    }
    struct Value { uint8_t type = 0; uint32_t raw = 0; };
    Value get(uint32_t node, const char* key) const {
        if (!node || f.u8(node) != 0xc1) return {};
        for (uint32_t i = 0, n = f.u32(node) >> 8; i < n; i++) {
            const uint32_t k = f.u32(node + 4 + 8ull * i);
            if (text(keys, k & 0xffffff) == key) return {(uint8_t)(k >> 24), f.u32(node + 8 + 8ull * i)};
        }
        return {};
    }
    std::string word(uint32_t node, const char* key) const { const Value v = get(node, key); return v.type == 0xa0 ? text(strings, v.raw) : std::string(); }
    std::vector<uint32_t> list(uint32_t node, const char* key) const {   // (the dictionaries in it)
        const Value v = get(node, key);
        std::vector<uint32_t> out;
        if (v.type != 0xc0) return out;
        const uint32_t n = f.u32(v.raw) >> 8, values = v.raw + 4 + ((n + 3) & ~3u);
        for (uint32_t i = 0; i < n; i++)
            if (f.u8(v.raw + 4 + i) == 0xc1) out.push_back(f.u32(values + 4ull * i));
        return out;
    }
};
/// A file of a pack (a little-endian SARC) by its exact name
Bytes in_pack(const File& pack, const std::string& name) {
    if (pack.b.size() < 0x20 || memcmp(pack.b.data(), "SARC", 4)) throw Bad("not a pack");
    const uint32_t data = pack.u32(0xc), n = pack.u16(0x1a);
    const uint64_t names = 0x20 + 16ull * n + 8;
    for (uint32_t i = 0; i < n; i++) {
        const uint64_t node = 0x20 + 16ull * i, at = names + 4ull * (pack.u32(node + 4) & 0xffffff);
        if (at + name.size() + 1 > pack.b.size() || memcmp(pack.b.data() + at, name.c_str(), name.size() + 1)) continue;
        const uint64_t from = (uint64_t)data + pack.u32(node + 8), to = (uint64_t)data + pack.u32(node + 12);
        if (to < from) break;
        pack.need(from, to - from);
        return Bytes(pack.b.begin() + (ptrdiff_t)from, pack.b.begin() + (ptrdiff_t)to);
    }
    throw Bad(name + " is not in its pack");
}
struct Says { std::string model, clips; bool fitted = false; };   // (fitted: the clips are another skeleton's: its bones' places are not the model's)
Says says_of(const char* actor) {
    Says out;
    File pack;
    if (!with_mods || !read(std::string("Pack/Actor/") + actor + ".pack.zs", pack)) return out;
    const auto part = [&](const std::string& name) {
        return Byml(in_pack(pack, !name.empty() && name[0] == '?' ? name.substr(1) : name));
    };
    try {
        const Byml it = part(std::string("Actor/") + actor + ".engine__actor__ActorParam.bgyml");
        const uint32_t parts = it.get(it.root, "Components").raw;
        const std::string looks = it.word(parts, "ModelInfoRef");
        if (looks.empty()) return out;   // (its parent's: the game's own)
        const Byml model = part(looks);
        const std::string project = model.word(model.root, "ModelProjectName"), name = model.word(model.root, "FmdbName");
        if (!project.empty() && !name.empty()) out.model = "Model/" + project + "." + name + ".bfres.zs";
        const std::string ref = it.word(parts, "AnimationRef");
        if (ref.empty()) return out;
        const Byml clips = part(ref);
        for (const uint32_t entry : clips.list(clips.root, "AnimationResources")) {   // (the ones he stands by: his "04" file's)
            const std::string file = clips.word(entry, "ModelProjectName");
            if (file.size() < 13 || file.compare(file.size() - 13, 13, "_04_Animation")) continue;
            out.clips = "Model/" + file + ".anim.bfres.zs", out.fitted = clips.get(entry, "IsRetarget").raw != 0;
        }
    } catch (const Bad& e) { mkwvk::logf("menu: Link's picture: %s: %s", actor, e.what()); }
    return out;
}
/// The file an actor's pack names, or the one it has in the game
bool read_one(const std::string& said, const char* own, File& f) { return (!said.empty() && read(said, f)) || read(own, f); }

struct Bone { std::string name; int parent; V3 scale, move; float turn[4]; bool euler; };
struct Vertex { V3 p, n; float u, v; int bone[8]; float weight[8]; int count; };
struct Shape { std::string name; int material; std::vector<Vertex> v; std::vector<uint32_t> index; };
struct Material { std::string name; std::vector<std::string> tex; float iris = 1; };
struct Model { std::vector<Bone> bones; std::vector<M> bind; std::vector<Material> mats; std::vector<Shape> shapes; };

float half(uint16_t h) {
    const uint32_t s = (h & 0x8000u) << 16, e = h >> 10 & 31, m = h & 1023;
    if (!e) return (s ? -1.0f : 1.0f) * m / 16777216.0f;
    const uint32_t bits = s | (e == 31 ? 255u : e + 112) << 23 | m << 13;
    float f;
    memcpy(&f, &bits, 4);
    return f;
}
bool attribute(const File& f, uint32_t fmt, uint64_t o, float v[4]) {
    v[0] = v[1] = v[2] = v[3] = 0;
    const auto each = [&](int n, auto&& g) { for (int i = 0; i < n; i++) v[i] = g(i); };
    switch (fmt) {
    case 0x1705: each(2, [&](int i) { return f.f(o + 4 * i); }); return true;
    case 0x1805: each(3, [&](int i) { return f.f(o + 4 * i); }); return true;
    case 0x1905: each(4, [&](int i) { return f.f(o + 4 * i); }); return true;
    case 0x1205: each(2, [&](int i) { return half(f.u16(o + 2 * i)); }); return true;
    case 0x1505: each(4, [&](int i) { return half(f.u16(o + 2 * i)); }); return true;
    case 0x1202: each(2, [&](int i) { return std::max((int16_t)f.u16(o + 2 * i) / 32767.0f, -1.0f); }); return true;
    case 0x1201: case 0x1001: each(2, [&](int i) { return f.u16(o + 2 * i) / 65535.0f; }); return true;
    case 0x1003: each(2, [&](int i) { return (float)f.u16(o + 2 * i); }); return true;
    case 0x0e02: {
        const uint32_t x = f.u32(o);
        each(3, [&](int i) { int q = (int)(x >> (10 * i) & 1023); if (q >= 512) q -= 1024; return std::max(q / 511.0f, -1.0f); });
        return true;
    }
    case 0x0201: each(1, [&](int) { return f.u8(o) / 255.0f; }); return true;
    case 0x0203: each(1, [&](int) { return (float)f.u8(o); }); return true;
    case 0x0901: each(2, [&](int i) { return f.u8(o + i) / 255.0f; }); return true;
    case 0x0903: each(2, [&](int i) { return (float)f.u8(o + i); }); return true;
    case 0x0b01: each(4, [&](int i) { return f.u8(o + i) / 255.0f; }); return true;
    case 0x0b03: each(4, [&](int i) { return (float)f.u8(o + i); }); return true;
    case 0x0a01: each(1, [&](int) { return f.u16(o) / 65535.0f; }); return true;
    case 0x0a03: each(1, [&](int) { return (float)f.u16(o); }); return true;
    case 0x1501: each(4, [&](int i) { return f.u16(o + 2 * i) / 65535.0f; }); return true;
    case 0x1503: each(4, [&](int i) { return (float)f.u16(o + 2 * i); }); return true;
    }
    return false;
}
/// a material's iris size (a shader parameter, by its name's hash): how much smaller than the eye its iris is drawn
float iris_size(const File& f, uint64_t mat) {
    try {
        const uint64_t info = f.u64(mat + 0x10), values = f.u64(mat + 0x58), assign = info ? f.u64(info) : 0;
        if (!values || !assign) return 1;
        const int n = f.u16(assign + 0x4a);
        const uint64_t list = f.u64(assign + 0x20);
        for (int i = 0; list && i < n && i < 1024; i++)
            if (f.u64(list + 0x18 * i + 8) == 0x3851331d68fbd697ull) return f.f(values + f.u16(list + 0x18 * i + 0x10));
    } catch (const Bad&) {}
    return 1;
}
Model model_of(const File& f) {
    if (f.b.size() < 0x180 || memcmp(f.b.data(), "FRES", 4)) throw Bad("not a model file");
    const uint64_t data = f.u64(0x170), fmdl = f.u64(0x28);
    f.need(fmdl, 0x70);
    if (memcmp(f.b.data() + fmdl, "FMDL", 4)) throw Bad("no model in the file");
    const uint64_t skl = f.u64(fmdl + 0x18), shapes = f.u64(fmdl + 0x28), mats = f.u64(fmdl + 0x38);
    const int nshapes = f.u16(fmdl + 0x6a), nmats = f.u16(fmdl + 0x6c), nbones = f.u16(skl + 0x38), nm2b = f.u16(skl + 0x3a) + f.u16(skl + 0x3c);
    if (nshapes > 512 || nmats > 512 || !nbones || nbones > 4096 || nm2b > 8192) throw Bad("a model too large");
    Model m;
    const uint64_t bones = f.u64(skl + 0x10), m2b_at = f.u64(skl + 0x18);
    for (int i = 0; i < nbones; i++) {
        const uint64_t o = bones + 0x58ull * i;
        Bone b{f.str(f.u64(o)), (int16_t)f.u16(o + 0x22), f.v3(o + 0x30), f.v3(o + 0x4c), {f.f(o + 0x3c), f.f(o + 0x40), f.f(o + 0x44), f.f(o + 0x48)}, (f.u32(o + 0x2c) & 0x1000) != 0};
        const M l = local(b.scale, b.turn, b.euler, b.move);
        m.bind.push_back(b.parent >= 0 && b.parent < i ? l * m.bind[b.parent] : l);
        m.bones.push_back(std::move(b));
    }
    std::vector<int> m2b(std::max(1, nm2b), 0);
    for (int i = 0; i < nm2b; i++) m2b[i] = std::min<int>(f.u16(m2b_at + 2 * i), nbones - 1);
    for (int i = 0; i < nmats; i++) {
        const uint64_t o = mats + 0xb0ull * i, names = f.u64(o + 0x20);
        Material mat{f.str(f.u64(o + 8)), {}, iris_size(f, o)};
        for (int k = 0; k < f.u8(o + 0xa3); k++) mat.tex.push_back(f.str(f.u64(names + 8 * k)));
        m.mats.push_back(std::move(mat));
    }
    for (int i = 0; i < nshapes; i++) {
        const uint64_t sh = shapes + 0x60ull * i, vb = f.u64(sh + 0x10);
        const int nattr = f.u8(vb + 0x4c), nbuf = f.u8(vb + 0x4d), skin = f.u8(vb + 0x54);
        const uint32_t count = f.u32(vb + 0x50);
        if (count > 400000 || nbuf > 16) throw Bad("a shape too large");
        uint64_t start[16], at = data + f.u32(vb + 0x48);
        uint32_t stride[16];
        for (int k = 0; k < nbuf; k++) {
            start[k] = at, stride[k] = f.u32(f.u64(vb + 0x38) + 0x10 * k);
            at += (f.u32(f.u64(vb + 0x30) + 0x10 * k) + 7) & ~7u;
        }
        struct Attr { uint32_t fmt = 0; uint64_t at = 0; uint32_t stride = 0; };
        std::map<std::string, Attr> attrs;
        for (int k = 0; k < nattr; k++) {
            const uint64_t a = f.u64(vb + 8) + 0x10 * k;
            const int buf = f.u16(a + 0xe);
            if (buf < nbuf) attrs[f.str(f.u64(a))] = {f.u32(a + 8), start[buf] + f.u16(a + 0xc), stride[buf]};
        }
        const uint64_t mesh = f.u64(sh + 0x18);
        const uint32_t fmt = f.u32(mesh + 0x28), n = f.u32(mesh + 0x2c), first = f.u32(mesh + 0x30);
        if (!attrs.count("_p0") || f.u32(mesh + 0x24) != 3 || fmt > 2 || n > 3000000) continue;
        Shape s{f.str(f.u64(sh + 8)), std::min<int>(f.u16(sh + 0x52), std::max(0, nmats - 1)), {}, {}};
        const int own = std::min<int>(f.u16(sh + 0x58), nbones - 1);
        s.v.resize(count);
        for (uint32_t v = 0; v < count; v++) {
            const auto got = [&](const char* name, float o[4]) {
                const auto it = attrs.find(name);
                o[0] = o[1] = o[2] = o[3] = 0;
                return it != attrs.end() && attribute(f, it->second.fmt, it->second.at + (uint64_t)v * it->second.stride, o);
            };
            Vertex& x = s.v[v];
            float a[4], w[4];
            if (!got("_p0", a)) throw Bad("positions of a format not read");
            x.p = {a[0], a[1], a[2]};
            x.n = got("_n0", a) ? V3{a[0], a[1], a[2]} : V3{0, 1, 0};
            got("_u0", a), x.u = a[0], x.v = a[1];
            if (skin <= 1) {   // (rigid: kept in its bone's space)
                const int bone = skin == 0 || !got("_i0", a) ? own : m2b[std::clamp((int)a[0], 0, (int)m2b.size() - 1)];
                x.p = place(x.p, m.bind[bone]), x.n = turn(x.n, m.bind[bone]);
                x.count = 1, x.bone[0] = bone, x.weight[0] = 1;
            } else {
                x.count = std::min(skin, 8);
                for (int k = 0; k < x.count; k += 4) {
                    got(k ? "_i1" : "_i0", a);
                    if (!got(k ? "_w1" : "_w0", w) && !k) w[0] = 1;
                    for (int j = 0; j < 4 && k + j < x.count; j++) x.bone[k + j] = m2b[std::clamp((int)a[j], 0, (int)m2b.size() - 1)], x.weight[k + j] = w[j];
                }
            }
        }
        const uint64_t faces = data + f.u32(mesh + 0x20);
        for (uint32_t k = 0; k < n; k++) {
            const uint32_t x = (fmt == 0 ? f.u8(faces + k) : fmt == 1 ? f.u16(faces + 2ull * k) : f.u32(faces + 4ull * k)) + first;
            s.index.push_back(x < count ? x : 0);
        }
        s.index.resize(s.index.size() / 3 * 3);
        m.shapes.push_back(std::move(s));
    }
    return m;
}

/// The first frame of one of a file's clips ("Wait", or how he stands with a sword or a shield in hand): each bone's scale, rotation and place, where it has them (its base values: the curves start at them)
struct Pose { bool has[3]; float scale[3], turn[4], move[3]; bool euler; };
std::unordered_map<std::string, Pose> wait_of(const File& f, const char* name) {
    std::unordered_map<std::string, Pose> out;
    for (size_t at = 0; at + 0x50 <= f.b.size(); at += 4) {
        if (memcmp(f.b.data() + at, "FSKA", 4) || f.str(f.u64(at + 8)) != name) continue;
        const bool euler = f.u32(at + 4) & 0x1000;
        const uint64_t tracks = f.u64(at + 0x28);
        for (int i = 0; i < f.u16(at + 0x4c); i++) {
            const uint64_t o = tracks + 0x38ull * i;
            uint64_t k = f.u64(o + 0x10);
            const uint32_t fl = f.u32(o + 0x28);
            Pose p{};
            const auto take = [&](int which, uint32_t bit, float* to, int n, int step) {
                if (!(p.has[which] = fl & bit)) return;
                for (int c = 0; c < n; c++) to[c] = f.f(k + 4 * c);
                k += step;
            };
            take(0, 8, p.scale, 3, 12), take(1, 16, p.turn, 4, 16), take(2, 32, p.move, 3, 12);
            p.euler = euler || (p.has[1] && std::fabs(p.turn[3] - 1) < 1e-6f);
            out[f.str(f.u64(o))] = p;
        }
        break;
    }
    return out;
}

// ---- the textures
struct Image {
    int w = 0, h = 0;
    std::vector<uint8_t> px;
    const uint8_t* at(float u, float v) const {
        const int x = (int)((u - std::floor(u)) * w), y = (int)((v - std::floor(v)) * h);
        return px.data() + ((size_t)std::min(y, h - 1) * w + std::min(x, w - 1)) * 4;
    }
};
std::shared_ptr<Image> image_of(const std::string& name) {
    File f;
    if (!read("Tex/" + name + ".bntx.zs", f)) return nullptr;
    size_t p = 0;
    while (p + 4 <= f.b.size() && memcmp(f.b.data() + p, "BRTI", 4)) p += 4;
    const uint32_t format = f.u32(p + 0x1c), kind = format >> 8, w = f.u32(p + 0x24), h = f.u32(p + 0x28);
    const int block_high = f.u32(p + 0x34) & 7;
    if (!w || !h || w > 4096 || h > 4096 || f.u16(p + 0x12)) return nullptr;
    static const uint8_t astc[14][2] = {{4, 4}, {5, 4}, {5, 5}, {6, 5}, {6, 6}, {8, 5}, {8, 6}, {8, 8}, {10, 5}, {10, 6}, {10, 8}, {10, 10}, {12, 10}, {12, 12}};
    const bool is_astc = kind >= 0x2d && kind <= 0x3a, bc = kind == 0x1a || kind == 0x1c || kind == 0x1d || kind == 0x20;
    if (!is_astc && !bc && kind != 0x0b) return nullptr;
    const uint32_t bw = is_astc ? astc[kind - 0x2d][0] : bc ? 4 : 1, bh = is_astc ? astc[kind - 0x2d][1] : bc ? 4 : 1, size = kind == 0x0b ? 4 : kind == 0x1a || kind == 0x1d ? 8 : 16;
    const uint32_t cols = (w + bw - 1) / bw, rows = (h + bh - 1) / bh, pitch = cols * size, gobs = (pitch + 63) >> 6;
    const uint64_t data = f.u64(f.u64(p + 0x70)), tall = 8ull << block_high;
    f.need(data, (uint64_t)gobs * 64 * ((rows + tall - 1) / tall * tall));
    Bytes lin((size_t)pitch * rows);
    for (uint32_t y = 0; y < rows; y++) {   // (block-linear undone: launcher BlockLinear.cs)
        const uint64_t oy = (uint64_t)((y >> 3) >> block_high) * ((uint64_t)gobs << (9 + block_high)) + ((uint64_t)((y >> 3) & ((1u << block_high) - 1)) << 9);
        const uint32_t sy = (y & 3) << 4 | (y & 4) << 5;
        for (uint32_t x = 0; x < pitch; x += size)
            memcpy(&lin[(size_t)y * pitch + x], f.b.data() + data + oy + ((uint64_t)(x >> 6) << (9 + block_high)) + ((x & 15) | (x & 16) << 2 | (x & 32) << 3 | sy), size);
    }
    auto o = std::make_shared<Image>();
    o->w = (int)w, o->h = (int)h, o->px.resize((size_t)w * h * 4);
    if (is_astc) Tegra::Texture::ASTC::DecompressSerial(std::span<const uint8_t>(lin.data(), lin.size()), w, h, 1, bw, bh, std::span<uint8_t>(o->px.data(), o->px.size()));
    else if (kind == 0x0b) memcpy(o->px.data(), lin.data(), o->px.size());
    else if (kind == 0x1d) {   // (BC4: one channel, a BC3 block's alpha half)
        Bytes two((size_t)cols * rows * 16);
        for (size_t i = 0; i < (size_t)cols * rows; i++) memcpy(&two[i * 16], &lin[i * 8], 8);
        char_dye::decode_bc(3, two.data(), cols, rows, o->px.data(), w, h);
        for (size_t i = 0; i < o->px.size(); i += 4) o->px[i] = o->px[i + 1] = o->px[i + 2] = o->px[i + 3], o->px[i + 3] = 255;
    } else char_dye::decode_bc(kind == 0x1a ? 1 : kind == 0x1c ? 3 : 7, lin.data(), cols, rows, o->px.data(), w, h);
    while (o->w > 768 || o->h > 768) {   // (halved: no larger on the page)
        auto s = std::make_shared<Image>();
        s->w = std::max(1, o->w / 2), s->h = std::max(1, o->h / 2), s->px.resize((size_t)s->w * s->h * 4);
        for (int y = 0; y < s->h; y++)
            for (int x = 0; x < s->w; x++)
                for (int c = 0; c < 4; c++) {
                    const auto g = [&](int dx, int dy) { return (int)o->px[((size_t)std::min(2 * y + dy, o->h - 1) * o->w + std::min(2 * x + dx, o->w - 1)) * 4 + c]; };
                    s->px[((size_t)y * s->w + x) * 4 + c] = (uint8_t)((g(0, 0) + g(1, 0) + g(0, 1) + g(1, 1) + 2) >> 2);
                }
        o = s;
    }
    return o;
}

// ---- a look: the shapes drawn, posed, with what they are painted with
struct Tint { std::string part; char_dye::Part band; int own = -1; };   // (own: its colour where none is picked; -1 its texture's)
struct Piece {
    std::vector<Vertex> v;   // (posed)
    std::vector<uint32_t> index;
    std::shared_ptr<Image> color, sclera, ring;
    float iris = 1;
    std::shared_ptr<Image> gaps, bumps;   // (hair: the dark between its strands, and their relief)
    std::vector<V3> along;                // (hair: the way the strands run, by the corner)
    std::shared_ptr<Image> metal, rough, dents, relief;   // (how much it is metal, how dull, the dark of its hollows, its relief; metal null: none of it is)
    bool glass = false;      // (seen through: the Hover Boots' toe and heel)
    bool cut = false;        // (its texture's alpha cuts it: hair, lashes, a feather)
    bool brow = false;       // (his brows and lashes: gray cards, the game's shader gives them their brown)
    std::vector<Tint> tints;
};
struct Figure { std::vector<Piece> pieces; float high = 1, wide = 1, room = 2.5f, face = 0; };   // (face: the height of the face, of high; 0 not known)

bool has(const std::string& s, const char* part) { return s.find(part) != std::string::npos; }
bool ends(const std::string& s, const char* with) { const size_t n = strlen(with); return s.size() >= n && !s.compare(s.size() - n, n, with); }
bool skipped(const std::string& mat) { return has(mat, "TransParent_Backside") || has(mat, "Eye_Outer") || has(mat, "EyeShadow") || has(mat, "Eyeshadow") || has(mat, "Eye_Shadow"); }

/// The adult's tunics on young Link, as the game fits them with Timeless Equipment (host/oot_timeless.c fit_parts, own_bones_find): each
/// of his bones the tunic has too, sized for its part of the body; the skirt's from his own; the others from their parent's
float fit_of(const std::string& bone) {
    static const struct { const char* start; float size; } parts[] = {
        {"Head", 1.06f}, {"Face", 1.06f}, {"Ear", 1.06f}, {"Eye", 1.06f}, {"Ph_Ear", 1.06f}, {"Ph_Cap", 0.90f}, {"Neck", 0.85f}, {"Ph_Collar", 0.85f},
        {"Ph_Eri", 0.85f}, {"Arm", 0.95f}, {"Clav", 0.95f}, {"Ph_Shl", 0.95f}, {"Wrist", 0.95f}, {"Elbow", 0.95f}, {"Shoulder", 0.95f}, {"Leg", 1.05f},
        {"Knee", 1.05f}, {"Ankle", 1.05f}, {"Waist", 0.86f}, {"Skl_Root", 0.86f}, {"Ph_Skirt", 0.86f}, {"Pod", 0.86f}, {"Ph_Porch", 0.86f}};
    for (const auto& p : parts)
        if (!bone.compare(0, strlen(p.start), p.start)) return p.size;
    return 0.82f;
}
M sized(M m, float k) {
    for (int r = 0; r < 3; r++)
        for (float& v : m.m[r]) v *= k;
    return m;
}
std::vector<M> fitted(const Model& tunic, const std::unordered_map<std::string, int>& his, const std::vector<M>& posed) {
    std::vector<M> at(tunic.bones.size());
    for (size_t i = 0; i < at.size(); i++) {
        const Bone& b = tunic.bones[i];
        auto it = his.find(b.name);
        if (it != his.end()) { at[i] = sized(posed[it->second], fit_of(b.name)); continue; }
        if (!b.name.compare(0, 14, "Ph_SkirtAdult_")) {
            const std::string mine = "Ph_Skirt_" + b.name.substr(14);
            if ((it = his.find(mine)) == his.end()) it = his.find(mine + "_1");
            if (it != his.end()) { at[i] = sized(posed[it->second], fit_of(b.name)); continue; }
        }
        if (b.parent >= 0 && b.parent < (int)i) at[i] = local(b.scale, b.turn, b.euler, b.move) * at[b.parent];
        else at[i] = tunic.bind[i];
    }
    return at;
}

/// The adult's boots on young Link: each made smaller whole, about its ankle, so that their layers stay on one another (his shin is
/// shorter than theirs: by his bones alone the leather and the metal over it come apart). What their bones' corners go by
std::vector<M> boots_fitted(const Model& shoes, const std::unordered_map<std::string, int>& his, const std::vector<M>& posed) {
    std::vector<M> skin(shoes.bones.size());
    const auto theirs = [&](const std::string& name) {
        for (size_t i = 0; i < shoes.bones.size(); i++) if (shoes.bones[i].name == name) return (int)i;
        throw Bad("the boots have no " + name);
    };
    const auto turned = [](M m) { m.m[3][0] = m.m[3][1] = m.m[3][2] = 0; return m; };
    const auto moved = [](V3 v) { M m; m.m[3][0] = v.x, m.m[3][1] = v.y, m.m[3][2] = v.z; return m; };
    for (const char* side : {"_L", "_R"}) {
        const int ankle = theirs(std::string("Ankle") + side);
        const auto mine = his.find(std::string("Ankle") + side);
        if (mine == his.end()) throw Bad("he has no ankle");
        const V3 from{-shoes.bind[ankle].m[3][0], -shoes.bind[ankle].m[3][1], -shoes.bind[ankle].m[3][2]};
        const V3 to{posed[mine->second].m[3][0], posed[mine->second].m[3][1], posed[mine->second].m[3][2]};
        M size;
        size.m[0][0] = size.m[2][2] = 0.78f, size.m[1][1] = 0.60f;   // (as wide as covers his own, as high as his shin has room for)
        for (size_t i = 0; i < skin.size(); i++) {
            const std::string& name = shoes.bones[i].name;
            if (!ends(name, side)) continue;
            const std::string by = std::string(has(name, "Ankle_L") || has(name, "Ankle_R") || has(name, "Toe") || has(name, "Wing") ? "Ankle" : "Leg_2") + side;
            const auto it = his.find(by);
            if (it == his.end()) continue;
            skin[i] = moved(from) * size * inverse(turned(shoes.bind[theirs(by)])) * turned(posed[it->second]) * moved(to);
        }
    }
    return skin;
}

// ((Triforce) the N64 menu's Link) the ways he stood on its Equipment page: what he holds chooses (stance_of), his limbs brought to it from the game's own standing clip.
// All as he stands before the eye: x to the picture's right, y up, z towards it (which looks down on him, kAbove); a hand from its shoulder in lengths of his arm, a foot from under his middle in lengths of his leg
struct Stance {
    float turned;            // (radians: he himself, to the picture's right)
    float twist, lean;       // (radians: his chest turned on from his hips the same way, and leant back to the eye above)
    float down;              // (his hips, in lengths of his leg; less than 0: as high as his legs let them be)
    V3 hand[2], elbow[2];    // (the left, the right: where the hand is, which way the elbow points; a hand with the shield goes where the shield is put)
    float foot[2][3];        // (x, z, and the way its toes point: radians, to the picture's right)
    V3 look;                 // (his face)
    float tilt;              // (radians: his head, a little to his left)
    V3 blade, flat;          // (the sword up its length, and the way its flat side faces; in both hands, hand[0] is from between his shoulders)
    V3 board, front, top;    // (the shield's middle, from his right shoulder; the way it faces; and its top's way)
    bool level = false;      // (his right arm left as the clip has it, his left hand straight on its forearm)
};
constexpr float kAbove = 0.42f;   // (radians: the eye looks down on him)
M only_moved(V3 by) { M o; o.m[3][0] = by.x, o.m[3][1] = by.y, o.m[3][2] = by.z; return o; }
M only_turned(M m) { m.m[3][0] = m.m[3][1] = m.m[3][2] = 0; return m; }
struct Skeleton {
    const Model& body;
    const std::unordered_map<std::string, int>& by_name;
    std::vector<M>& posed;
    int at(const char* name) const {
        const auto it = by_name.find(name);
        if (it == by_name.end()) throw Bad(std::string("he has no ") + name);
        return it->second;
    }
    V3 where(int b) const { return {posed[b].m[3][0], posed[b].m[3][1], posed[b].m[3][2]}; }
    /// a bone and all that hangs on it, turned about its own place
    void turned_by(int b, const M& r) {
        const V3 o = where(b);
        const M by = only_moved(o * -1.0f) * r * only_moved(o);
        std::vector<char> on(posed.size(), 0);
        for (size_t i = 0; i < posed.size(); i++) {
            const int up = body.bones[i].parent;
            if ((on[i] = (int)i == b || (up >= 0 && up < (int)i && on[up]))) posed[i] = posed[i] * by;
        }
    }
    static M around(V3 axis, float angle) {
        const V3 k = axis * std::sin(angle / 2);
        const float q[4] = {k.x, k.y, k.z, std::cos(angle / 2)};
        return local({1, 1, 1}, q, false, {});
    }
    static V3 cross(V3 a, V3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
    static M onto(V3 from, V3 to) {   // (the least turn that brings one way onto another)
        from = unit(from, {0, 1, 0}), to = unit(to, {0, 1, 0});
        const V3 c = cross(from, to);
        return around(unit(c, {1, 0, 0}), std::atan2(std::sqrt(dot(c, c)), dot(from, to)));
    }
    /// an arm or a leg: its end brought to a place, its middle joint to the side asked for
    void limb(int top, int mid, int end, V3 to, V3 side) {
        const V3 o = where(top);
        const V3 d1 = where(mid) + o * -1.0f, d2 = where(end) + where(mid) * -1.0f;
        const float a = std::sqrt(dot(d1, d1)), b = std::sqrt(dot(d2, d2));
        V3 way = to + o * -1.0f;
        const float reach = std::clamp(std::sqrt(dot(way, way)), std::fabs(a - b) + 1e-3f, (a + b) * 0.995f);
        way = unit(way, {0, -1, 0});
        const V3 out = unit(side + way * -dot(side, way), {0, 0, 1});
        const float along = (a * a - b * b + reach * reach) / (2 * reach), off = std::sqrt(std::max(a * a - along * along, 0.0f));
        turned_by(top, onto(d1, way * along + out * off));
        turned_by(mid, onto(where(end) + where(mid) * -1.0f, o + way * reach + where(mid) * -1.0f));
    }
    /// a hand straight on its forearm, the two turned about the forearm until what is at `hold` points the nearest it can to `up`
    void straight(int mid, int end, int hold, V3 up) {
        turned_by(end, inverse(only_turned(posed[end])) * only_turned(body.bind[end] * inverse(body.bind[mid]) * posed[mid]));
        const V3 axis = unit(where(end) + where(mid) * -1.0f, {0, 1, 0}), now = turn({0, 0, 1}, only_turned(posed[hold]));
        const V3 a = unit(now + axis * -dot(now, axis), now), b = unit(up + axis * -dot(up, axis), a);
        turned_by(mid, around(axis, std::atan2(dot(cross(a, b), axis), dot(a, b))));
    }
    /// a hand turned so that what is at `hold` has the axes given: part of its twist taken by the forearm
    void grip(int mid, int end, int hold, const M& want) {
        const M from = only_turned(posed[hold]);
        M by = inverse(from) * want;
        const V3 axis = unit(where(end) + where(mid) * -1.0f, {0, 1, 0});
        const V3 side = unit(cross(axis, std::fabs(axis.y) < 0.9f ? V3{0, 1, 0} : V3{1, 0, 0}), {1, 0, 0});
        const V3 now = turn(side, by), flat = unit(now + axis * -dot(now, axis), side);
        const float twist = std::atan2(dot(cross(side, flat), axis), dot(side, flat));
        turned_by(mid, around(axis, twist * 0.6f));
        by = inverse(only_turned(posed[hold])) * want;
        turned_by(end, by);
    }
};
M axes(V3 x, V3 y, V3 z) {
    M o;
    o.m[0][0] = x.x, o.m[0][1] = x.y, o.m[0][2] = x.z, o.m[1][0] = y.x, o.m[1][1] = y.y, o.m[1][2] = y.z, o.m[2][0] = z.x, o.m[2][1] = z.y, o.m[2][2] = z.z;
    return o;
}
const Stance& stance_of(bool child, int sword, int shield) {
    static const Stance kGrown = {0.05f, 0.25f, 0.76f, 0.012f, {{0.43f, -0.74f, 0.36f}, {-0.40f, -0.90f, 0.06f}}, {{-0.38f, -0.34f, -0.28f}, {-1, 0.1f, -0.5f}}, {{0.24f, -0.04f, 0.50f}, {-0.24f, -0.02f, -0.50f}}, {0.05f, 0.36f, 1}, 0.12f,
                                  {0.38f, 0.92f, -0.10f}, {-0.25f, 0.35f, 1}, {0.04f, 0.04f, 0.80f}, {-0.495f, 0.477f, 0.726f}, {0.105f, 0.872f, -0.50f}};
    static const Stance kGrownLong = {0.85f, 0.60f, 0.58f, 0.07f, {{0.62f, -0.22f, 0.40f}, {}}, {{0.3f, -1, -0.6f}, {-0.5f, -0.7f, 1}}, {{0.18f, -0.34f, 1.15f}, {-0.26f, 0.32f, -0.05f}}, {0.25f, 0.16f, 1}, 0.16f,
                                      {-0.06f, 1, 0.22f}, {-0.5f, 0.3f, 1}, {}, {}, {}};
    static const Stance kYoung = {0.08f, 0.22f, 0.74f, -1, {{0.50f, -0.66f, 0.36f}, {-0.36f, -0.84f, 0.02f}}, {{-0.38f, -0.34f, -0.28f}, {-1, 0.1f, -0.5f}}, {{0.20f, -0.05f, 0.40f}, {-0.22f, -0.02f, -0.35f}}, {0.05f, 0.34f, 1}, 0.12f,
                                  {0.38f, 0.92f, -0.10f}, {-0.25f, 0.35f, 1}, {-0.06f, -0.12f, 0.74f}, {-0.52f, 0.22f, 0.83f}, {0.27f, 1, 0}};
    static const Stance kYoungOpen = {0.50f, 0.20f, 0.66f, -1, {{0.664f, -0.474f, -0.076f}, {-0.40f, -0.66f, 0.56f}}, {{0.35f, -0.92f, -0.15f}, {-1, 0, -0.4f}}, {{0.17f, -0.30f, 1.0f}, {-0.20f, 0.20f, 0.15f}}, {0.15f, 0.34f, 1}, 0.20f,
                                      {0.38f, 0.92f, -0.10f}, {-0.25f, 0.35f, 1}, {}, {}, {}};
    static const Stance kYoungLevel = [] {   // (his right arm at his side, his left forearm level: what it holds runs down behind him, out of the picture)
        Stance s = kYoungOpen;
        s.blade = {0, -0.92f, -0.38f}, s.level = true;
        return s;
    }();
    static const Stance kYoungFist = [] { Stance s = kYoung; s.hand[1] = {-0.10f, -0.42f, 0.44f}, s.elbow[1] = {-0.14f, -0.03f, -0.09f}; return s; }();   // (no shield on his arm: his right fist before his hip)
    static const Stance kYoungLong = [] { Stance s = kYoungFist; s.blade = {-0.40f, -0.80f, -0.45f}; return s; }();
    if (!child) return sword == 3 ? kGrownLong : kGrown;
    if (shield > 1) return sword == 1 || sword == 2 ? kYoungOpen : kYoungLevel;   // (a big one on his back: he is turned)
    return sword == 3 ? kYoungLong : !sword ? (shield ? kYoung : kYoungLevel) : shield ? kYoung : kYoungFist;
}
void stand(const Model& body, const std::unordered_map<std::string, int>& by_name, std::vector<M>& posed, const Stance& s, bool sword, bool board, bool both, bool child, bool upended) {
    Skeleton k{body, by_name, posed};
    const int hips = k.at("Skl_Root");
    k.turned_by(0, Skeleton::around({0, 1, 0}, s.turned));
    const char* const side[2] = {"_L", "_R"};
    const auto joint = [&](const char* name, int i) { return k.at((std::string(name) + side[i]).c_str()); };
    const auto long_of = [&](int a, int b, int c) {
        const V3 d1 = k.where(b) + k.where(a) * -1.0f, d2 = k.where(c) + k.where(b) * -1.0f;
        return std::sqrt(dot(d1, d1)) + std::sqrt(dot(d2, d2));
    };
    const float leg = long_of(joint("Leg_1", 0), joint("Leg_2", 0), joint("Ankle", 0)), arm = long_of(joint("Arm_1", 0), joint("Arm_2", 0), joint("Wrist", 0));
    const float ground = std::min(k.where(joint("Ankle", 0)).y, k.where(joint("Ankle", 1)).y);
    {   // (lower, his feet stay)
        float by = -s.down * leg;
        if (s.down < 0) {
            by = 1e9f;
            for (int i = 0; i < 2; i++) {
                const V3 from = k.where(joint("Leg_1", i)), at = k.where(hips);
                const float x = at.x + s.foot[i][0] * leg - from.x, z = at.z + s.foot[i][1] * leg - from.z;
                by = std::min(by, ground + std::sqrt(std::max(leg * leg * 0.988f - x * x - z * z, 0.0f)) - from.y);
            }
        }
        const M drop = only_moved({0, by, 0});
        std::vector<char> on(posed.size(), 0);
        for (size_t i = 0; i < posed.size(); i++) {
            const int up = body.bones[i].parent;
            if ((on[i] = (int)i == hips || (up >= 0 && up < (int)i && on[up]))) posed[i] = posed[i] * drop;
        }
    }
    for (const char* spine : {"Spine_1", "Spine_2"}) k.turned_by(k.at(spine), Skeleton::around({0, 1, 0}, s.twist / 2) * Skeleton::around({1, 0, 0}, -s.lean / 2));
    const V3 mid = k.where(hips);
    const int wl = joint("Wrist", 0), wr = joint("Wrist", 1), hl = joint("Weapon", 0);
    const M left = posed[wl] * inverse(posed[hl]);   // (his hands on the long sword's handle)
    M right = posed[wr] * inverse(posed[hl]);
    right.m[3][2] += 0.115f;   // (his fists one on the other: the clip's are wide apart)
    for (int i = 0; i < 2; i++) {
        const int a = joint("Leg_1", i), b = joint("Leg_2", i), c = joint("Ankle", i);
        const V3 toes{std::sin(s.foot[i][2]), 0, std::cos(s.foot[i][2])};
        k.limb(a, b, c, {mid.x + s.foot[i][0] * leg, ground, mid.z + s.foot[i][1] * leg}, toes);
        k.turned_by(c, inverse(only_turned(posed[c])) * only_turned(body.bind[c]) * Skeleton::around({0, 1, 0}, s.foot[i][2]));
    }
    if (!both) {
        if (!child && !board) k.turned_by(joint("Clavicle", 1), Skeleton::around({0, 0, 1}, 0.12f));   // (that shoulder let down)
        for (int i = 0; i < (s.level ? 1 : 2); i++) {
            const int a = joint("Arm_1", i), b = joint("Arm_2", i), c = joint("Wrist", i), h = joint("Weapon", i);
            const V3 from = k.where(a);
            V3 to = from + s.hand[i] * arm;
            M want;
            const bool holds = i ? board : sword;
            if (holds && i) {   // (the shield: its face y, its top z; its middle beside the hand)
                const V3 y = unit(s.front, {0, 0, 1}), x = unit(Skeleton::cross(y, s.top), {1, 0, 0}), z = Skeleton::cross(x, y);
                want = axes(x, y, z);
                const V3 grip = from + s.board * arm + x * -0.143f, in_hand = place({0, 0, 0}, posed[h] * inverse(posed[c]));
                to = grip + turn(in_hand, inverse(only_turned(posed[h] * inverse(posed[c]))) * want) * -1.0f;
            } else if (holds) {   // (the sword: up its length z, its flat side y)
                const V3 z = unit(s.blade * (upended ? -1.0f : 1.0f), {0, 1, 0}), x = unit(Skeleton::cross(s.flat, z), {1, 0, 0});
                want = axes(x, Skeleton::cross(z, x), z);
            }
            k.limb(a, b, c, to, s.elbow[i]);
            if (!i && (s.level || (holds && child))) k.straight(b, c, h, s.blade * (s.level || upended ? -1.0f : 1.0f));
            else if (holds) k.grip(b, c, h, want);
        }
    }
    if (both) {
        const V3 z = unit(s.blade, {0, 1, 0}), x = unit(Skeleton::cross(s.flat, z), {1, 0, 0});
        M want = axes(x, Skeleton::cross(z, x), z);
        const V3 at = (k.where(joint("Arm_1", 0)) + k.where(joint("Arm_1", 1))) * 0.5f + s.hand[0] * arm;
        want.m[3][0] = at.x, want.m[3][1] = at.y, want.m[3][2] = at.z;
        for (int i = 0; i < 2; i++) {
            const int b = joint("Arm_2", i), c = joint("Wrist", i);
            const M to = (i ? right : left) * want;
            k.limb(joint("Arm_1", i), b, c, {to.m[3][0], to.m[3][1], to.m[3][2]}, s.elbow[i]);
            k.grip(b, c, c, only_turned(to));
        }
    }
    for (size_t b = 0; b < posed.size(); b++) {   // (the tunic's hem off his thighs)
        const std::string& name = body.bones[b].name;
        if (name.rfind("Ph_Skirt", 0)) continue;
        for (size_t n = b + 1; n < posed.size(); n++) {
            if (body.bones[n].parent != (int)b || body.bones[n].name.rfind("Ph_Skirt", 0)) continue;
            V3 tip = k.where((int)n);
            const V3 from = k.where((int)b), was = tip;
            V3 out = from + k.where(hips) * -1.0f;
            out.y = 0, out = unit(out, {0, 0, 1});
            for (int i = 0; i < 2; i++) {
                const V3 a = k.where(joint("Leg_1", i)), d = k.where(joint("Leg_2", i)) + a * -1.0f;
                const float room = leg * 0.155f;
                for (int step = 0; step < 24; step++) {
                    const float t = std::clamp(dot(tip + a * -1.0f, d) / dot(d, d), 0.0f, 1.0f);
                    const V3 gap = tip + (a + d * t) * -1.0f;
                    if (dot(gap, gap) >= room * room) break;
                    tip = tip + out * (room * 0.08f);
                }
            }
            if (dot(tip + was * -1.0f, tip + was * -1.0f) > 1e-8f) k.turned_by((int)b, Skeleton::onto(was + from * -1.0f, tip + from * -1.0f));
            break;
        }
    }
    const int head = k.at("Head");
    const V3 z = unit(s.look, {0, 0, 1}), level = unit(Skeleton::cross({0, 1, 0}, z), {1, 0, 0}), over = Skeleton::cross(z, level);
    const V3 x = level * std::cos(s.tilt) + over * -std::sin(s.tilt);   // (he faces z at rest: his look and its tilt are his own, however he leans)
    k.turned_by(head, inverse(only_turned(posed[head])) * only_turned(body.bind[head]) * axes(x, Skeleton::cross(z, x), z));
    k.turned_by(0, Skeleton::around({1, 0, 0}, kAbove));
}

Figure figure_of(const Ask& ask) {
    const int look = ask.look, boots = ask.boots, hands = ask.hands, sword = ask.sword, shield = sword == 3 && !ask.n64 ? 0 : ask.shield;   // (Biggoron's takes both hands)
    const bool child = look == kChild || look == kChildGoron || look == kChildZora, goron = look == kGoron || look == kChildGoron, zora = look == kZora || look == kChildZora;
    const bool on_back = ask.n64 && shield && (sword == 3 || (child && shield > 1)), in_hand = shield && !on_back;   // (a grown man's shield is too big for young Link's arm)
    const bool upended = ask.n64 && child && sword == 3;   // (as the N64's young Link had it: upside down in one hand)
    File bf, af, wf;
    const Says young = says_of("Player_Child");
    const int hero = ask.hero > 0 && ask.hero < HEROES ? ask.hero : young.model == LINKLE_MODEL ? HERO_LINKLE : HERO_LINK;
    const bool hers = hero == HERO_LINKLE;   // (Playable Linkle: her own parts)
    const bool own_hair = hero != HERO_LINK;   // (his hair coloured by a ramp of the game's; theirs by its own colours)
    const LinkPiece* const pieces = link_heroes[hero].pieces;
    const int npieces = link_heroes[hero].npieces;
    const Says self = child ? young : says_of("Player_Adult");
    if (!read_one(self.model, child ? "Model/Player_Child.Player_Child.bfres.zs" : "Model/Player_Adult.Player_Adult.bfres.zs", bf)) throw Bad("his model was not found");
    const Model body = model_of(bf);
    Model armour;
    bool worn = goron || zora;
    if (worn) {
        if (!read_one(says_of(goron ? "Armor_Adult_Goron" : "Armor_Adult_Zora").model, goron ? "Model/Armor_Adult_Goron.Armor_Adult_Goron.bfres.zs" : "Model/Armor_Adult_Zora.Armor_Adult_Zora.bfres.zs", af))
            throw Bad("the tunic's model was not found");
        armour = model_of(af);
        if (child && std::any_of(armour.mats.begin(), armour.mats.end(), [](const Material& m) { return has(m.name, "Eye_Inner"); })) worn = false;   // (a grown woman whole, not a tunic: the child keeps her own clothes, in the tunic's colour)
    }
    Model shoes;
    File sf;
    if (boots) {
        if (!read(boots == 1 ? "Model/Armor_Adult_HeavyBoot.Armor_Adult_HeavyBoot.bfres.zs" : "Model/Armor_Adult_HoverBoot.Armor_Adult_HoverBoot.bfres.zs", sf)) throw Bad("the boots' model was not found");
        shoes = model_of(sf);
    }
    std::unordered_map<std::string, Pose> wait;
    if (read_one(self.clips, child ? "Model/Player_Child_04_Animation.anim.bfres.zs" : "Model/Player_Adult_04_Animation.anim.bfres.zs", wf)) {
        wait = wait_of(wf, sword == 3 ? "Wait_LSword" : sword && in_hand ? "Wait_Sword_Shield" : sword ? "Wait_Sword" : in_hand ? "Wait_Shield" : "Wait");
        const bool level = ask.n64 && stance_of(child, sword, shield).level;
        if (level || (wait.empty() && sword)) wait = wait_of(wf, "Wait_Sword");   // (young Link has no way of his own to hold the long one)
        if (wait.empty()) wait = wait_of(wf, "Wait");
        const auto lend = [&](const char* clip, std::initializer_list<const char*> parts) {   // (of his right side)
            for (const auto& [bone, pose] : wait_of(wf, clip))
                if (ends(bone, "_R") && std::any_of(parts.begin(), parts.end(), [&](const char* part) { return has(bone, part); })) wait[bone] = pose;
        };
        if (level) lend("Wait", {"Finger", "Arm_", "Clavicle", "Wrist", "Elbow"});   // (that arm as he stands with nothing)
        else if (ask.n64 && child && sword && !in_hand) lend("Wait_Shield", {"Finger"});   // (a fist)
    }
    std::vector<M> posed(body.bones.size());
    std::unordered_map<std::string, int> by_name;
    for (size_t i = 0; i < body.bones.size(); i++) {
        const Bone& b = body.bones[i];
        by_name.emplace(b.name, (int)i);
        const auto it = wait.find(b.name);
        M l = local(b.scale, b.turn, b.euler, b.move);
        if (it != wait.end()) {
            const Pose& p = it->second;
            l = local(p.has[0] ? V3{p.scale[0], p.scale[1], p.scale[2]} : b.scale, p.has[1] ? p.turn : b.turn, p.has[1] ? p.euler : b.euler,
                      p.has[2] && (!self.fitted || !b.name.compare(0, 7, "Weapon_")) ? V3{p.move[0], p.move[1], p.move[2]} : b.move);
        }
        posed[i] = b.parent >= 0 && b.parent < (int)i ? l * posed[b.parent] : l;
    }
    if (ask.n64) stand(body, by_name, posed, stance_of(child, sword, shield), sword, in_hand, sword == 3 && !child, child, upended);
    Figure out;
    static std::map<std::string, std::weak_ptr<Image>> images;   // (shared by the looks: each texture is read once)
    const auto image = [&](const std::string& name) {
        const auto it = images.find(name);
        std::shared_ptr<Image> got = it != images.end() ? it->second.lock() : nullptr;
        if (got) return got;
        try { got = image_of(name); } catch (const Bad&) {}
        images[name] = got;
        return got;
    };
    Model gloves, bangle;
    if (hands) {
        static const char* const files[3] = {"Model/Armor_Adult_Gauntlet_Silver.Armor_Adult_Gauntlet_Silver.bfres.zs", "Model/Armor_Adult_Gauntlet_Gold.Armor_Adult_Gauntlet_Gold.bfres.zs", "Model/Item_Gauntlet_Goron.Item_Gauntlet_Goron.bfres.zs"};
        File gf;
        if (!read(files[hands - 1], gf)) throw Bad("the gauntlets' model was not found");
        (hands == 3 ? bangle : gloves) = model_of(gf);
    }
    Model blade, guard, sheath;   // (the sword, the shield and the sword's sheath)
    struct Place { V3 deg, at; };
    static const Place sheath_at[3] = {{{5, -123, 0}, {0.11f, -0.01f, 0.075f}}, {{8, -120, 1.2f}, {0.25f, 0.012f, 0.135f}}, {{-4, 126, 179}, {0.15f, -0.04f, 0.16f}}};   // (on his back as the game has them: its WeaponParam and ShieldParam)
    const auto add = [&](const Model& m, bool is_armour) {
        std::vector<M> skin(m.bones.size());
        const std::vector<M> fit = is_armour && child && &m != &shoes && &m != &blade && &m != &guard && &m != &sheath && &m != &gloves && &m != &bangle ? fitted(m, by_name, posed) : std::vector<M>();
        std::vector<M> at(m.bones.size());   // (the adult's: one he has none of goes by its parent's)
        for (size_t i = 0; i < skin.size(); i++) {
            const auto it = by_name.find(m.bones[i].name);
            const Bone& bone = m.bones[i];
            at[i] = it != by_name.end() ? posed[it->second] : bone.parent >= 0 && bone.parent < (int)i ? local(bone.scale, bone.turn, bone.euler, bone.move) * at[bone.parent] : m.bind[i];
            if (!fit.empty()) skin[i] = inverse(m.bind[i]) * fit[i];
            else if (!is_armour) skin[i] = inverse(m.bind[i]) * posed[i];
            else skin[i] = inverse(m.bind[i]) * at[i];   // (from its own rest: the boots stand straighter than he does)
        }
        if (child && &m == &shoes) skin = boots_fitted(m, by_name, posed);
        if (&m == &bangle) {   // (round the arm: its ring's hole is its y, the bone's x; its gem on the arm's outer side)
            const auto arm = by_name.find("Ph_Bangle");
            if (arm == by_name.end()) throw Bad("he has no place for the bracelet");
            M on = posed[arm->second];
            const M was = on;
            for (int c = 0; c < 3; c++) on.m[0][c] = was.m[1][c], on.m[1][c] = was.m[0][c], on.m[2][c] = -was.m[2][c];
            for (M& s : skin) s = on;
        }
        if (&m == &sheath) {
            const auto pod = by_name.find("Pod_A");
            if (pod == by_name.end()) throw Bad("he has no place on his back for it");
            const Place& on = sheath_at[sword - 1];
            const float rad = 3.14159265f / 180, r[4] = {on.deg.x * rad, on.deg.y * rad, on.deg.z * rad, 1};
            for (M& s : skin) s = local({1, 1, 1}, r, true, on.at) * posed[pod->second];
        } else if (&m == &guard && on_back) {   // (flat on the middle of his back, upright as he stands: its face y, its top z)
            Skeleton k{body, by_name, posed};
            const V3 from = k.where(k.at("Spine_2")), neck = k.where(k.at("Neck")), l = k.where(k.at("Arm_1_L")), r = k.where(k.at("Arm_1_R"));
            const V3 up = unit(neck + from * -1.0f, {0, 1, 0}), side = unit(l + r * -1.0f, {1, 0, 0}), back = unit(Skeleton::cross(up, side), {0, 0, -1}), across = Skeleton::cross(back, up);
            static const V3 middle[3] = {{0.084f, 0, -0.017f}, {0.142f, 0, -0.03f}, {0.142f, 0, -0.03f}};   // (its own middle)
            M on = axes(across, back, up);
            const V3 at = from + (neck + from * -1.0f) * (!child ? 0.45f : shield == 1 ? 0.35f : -0.22f) + back * (child ? 0.100f : 0.125f) + turn(middle[shield - 1], on) * -1.0f;
            on.m[3][0] = at.x, on.m[3][1] = at.y, on.m[3][2] = at.z;
            for (M& s : skin) s = on;
        } else if (&m == &blade || &m == &guard) {
            const auto hand = by_name.find(&m == &blade ? "Weapon_L" : "Weapon_R");
            if (hand == by_name.end()) throw Bad("he has no hand for it");
            M over_end;   // (turned end for end in his hand)
            if (upended && &m == &blade) over_end = axes({1, 0, 0}, {0, -1, 0}, {0, 0, -1}), over_end.m[3][2] = -0.22f;
            for (M& s : skin) s = over_end * posed[hand->second];
        }
        for (const Shape& s : m.shapes) {
            const Material& mat = m.mats[s.material];
            if (skipped(mat.name)) continue;
            if (worn && !is_armour) {   // (what the tunic brings its own of)
                static const char* const hidden[] = {"Mt_Angin", "Mt_Angin_Acs", "Mt_Angin_Acs_AlphaMask", "Mt_Vest", "Mt_Inner", "Mt_Leater_Upper", "Mt_Leather_Upper_Metal"};
                static const char* const childs[] = {"Mt_Cloth", "Mt_Cloth_Parts", "Mt_Cloth_Parts_AlphaMask", "Mt_Feather", "Mt_ShoulderBelt", "Mt_Vest", "Mt_Metal"};
                const bool hair_on_it = std::any_of(mat.tex.begin(), mat.tex.end(), [](const std::string& t) { return has(t, "Hair"); });   // (a mod's hair on one of his: Malon's on his feather)
                bool gone = zora && mat.name == "Mt_Feather" && !hair_on_it;
                if (child) for (const char* h : childs) gone |= mat.name == h && !hair_on_it;
                else for (const char* h : hidden) gone |= mat.name == h;
                if (gone) continue;
            }
            if ((hands == 1 || hands == 2) && !is_armour && (mat.name == "Mt_Glove" || mat.name == "Mt_Glove_Metal")) continue;
            if (boots && !is_armour && (mat.name.rfind("Mt_Boots", 0) == 0 || mat.name.rfind("Mt_Fur_Boots", 0) == 0)) continue;
            Piece p;
            const bool hair = has(mat.name, "Hair") && !own_hair, eye = has(mat.name, "Eye_Inner");
            std::string color;
            for (const std::string& t : mat.tex) {
                if (eye && has(t, "Sclera") && ends(t, "_Alb")) p.sclera = image(t);
                else if (eye && has(t, "Mask") && ends(t, "_Gn3")) p.ring = image(t);
                else if (color.empty() && (ends(t, "_Alb") || (t.size() > 7 && !t.compare(t.size() - 7, 6, "_Alb.0"))) && image(t)) color = t;
            }
            if (color.empty() && hair) color = "Mt_Hairs_Player_Adult_Alb";   // (young Link's cards are laid out on the adult's sheet)
            if (color.empty() && mat.name == "Mt_Boots_TransParent") color = "Mt_Boots_TransParent_Armor_Adult_HoverBoot_Alb";   // (it names none: its inner side's)
            if (color.empty() && mat.name == "Mt_Item_Gauntlet_Goron_Glass") color = "Mt_Item_Gauntlet_Goron_Emc";
            static const std::shared_ptr<Image> hilt = std::make_shared<Image>(Image{1, 1, {36, 40, 120, 255}});   // (the Master Sword's is painted by its material, not a texture)
            p.color = color.empty() && mat.name == "Mt_Weapon_Sword_Master" ? hilt : color.empty() ? nullptr : image(color);
            if (!p.color) continue;
            p.iris = mat.iris;
            p.glass = mat.name == "Mt_Boots_TransParent";
            for (const std::string& t : mat.tex)   // (what he wears: what he holds reads well enough in its own colours)
                if (ends(t, "_Mtl") && &m != &blade && &m != &guard && &m != &sheath) p.metal = image(t);
            for (const std::string& t : mat.tex) {
                if (p.metal && ends(t, "_Rgh")) p.rough = image(t);
                if (p.metal && ends(t, "_AO")) p.dents = image(t);
                if (p.metal && ends(t, "_Nrm")) p.relief = image(t);
            }
            p.cut = has(mat.name, "Hair") || has(mat.name, "Eyelash") || has(mat.name, "Eyebrow") || has(mat.name, "Feather") || has(mat.name, "SoftEdge") || has(mat.name, "AlphaMask");
            p.brow = has(mat.name, "Eyelash") || has(mat.name, "Eyebrow");
            for (int i = 0; i < npieces; i++) {
                const LinkPiece& lp = pieces[i];
                const bool mine = hair ? !strcmp(lp.part, "hair") && p.tints.empty() : color == lp.tex && !strcmp(lp.age, child && !is_armour ? "child" : "adult");
                if (!mine) continue;
                Tint t{lp.part, {}};
                if (hers && child && !is_armour && (goron || zora) && t.part == "kokiri") t.part = goron ? "goron" : "zora", t.own = goron ? LINKLE_CHILD_GORON : LINKLE_CHILD_ZORA;
                const bool band = lp.hue_hi > 0 && !hair;
                t.band.hue_lo = band ? lp.hue_lo : 0, t.band.hue_hi = band ? lp.hue_hi : 360, t.band.min_sat = band ? lp.sat : 0, t.band.min_val = lp.val, t.band.max_val = 1.01f;
                t.band.nrects = lp.areas, memcpy(t.band.rects, lp.area, sizeof lp.area);
                std::vector<float> ys;
                for (int y = 0; y < p.color->h; y += 2)
                    for (int x = 0; x < p.color->w; x += 2) {
                        const uint8_t* px = p.color->px.data() + ((size_t)y * p.color->w + x) * 4;
                        if (char_dye::weight(t.band, px, x, y, p.color->w, p.color->h) > 0.5f) ys.push_back(char_dye::lum(px));
                    }
                if (!ys.empty()) std::nth_element(ys.begin(), ys.begin() + ys.size() / 2, ys.end());
                t.band.ym = ys.empty() ? 0.1f : std::max(ys[ys.size() / 2], 1e-4f);
                p.tints.push_back(std::move(t));
            }
            if (hair) p.gaps = image("Mt_Hairs_Player_Adult_AO"), p.bumps = image("Mt_Hairs_Player_Adult_Nrm");   // (young Link's has none of its own)
            p.index = s.index, p.v = s.v;
            if (boots && child && !is_armour && mat.name == "Mt_Leather") {   // (his own boots are of his belts' leather: the low part of it)
                size_t kept = 0;
                for (size_t i = 0; i + 2 < s.index.size(); i += 3) {
                    if (s.v[s.index[i]].p.y < 0.3f) continue;
                    for (size_t k = 0; k < 3; k++) p.index[kept++] = s.index[i + k];
                }
                p.index.resize(kept);
            }
            for (Vertex& v : p.v) {
                V3 at, n;
                float total = 0;
                for (int k = 0; k < v.count; k++) {
                    if (v.weight[k] <= 0) continue;
                    const M& b = skin[std::clamp(v.bone[k], 0, (int)skin.size() - 1)];
                    at = at + place(v.p, b) * v.weight[k], n = n + turn(v.n, b) * v.weight[k], total += v.weight[k];
                }
                if (total > 0) v.p = at * (1 / total), v.n = n;
                v.n = unit(v.n, {0, 1, 0});
            }
            if (hair) {   // (a strand runs down its card's picture)
                p.along.assign(p.v.size(), V3{0, 0, 0});
                for (size_t i = 0; i + 2 < p.index.size(); i += 3) {
                    const Vertex &a = p.v[p.index[i]], &b = p.v[p.index[i + 1]], &d = p.v[p.index[i + 2]];
                    const float u1 = b.u - a.u, v1 = b.v - a.v, u2 = d.u - a.u, v2 = d.v - a.v, det = u1 * v2 - u2 * v1;
                    if (std::fabs(det) < 1e-12f) continue;
                    const V3 way = unit((d.p + a.p * -1.0f) * (u1 / det) + (b.p + a.p * -1.0f) * (-u2 / det), {0, 0, 0});
                    for (int k = 0; k < 3; k++) p.along[p.index[i + k]] = p.along[p.index[i + k]] + way;
                }
                for (V3& way : p.along) way = unit(way, {0, 1, 0});
            }
            out.pieces.push_back(std::move(p));
        }
    };
    add(body, false);
    if (worn) add(armour, true);
    if (boots) add(shoes, true);
    if (hands && (hands != 3 || by_name.count("Ph_Bangle"))) add(hands == 3 ? bangle : gloves, true);   // ((Triforce) one with no place for the bracelet (Ruto) is drawn without it
    const size_t own = out.pieces.size();   // (he himself, for his size: what he holds does not count)
    const auto hold = [&](Model& into, const char* name) {
        File hf;
        if (!read(std::string("Model/") + name + "." + name + ".bfres.zs", hf)) throw Bad(std::string(name) + " was not found");
        into = model_of(hf);
        add(into, true);
    };
    static const char* const swords[3] = {"Weapon_Sword_Kokiri", "Weapon_Sword_Master", "Weapon_Sword_Biggoron"};
    static const char* const shields[3] = {"Weapon_Shield_Deku", "Weapon_Shield_Hylian", "Weapon_Shield_Mirror"};
    if (sword) hold(blade, swords[sword - 1]);
    if (shield) hold(guard, shields[shield - 1]);
    static const char* const sheaths[3] = {"Weapon_Sheath_Kokiri", "Weapon_Sheath_Master", "Weapon_Sheath_Biggoron"};
    if (sword && ask.n64 && sword != 3) hold(sheath, sheaths[sword - 1]);
    V3 lo{1e9f, 1e9f, 1e9f}, hi{-1e9f, -1e9f, -1e9f};
    for (size_t i = 0; i < own; i++)
        for (const Vertex& v : out.pieces[i].v) lo = {std::min(lo.x, v.p.x), std::min(lo.y, v.p.y), std::min(lo.z, v.p.z)}, hi = {std::max(hi.x, v.p.x), std::max(hi.y, v.p.y), std::max(hi.z, v.p.z)};
    if (out.pieces.empty() || hi.y <= lo.y) throw Bad("nothing of him to draw");
    const V3 shift{-(lo.x + hi.x) / 2, -lo.y, -(lo.z + hi.z) / 2};
    for (Piece& p : out.pieces)
        for (Vertex& v : p.v) v.p = v.p + shift;
    out.high = hi.y - lo.y;
    if (const auto f = by_name.find("Face_Root"); f != by_name.end())   // ((Triforce) the face, where the page's nearest view is: another's head is not Link's)
        out.face = std::clamp((posed[f->second].m[3][1] - lo.y) / out.high, 0.3f, 1.0f);
    out.room = child ? 1.62f : 2.28f;   // (the N64 menu's: room over him for the longest sword, young Link nearly as tall there as the grown one)
    for (size_t i = 0; i < own; i++)
        for (const Vertex& v : out.pieces[i].v) out.wide = std::max(out.wide == 1 ? 0.0f : out.wide, 2 * std::hypot(v.p.x, v.p.z));
    return out;
}

// ---- the drawing
struct Dye { const char_dye::Part* band; float lin[3], carry; bool stays; };   // (stays: not dyed, within a texture whose rest is)
void draw(const Figure& fig, const Ask& a, std::vector<uint8_t>& out) {
    const int fine = a.plain ? 1 : 2, w = a.w * fine, h = a.h * fine;
    std::vector<float> depth((size_t)w * h, -1e9f);
    std::vector<uint8_t> px((size_t)w * h * 4, 0);
    const bool clear = std::any_of(fig.pieces.begin(), fig.pieces.end(), [](const Piece& p) { return p.glass; });
    std::vector<float> clear_depth(clear ? depth.size() : 0, -1e9f);   // (what is seen through: the nearest of it, laid over the rest at the end)
    std::vector<uint8_t> clear_px(clear ? px.size() : 0, 0);
    bool glassy = false;
    constexpr float kTall = 1.70f;   // (the adult's height, his cap and the Iron Boots with it: young Link is as much smaller as he is)
    const float far_k = a.n64 ? h * 0.95f / fig.room : std::min(h * 0.95f / std::max(kTall, fig.high), w * 0.97f / fig.wide), zoom = std::clamp(a.zoom, 1.0f, 6.0f), k = far_k * zoom;
    const float focus = a.hero > HERO_LINKLE && fig.face > 0 ? fig.face : a.focus;   // (Ruto's, Zelda's, Malon's and Revali's own face)
    const float there = h * 0.975f - far_k * focus * fig.high, to_middle = std::min(1.0f, (zoom - 1) / 0.8f);   // (nearer, what is looked at goes to the middle)
    const float cx = w * 0.5f, floor = there + (h * 0.5f - there) * to_middle + k * focus * fig.high, co = std::cos(a.yaw), si = std::sin(a.yaw);
    const V3 light = unit({-0.35f, 0.55f, 0.76f}, {0, 0, 1});
    const V3 half = unit(light + V3{0, 0, 1}, {0, 0, 1});   // (between the light and the eye: where a shine is)
    struct Ready { const Piece* p; std::vector<V3> at, n, along; std::vector<Dye> dyes; };
    std::vector<Ready> ready(fig.pieces.size());
    for (size_t f = 0; f < ready.size(); f++) {
        const Piece& p = *(ready[f].p = &fig.pieces[f]);
        auto& [unused, at, n, along, dyes] = ready[f];
        const auto given = [&](const Tint& t) { return std::any_of(a.colors.begin(), a.colors.end(), [&](const auto& c) { return c.first == t.part; }); };
        const bool rest = std::any_of(p.tints.begin(), p.tints.end(), [&](const Tint& t) { return t.band.hue_lo == 0 && t.band.hue_hi >= 360 && !t.band.nrects && given(t); });
        for (const Tint& t : p.tints) {
            if (rest && !given(t)) dyes.push_back({&t.band, {}, 0, true});
            std::vector<std::pair<std::string, unsigned>> picked(a.colors.begin(), a.colors.end());
            if (t.own >= 0 && !given(t)) picked.push_back({t.part, (unsigned)t.own});
            for (const auto& [part, rgb] : picked) {
                if (part != t.part) continue;
                Dye d{&t.band, {char_dye::to_lin(rgb >> 16 & 255), char_dye::to_lin(rgb >> 8 & 255), char_dye::to_lin(rgb & 255)}, 0, false};
                const float ty = std::max(0.2126f * d.lin[0] + 0.7152f * d.lin[1] + 0.0722f * d.lin[2], 1e-4f);
                d.carry = t.band.ym * std::pow(ty / t.band.ym, 0.62f) / ty / t.band.ym;
                dyes.push_back(d);
            }
        }
        at.resize(p.v.size()), n.resize(p.v.size());
        for (size_t i = 0; i < p.v.size(); i++) {
            const V3 q = p.v[i].p, m = p.v[i].n;
            at[i] = {cx + k * (q.x * co + q.z * si), floor - k * q.y, q.z * co - q.x * si};
            n[i] = {m.x * co + m.z * si, m.y, m.z * co - m.x * si};
        }
        for (const V3& m : p.along) along.push_back({m.x * co + m.z * si, m.y, m.z * co - m.x * si});
    }
    const auto band = [&](int from, int to) {   // (rows from..to: each thread its own, every shape)
        for (const auto& [piece, at, n, along, dyes] : ready) {
            const Piece& p = *piece;
            if (p.glass != glassy) continue;
        for (size_t t = 0; t + 2 < p.index.size(); t += 3) {
            const uint32_t ia = p.index[t], ib = p.index[t + 1], ic = p.index[t + 2];
            const V3 A = at[ia], B = at[ib], C = at[ic];
            const float area = (B.x - A.x) * (C.y - A.y) - (B.y - A.y) * (C.x - A.x);
            if (std::fabs(area) < 1e-6f) continue;
            const int x0 = std::max(0, (int)std::floor(std::min({A.x, B.x, C.x}))), x1 = std::min(w - 1, (int)std::ceil(std::max({A.x, B.x, C.x})));
            const int y0 = std::max(from, (int)std::floor(std::min({A.y, B.y, C.y}))), y1 = std::min(to - 1, (int)std::ceil(std::max({A.y, B.y, C.y})));
            const float inv = 1 / area;
            V3 along_u, along_v;   // (the ways its picture runs over it, y up: for its relief)
            if (p.relief) {
                const float du1 = p.v[ib].u - p.v[ia].u, dv1 = p.v[ib].v - p.v[ia].v, du2 = p.v[ic].u - p.v[ia].u, dv2 = p.v[ic].v - p.v[ia].v, det = du1 * dv2 - du2 * dv1;
                if (std::fabs(det) > 1e-12f) {
                    const V3 e1{(B.x - A.x) / k, (A.y - B.y) / k, B.z - A.z}, e2{(C.x - A.x) / k, (A.y - C.y) / k, C.z - A.z};
                    along_u = unit((e1 * dv2 + e2 * -dv1) * (1 / det), {}), along_v = unit((e2 * du1 + e1 * -du2) * (1 / det), {});
                }
            }
            for (int y = y0; y <= y1; y++)
                for (int x = x0; x <= x1; x++) {
                    const float fx = x + 0.5f, fy = y + 0.5f;
                    const float wb = ((fx - A.x) * (C.y - A.y) - (fy - A.y) * (C.x - A.x)) * inv, wc = ((B.x - A.x) * (fy - A.y) - (B.y - A.y) * (fx - A.x)) * inv, wa = 1 - wb - wc;
                    if (wa < 0 || wb < 0 || wc < 0) continue;
                    const size_t i = (size_t)y * w + x;
                    const float z = wa * A.z + wb * B.z + wc * C.z;
                    if (z <= depth[i] || (glassy && z <= clear_depth[i])) continue;
                    const float u = wa * p.v[ia].u + wb * p.v[ib].u + wc * p.v[ic].u, v = wa * p.v[ia].v + wb * p.v[ib].v + wc * p.v[ic].v;
                    const Image* img = p.color.get();
                    float tu = u, tv = v;
                    bool dyed = true;
                    float pupil = 1, glint = 0;
                    if (p.sclera && p.ring) {   // (an eye: the iris inside its ring, at the material's size, the white around it)
                        tu = (u - 0.5f) * p.iris + 0.5f, tv = (v - 0.5f) * p.iris + 0.5f;
                        if (tu < 0 || tu >= 1 || tv < 0 || tv >= 1 || p.ring->at(tu, tv)[0] < 128) img = p.sclera.get(), tu = u, tv = v, dyed = false;
                        else {   // (the pupil, and the iris' darker rim: the game's eye shader makes them)
                            const float r = std::hypot(tu - 0.5f, tv - 0.5f);
                            pupil = 0.04f + 0.96f * std::clamp((r - 0.135f) / 0.035f, 0.0f, 1.0f);
                            pupil *= 1 - 0.55f * std::clamp((r - 0.36f) / 0.12f, 0.0f, 1.0f);
                            glint = std::clamp((0.085f - std::hypot(tu - 0.40f, tv - 0.34f)) / 0.03f, 0.0f, 1.0f) + 0.5f * std::clamp((0.045f - std::hypot(tu - 0.62f, tv - 0.64f)) / 0.02f, 0.0f, 1.0f);
                        }
                    }
                    const uint8_t* s = img->at(tu, tv);
                    if (p.cut && s[3] < 110) continue;
                    float c[3] = {char_dye::to_lin(s[0]), char_dye::to_lin(s[1]), char_dye::to_lin(s[2])};
                    if (p.glass) {   // (its own texture is pale: the material's gold, unless it is dyed)
                        static constexpr float gold[3] = {1.42f, 1.22f, 0.64f}, plain[3] = {1.5f, 1.5f, 1.5f};
                        for (int q = 0; q < 3; q++) c[q] *= (dyes.empty() ? gold : plain)[q];
                    }
                    for (size_t d = 0; dyed && d < dyes.size(); d++) {
                        const float wt = char_dye::weight(*dyes[d].band, s, (uint32_t)((tu - std::floor(tu)) * 4096), (uint32_t)((tv - std::floor(tv)) * 4096), 4096, 4096);
                        if (wt <= (dyes[d].stays ? 0.5f : 0.0f)) continue;
                        if (dyes[d].stays) break;
                        const float g = dyes[d].carry * char_dye::lum(s);
                        for (int q = 0; q < 3; q++) c[q] += (dyes[d].lin[q] * g - c[q]) * wt;
                        break;
                    }
                    if (p.brow) c[0] *= 0.16f, c[1] *= 0.085f, c[2] *= 0.035f;
                    V3 nn = unit(n[ia] * wa + n[ib] * wb + n[ic] * wc, {0, 0, 1});
                    if (nn.z < 0) nn = nn * -1.0f;   // (a cloth's inner side)
                    float shine = 0;
                    if (p.sclera) {   // (an eye is wet)
                        for (float& q : c) q *= pupil;
                        shine = 0.8f * glint;
                    }
                    float gap = 1;
                    if (!along.empty()) {   // (hair: dark in its gaps, lit by each strand's side, its shine a band across the strands)
                        const V3 way = unit(along[ia] * wa + along[ib] * wb + along[ic] * wc, {0, 1, 0});
                        const float deep = p.gaps ? p.gaps->at(tu, tv)[0] / 255.0f : 1, side = p.bumps ? p.bumps->at(tu, tv)[0] / 127.5f - 1 : 0;
                        nn = unit(nn + V3{way.y * nn.z - way.z * nn.y, way.z * nn.x - way.x * nn.z, way.x * nn.y - way.y * nn.x} * (side * 2.2f), nn);
                        gap = 0.36f + 0.98f * std::pow(deep, 0.8f);
                        const V3 lean = unit(way + nn * (0.12f + 0.25f * (deep - 0.5f)), way);
                        const float across = dot(lean, half), facing = std::clamp(dot(nn, light) * 1.4f + 0.25f, 0.0f, 1.0f);
                        shine = facing * deep * (0.40f * std::pow(std::max(0.0f, 1 - across * across), 48.0f) + 0.12f * std::pow(std::max(0.0f, 1 - across * across), 9.0f));
                    }
                    float l = (0.42f + 0.85f * std::max(0.0f, dot(nn, light)) + 0.12f * std::max(0.0f, nn.y)) * gap;
                    if (const float m = p.metal ? p.metal->at(tu, tv)[0] / 255.0f : 0; m > 0.02f) {   // (metal: what it mirrors, a bright sky over a dark ground, the duller the softer)
                        const float dull = p.rough ? p.rough->at(tu, tv)[0] / 255.0f : 0.5f, hollow = p.dents ? p.dents->at(tu, tv)[0] / 255.0f : 1;
                        if (p.relief) {
                            const uint8_t* d = p.relief->at(tu, tv);   // (its x the colour, its y, upward, the alpha)
                            nn = unit(nn + along_u * ((d[0] / 127.5f - 1) * 1.6f) + along_v * ((1 - d[3] / 127.5f) * 1.6f), nn);
                        }
                        const V3 back{2 * nn.x * nn.z, 2 * nn.y * nn.z, 2 * nn.z * nn.z - 1};
                        const float soft = 0.35f + 0.9f * dull, up = std::clamp((back.y - 0.05f + soft * 0.5f) / soft, 0.0f, 1.0f);
                        const float side = std::pow(std::max(0.0f, -back.x), 3.0f);
                        const float sky = 0.10f + 0.62f * up * up * (3 - 2 * up) + 0.22f * side + 0.16f * std::pow(std::max(0.0f, -back.y), 2.0f);
                        const float spot = std::pow(std::max(0.0f, dot(back, light)), 5 + 70 * (1 - dull) * (1 - dull)) * (1.1f - 0.6f * dull);
                        l += ((sky + spot) * (0.30f + 0.70f * hollow * hollow) - l) * m;
                        shine += m * 0.10f * spot;
                    }
                    if (p.glass) shine = 0.55f * std::pow(std::max(0.0f, dot(nn, half)), 60.0f);
                    (glassy ? clear_depth : depth)[i] = z;
                    uint8_t* o = &(glassy ? clear_px : px)[i * 4];
                    for (int q = 0; q < 3; q++) o[q] = char_dye::to_srgb(std::min(1.0f, c[q] * l + shine * (p.sclera ? 1.0f : 0.35f + 0.65f * std::min(1.0f, c[q] * 2.2f))));
                    o[3] = 255;
                }
        }
        }
    };
    const int threads = std::clamp((int)cpu_count() / 2, 1, 6), slices = threads * 4;
    std::atomic<int> next{0};   // (his middle is the busy part: taken slice by slice)
    const auto run = [&] { for (int i; (i = next++) < slices;) band(h * i / slices, h * (i + 1) / slices); };
    std::vector<std::thread> others;
    for (int i = 1; i < threads; i++) others.emplace_back(run);
    run();
    for (std::thread& t : others) t.join();
    if (clear) {
        glassy = true, next = 0, others.clear();
        for (int i = 1; i < threads; i++) others.emplace_back(run);
        run();
        for (std::thread& t : others) t.join();
    }
    // (what stands between a place and the light, by the depths drawn: a lock of hair on the next, the chin on the neck, a strap on the cloth)
    std::vector<uint8_t> shade((size_t)w * h, 0);
    next = 0, others.clear();
    const auto shadows = [&](int from, int to) {
        for (int y = from; y < to; y++)
            for (int x = 0; x < w; x++) {
                const size_t i = (size_t)y * w + x;
                if (!px[i * 4 + 3]) continue;
                float dark = 0;
                for (int j = 1; j <= 9; j++) {
                    const float far_off = 0.0022f * j * (1 + 0.22f * j);   // (metres toward the light)
                    const int sx = (int)(x + light.x * far_off * k), sy = (int)(y - light.y * far_off * k);
                    if (sx < 0 || sx >= w || sy < 0 || sy >= h) break;
                    const float over = depth[(size_t)sy * w + sx] - (depth[i] + light.z * far_off);
                    if (over > 0.0015f && over < 0.07f) dark = std::max(dark, 1 - j / 11.0f);
                }
                shade[i] = (uint8_t)(dark * 255);
            }
    };
    const auto run_shadows = [&] { for (int i; (i = next++) < slices;) shadows(h * i / slices, h * (i + 1) / slices); };
    for (int i = 1; i < threads; i++) others.emplace_back(run_shadows);
    run_shadows();
    for (std::thread& t : others) t.join();
    for (size_t i = 0; i < shade.size(); i++)
        if (shade[i]) for (int q = 0; q < 3; q++) px[i * 4 + q] = (uint8_t)(px[i * 4 + q] * (1 - 0.34f * shade[i] / 255.0f));
    for (size_t i = 0; i < clear_depth.size(); i++) {
        if (!clear_px[i * 4 + 3]) continue;
        uint8_t* o = &px[i * 4];
        for (int q = 0; q < 3; q++) o[q] = o[3] ? char_dye::to_srgb(char_dye::to_lin(o[q]) * 0.42f + char_dye::to_lin(clear_px[i * 4 + q]) * 0.58f) : clear_px[i * 4 + q];
        o[3] = 255;
    }
    if (fine == 1) { out = std::move(px); return; }
    out.assign((size_t)a.w * a.h * 4, 0);
    for (int y = 0; y < a.h; y++)
        for (int x = 0; x < a.w; x++) {
            int sum[4] = {};
            for (int j = 0; j < 4; j++) {
                const uint8_t* s = &px[((size_t)(2 * y + (j >> 1)) * w + 2 * x + (j & 1)) * 4];
                if (s[3]) sum[0] += s[0], sum[1] += s[1], sum[2] += s[2], sum[3]++;
            }
            uint8_t* o = &out[((size_t)y * a.w + x) * 4];
            for (int q = 0; q < 3 && sum[3]; q++) o[q] = (uint8_t)(sum[q] / sum[3]);
            o[3] = (uint8_t)(sum[3] * 255 / 4);
        }
}

// ---- the thread (kept for the run: never ended, so nothing of it is taken apart under it at the game's end)
struct Shop {
    std::mutex mu;
    std::condition_variable cv;
    Ask asked, drawn;
    bool fresh = false, started = false;
    std::vector<uint8_t> done;
    int done_w = 0, done_h = 0;
    State states[kLooks * 3 * 4 * 32] = {};   // (each in each of the boots and the gauntlets, with each sword and shield, the shield in hand or on his back: place_of)
};
int place_of(const Ask& a) { return ((a.look * 3 + a.boots) * 4 + a.hands) * 32 + a.n64 * 16 + a.sword * 4 + a.shield; }
bool known(const Ask& a) { return a.look >= 0 && a.look < kLooks && a.boots >= 0 && a.boots < 3 && a.hands >= 0 && a.hands < 4 && a.sword >= 0 && a.sword < 4 && a.shield >= 0 && a.shield < 4; }
Shop& shop() {
    static Shop* s = new Shop;
    return *s;
}
void work() {
    Shop& s = shop();
    std::unique_ptr<Figure> figures[kLooks * 3 * 4 * 32];
    std::vector<int> kept;   // (the ones made, the newest last: the oldest are let go)
    for (;;) {
        Ask a;
        {
            std::unique_lock lk(s.mu);
            s.cv.wait(lk, [&] { return !(s.asked == s.drawn); });
            a = s.asked;
        }
        const int who = place_of(a);
        std::erase(kept, who), kept.push_back(who);
        if (kept.size() > 8) figures[kept.front()].reset(), kept.erase(kept.begin());
        if (!figures[who] && s.states[who] != kMissing) {
            const auto t0 = std::chrono::steady_clock::now();
            State st = kReady;
            try {
                try {
                    with_mods = true;
                    figures[who] = std::make_unique<Figure>(figure_of(a));
                } catch (const std::exception& e) {   // (a mod's file of another make: the game's own then)
                    mkwvk::logf("menu: Link's picture %d not read with the mods' files (%s): with the game's", who, e.what());
                    with_mods = false;
                    figures[who] = std::make_unique<Figure>(figure_of(a));
                }
                size_t tris = 0;
                for (const Piece& p : figures[who]->pieces) tris += p.index.size() / 3;
                mkwvk::logf("menu: the Cosmetics page's Link %d read: %zu shapes, %zu triangles, %.0f ms", who, figures[who]->pieces.size(), tris,
                            std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count());
            } catch (const std::exception& e) {
                st = kMissing;
                mkwvk::logf("menu: the Cosmetics page's Link %d not read: %s", who, e.what());
            }
            std::lock_guard lk(s.mu);
            s.states[who] = st;
        }
        std::vector<uint8_t> px;
        if (figures[who] && a.w > 0 && a.h > 0) draw(*figures[who], a, px);
        std::lock_guard lk(s.mu);
        s.drawn = a;
        if (!px.empty()) s.done = std::move(px), s.done_w = a.w, s.done_h = a.h, s.fresh = true;
    }
}
}   // namespace

void want(const Ask& ask) {
    if (!known(ask) || ask.w <= 0 || ask.h <= 0 || ask.w > 2048 || ask.h > 2048) return;
    Shop& s = shop();
    std::lock_guard lk(s.mu);
    if (ask == s.asked) return;
    s.asked = ask;
    if (!s.started) s.started = true, std::thread(work).detach();
    s.cv.notify_one();
}
bool take(std::vector<uint8_t>* rgba, int* w, int* h) {
    Shop& s = shop();
    std::lock_guard lk(s.mu);
    if (!s.fresh) return false;
    rgba->swap(s.done), *w = s.done_w, *h = s.done_h, s.fresh = false;
    return true;
}
State state(const Ask& ask) {
    Shop& s = shop();
    std::lock_guard lk(s.mu);
    return known(ask) ? s.states[place_of(ask)] : kMissing;
}
}   // namespace link_preview
