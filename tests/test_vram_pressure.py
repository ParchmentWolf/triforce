"""Compile and run the write-back shadows' rules near the VRAM limit (gpu/vk/vram_pressure.h; no game/GPU required), and check
that vk_memory.cpp still judges the shadows by what is really allocated, with the switch back to the driver's count alone."""
import argparse
import subprocess
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def check_source():
    src = (ROOT / "gpu/vk/vk_memory.cpp").read_text(encoding="utf-8")
    for needle in ('#include "vram_pressure.h"', 'getenv("RX_VK_SHADOW_RAW")',
                   "vram_pressure::shadow_fits(n, used, allowed, block_free)",
                   "vram_pressure::shadows_go(used, allowed, block_free)",
                   'getenv("RX_VK_SHADOW_PARTIAL")', "vram_pressure::shadows_clear_after(freed, used, allowed, block_free)",
                   "p->wb_recent += run_bytes;",
                   'getenv("RX_VK_SHADOW_RANGE")', "std::pair<uint64_t, uint64_t> shadow_window(const Pool& p) {",
                   "p.shadow_lo = win_lo, p.shadow_n = n, p.shadow_regrow = false;", "shadow_bytes -= p.shadow_n;",
                   "chunks.push_back({mirror_address + at, p->shadow_address + (at - wlo), p->address + at,",
                   "fills.push_back({at, at - wlo, len});", "if (a < b) in_win.push_back({a, a - wlo, b - a});",
                   "const uint64_t i = (off - p->shadow_lo) >> kPageShift;"):
        if needle not in src:
            raise SystemExit("vk_memory.cpp no longer has: " + needle)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cxx", default="g++")
    args = parser.parse_args()
    check_source()
    with tempfile.TemporaryDirectory(prefix="vram-pressure-") as tmp:
        exe = Path(tmp) / "vram-pressure"
        subprocess.run([args.cxx, "-std=c++20", "-Wall", "-Wextra", "-Werror",
                        str(ROOT / "tests/test_vram_pressure.cpp"), "-o", str(exe)], check=True)
        subprocess.run([str(exe)], check=True)


if __name__ == "__main__":
    main()
