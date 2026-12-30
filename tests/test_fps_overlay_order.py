"""The overlays (the start-up screen, the menu, the FPS counter) over the window's image: menu_record draws them with Dear ImGui
in one frame and one recording, the start-up screen under the menu and the counter over both; nothing at all (no ImGui frame,
no render pass, only ui::idle letting old textures go) while none shows (but one frame that bakes the glyphs after a resize), and no "0 FPS" over the start-up screen.

(Triforce) The FPS counter row's Full (opts.show_fps == 2) draws the performance overlay's panel in the counter's place, as
NX2navi's Full draws its panel alone: no counter then; with the options open the panel is drawn by draw_menu itself, over its
dim and under its pages (NX2navi keeps its panel under its menu's window). 0 and 1 are the row's Off and On, as before. A bug
capture's picture (bugshot_record) is taken before any of it is drawn, and not over the start-up screen. menu_record_image
(a still: a headless shot, tests/ui_preview.cpp's pictures) draws the same in the same order, with no bake, no capture and no
start-up screen.

python -I -B tests/test_fps_overlay_order.py [--cxx g++] [--source path/to/vk_menu.cpp]
Executes the real menu_record and menu_record_image with recording stubs; no GPU or game data.
"""
import argparse
import subprocess
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def block(text, marker):
    start = text.index(marker)
    end = text.index("{", start) + 1
    depth = 1
    while depth:
        depth += (text[end] == "{") - (text[end] == "}")
        end += 1
    return text[start:end]


# ((Triforce) what showing_now, draw_overlays and menu_record ask besides, none of it showing here: no benchmark, no N64 menu
# or TV, no C buttons, no rupees, no backdrop, the window's images not drawn on by pause_back_record
STUBS = r'''
struct MkwVkBench {};
MkwVkBench overlay_bench;
bool bench_now(MkwVkBench*) { return false; }
void draw_bench(ui::Ctx&, const MkwVkBench&) { calls += "x"; }
int radial_menu_n64_leaving(int*) { return 0; }
int menu_rstick_c() { return 0; }
int radial_menu_hud_play() { return 0; }
int radial_menu_n64_backdrop() { return 0; }
bool menu_n64_menu() { return false; }
constexpr int kN64Arts = 1;
void n64_art(int) {}
bool n64_warm_due() { return false; }
void n64_warm(ui::Ctx&) {}
bool mods_title_fading() { return false; }
bool vr_tip_now(bool) { return false; }   // ((Triforce VR, NetPlay, Archipelago) none of their notes here
bool net_note_now() { return false; }
bool ap_toasts_now() { return false; }
bool found_now() { return false; }   // ((Triforce) no item found, no Navi, no other players' fairies here
bool navi_now() { return false; }
int net_fairies(float*) { return 0; }
float net_fairy_at[16 * 5];
bool net_usable() { return false; }
struct HostStub { int (*netplay)(int, int, void*, int); };
HostStub* host = nullptr;
enum { HOS_NETPLAY_BLEED = 0, HOS_NETPLAY_DOWN };
void draw_vr_tip(ui::Ctx&) { calls += "1"; }
void draw_net_note(ui::Ctx&) { calls += "2"; }
void draw_ap_toasts(ui::Ctx&) { calls += "3"; }
void draw_navi_balloon(ui::Ctx&) { calls += "5"; }
void draw_found(ui::Ctx&) { calls += "6"; }
void draw_net_respawn(ui::Ctx&, int, int) { calls += "7"; }
bool tv_layer = false, tv_asked = false;
Showing tv_showing;
struct { std::vector<int> swap_images; bool offscreen = true; int swap_format = 0; } dev;
void pause_back_record(VkCommandBuffer, int, int, uint32_t, uint32_t) {}
namespace ui { void record_rest(VkCommandBuffer, uint32_t, uint32_t, uint32_t) { calls += "T"; } }
'''


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--cxx", default="g++")
    p.add_argument("--source", type=Path, default=ROOT / "gpu/vk/vk_menu.cpp")
    a = p.parse_args()
    src = a.source.read_text(encoding="utf-8")
    # ((Triforce) menu_record decides what shows (showing_now) and draws it in draw_overlays; the radial menus' own list (never
    # open here: radial_menu_open answers none) left out of it
    overlays = block(src, "void draw_overlays(")
    cut = overlays.index("    {   // ((Triforce) the radial menus and the D-pad's items in a list of their own")
    overlays = overlays[:cut] + overlays[overlays.index("    if (s.bench_on) {", cut):]
    # ((Triforce NetPlay) the other players' fairies (never here: net_fairies answers none) left out too
    f0 = overlays.index("    for (int i = 0; i < s.net_fairies; i++)")
    overlays = overlays[:f0] + overlays[overlays.index("net_fairy_at[i * 5 + 4], 2);", f0) + len("net_fairy_at[i * 5 + 4], 2);"):]
    fn = (block(src, "struct Showing {") + ";\n" + STUBS + block(src, "Showing showing_now() {") + "\n" + overlays + "\n" +
          block(src, "void menu_record(") + "\n" + block(src, "void menu_record_image("))
    fixture = r'''#include <algorithm>
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>
#define CHECK(x) do { if (!(x)) { std::fprintf(stderr, "FAIL:%d %s\n", __LINE__, #x); std::exit(1); } } while (0)
using VkCommandBuffer = int;
using VkImage = int;
using VkImageView = int;
struct { int show_fps = 0, hud_rupee = 0; } opts;
std::atomic<bool> open_now{false}, startup_on{false};
std::string calls;
// (what menu_record looks at besides: a notice at the foot of the screen and the game's own Options screen, neither here)
std::atomic<int64_t> game_options_ns{0};
int64_t embed_since = 0, notice_until = 0;
char notice_text[64] = "";
bool embed_allowed() { return true; }
bool game_options_shown() { return game_options_ns.load() != 0; }   // (menu_record_image's look at the game's Options screen)
void bugshot_record(VkCommandBuffer cmd, uint32_t index, uint32_t w, uint32_t h) { CHECK(cmd == 1 && index == 2 && w == 640 && h == 360); calls += "B"; }
bool can_draw = true;
bool tv_drawn = false, options_under_tv = false;   // ((Triforce) N64 Classic's TV: not drawn here
float ease_step = 0;
bool ease_live = false;   // (menu_record's frames step the easing; a still, menu_record_image, is drawn settled)
int64_t prof_now() { return 1000; }
// ((Triforce VR) the HUD panel's place of the counter's overlay)
float perf_rect[4];
// ((Triforce) the radial menus: never open here
int radial_menu_open(int* slot) { *slot = -1; return 0; }
int radial_menu_dpad_hud() { return 0; }   // ((Triforce) the D-pad's items: never shown here
int radial_menu_menu_page_now() { return -1; }
struct ImDrawList;   // ((Triforce) draw_overlays' list under the options, none here
namespace ui {
struct Ctx { ImDrawList* d = nullptr; };
bool begin(uint32_t, uint32_t) { calls += "b"; return can_draw; }
void idle() { calls += "i"; }
void record(VkCommandBuffer cmd, uint32_t index, uint32_t w, uint32_t h) { CHECK(cmd == 1 && index == 2 && w == 640 && h == 360); calls += "r"; }
void record_to(VkCommandBuffer cmd, VkImage image, VkImageView view, uint32_t w, uint32_t h) {   // (a still's: "R")
    CHECK(cmd == 1 && image == 3 && view == 4 && w == 640 && h == 360); calls += "R";
}
}
namespace mkwvk::rec {   // (RX_VK_RECORDER: the boundary before each Dear ImGui recording, logged as "d")
enum Bound { B_DIRECT };
void boundary(Bound) { calls += "d"; }
}
ui::Ctx ui_ctx(uint32_t, uint32_t) { return {}; }
ui::Ctx menu_ctx(uint32_t, uint32_t) { return {}; }
void prebake(const ui::Ctx&) { calls += "p"; }
bool resized = false;
bool prebake_needed(uint32_t, uint32_t) { return resized; }
void draw_startup(ui::Ctx&) { calls += "s"; }
void draw_menu(ui::Ctx&, bool perf_under) { calls += perf_under ? "M" : "m"; }   // ("M": with the Full panel under its pages)
void draw_fps(ui::Ctx&, bool under_banner) { calls += under_banner ? "F" : "f"; }
void draw_perf(ui::Ctx&) { calls += "P"; }
void draw_game_tab(ui::Ctx&) { calls += "g"; }
bool mods_list_fresh() { return false; }   // ((Triforce) no game list with the Mods entry under it here)
int page = 0;                              // ((Triforce) the menu's page: not the Mods entry's (kModsRowPage) here
constexpr int kModsRowPage = 9;
void draw_mods_row_shut(ui::Ctx&) { calls += "M"; }
void draw_notice(ui::Ctx&) { calls += "n"; }
int ach_notice = -1;                       // ((Triforce) no achievement earned here: its notice is tests/test_achievements.py's)
int64_t ach_notice_at = 0;
constexpr int64_t kAchNoticeMs = 4000;
void draw_ach_notice(ui::Ctx&) { calls += "a"; }
void draw_radial_menu(ui::Ctx&, int, int) { calls += "w"; }   // ((Triforce) never here: radial_menu_open answers none)
void draw_radial_dpad(ui::Ctx&, bool, bool = false) { calls += "d"; }   // ((Triforce) never here: radial_menu_dpad_hud answers no)
''' + fn + r'''
int main() {
    for (bool startup : {false, true}) for (int fps : {0, 1, 2}) for (bool menu : {false, true}) for (bool can : {true, false}) {
        opts.show_fps = fps;
        open_now = menu;
        startup_on = startup;
        can_draw = can;
        calls.clear();
        menu_record(1, 2, 640, 360);
        // (a bug capture's picture first, before any overlay is drawn; none of the start-up screen)
        const std::string shot = startup ? "" : "B";
        if (!startup && !fps && !menu) {   // (nothing shows: no ImGui frame at all, only the reaping; after a resize, one bake)
            CHECK(calls == shot + "i");
            calls.clear(), resized = true;
            menu_record(1, 2, 640, 360);
            CHECK(calls == shot + (can ? "bpdr" : "bi"));
            resized = false;
            continue;
        }
        if (!can) { CHECK(calls == shot + "b"); continue; }                    // (no ImGui here: nothing recorded)
        std::string want = shot + "bp";
        if (startup) want += "s";
        const bool full = fps == 2 && !startup;
        if (menu) want += full ? "M" : "m";   // (Full with the options open: the panel under them, drawn by draw_menu)
        else if (full) want += "P";           // (Full: the panel alone)
        if (fps && !startup && !full) want += menu ? "F" : "f";   // (the counter on On only: Full draws none)
        want += "dr";   // (the recorder boundary right before the recording)
        CHECK(calls == want);
    }
    // ((Triforce) the game's own Options screen with our header's tabs over it: the Full panel under them, the counter of On
    // under the header)
    game_options_ns = 999, embed_since = 1;
    for (int fps : {0, 1, 2}) {
        opts.show_fps = fps, open_now = false, startup_on = false, can_draw = true;
        calls.clear();
        menu_record(1, 2, 640, 360);
        CHECK(calls == std::string("Bbp") + (fps == 2 ? "Pg" : fps == 1 ? "gF" : "g") + "dr");
    }
    game_options_ns = 0, embed_since = 0;
    // ((Triforce) a still, menu_record_image: the same overlays in the same order (Full's panel in the counter's place, under
    // an open menu), no bake, no bug capture, no start-up screen; nothing at all while none shows)
    for (int fps : {0, 1, 2}) for (bool menu : {false, true}) for (bool can : {true, false}) for (bool tab : {false, true}) {
        opts.show_fps = fps, open_now = menu, startup_on = false, can_draw = can;
        game_options_ns = tab ? 999 : 0, embed_since = tab;
        calls.clear();
        menu_record_image(1, 3, 4, 640, 360);
        const bool game_tab = tab && !menu, full = fps == 2;
        if (!fps && !menu && !game_tab) { CHECK(calls.empty()); continue; }
        if (!can) { CHECK(calls == "b"); continue; }
        std::string want = "b";
        if (menu) want += full ? "M" : "m";
        else {
            if (full) want += "P";
            if (game_tab) want += "g";
        }
        if (fps && !full) want += menu || game_tab ? "F" : "f";
        CHECK(calls == want + "dR");
    }
    game_options_ns = 0, embed_since = 0;
    std::printf("PASS: one ImGui frame and recording for whatever shows, in order, nothing while nothing shows (a still's too)\n");
}
'''
    with tempfile.TemporaryDirectory(prefix="fps-overlay-") as tmp:
        cpp = Path(tmp) / "fixture.cpp"
        exe = Path(tmp) / "fixture"
        cpp.write_text(fixture, encoding="utf-8")
        subprocess.run([a.cxx, "-std=c++20", "-Wall", "-Wextra", "-Werror", str(cpp), "-o", str(exe)], check=True)
        subprocess.run([str(exe)], check=True)


if __name__ == "__main__":
    main()
