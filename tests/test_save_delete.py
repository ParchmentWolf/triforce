"""(Triforce) Save Select's Delete (gpu/vk/vk_menu.cpp, host/save_files.c, gpu/vk/save_file_rows.h; no game):

- X (the options' Apply key and button) on Save Select asks first: "Warning: You are about to delete the save file <the card's
  name>. Once this is done, the file cannot be recovered. Do you wish to continue?", Yes / No, No chosen first; B is No;
- the file the game plays is never deleted (its saves are open); Delete is listed on the prompt bar with the others;
- the host deletes a Vanilla file's saves alone (its listing kept, an empty file; File 1's folder's other files untouched) and
  another mode's whole folder (its listing gone), then names the files to the menu again, which empties its list first.

python -I -B tests/test_save_delete.py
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
    api = (ROOT / "gpu" / "vk" / "vk_api.h").read_text(encoding="utf-8")
    check("enum { HOS_OPT_FILES_DELETE = 187, HOS_OPT_FILES_DELETED = 188 };" in api, "vk_api.h: no Delete options")
    menu = (ROOT / "gpu" / "vk" / "vk_menu.cpp").read_text(encoding="utf-8")
    check('{ui::kApply, "Delete"}' in menu, "vk_menu.cpp: Delete not on Save Select's prompt bar")
    check('"Warning: You are about to delete the save file "' in menu and
          '". Once this is done, the file cannot be recovered. Do you wish to continue?"' in menu and '{"Yes", "No"}' in menu,
          "vk_menu.cpp: the warning's words or its Yes / No")
    check("files_del_ask = true, files_del_sel = 1, files_del_file = files_choice;" in menu and "files_del_name = save_files.names[files_choice];" in menu,
          "vk_menu.cpp: the question not for the card chosen, No not first, or not named as the card is")
    check("if (files_choice == save_files.current())" in menu and "else if (press[5] || (press[7] && files_del_sel == 1)) files_del_ask = false" in menu,
          "vk_menu.cpp: the file in play deletable, or B not No")
    check("files_delete.store(files_del_file + 1);" in menu and "if (value == HOS_FILES_DELETED_DONE) save_files.reset();" in menu,
          "vk_menu.cpp: the host not asked, or its list not emptied before it names the files again")
    rows = (ROOT / "gpu" / "vk" / "save_file_rows.h").read_text(encoding="utf-8")
    check("void reset() {" in rows, "save_file_rows.h: no reset")
    host = (ROOT / "host" / "save_files.c").read_text(encoding="utf-8")
    d = host[host.index("static int delete_entry("):host.index("static void files_delete(")]
    check('if (e->mode != SAVE_MODE_VANILLA) return remove_tree(e->dir);' in d and '{"save", "save-backup", "save-tx", "temp"}' in d
          and '{"save.lock", "triforce_card.txt"}' in d, "save_files.c: a Vanilla file not emptied of its saves alone, or another mode's not removed")
    check("builder" not in d and "achievements" not in d, "save_files.c: Delete reaches past a file's saves")
    f = host[host.index("static void files_delete("):]
    check("if (ask - 1 == entry_now)" in f and "HOS_FILES_DELETED_PLAYING" in f and "entries_list();" in f and "if (ok) name_files();" in f,
          "save_files.c: the file in play deleted, or the list not named again")
    check("files_delete(rx_option(HOS_OPT_FILES_DELETE, 0));" in host, "save_files.c: Delete not taken at the present")
    check("if (id == HOS_OPT_FILES_DELETE) return menu_take_file_delete();" in (ROOT / "gpu" / "vk" / "vk_replay.cpp").read_text(encoding="utf-8"),
          "vk_replay.cpp: Delete's ask not answered")
    if (ROOT / "host" / "ap_seed.c").is_file():   # ((Triforce) the Archipelago game mode's branches: its files too
        check("if (ok && e->mode == SAVE_MODE_AP)" in f and "hos_ap_seed_deleted(e->folder);" in f, "save_files.c: the connector not told an Archipelago file is gone")
        seed = (ROOT / "host" / "ap_seed.c").read_text(encoding="utf-8")
        check("void hos_ap_seed_deleted(const char *folder)" in seed and "InterlockedExchange(&file_state, HOS_AP_SLOT_NONE);" in seed,
              "ap_seed.c: a deleted room's file still offered")
    if fails:
        sys.exit(1)
    print("save select delete: asked first, never the file in play, Vanilla emptied, another mode's removed, the list named again")
    print("PASS")


if __name__ == "__main__":
    main()
