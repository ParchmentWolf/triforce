"""(Triforce) The Archipelago game mode (host/ap_seed.c, host/save_files.h, host/mods.c, gpu/vk/vk_menu.cpp; no game, no server):

- a third save mode, archipelago/, its files user-<seed key>: Save Select's third tab, the Game Mode screen's third card;
- at Connected, the slot's patch from its slot data made into the room's file by OOTRR's ap-build (--host hookshot) on a
  thread, its mod's romfs kept as seed\\romfs (served as a Randomizer seed's), a file made before kept as it is;
- the menu asks once a connection to restart with the room's file when it is made and is not the one played, and a file
  left connected connects again by itself (archipelago_connected.txt, cleared by Disconnect).

python -I -B tests/test_ap_seed.py
"""
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
fails = []


def check(cond, what):
    if not cond:
        fails.append(what)
        print("FAIL: " + what)


def main():
    sf = (ROOT / "host" / "save_files.h").read_text(encoding="utf-8")
    check("SAVE_MODE_VANILLA, SAVE_MODE_RANDO, SAVE_MODE_AP, SAVE_MODES" in sf and '{"", "randomizer", "archipelago"}' in sf,
          "save_files.h: no Archipelago mode in archipelago/")
    check("constexpr int kModes = 3," in (ROOT / "gpu" / "vk" / "save_file_rows.h").read_text(encoding="utf-8"), "save_file_rows.h: not three modes")
    mods = (ROOT / "host" / "mods.c").read_text(encoding="utf-8")
    check("hos_save_files_mode() != SAVE_MODE_RANDO && hos_save_files_mode() != SAVE_MODE_AP" in mods, "mods.c: an Archipelago file's seed not served")
    seed = (ROOT / "host" / "ap_seed.c").read_text(encoding="utf-8")
    check('{tool, "ap-build", patch, hos_romfs_dir, mods, "Triforce-AP", "--host", "hookshot", NULL}' in seed and "MoveFileA(made, kept)" in seed
          and '"%s%cseed", making, sep' in seed, "ap_seed.c: the slot's mod not built by ap-build for hookshot, or not kept as seed")
    check('"%s%cuser-%s", root, sep, key' in seed and "the room's file was made before" in seed and "HOS_AP_SLOT_PLAYING" in seed,
          "ap_seed.c: the room's file not user-<key>, or one made before made again")
    check("hos_save_files_pick(SAVE_MODE_AP, folder)" in seed, "ap_seed.c: the room's file not kept as the next start's")
    client = (ROOT / "host" / "ap_client.c").read_text(encoding="utf-8")
    check("hos_ap_seed_offer(cJSON_IsString(key) ? key->valuestring : NULL, ptext);" in client and "hos_ap_seed_forget();" in client,
          "ap_client.c: the slot's patch not handed to the file's maker")
    check("archipelago_connected.txt" in client and "flag_on() && hos_save_files_mode() == SAVE_MODE_AP" in client and "flag_set(0);" in client,
          "ap_client.c: an Archipelago file left connected does not connect again, or Disconnect does not stop it")
    net = (ROOT / "host" / "netplay.c").read_text(encoding="utf-8")
    check("return hos_ap_seed_state();" in net and "return hos_ap_seed_play(text, capacity);" in net, "netplay.c: the file's ops not handed over")
    menu = (ROOT / "gpu" / "vk" / "vk_menu.cpp").read_text(encoding="utf-8")
    check('{"Vanilla", "Rando", "Archipelago"}' in menu and '{"Archipelago", "A Randomizer slot in an Archipelago multiworld' in menu,
          "vk_menu.cpp: no Archipelago tab or card")
    check("kQuestionAp = 3" in menu and "af == HOS_AP_SLOT_READY && !asked" in menu and "HOS_NETPLAY_AP_PLAY" in menu
          and "Your Archipelago file for this room is ready. Restart with it now?" in menu, "vk_menu.cpp: the room's file not offered")
    check("char *ptext = json_exact(patch);" in client and '"%lld", (long long)d' in client,
          "ap_client.c: the patch written with cJSON's exponent form for large ids (OOTRR reads them as not numbers)")
    tp = ROOT / "third_party" / "archipelago"
    check((tp / "icon.png").is_file() and "MIT License" in (tp / "LICENSE").read_text() and (tp / "PROVENANCE.md").is_file(),
          "third_party/archipelago: no logo with its license")
    tool = (ROOT / "scripts" / "rando" / "ootrr_tool.py").read_text(encoding="utf-8")
    check("def place_ap_logo(game):" in tool and '("icon.png", "archipelago.png")' in tool and "place_ap_logo(game)" in tool,
          "ootrr_tool.py: the logo not put beside the game")
    check("void ap_logo_load()" in menu and "FilePicture& logo = i == 2 ? ap_logo : rando_logo;" in menu, "vk_menu.cpp: the Archipelago card has no logo")
    check('ap_tell("Generating multiworld save...",' in seed and 'ap_tell("Multiworld save ready.",' in seed and "ap_tell_failed(log);" in seed
          and "hos_save_share_say(HOS_SHARE_NOTICE, shown);" in seed and "void hos_ap_client_note(const char *text)" in client,
          "ap_seed.c: the player not told the room's save is being made, made, or not made")
    check('{tool, "seed-hash", patch, NULL}' in seed and '"%s%chash.txt", making, sep' in seed, "ap_seed.c: the room's file has no five icons")
    check("e->mode != SAVE_MODE_RANDO && e->mode != SAVE_MODE_AP" in (ROOT / "host" / "save_files.c").read_text(encoding="utf-8"),
          "save_files.c: an Archipelago file's icons not shown")
    patch = (ROOT / "scripts" / "rando" / "ootrr_patches" / "02-triforce-archipelago.patch").read_text(encoding="utf-8")
    check('Some("ootrr-ap-patch")' in patch and 'hash_art::ids(&format!("archipelago:{key}"))' in patch, "02 patch: seed-hash takes no Archipelago patch")
    check('af == HOS_AP_SLOT_MAKING ? "Generating save..." : af == HOS_AP_SLOT_READY ? "Restart to play"' in menu,
          "vk_menu.cpp: the Connect row does not say how the room's save goes")
    if fails:
        sys.exit(1)
    print("archipelago mode: the room's file made from its slot data, offered, served, connected again")
    print("PASS")


if __name__ == "__main__":
    main()
