"""The menus' and the HUD's small pictures share pages, and their turned, mirrored and shadowed copies are baked once
(gpu/vk/ui_atlas.h; no game, no GPU).

(Triforce, 12-31.) Every icon was a texture of its own and n64_image drew each shadowed one as two quads. This compiles
ui_atlas.h alone and checks: the packer's places never overlap, stay inside their page with their pad, and a picture over
kMaxSide is not placed; blit repeats the rim into the pad; bake at 0 degrees without a shadow gives the picture back, its
place the icon's own; turned 90 degrees a texel at the top left lands at the top right; mirrored it lands at the right; a
shadow widens the box by its shift and is black where the icon is not; the icon over its shadow is the icon's colour.

    python -I -B tests/test_ui_atlas.py [--cxx clang++]
"""
import argparse
import subprocess
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
VK = ROOT / "gpu" / "vk"
RUN_ALL_ARGS = ["--cxx", "{cxx}"]

PROGRAM = r'''
#include "ui_atlas.h"
#include <cstdio>
#include <cstdlib>
#define CHECK(x) do { if (!(x)) { printf("FAIL line %d: %s\n", __LINE__, #x); return 1; } } while (0)
using namespace ui_atlas;
static const uint8_t* px(const Baked& b, int x, int y) { return &b.rgba[((size_t)y * b.w + x) * 4]; }
int main() {
    Packer p;
    std::vector<Rect> rs;
    srand(7);
    for (int i = 0; i < 400; i++) {
        const int w = 8 + rand() % 200, h = 8 + rand() % 200;
        Rect r = p.place(w, h);
        CHECK(r.page >= 0 && r.w == w && r.h == h);
        CHECK(r.x - kPad >= 0 && r.y - kPad >= 0 && r.x + w + kPad <= kPage && r.y + h + kPad <= kPage);
        for (const Rect& o : rs)
            if (o.page == r.page)
                CHECK(r.x + w + kPad <= o.x - kPad || o.x + o.w + kPad <= r.x - kPad || r.y + h + kPad <= o.y - kPad ||
                      o.y + o.h + kPad <= r.y - kPad);
        rs.push_back(r);
    }
    CHECK(p.pages() > 1);
    CHECK(p.place(kMaxSide + 1, 10).page == -1 && p.place(0, 4).page == -1);

    std::vector<uint8_t> page((size_t)kPage * kPage * 4, 0);
    const uint8_t two[2 * 1 * 4] = {10, 20, 30, 255, 40, 50, 60, 128};
    blit(page.data(), kPage, 10, 10, two, 2, 1);
    CHECK(page[((size_t)10 * kPage + 10) * 4] == 10 && page[((size_t)10 * kPage + 11) * 4] == 40);
    CHECK(page[((size_t)8 * kPage + 8) * 4] == 10 && page[((size_t)12 * kPage + 13) * 4 + 3] == 128);

    // (an 8 x 8 icon: red at its top left quarter, opaque; the rest clear)
    std::vector<uint8_t> icon(8 * 8 * 4, 0);
    for (int y = 0; y < 4; y++)
        for (int x = 0; x < 4; x++) { uint8_t* q = &icon[(y * 8 + x) * 4]; q[0] = 255, q[3] = 255; }
    Baked b = bake(icon.data(), 8, 8, 0, 1, 1, false, 0, 0);
    CHECK(b.w == 8 && b.h == 8 && b.ex == 1 && b.ey == 1 && b.cx == 0 && b.cy == 0);
    CHECK(px(b, 1, 1)[0] == 255 && px(b, 1, 1)[3] == 255 && px(b, 6, 6)[3] == 0);
    b = bake(icon.data(), 8, 8, 90, 1, 1, false, 0, 0);   // (clockwise on screen: the top left to the top right)
    CHECK(px(b, 6, 1)[3] == 255 && px(b, 1, 1)[3] == 0);
    b = bake(icon.data(), 8, 8, 0, 1, 1, true, 0, 0);
    CHECK(px(b, 6, 1)[3] == 255 && px(b, 1, 1)[3] == 0);
    b = bake(icon.data(), 8, 8, 0, 1, 1, false, 0.5f, 1.0f);   // (a shadow half the half size right and down)
    CHECK(b.w == 10 && b.h == 10 && b.ex > 1.2f && b.cx > 0.2f && b.cy > 0.2f);
    CHECK(px(b, 1, 1)[0] == 255 && px(b, 1, 1)[3] == 255);    // (the icon, over its shadow)
    CHECK(px(b, 4, 4)[0] == 0 && px(b, 4, 4)[3] == 255);      // (the shadow alone: black)
    CHECK(px(b, 8, 8)[3] == 0);
    b = bake(icon.data(), 8, 8, 45, 1, 1, false, 0, 0);
    CHECK(b.ex > 1.4f && b.ex <= 1.5f && b.w >= 11);
    int hw = 0, hh = 0;   // (halved: the red quarter 2 x 2, opaque; a texel half covered averaged with its alpha)
    std::vector<uint8_t> hv = half(icon.data(), 8, 8, &hw, &hh);
    CHECK(hw == 4 && hh == 4 && hv[0] == 255 && hv[3] == 255 && hv[(1 * 4 + 1) * 4 + 3] == 255 && hv[(3 * 4 + 3) * 4 + 3] == 0);
    b = bake(icon.data(), 8, 8, 0, 1, 1, false, 0, 0, 0.5f);   // (half the detail: half as wide, the red quarter averaged in)
    CHECK(b.w == 4 && b.h == 4 && b.ex == 1 && px(b, 0, 0)[0] == 255 && px(b, 0, 0)[3] == 255 && px(b, 3, 3)[3] == 0);
    return 0;
}
'''


def check(ok, why):
    if not ok:
        raise SystemExit("FAIL: " + why)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cxx", default="clang++")
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(prefix="ui-atlas-") as tmp:
        c, exe = Path(tmp) / "atlas.cpp", Path(tmp) / "atlas.exe"
        c.write_text(PROGRAM, encoding="utf-8")
        subprocess.run([args.cxx, "-std=c++20", "-O1", "-Wall", "-Wextra", "-Werror", "-I" + str(VK), str(c), "-o", str(exe)], check=True)
        r = subprocess.run([str(exe)], capture_output=True, text=True)
        check(r.returncode == 0, "the atlas as made:\n" + r.stdout)
    print("PASS: the small pictures share pages, and their turned, mirrored and shadowed copies are baked once")


if __name__ == "__main__":
    main()
