"""OOTRR, the randomizer the title screen's Game Mode makes seeds with: fetched, patched and built for the game folder.

OOTRR (github.com/ootrando/ootrr, GPL-3.0-or-later) is not forked: its source is taken at one stable release, the one
scripts/rando/ootrr_version.txt names (its tag, then its commit, checked), and Triforce's own changes to it are the patch
files of scripts/rando/ootrr_patches/, applied over it in their names' order. Each patch changes nothing unless a setting of
ours asks for it (they are off by default), so with ours off a seed is OOTRR's own, and an Archipelago one stays theirs.
Built with Rust's cargo (its "ci" profile: optimised, built in parallel), into <work>/ootrr-target; the program and OOTRR's
license and notice go into <game>/randomizer-tool. Built again only when the release or a patch changed.

Rust is needed: https://rustup.rs (Windows: rustup-init.exe; Linux: the rustup line there, or the distribution's rustup).
Without it the game is built all the same, and the Game Mode screen says the randomizer is missing.

    python -I scripts/rando/ootrr_tool.py <work folder> <game folder>
"""
import hashlib
import os
import shutil
import struct
import subprocess
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
REPO = "https://github.com/ootrando/ootrr.git"
TOOL_DIR = "randomizer-tool"   # (in the game folder: the program, OOTRR's LICENSE and NOTICE)


def pinned():
    """(tag, commit) of the release used: scripts/rando/ootrr_version.txt's first line, then its commit"""
    lines = (HERE / "ootrr_version.txt").read_text(encoding="utf-8").split()
    return lines[0], lines[1]


def patches():
    d = HERE / "ootrr_patches"
    return sorted(d.glob("*.patch")) if d.is_dir() else []


def program_name():
    return "ootrr.exe" if os.name == "nt" else "ootrr"


def stamp():
    """What the program in the game folder was built from: the commit and every patch's bytes"""
    h = hashlib.sha256(pinned()[1].encode())
    for p in patches():
        h.update(p.name.encode() + b"\0" + p.read_bytes())
    return h.hexdigest()


def cargo():
    found = shutil.which("cargo")
    if found:
        return found
    home = Path(os.environ.get("CARGO_HOME", Path.home() / ".cargo")) / "bin" / ("cargo.exe" if os.name == "nt" else "cargo")
    return str(home) if home.is_file() else None


def git(args, cwd, say):
    r = subprocess.run(["git"] + args, cwd=cwd, capture_output=True, text=True)
    if r.returncode:
        raise RuntimeError("git %s: %s" % (" ".join(args), (r.stderr or r.stdout).strip()[-400:]))
    return r.stdout.strip()


def fetch(src, say):
    """OOTRR's source at the pinned commit in src, as it is there (whatever was applied before taken back), then our patches"""
    tag, commit = pinned()
    src.mkdir(parents=True, exist_ok=True)
    if not (src / ".git").exists():
        git(["init", "-q"], src, say)
        git(["remote", "add", "origin", REPO], src, say)
    have = subprocess.run(["git", "cat-file", "-e", commit + "^{commit}"], cwd=src, capture_output=True).returncode == 0
    if not have:
        say("OOTRR %s: fetching its source" % tag)
        git(["fetch", "-q", "--depth", "1", "origin", commit], src, say)
    git(["checkout", "-q", "--force", "--detach", commit], src, say)
    git(["clean", "-q", "-fdx"], src, say)
    if git(["rev-parse", "HEAD"], src, say) != commit:
        raise RuntimeError("OOTRR's source is not the commit %s names (%s)" % (tag, commit))
    for p in patches():
        git(["apply", "--whitespace=nowarn", str(p)], src, say)
        say("OOTRR: %s applied" % p.name)


def place_logo(src, dest):
    """OOTRR's logo (its app icon's largest picture, a PNG: packaging/windows/ootrr.ico) as <dest>/logo.png, for the Game Mode
    screen's Randomizer card (gpu/vk/vk_menu.cpp). True when it is there"""
    ico, out = Path(src) / "packaging" / "windows" / "ootrr.ico", Path(dest) / "logo.png"
    if out.is_file():
        return True
    if not ico.is_file():
        return False
    b = ico.read_bytes()
    best = None
    for i in range(struct.unpack_from("<H", b, 4)[0]):
        w, _, _, _, _, _, size, at = struct.unpack_from("<BBBBHHII", b, 6 + 16 * i)
        w = w or 256
        if b[at:at + 8] == b"\x89PNG\r\n\x1a\n" and (not best or w > best[0]):
            best = (w, at, size)
    if not best:
        return False
    out.write_bytes(b[best[1]:best[1] + best[2]])
    return True


MULTIWORLD_DIR = "multiworld"


def place_apworld(src, tool, game, want, say):
    """(Triforce) OOTRR's Archipelago world, with our patches (02-triforce-archipelago.patch: the slot's whole patch in its slot
    data, so the game builds its mod from the room itself), packed by OOTRR's own tools/build_apworld.py into
    <game>/multiworld/triforce.apworld (its own game, Triforce, beside the official OOTRR world: the patch renames it): the
    room's host puts it in Archipelago's custom_worlds. Each player's own file is written
    there by the game (its NetPlay tab). True when it is there for this release and these patches"""
    dest = Path(game) / MULTIWORLD_DIR
    out, mark = dest / "triforce.apworld", dest / "built_from.txt"
    if out.is_file() and mark.is_file() and mark.read_text(encoding="utf-8").strip() == want:
        return True
    script = Path(src) / "tools" / "build_apworld.py"
    if not script.is_file():
        say("OOTRR: no tools/build_apworld.py in its source: the Archipelago world was not made")
        return False
    dest.mkdir(parents=True, exist_ok=True)
    made = dest / "triforce.apworld.new"
    r = subprocess.run([sys.executable, "-I", str(script), "--ootrr", str(tool), "--out", str(made), "--name", "triforce"], cwd=src,
                       capture_output=True, text=True)
    if r.returncode or not made.is_file():
        say("OOTRR: the Archipelago world was not made: %s" % (r.stderr or r.stdout).strip()[-300:])
        if made.is_file():
            made.unlink()
        return False
    os.replace(made, out)
    old = dest / "ootrr.apworld"   # (an earlier build's, under the official world's name: ours is triforce.apworld now)
    if old.is_file():
        old.unlink()
    mark.write_text(want + "\n", encoding="utf-8")
    say("OOTRR %s: its Archipelago world is in %s" % (pinned()[0], out))
    return True


def place_ap_logo(game):
    """(Triforce) Archipelago's logo (third_party/archipelago/icon.png, MIT, with its license) as <game>/multiworld/archipelago.png,
    for the Game Mode screen's Archipelago card (gpu/vk/vk_menu.cpp ap_logo_load). True when it is there"""
    src = Path(__file__).resolve().parent.parent.parent / "third_party" / "archipelago"
    dest = Path(game) / MULTIWORLD_DIR
    if not (src / "icon.png").is_file():
        return False
    dest.mkdir(parents=True, exist_ok=True)
    for name, out in (("icon.png", "archipelago.png"), ("LICENSE", "archipelago-LICENSE.txt")):
        if not (dest / out).is_file() or (dest / out).read_bytes() != (src / name).read_bytes():
            shutil.copy2(src / name, dest / out)
    return True


def put_program(built, dest):
    """The program copied in beside it and renamed over the one there: a copy of it still running (Linux: "text file busy")
    keeps its own, the next start takes this one"""
    fresh = dest / (program_name() + ".new")
    shutil.copy2(built, fresh)
    os.replace(fresh, dest / program_name())


def build(work, game, say=print):
    """The program into <game>/randomizer-tool: True when it is there for this release and these patches"""
    work, game = Path(work), Path(game)
    place_ap_logo(game)   # (the Archipelago card's picture: no OOTRR needed for it)
    dest = game / TOOL_DIR
    mark = dest / "built_from.txt"
    want = stamp()
    if (dest / program_name()).is_file() and mark.is_file() and mark.read_text(encoding="utf-8").strip() == want:
        place_logo(work / "ootrr-src", dest)   # (a folder built before the logo was placed: its logo now)
        say("OOTRR %s: the randomizer is the one built before (the same release and patches)" % pinned()[0])
        mw = Path(game) / MULTIWORLD_DIR / "built_from.txt"
        if not (mw.is_file() and mw.read_text(encoding="utf-8").strip() == want and (mw.parent / "triforce.apworld").is_file()):   # (the world not made for it yet, or gone: its source again, then it)
            try:
                fetch(work / "ootrr-src", say)
                place_apworld(work / "ootrr-src", dest / program_name(), game, want, say)
            except (OSError, RuntimeError) as e:
                say("OOTRR: its source could not be had (%s): the Archipelago world was not made" % e)
        return True
    tool = cargo()
    if not tool:
        say("OOTRR: Rust's cargo was not found: the randomizer was not built (Game Mode's Randomizer needs it). "
            "Install Rust from https://rustup.rs and build again.")
        return False
    src, target = work / "ootrr-src", work / "ootrr-target"
    try:
        fetch(src, say)
    except (OSError, RuntimeError) as e:
        say("OOTRR: its source could not be had (%s): the randomizer was not built. Build again with a connection." % e)
        return False
    say("OOTRR %s: building the randomizer (Rust; the first time takes a few minutes)" % pinned()[0])
    env = dict(os.environ, CARGO_TARGET_DIR=str(target))
    r = subprocess.run([tool, "build", "--profile", "ci", "--locked", "-p", "ootrr"], cwd=src, env=env)
    built = target / "ci" / program_name()
    if r.returncode or not built.is_file():
        say("OOTRR: the randomizer did not build (cargo's lines above say why): Game Mode's Randomizer is not there this build.")
        return False
    dest.mkdir(parents=True, exist_ok=True)
    put_program(built, dest)
    for name in ("LICENSE", "NOTICE"):   # (GPL: its license and the notices of the work it builds on, beside it)
        if (src / name).is_file():
            shutil.copy2(src / name, dest / name)
    with_logo = dest / "logo.png"
    if with_logo.is_file():
        with_logo.unlink()   # (another release's: this one's)
    place_logo(src, dest)
    mark.write_text(want + "\n", encoding="utf-8")
    say("OOTRR %s: the randomizer is in %s" % (pinned()[0], dest))
    place_apworld(src, dest / program_name(), game, want, say)
    return True


if __name__ == "__main__":
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    sys.exit(0 if build(sys.argv[1], sys.argv[2]) else 1)
