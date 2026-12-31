// (Triforce, 12-31) The menus' and the HUD's small pictures in shared pages (vk_menu.cpp wheel_icon, n64_image, the HUD), not a
// texture each: the icons the game's files give (items, equipment, quest pieces, songs, the HUD's rupee, D-pad and Navi) and the
// copies made of them (gray, turned, mirrored, with their shadow baked in). Apart from ImGui and Vulkan so that
// tests/test_ui_atlas.py runs it.
//  - Packer: shelves in pages of kPage x kPage; a picture over kMaxSide on a side is not placed (the caller keeps its own texture).
//  - blit: a picture into a page with its edge texels repeated kPad wide around it, so a filtered sample at its rim never reads
//    a neighbour.
//  - bake: an icon turned by deg, scaled by sx, sy, mirrored, and a black copy behind it shifted by (shadow, shadow) in units
//    of the icon's half size, at shadow_alpha: the picture n64_image drew as two quads, as one. Its place: half extents and the
//    middle's shift, in the same units, so the caller draws it as one axis-aligned quad.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

namespace ui_atlas {

inline constexpr int kPage = 1024, kPad = 2, kMaxSide = 384;

struct Rect {
    int page = -1, x = 0, y = 0, w = 0, h = 0;   // (the picture's own texels; its pad around them)
};

class Packer {
public:
    /// A place for a w x h picture (its pad added around it), or page -1 when it is too large for a page
    Rect place(int w, int h) {
        Rect r;
        if (w <= 0 || h <= 0 || w > kMaxSide || h > kMaxSide) return r;
        const int pw = w + 2 * kPad, ph = h + 2 * kPad;
        for (size_t p = 0; p < pages_.size(); p++)
            if (fit(pages_[p], pw, ph, &r.x, &r.y)) return r.page = (int)p, r.x += kPad, r.y += kPad, r.w = w, r.h = h, r;
        pages_.emplace_back();
        if (!fit(pages_.back(), pw, ph, &r.x, &r.y)) return Rect{};
        r.page = (int)pages_.size() - 1, r.x += kPad, r.y += kPad, r.w = w, r.h = h;
        return r;
    }
    int pages() const { return (int)pages_.size(); }

private:
    struct Shelf { int y, h, x; };
    struct Page { std::vector<Shelf> shelves; int top = 0; };
    std::vector<Page> pages_;
    static bool fit(Page& pg, int w, int h, int* x, int* y) {
        // (the shelf whose height wastes least, then a new one)
        Shelf* best = nullptr;
        for (Shelf& s : pg.shelves)
            if (s.h >= h && kPage - s.x >= w && (!best || s.h < best->h)) best = &s;
        if (!best) {
            if (kPage - pg.top < h) return false;
            pg.shelves.push_back({pg.top, h, 0});
            pg.top += h;
            best = &pg.shelves.back();
        }
        *x = best->x, *y = best->y;
        best->x += w;
        return true;
    }
};

/// src (w x h RGBA8) into page (pw wide, RGBA8) at x, y, its rim repeated kPad texels outward
inline void blit(uint8_t* page, int pw, int x, int y, const uint8_t* src, int w, int h) {
    for (int yy = -kPad; yy < h + kPad; yy++) {
        const int sy = std::clamp(yy, 0, h - 1);
        uint8_t* row = page + ((size_t)(y + yy) * pw + x) * 4;
        for (int xx = -kPad; xx < w + kPad; xx++) {
            const int sx = std::clamp(xx, 0, w - 1);
            memcpy(row + (ptrdiff_t)xx * 4, src + ((size_t)sy * w + sx) * 4, 4);
        }
    }
}

struct Baked {
    std::vector<uint8_t> rgba;
    int w = 0, h = 0;
    float ex = 1, ey = 1;   // (its half extents, in units of the icon's half size)
    float cx = 0, cy = 0;   // (its middle's shift from the icon's, in the same units)
};

/// a texel of src, bilinear, (u, v) in 0..1 across it; outside: clear
inline void sample(const uint8_t* src, int w, int h, float u, float v, float out[4]) {
    const float fx = u * w - 0.5f, fy = v * h - 0.5f;
    const int x0 = (int)std::floor(fx), y0 = (int)std::floor(fy);
    const float ax = fx - x0, ay = fy - y0;
    for (int c = 0; c < 4; c++) out[c] = 0;
    for (int j = 0; j < 2; j++)
        for (int i = 0; i < 2; i++) {
            const int x = x0 + i, y = y0 + j;
            if (x < 0 || y < 0 || x >= w || y >= h) continue;
            const float k = (i ? ax : 1 - ax) * (j ? ay : 1 - ay);
            const uint8_t* q = src + ((size_t)y * w + x) * 4;
            const float a = q[3] / 255.0f * k;   // (colour weighted by alpha: a clear texel's colour does not bleed in)
            out[0] += q[0] * a, out[1] += q[1] * a, out[2] += q[2] * a, out[3] += a;
        }
    if (out[3] > 0) out[0] /= out[3], out[1] /= out[3], out[2] /= out[3];
}

/// src turned by deg (clockwise on screen, y down), scaled by sx, sy and mirrored across, with a black copy behind it shifted
/// by shadow (units of the half size, right and down) at shadow_alpha (0 to 1; 0 or shadow 0: none). At src's own density
inline Baked bake(const uint8_t* src, int w, int h, float deg, float sx, float sy, bool mirror, float shadow, float shadow_alpha) {
    Baked b;
    const float a = deg * 3.14159265f / 180.0f, cs = std::cos(a), sn = std::sin(a);
    const bool shade = shadow != 0 && shadow_alpha > 0;
    // (the icon's corners turned, and the shadow's: the box over both)
    float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f;
    for (int k = 0; k < 4; k++) {
        const float x = (k & 1 ? 1 : -1) * sx, y = (k & 2 ? 1 : -1) * sy;
        const float X = x * cs - y * sn, Y = x * sn + y * cs;
        for (int s = 0; s < (shade ? 2 : 1); s++) {
            const float o = s ? shadow : 0;
            x0 = std::min(x0, X + o), x1 = std::max(x1, X + o), y0 = std::min(y0, Y + o), y1 = std::max(y1, Y + o);
        }
    }
    const float density = std::max(w, h) * 0.5f;   // (texels a unit: src's own)
    b.w = std::max(1, (int)std::ceil((x1 - x0) * density)), b.h = std::max(1, (int)std::ceil((y1 - y0) * density));
    b.ex = b.w / density * 0.5f, b.ey = b.h / density * 0.5f;
    b.cx = x0 + b.ex, b.cy = y0 + b.ey;
    b.rgba.assign((size_t)b.w * b.h * 4, 0);
    // (a point X, Y back to src's u, v: unturned, unscaled, mirrored)
    const auto at = [&](float X, float Y, float* u, float* v) {
        const float x = (X * cs + Y * sn) / sx, y = (-X * sn + Y * cs) / sy;
        *u = (x + 1) * 0.5f, *v = (y + 1) * 0.5f;
        if (mirror) *u = 1 - *u;
    };
    for (int py = 0; py < b.h; py++)
        for (int px = 0; px < b.w; px++) {
            const float X = x0 + (px + 0.5f) / density, Y = y0 + (py + 0.5f) / density;
            float u, v, ic[4], sh[4] = {0, 0, 0, 0};
            at(X, Y, &u, &v);
            sample(src, w, h, u, v, ic);
            if (shade) {
                at(X - shadow, Y - shadow, &u, &v);
                sample(src, w, h, u, v, sh);
                sh[3] *= shadow_alpha;
            }
            // (the icon over its shadow, as the two quads blended: straight alpha)
            const float A = ic[3] + sh[3] * (1 - ic[3]);
            uint8_t* o = &b.rgba[((size_t)py * b.w + px) * 4];
            if (A <= 0) continue;
            for (int c = 0; c < 3; c++) o[c] = (uint8_t)std::clamp(std::lround(ic[c] * ic[3] / A), 0l, 255l);
            o[3] = (uint8_t)std::clamp(std::lround(A * 255), 0l, 255l);
        }
    return b;
}

} // namespace ui_atlas
