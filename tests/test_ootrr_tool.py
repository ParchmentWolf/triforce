"""OOTRR's build for the game folder (scripts/rando/ootrr_tool.py, nx2/make_game.py place_ootrr; no network, no Rust).

- the release used is one tag and its full commit (scripts/rando/ootrr_version.txt), the one the settings list came from;
- what the game folder's program was built from (its stamp) changes with any patch, and only then;
- the source is checked out at that commit and our patches applied over it, never anything else fetched;
- the builder places it after the game's other runtimes, and never stops a build for it (no fail(), its answer unused).

    python -I -B tests/test_ootrr_tool.py
"""
import re
import shutil
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "scripts" / "rando"))
import ootrr_tool  # noqa: E402


def check(cond, what):
    if not cond:
        raise SystemExit("FAIL: " + what)


def main():
    tag, commit = ootrr_tool.pinned()
    check(re.fullmatch(r"v\d+\.\d+\.\d+", tag) and re.fullmatch(r"[0-9a-f]{40}", commit), "ootrr_version.txt is not a release tag and its commit")
    check('#include "rando_rows.h"' in (ROOT / "gpu" / "vk" / "vk_menu.cpp").read_text(encoding="utf-8")
          and 'kOotrrVersion[] = "%s";' % tag in (ROOT / "gpu" / "vk" / "rando_rows.h").read_text(encoding="utf-8"),
          "the settings list is not the release the randomizer is built from")
    # (the stamp: the commit and the patches, as they are; a patch added or changed is another stamp)
    with tempfile.TemporaryDirectory() as tmp:
        saved = ootrr_tool.HERE
        fake = Path(tmp)
        shutil.copy2(saved / "ootrr_version.txt", fake / "ootrr_version.txt")
        ootrr_tool.HERE = fake
        try:
            bare = ootrr_tool.stamp()
            (fake / "ootrr_patches").mkdir()
            (fake / "ootrr_patches" / "01-a.patch").write_text("a\n")
            one = ootrr_tool.stamp()
            (fake / "ootrr_patches" / "01-a.patch").write_text("b\n")
            other = ootrr_tool.stamp()
            check(len({bare, one, other}) == 3 and ootrr_tool.stamp() == other, "the build's stamp does not follow the patches")
            check([p.name for p in ootrr_tool.patches()] == ["01-a.patch"], "the patches are not the folder's .patch files")
        finally:
            ootrr_tool.HERE = saved
    # (OOTRR's logo: its icon's largest PNG picture, as logo.png; an icon with no PNG in it: none)
    import struct
    with tempfile.TemporaryDirectory() as tmp:
        src_dir, dest = Path(tmp) / "src", Path(tmp) / "dest"
        (src_dir / "packaging" / "windows").mkdir(parents=True), dest.mkdir()
        small, big = b"\x89PNG\r\n\x1a\nsmall", b"\x89PNG\r\n\x1a\nbig one"
        head = struct.pack("<HHH", 0, 1, 3)
        at = 6 + 16 * 3
        entries, data = b"", b""
        for w, blob in ((32, small), (0, big), (64, b"BMP-ish!")):
            entries += struct.pack("<BBBBHHII", w, w, 0, 0, 1, 32, len(blob), at + len(data))
            data += blob
        (src_dir / "packaging" / "windows" / "ootrr.ico").write_bytes(head + entries + data)
        check(ootrr_tool.place_logo(src_dir, dest) and (dest / "logo.png").read_bytes() == big, "OOTRR's logo is not its icon's largest PNG")
        (dest / "logo.png").unlink()
        (src_dir / "packaging" / "windows" / "ootrr.ico").write_bytes(head + entries.replace(b"\x89PNG", b"XXXX") + data.replace(b"\x89PNG", b"XXXX"))
        check(not ootrr_tool.place_logo(src_dir, dest) and not (dest / "logo.png").exists(), "a logo was made of an icon with no PNG in it")
    src = (ROOT / "scripts" / "rando" / "ootrr_tool.py").read_text(encoding="utf-8")
    fetch = src[src.index("def fetch("):src.index("def build(")]
    check('"checkout", "-q", "--force", "--detach", commit' in fetch and '"fetch", "-q", "--depth", "1", "origin", commit' in fetch
          and 'git(["rev-parse", "HEAD"], src, say) != commit' in fetch and '"apply", "--whitespace=nowarn"' in fetch,
          "the source is not that commit, checked, with our patches over it")
    check('"build", "--profile", "ci", "--locked", "-p", "ootrr"' in src and '"LICENSE", "NOTICE"' in src,
          "the randomizer is not built locked to its release's crates, or goes without OOTRR's license and notice")
    game = (ROOT / "nx2" / "make_game.py").read_text(encoding="utf-8")
    place = game[game.index("def place_ootrr("):game.index("def place_ngx_runtime(")]
    check("fail(" not in place and game.count("    place_ootrr(work, out)   #") == 1
          and game.index("place_fsr_runtime(out, work,") < game.index("    place_ootrr(work, out)   #"),
          "the builder may stop for the randomizer, or does not place it after the game's runtimes")
    print("PASS: OOTRR %s (%s): fetched at its commit, our patches over it, built into the game folder, never stopping a build" % (tag, commit[:8]))


if __name__ == "__main__":
    main()
