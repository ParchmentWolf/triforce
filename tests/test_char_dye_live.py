"""((Triforce) Cosmetics' Rainbow) the GPU's dye (gpu/vk/shaders/char_dye.comp) and what is told to it: the header is made from the shader as it is,
the half floats it is given are right, a Rainbow and a part that stays are read from the host's bytes, and the CPU's dye leaves a part that stays alone.

    python tests/test_char_dye_live.py [--write]
--write makes the header (glslc)."""
import hashlib, pathlib, shutil, struct, subprocess, sys, tempfile

ROOT = pathlib.Path(__file__).resolve().parents[1]
SHADER, HEADER = ROOT / "gpu/vk/shaders/char_dye.comp", ROOT / "gpu/vk/shaders/char_dye_comp_spv.h"
FLAGS = ["--target-env=vulkan1.2", "-O"]
CODE = r"""
#include "char_dye.h"
#include <cassert>
static float back(uint16_t h) { const int e = h >> 10; const float m = (h & 1023) / 1024.0f; return e ? std::ldexp(1 + m, e - 15) : std::ldexp(m, -14); }
static void say(uint32_t id, std::vector<int> b) { for (int v : b) char_dye::option(1, v, 1, 2); char_dye::option(2, (int)id, 1, 2); }
int main() {
    using namespace char_dye;
    for (float x : {0.0f, 1e-6f, 6.2e-5f, 0.001f, 0.06f, 0.3f, 0.99999f, 1.0f, 2.5f, 12.0f, 359.9f, 373.0f, 2047.9f, 60000.0f})
        if (std::fabs(back(half(x)) - x) > std::max(x * 0.0006f, 4e-8f)) return printf("half %g is %g\n", x, back(half(x))), 1;
    // (a blue band that stays, then the rest dyed red: as the Hylian Shield with its metal's colour alone)
    say(5000, {2, 0, 0, 0, 2100 & 255, 2100 >> 8, 2550 & 255, 2550 >> 8, 75, 0, 252, 0x40, 255, 0, 0, 0, 0, 3600 & 255, 3600 >> 8, 0, 0, 252, 0});
    uint8_t px[8] = {30, 40, 160, 255, 180, 180, 178, 255};
    apply(5000, px, 2, 1, true);
    if (px[0] != 30 || px[1] != 40 || px[2] != 160) return printf("the part that stays was dyed: %d %d %d\n", px[0], px[1], px[2]), 1;
    if (px[4] < 2 * px[5] || runs(5000)) return printf("the rest was not dyed red: %d %d %d\n", px[4], px[5], px[6]), 1;
    say(5001, {1, 255, 51, 51, 0, 0, 3600 & 255, 3600 >> 8, 0, 0, 252, 0x80, 60});
    std::vector<Part> p;
    if (!runs(5001) || parts_of(5001, p)) return printf("a Rainbow is not read, or is measured before it is seen\n"), 1;
    uint8_t q[4] = {180, 180, 180, 255};
    apply(5001, q, 1, 1, true);
    if (!parts_of(5001, p) || p[0].speed != 60 || std::fabs(p[0].sat - 0.8f) > 0.01f || p[0].value != 1) return printf("its parts\n"), 1;
    float lin[3];
    rainbow(p[0], lin);
    const float mx = std::max(lin[0], std::max(lin[1], lin[2])), mn = std::min(lin[0], std::min(lin[1], lin[2]));
    if (std::fabs(mx - 1) > 0.01f || std::fabs(mn - to_lin(51)) > 0.01f) return printf("its saturation or brightness moved: %g %g\n", mx, mn), 1;
    return 0;
}
"""


def words():
    text = HEADER.read_text()
    body = text[text.index("{") + 1:text.index("}")]
    return text.split("sha256 ")[1][:64], [int(x, 16) for x in body.replace("\n", "").replace("\t", "").split(",") if x]


def main():
    sha = hashlib.sha256(SHADER.read_bytes()).hexdigest()
    glslc = shutil.which("glslc")
    if "--write" in sys.argv:
        with tempfile.TemporaryDirectory() as d:
            out = pathlib.Path(d) / "a.spv"
            subprocess.run([glslc, *FLAGS, str(SHADER), "-o", str(out)], check=True)
            b = out.read_bytes()
        w = struct.unpack("<%dI" % (len(b) // 4), b)
        HEADER.write_text("// char_dye.comp sha256 %s (tests/test_char_dye_live.py --write: glslc %s)\n#pragma once\nconst uint32_t CHAR_DYE_COMP_SPV[] = {\n" % (sha, " ".join(FLAGS))
                          + "".join("\t" + ",".join("0x%08x" % x for x in w[i:i + 8]) + ",\n" for i in range(0, len(w), 8)) + "};\n")
    was, w = words()
    assert was == sha, "char_dye_comp_spv.h is of another char_dye.comp: --write"
    assert w[0] == 0x07230203 and len(w) > 500
    cxx = shutil.which("clang++") or shutil.which("g++")
    with tempfile.TemporaryDirectory() as d:
        src = pathlib.Path(d) / "t.cpp"
        src.write_text(CODE)
        exe = pathlib.Path(d) / "t"
        subprocess.run([cxx, "-std=c++20", "-O1", "-w", "-I" + str(ROOT / "gpu/vk"), "-I" + str(ROOT / "gpu/vk/compat"), "-I" + str(ROOT / "gpu/compat"),
                        "-include", "functional", "-include", "string", str(src), "-o", str(exe)], check=True)
        r = subprocess.run([str(exe)], capture_output=True, text=True)
        assert r.returncode == 0, r.stdout + r.stderr
    print("ok")


if __name__ == "__main__":
    main()
