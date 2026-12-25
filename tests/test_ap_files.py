"""(Triforce) The multiworld folder (host/ap_files.c, scripts/rando/ootrr_tool.py place_apworld; no game, no Rust):

- the build packs OOTRR's Archipelago world, our patches applied, into <game>/multiworld/triforce.apworld (its own game, Triforce) with OOTRR's own
  tools/build_apworld.py, again only for another release or other patches; the program is put in place by a rename, so one
  still running does not stop the build;
- our patch puts the slot's whole patch in its slot data (the game builds its mod from the room, nothing downloaded), and
  OOTRR's settings-string makes a settings file a settings string;
- NetPlay's Archipelago page's Setting File (Export) writes the Randomizer page's settings, then asks the host (HOS_OPT_AP_FILE_ASK),
  which writes multiworld/<Player>.yaml with OOTRR's ap-yaml: name, game, every setting by name; and says what became of it;
- the apworld makes each slot's world itself from those settings (its Python port of OOTRR's logic, archipelago/ootrr/port,
  with the tables OOTRR's ap-port-data writes at the pack), so no host needs OOTRR.

python -I -B tests/test_ap_files.py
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
    tool = (ROOT / "scripts" / "rando" / "ootrr_tool.py").read_text(encoding="utf-8")
    check('MULTIWORLD_DIR = "multiworld"' in tool and "def place_apworld(" in tool and '"build_apworld.py"' in tool
          and 'out, mark = dest / "triforce.apworld", dest / "built_from.txt"' in tool and '"--name", "triforce"' in tool, "ootrr_tool.py: the apworld not packed into multiworld/")
    check("os.replace(made, out)" in tool and "os.replace(fresh, dest / program_name())" in tool and "put_program(built, dest)" in tool,
          "ootrr_tool.py: the apworld or the program not put in place by a rename")
    check(tool.count("place_apworld(") == 3, "ootrr_tool.py: the apworld not made after a build and after one kept")
    patch = (ROOT / "scripts" / "rando" / "ootrr_patches" / "02-triforce-archipelago.patch").read_text(encoding="utf-8")
    check('+            "patch": patch,' in patch, "02 patch: the slot's patch not in its slot data")
    check("# (Triforce) no player file: the slot's patch is in its slot data" in patch, "02 patch: a player file still written (archipelago.gg would offer it)")
    check('Some("settings-string") => slice_cmd::settings_string' in patch and "pub fn settings_string(" in patch,
          "02 patch: no settings-string command")
    host = (ROOT / "host" / "ap_files.c").read_text(encoding="utf-8")
    check('{tool, "settings-string", wanted, NULL}' in host and '"settings string: "' in host and '{tool, "ap-yaml", at, name, out, death_link(game) ? "--death-link" : NULL, NULL}' in host
          and 'snprintf(out, sizeof out, "%s%c%s.yaml", dir, sep, file);' in host, "ap_files.c: the player file not written by OOTRR's ap-yaml")
    check('Some("ap-yaml") => ap_port::yaml' in patch and '+    o.push_str(&format!("name: {}\\ngame: Ocarina of Time NX2\\nOcarina of Time NX2:\\n", yaml_text(name)));' in patch
          and '+        Value::Str(c) if c == "random" => "randomized".to_string(),' in patch, "02 patch: no ap-yaml, or it not the apworld's game and names")
    check('+GAME = "Ocarina of Time NX2"' in patch and '+PATCH_EXT = ".aptriforce"' in patch and 'no host.yaml group: no host runs OOTRR' in patch and "A slot's world is made here from its settings (port/)" in patch
          and '"game": "OOTRR",   # (Triforce)' in patch and '"game": "Ocarina of Time NX2"' in patch, "02 patch: the world not its own game, Triforce")
    check("+++ b/data/presets/triforce.json" in patch and '("triforce", include_str!' in patch and '"skip_tower_escape": false' in patch,
          "02 patch: no Triforce preset")
    check('!strncmp(line, "ap_player=", 10)' in host and "HOS_AP_FILE_NO_NAME" in host, "ap_files.c: the slot's name not read, or none not said")
    check("rx_option(HOS_OPT_AP_FILE_ASK, 0) != 1" in host and "rx_option_set(HOS_OPT_AP_FILE_SAID, (int)now);" in host,
          "ap_files.c: not asked by the menu, or the menu not told")
    nvn = (ROOT / "host" / "nvn_native.c").read_text(encoding="utf-8")
    check("hos_ap_files_frame();" in nvn, "nvn_native.c: the player file's frame not run")
    menu = (ROOT / "gpu" / "vk" / "vk_menu.cpp").read_text(encoding="utf-8")
    press = menu[menu.index("else if (press[7] && r.name == kApFile)"):][:400]
    check("rando_settings_write()" in press and "ap_file_ask.store(1)" in press, "vk_menu.cpp: Setting File does not write the settings, then ask")
    check("{TAB_NP_AP, kApFile," in menu and "if (id == HOS_OPT_AP_FILE_SAID)" in menu, "vk_menu.cpp: no Setting File row, or its word not taken")
    replay = (ROOT / "gpu" / "vk" / "vk_replay.cpp").read_text(encoding="utf-8")
    check("if (id == HOS_OPT_AP_FILE_ASK) return menu_take_ap_file_ask();" in replay, "vk_replay.cpp: the ask not answered")
    check("ap-export" not in host and "bundle" not in host and "stbi_" not in host and "base64" not in host,
          "ap_files.c: a world bundle still made into the file")
    check("+    bundle: TriforceBundle" not in patch and "+class TriforceBundle" not in patch, "02 patch: the apworld still takes a world bundle")
    check('Some("ap-port-data") => ap_port::port_all' in patch and '+    r = subprocess.run([a.ootrr, "ap-port-data", os.path.join(data, "port")])' in patch
          and "+++ b/archipelago/ootrr/port/prepare.py" in patch and "self.b = Bundle(port.make(values, f\"ap{self.multiworld.seed}p{self.player}\"))" in patch,
          "02 patch: the apworld does not make the slot's world itself")
    check("+OOTRROptions, KINDS = _dataclass()" in patch and "+    options_presets = option_presets()" in patch and '+AP_NAME: Dict[str, str] = {"random": "randomized"}' in patch,
          "02 patch: OOTRR's settings not the apworld's options, or its presets not option presets")
    check("+++ b/data/ap_models.json" in patch and '"Progressive Sword": "Kokiri Sword",' in patch and '"Progressive Bow": "Bow",' in patch
          and '"same_names": [' in patch and "+pub fn donor(d: &Data, game: &str, item: &str) -> Option<String> {" in patch,
          "02 patch: no table of the remake's own models for other games' items")
    check('"2 Ship 2 Harkinian (MM)"' in patch and '"Hero\'s Shield": "Hylian Shield",' in patch and '"Gilded Sword": "Biggoron Sword",' in patch,
          "02 patch: 2 Ship 2 Harkinian's items not given the remake's own models")
    check("+fn donor_parts(rf: &mut Romfs, work: &P, donor: &str) -> Res<Parts> {" in patch
          and "super::item::stage_models(rf, work, outs, &foreign, &forms, &models)" in patch and "+    pub games: BM<String, String>," in patch,
          "02 patch: other games' items not given the remake's own model")
    check('+    fields.append(("death_link", DeathLink))' in patch and '+            "death_link": bool(self.options.death_link.value),' in patch
          and '+    o.push_str(&format!("  death_link: {death}\\n"));' in patch, "02 patch: no Death Link option, slot data or player file line")
    client = (ROOT / "host" / "ap_client.c").read_text(encoding="utf-8")
    check('"Bounced"' in client and 'cJSON_AddStringToObject(cmd, "cmd", "Bounce");' in client and '"ConnectUpdate"' in client
          and 'cJSON_GetObjectItemCaseSensitive(sd, "death_link")' in client and '!strcmp(cmd, "deathlink")' in client,
          "ap_client.c: Death Link not joined, sent or taken")
    game = (ROOT / "host" / "ap_game.c").read_text(encoding="utf-8")
    check("oot_game_free_play() && !hos_oot_menu_front()" in game and "hos_oot_death_kill()" in game and "DEATH_ECHO_NS" in game,
          "ap_game.c: a death from the room not held till Link is in control, or ours sent back")
    death = (ROOT / "host" / "oot_death.c").read_text(encoding="utf-8")
    check("if (!has_fairy()) hos_ap_game_died();" in death and "int hos_oot_death_kill(void)" in death, "oot_death.c: Link's death not told to Death Link")
    check("kApDeathLink" in menu and '"ap_death_link="' in menu, "vk_menu.cpp: no Death Link row, or it not kept")
    sh = (ROOT / "scripts" / "linux" / "appimage.sh").read_text(encoding="utf-8")
    check(all('cp -a third_party/%s "$T/third_party/"' % d in sh for d in ("mbedtls", "cjson", "archipelago", "stb_image")),
          "appimage.sh: a library the Archipelago parts compile, or the logo, not in the image")
    if fails:
        sys.exit(1)
    print("multiworld: the apworld packed and makes each world itself, the player file every setting by name")
    print("PASS")


if __name__ == "__main__":
    main()
