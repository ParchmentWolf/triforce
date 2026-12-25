/* (Triforce) The multiworld folder beside the game (multiworld\): what an Archipelago room needs of this game.

   - triforce.apworld: OOTRR's Archipelago world (MIT, the OOTRR team) with our patches (scripts/rando/ootrr_patches/
     02-triforce-archipelago.patch: its own game, Triforce, so it never stands in for the official OOTRR world; the slot's
     whole patch in its slot data), packed at the build (scripts/rando/ootrr_tool.py place_apworld). The room's host puts it in Archipelago's custom_worlds; a player needs nothing of Archipelago's.
   - <slot>.yaml: a player's file, made here when NetPlay's Archipelago page asks (HOS_OPT_AP_FILE_ASK): `name:` the page's
     Player, `game: Triforce`, and the Randomizer page's settings (randomizer_seed.json, written by the menu as for Generate:
     OOTRR's own skips and speedups there are off, the game's FasterQuest rows do them). Settings as the Triforce preset's (the
     02 patch's: OOTRR's defaults, those skips off) are `preset: triforce`, which a host generates with the apworld alone;
     others are OOTRR's settings string, which the host's Archipelago works out with the OOTRR app (host.yaml's
     triforce_options.ootrr_exe).
     OOTRR's `settings-string` (02 patch) makes both strings; the file goes to the room's host with the apworld.
   What became of it is told to the menu (HOS_OPT_AP_FILE_SAID) at the game's present, from here alone. */
#include "hos.h"
#include "hos_paths.h"
#include "../gpu/vk/vk_api.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

int rx_option(int id, int otherwise);
void rx_option_set(int id, int value);
int hos_rando_run(const char *const *argv, const char *log);   /* host/rando_seed.c */

enum { AP_PATH = MAX_PATH + 96 };
static volatile LONG file_state;

/* the game folder, with its separator at the end */
static int game_dir(char *out, size_t cap) {
    char path[MAX_PATH];
    const DWORD n = hos_game_path_a(path, MAX_PATH);
    char *slash = n ? (strrchr(path, 92) ? strrchr(path, 92) : strrchr(path, 47)) : NULL;
    if (!slash) return 0;
    slash[1] = 0;
    return snprintf(out, cap, "%s", path) < (int)cap;
}

/* the slot's name from connectors_options.ini (ap_player=), as a YAML value and a file name may hold it: its printable
   characters, those a file name cannot have as '_'. "" none */
static void slot_name(const char *game, char *name, size_t cap, char *file, size_t fcap) {
    char path[AP_PATH], line[256];
    name[0] = file[0] = 0;
    snprintf(path, sizeof path, "%sconnectors_options.ini", game);
    FILE *f = fopen(path, "rb");
    if (!f) return;
    while (fgets(line, sizeof line, f))
        if (!strncmp(line, "ap_player=", 10)) {
            size_t n = 0, k = 0;
            for (const char *p = line + 10; *p && *p != '\r' && *p != '\n'; p++) {
                const unsigned char ch = (unsigned char)*p;
                if (ch < 0x20 || ch == 0x7f || ch == '"' || ch == '\\') continue;
                if (n + 1 < cap) name[n++] = (char)ch;
                if (k + 1 < fcap) file[k++] = strchr("/\\:*?<>|", ch) || ch >= 0x80 ? '_' : (char)ch;
            }
            name[n] = file[k] = 0;
            while (n && name[n - 1] == ' ') name[--n] = 0;
        }
    fclose(f);
}

/* OOTRR's settings-string words in log: its string ("OOTRR..."), 1 when there */
static int string_of(const char *log, char *out, size_t cap) {
    char text[512];
    out[0] = 0;
    FILE *f = fopen(log, "rb");
    if (!f) return 0;
    while (fgets(text, sizeof text, f))
        if (!strncmp(text, "settings string: ", 17)) {
            snprintf(out, cap, "%s", text + 17);
            out[strcspn(out, "\r\n")] = 0;
        }
    fclose(f);
    return !strncmp(out, "OOTRR", 5);
}

static DWORD WINAPI make_file(void *unused) {
    (void)unused;
    char game[MAX_PATH], tool[AP_PATH], wanted[AP_PATH], dir[AP_PATH], log[AP_PATH], out[AP_PATH], name[64], file[64];
#ifdef _WIN32
    const char sep = '\\';
#else
    const char sep = '/';
#endif
    if (!game_dir(game, sizeof game)) return InterlockedExchange(&file_state, HOS_AP_FILE_FAILED), 0;
    slot_name(game, name, sizeof name, file, sizeof file);
    if (!name[0]) return InterlockedExchange(&file_state, HOS_AP_FILE_NO_NAME), 0;
    snprintf(tool, sizeof tool, "%srandomizer-tool%c%s", game, sep,
#ifdef _WIN32
             "ootrr.exe"
#else
             "ootrr"
#endif
    );
    snprintf(wanted, sizeof wanted, "%srandomizer_seed.json", game);
    snprintf(dir, sizeof dir, "%smultiworld", game);
    if (GetFileAttributesA(tool) == INVALID_FILE_ATTRIBUTES) return InterlockedExchange(&file_state, HOS_AP_FILE_NO_TOOL), 0;
    CreateDirectoryA(dir, NULL);
    snprintf(log, sizeof log, "%s%csettings-string.log", dir, sep);
    const char *argv[] = {tool, "settings-string", wanted, NULL};
    if (!hos_rando_run(argv, log)) {
        hos_log("archipelago: OOTRR could not make the settings string: its words are in %s", log);
        return InterlockedExchange(&file_state, HOS_AP_FILE_FAILED), 0;
    }
    char code[400], preset[400];
    if (!string_of(log, code, sizeof code)) return InterlockedExchange(&file_state, HOS_AP_FILE_FAILED), 0;
    const char *pv[] = {tool, "settings-string", "triforce", NULL};   /* (the Triforce preset's, to see whether these are it) */
    const int as_preset = hos_rando_run(pv, log) && string_of(log, preset, sizeof preset) && !strcmp(code, preset);
    FILE *f;
    snprintf(out, sizeof out, "%s%c%s.yaml", dir, sep, file);
    if (!(f = fopen(out, "wb"))) return InterlockedExchange(&file_state, HOS_AP_FILE_FAILED), 0;
    if (as_preset)
        fprintf(f, "# Triforce's Archipelago player file: give it to the room's host with triforce.apworld (this folder).\n"
                   "# The settings are this game's Randomizer page's: the Triforce preset, which the host needs nothing more for.\n"
                   "name: \"%s\"\n"
                   "game: Triforce\n"
                   "Triforce:\n"
                   "  preset: triforce\n", name);
    else
        fprintf(f, "# Triforce's Archipelago player file: give it to the room's host with triforce.apworld (this folder).\n"
                   "# The settings are this game's Randomizer page's, as OOTRR's settings string: the host's Archipelago works\n"
                   "# them out with the OOTRR app (host.yaml's triforce_options.ootrr_exe; a Triforce folder's randomizer-tool\n"
                   "# program will do). The Randomizer page at its defaults makes a file that needs nothing more.\n"
                   "name: \"%s\"\n"
                   "game: Triforce\n"
                   "Triforce:\n"
                   "  settings_string: \"%s\"\n", name, code);
    if (fclose(f)) return InterlockedExchange(&file_state, HOS_AP_FILE_FAILED), 0;
    hos_log("archipelago: player file %s made (%s)", out, as_preset ? "the Triforce preset" : code);
    InterlockedExchange(&file_state, HOS_AP_FILE_DONE);
    return 0;
}

/* host/nvn_native.c, at each present: the player file asked for (made on a thread), and what became of it told to the menu */
void hos_ap_files_frame(void) {
    static LONG told = HOS_AP_FILE_IDLE;
    const LONG now = InterlockedCompareExchange(&file_state, 0, 0);
    if (now != told) {
        told = now;
        rx_option_set(HOS_OPT_AP_FILE_SAID, (int)now);
    }
    if (now == HOS_AP_FILE_MAKING || rx_option(HOS_OPT_AP_FILE_ASK, 0) != 1) return;
    InterlockedExchange(&file_state, HOS_AP_FILE_MAKING);
    HANDLE t = CreateThread(NULL, 0, make_file, NULL, 0, NULL);
    if (!t) InterlockedExchange(&file_state, HOS_AP_FILE_FAILED);
    else CloseHandle(t);
}
