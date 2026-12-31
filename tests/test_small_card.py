"""Cards of 3.5 GB or less get smaller image blocks, a smaller render targets' pool and the mirrors' 90% rule
(gpu/vk/small_card.h, vk_vma.cpp image_block_bytes, vk_texture.cpp pool_cap, vk_memory.cpp's tight rule; no game, no GPU).

(Triforce, 12-31, after Longshot's fb771f309 and 7feb6b176.) On a 4 GB card playing 2 GB (RX_VK_TEST_CARD_MB=2048) 496 of
the 1641 MB allowed sat free inside 128 MB image blocks. This compiles small_card.h alone and checks the rules: on at a heap
of 3584 MB or less, off above and when not known, RX_VK_SMALL_CARD over both; blocks of 32 MB there and 128 MB elsewhere,
RX_VK_IMAGE_BLOCK_MB over both (16 at least); the pool a twelfth of the allowance from 96 to 256 MB under 3 GB allowed on a
small card, the normal bound otherwise. And reads the source: the three places take the rules; the switch is in the table.

    python -I -B tests/test_small_card.py [--cxx clang++]
"""
import argparse
import subprocess
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
VK = ROOT / "gpu" / "vk"
RUN_ALL_ARGS = ["--cxx", "{cxx}"]

PROGRAM = r'''
#include "small_card.h"
#include <cstdio>
#define CHECK(x) do { if (!(x)) { printf("FAIL line %d: %s\n", __LINE__, #x); return 1; } } while (0)
int main() {
    using namespace small_card;
    CHECK(on(nullptr, 2048 * kMB) && on(nullptr, 3584 * kMB) && !on(nullptr, 3585 * kMB) && !on(nullptr, 4096 * kMB));
    CHECK(!on(nullptr, 0) && !on("", 0) && on("1", 16384 * kMB) && !on("0", 2048 * kMB));
    CHECK(image_block(0, true) == 32 * kMB && image_block(0, false) == 128 * kMB);
    CHECK(image_block(64, true) == 64 * kMB && image_block(8, false) == 16 * kMB);
    CHECK(target_pool_mb(true, 1828 * kMB, 256) == 152 && target_pool_mb(true, 1000 * kMB, 256) == 96);
    CHECK(target_pool_mb(true, 3071 * kMB, 256) == 255 && target_pool_mb(true, 3072 * kMB, 256) == 256);
    CHECK(target_pool_mb(false, 1828 * kMB, 256) == 256 && target_pool_mb(true, 0, 256) == 256);
    CHECK(target_pool_mb(true, 3300 * kMB, 275) == 275);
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
    vma = (VK / "vk_vma.cpp").read_text(encoding="utf-8")
    tex = (VK / "vk_texture.cpp").read_text(encoding="utf-8")
    mem = (VK / "vk_memory.cpp").read_text(encoding="utf-8")
    check('#include "small_card.h"' in vma and "small_card::image_block(" in vma and "kImageBlock" not in vma,
          "vk_vma.cpp's image blocks are not the rule's")
    check("v = small_card::target_pool_mb(" in tex, "vk_texture.cpp's pool bound is not the rule's")
    check("small_card::on(getenv(\"RX_VK_SMALL_CARD\"), device_vram_bytes())" in mem, "vk_memory.cpp's tight rule does not take it")
    dev = (ROOT / "docs" / "development.md").read_text(encoding="utf-8")
    check("| `RX_VK_SMALL_CARD=0` or `1` |" in dev, "docs/development.md: the switch is not in the table")
    with tempfile.TemporaryDirectory(prefix="small-card-") as tmp:
        c, exe = Path(tmp) / "small.cpp", Path(tmp) / "small.exe"
        c.write_text(PROGRAM, encoding="utf-8")
        subprocess.run([args.cxx, "-std=c++20", "-O1", "-Wall", "-Wextra", "-Werror", "-I" + str(VK), str(c), "-o", str(exe)], check=True)
        r = subprocess.run([str(exe)], capture_output=True, text=True)
        check(r.returncode == 0, "the rules as made:\n" + r.stdout)
    print("PASS: cards of 3.5 GB or less get smaller image blocks, a smaller targets' pool and the mirrors' 90% rule")


if __name__ == "__main__":
    main()
