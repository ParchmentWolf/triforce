// (Triforce) The Randomizer page's rows (Options > Gameplay > Game Modes > Randomizer): OOTRR's own settings, by their ids,
// made from OOTRR's settings list (scripts/rando/ootrr_settings.json, OOTRR v0.9.1) by scripts/rando/rando_rows.py: do not
// edit, run that again. Kept in randomizer_options.ini beside triforce_options.ini (vk_menu.cpp rando_ini_path, rr_<id>),
// told to the host as vk_api.h HOS_OPT_RANDO_BASE + their index. OOTRR: github.com/ootrando/ootrr, GPL-3.0-or-later.
#pragma once
#include <cstdio>

namespace rando_rows {
constexpr char kOotrrVersion[] = "v0.9.1";
constexpr int kCount = 113;   // (the rows below; HOS_OPT_RANDO_BASE + 0 to kCount - 1)
enum Kind { kChoice, kNumber };
/// A row's setting: its id, how its value is kept (a choice: its index among `ours`, the setting's values as OOTRR writes them;
/// a number: itself), its default
/// a number: itself), its default, and how OOTRR's settings file writes its value: 'b' true or false, 's' text, 'n' a number
struct Setting { const char* id; Kind kind; int n; const char* const* ours; int fallback; char json; };
inline const char* const ours0[] = {"false", "true"};
inline const char* tx0(int v) { static const char* const t[] = {"Off", "On"}; return t[v < 0 ? 0 : v > 1 ? 1 : v]; }
inline const char* const ours1[] = {"false", "true"};
inline const char* tx1(int v) { static const char* const t[] = {"Off", "On"}; return t[v < 0 ? 0 : v > 1 ? 1 : v]; }
inline const char* const ours2[] = {"false", "true"};
inline const char* tx2(int v) { static const char* const t[] = {"Don't Skip", "Skip"}; return t[v < 0 ? 0 : v > 1 ? 1 : v]; }
inline const char* const ours3[] = {"false", "true"};
inline const char* tx3(int v) { static const char* const t[] = {"Off", "On"}; return t[v < 0 ? 0 : v > 1 ? 1 : v]; }
inline const char* const ours4[] = {"vanilla", "classic"};
inline const char* tx4(int v) { static const char* const t[] = {"Vanilla", "Classic"}; return t[v < 0 ? 0 : v > 1 ? 1 : v]; }
inline const char* hn4(int v, int variant) { static const char* const t[] = {"Clear the Forest, Fire and Water Temples.", "Hold the Forest, Fire and Water Medallions."}; return variant <= 0 && v >= 0 && v < 2 && t[v][0] ? t[v] : nullptr; }
inline const char* const ours5[] = {"vanilla", "classic"};
inline const char* tx5(int v) { static const char* const t[] = {"Vanilla", "Classic"}; return t[v < 0 ? 0 : v > 1 ? 1 : v]; }
inline const char* hn5(int v, int variant) { static const char* const t[] = {"Clear the Forest Temple.", "Hold the Forest Medallion."}; return variant <= 0 && v >= 0 && v < 2 && t[v][0] ? t[v] : nullptr; }
inline const char* const ours6[] = {"vanilla", "dungeon", "remove", "any_dungeon", "overworld", "keysanity", "lacs_dungeons", "lacs_medallions", "regional"};
inline const char* tx6(int v) { static const char* const t[] = {"Vanilla", "Own Dungeon", "Start With", "Any Dungeon", "Overworld", "Anywhere", "LACS - Dungeon Rewards", "LACS - Medallions", "Same Region"}; return t[v < 0 ? 0 : v > 8 ? 8 : v]; }
inline const char* const ours9[] = {"open", "closed"};
inline const char* tx9(int v) { static const char* const t[] = {"Open", "Closed"}; return t[v < 0 ? 0 : v > 1 ? 1 : v]; }
inline const char* const ours10[] = {"false", "true"};
inline const char* tx10(int v) { static const char* const t[] = {"Off", "On"}; return t[v < 0 ? 0 : v > 1 ? 1 : v]; }
inline const char* const ours11[] = {"open", "closed"};
inline const char* tx11(int v) { static const char* const t[] = {"Open", "Closed"}; return t[v < 0 ? 0 : v > 1 ? 1 : v]; }
inline const char* hn11(int v, int variant) { static const char* const t[] = {"Open from the start. The castle visit is unchanged.", "Opens when you show Zelda's Letter to the guard."}; return variant <= 0 && v >= 0 && v < 2 && t[v][0] ? t[v] : nullptr; }
inline const char* const ours12[] = {"vanilla", "stones", "song", "open"};
inline const char* tx12(int v) { static const char* const t[] = {"Closed - Vanilla", "Closed - Classic", "Closed - Song Only", "Open"}; return t[v < 0 ? 0 : v > 3 ? 3 : v]; }
inline const char* const ours13[] = {"vanilla", "stones", "moat"};
inline const char* tx13(int v) { static const char* const t[] = {"Vanilla", "Classic", "Not Required"}; return t[v < 0 ? 0 : v > 2 ? 2 : v]; }
inline const char* hn13(int v, int variant) { static const char* const t[] = {"Clear Dodongo's Cavern and Jabu-Jabu's Belly.", "Hold all three Spiritual Stones.", "Zelda never escapes. The Ocarina of Time is in the moat from the start."}; return variant <= 0 && v >= 0 && v < 3 && t[v][0] ? t[v] : nullptr; }
inline const char* const ours14[] = {"false", "true"};
inline const char* tx14(int v) { static const char* const t[] = {"Off", "On"}; return t[v < 0 ? 0 : v > 1 ? 1 : v]; }
inline const char* const ours15[] = {"closed", "open"};
inline const char* tx15(int v) { static const char* const t[] = {"Closed", "Open"}; return t[v < 0 ? 0 : v > 1 ? 1 : v]; }
inline const char* const ours16[] = {"false", "true"};
inline const char* tx16(int v) { static const char* const t[] = {"Closed", "Open"}; return t[v < 0 ? 0 : v > 1 ? 1 : v]; }
inline const char* const ours17[] = {"normal", "fast", "open"};
inline const char* tx17(int v) { static const char* const t[] = {"Normal", "Fast", "Open"}; return t[v < 0 ? 0 : v > 2 ? 2 : v]; }
inline const char* const ours18[] = {"false", "true"};
inline const char* tx18(int v) { static const char* const t[] = {"Vanilla", "Repaired"}; return t[v < 0 ? 0 : v > 1 ? 1 : v]; }
inline const char* const ours19[] = {"vanilla", "medallions", "dungeons"};
inline const char* tx19(int v) { static const char* const t[] = {"Vanilla", "Medallions", "Dungeon rewards"}; return t[v < 0 ? 0 : v > 2 ? 2 : v]; }
inline const char* const ours22[] = {"true", "false"};
inline const char* tx22(int v) { static const char* const t[] = {"Skip", "Set Number"}; return t[v < 0 ? 0 : v > 1 ? 1 : v]; }
inline const char* const ours24[] = {"off", "dungeons"};
inline const char* tx24(int v) { static const char* const t[] = {"Off", "On"}; return t[v < 0 ? 0 : v > 1 ? 1 : v]; }
inline const char* const ours25[] = {"startwith", "vanilla", "dungeon", "any_dungeon", "keysanity", "regional"};
inline const char* tx25(int v) { static const char* const t[] = {"Start With", "Vanilla", "Own Dungeon", "Any Dungeon", "Anywhere", "Same Region"}; return t[v < 0 ? 0 : v > 5 ? 5 : v]; }
inline const char* const ours26[] = {"vanilla", "dungeon", "any_dungeon", "keysanity"};
inline const char* tx26(int v) { static const char* const t[] = {"Vanilla", "Own Dungeon", "Any Dungeon", "Anywhere"}; return t[v < 0 ? 0 : v > 3 ? 3 : v]; }
inline const char* const ours27[] = {"remove", "vanilla", "dungeon", "any_dungeon", "overworld", "keysanity", "regional"};
inline const char* tx27(int v) { static const char* const t[] = {"Start With", "Vanilla", "Own Dungeon", "Any Dungeon", "Overworld", "Anywhere", "Same Region"}; return t[v < 0 ? 0 : v > 6 ? 6 : v]; }
inline const char* const ours28[] = {"vanilla", "dungeons", "anywhere"};
inline const char* tx28(int v) { static const char* const t[] = {"Vanilla", "End of dungeons", "Anywhere"}; return t[v < 0 ? 0 : v > 2 ? 2 : v]; }
inline const char* const ours29[] = {"false", "true"};
inline const char* tx29(int v) { static const char* const t[] = {"Off", "On"}; return t[v < 0 ? 0 : v > 1 ? 1 : v]; }
inline const char* const ours30[] = {"off", "own", "anywhere"};
inline const char* tx30(int v) { static const char* const t[] = {"Vanilla", "Song locations", "Anywhere"}; return t[v < 0 ? 0 : v > 2 ? 2 : v]; }
inline const char* hn30(int v, int variant) { static const char* const t[] = {"Each song comes from its usual teacher.", "Songs are shuffled among the song teachers.", "Songs can be anywhere, and teachers can give any item."}; return variant <= 0 && v >= 0 && v < 3 && t[v][0] ? t[v] : nullptr; }
inline const char* const ours31[] = {"false", "true"};
inline const char* tx31(int v) { static const char* const t[] = {"Off", "On"}; return t[v < 0 ? 0 : v > 1 ? 1 : v]; }
inline const char* const ours32[] = {"false", "true"};
inline const char* tx32(int v) { static const char* const t[] = {"Off", "On"}; return t[v < 0 ? 0 : v > 1 ? 1 : v]; }
inline const char* const ours33[] = {"false", "true"};
inline const char* tx33(int v) { static const char* const t[] = {"Off", "On"}; return t[v < 0 ? 0 : v > 1 ? 1 : v]; }
inline const char* const ours34[] = {"false", "true"};
inline const char* tx34(int v) { static const char* const t[] = {"Off", "On"}; return t[v < 0 ? 0 : v > 1 ? 1 : v]; }
inline const char* const ours35[] = {"off", "matched"};
inline const char* tx35(int v) { static const char* const t[] = {"Off", "Everywhere"}; return t[v < 0 ? 0 : v > 1 ? 1 : v]; }
inline const char* const ours36[] = {"off", "all"};
inline const char* tx36(int v) { static const char* const t[] = {"Off", "Everywhere"}; return t[v < 0 ? 0 : v > 1 ? 1 : v]; }
inline const char* const ours37[] = {"false", "true"};
inline const char* tx37(int v) { static const char* const t[] = {"Off", "On"}; return t[v < 0 ? 0 : v > 1 ? 1 : v]; }
inline const char* const ours39[] = {"off", "shuffle", "deals_1", "deals_2", "deals_3", "deals_4", "random"};
inline const char* tx39(int v) { static const char* const t[] = {"Off", "0 Items", "1 Item", "2 Items", "3 Items", "4 Items", "Random"}; return t[v < 0 ? 0 : v > 6 ? 6 : v]; }
inline const char* const ours40[] = {"affordable", "cheap", "adult", "giant"};
inline const char* tx40(int v) { static const char* const t[] = {"Affordable", "Cheap", "Adult Wallet", "Giant's Wallet"}; return t[v < 0 ? 0 : v > 3 ? 3 : v]; }
inline const char* const ours41[] = {"false", "true"};
inline const char* tx41(int v) { static const char* const t[] = {"Off", "One-Time Sales"}; return t[v < 0 ? 0 : v > 1 ? 1 : v]; }
inline const char* const ours42[] = {"vanilla", "cheap", "fixed"};
inline const char* tx42(int v) { static const char* const t[] = {"Vanilla", "Cheap Balanced", "Fixed"}; return t[v < 0 ? 0 : v > 2 ? 2 : v]; }
inline const char* const ours44[] = {"off", "beans", "no_beans", "all"};
inline const char* tx44(int v) { static const char* const t[] = {"Off", "Bean Merchant Only", "All But Beans", "All"}; return t[v < 0 ? 0 : v > 3 ? 3 : v]; }
inline const char* const ours45[] = {"vanilla", "cheap", "fixed"};
inline const char* tx45(int v) { static const char* const t[] = {"Vanilla", "Cheap Balanced", "Fixed"}; return t[v < 0 ? 0 : v > 2 ? 2 : v]; }
inline const char* const ours47[] = {"vanilla", "cheap", "fixed"};
inline const char* tx47(int v) { static const char* const t[] = {"Vanilla", "Cheap Balanced", "Fixed"}; return t[v < 0 ? 0 : v > 2 ? 2 : v]; }
inline const char* const ours49[] = {"false", "true"};
inline const char* tx49(int v) { static const char* const t[] = {"Off", "On"}; return t[v < 0 ? 0 : v > 1 ? 1 : v]; }
inline const char* const ours50[] = {"false", "true"};
inline const char* tx50(int v) { static const char* const t[] = {"Off", "On"}; return t[v < 0 ? 0 : v > 1 ? 1 : v]; }
inline const char* const ours51[] = {"false", "true"};
inline const char* tx51(int v) { static const char* const t[] = {"Off", "On"}; return t[v < 0 ? 0 : v > 1 ? 1 : v]; }
inline const char* const ours52[] = {"false", "true"};
inline const char* tx52(int v) { static const char* const t[] = {"Off", "On"}; return t[v < 0 ? 0 : v > 1 ? 1 : v]; }
inline const char* const ours53[] = {"false", "true"};
inline const char* tx53(int v) { static const char* const t[] = {"Off", "On"}; return t[v < 0 ? 0 : v > 1 ? 1 : v]; }
inline const char* const ours54[] = {"false", "true"};
inline const char* tx54(int v) { static const char* const t[] = {"Off", "On"}; return t[v < 0 ? 0 : v > 1 ? 1 : v]; }
inline const char* const ours55[] = {"false", "true"};
inline const char* tx55(int v) { static const char* const t[] = {"Off", "On"}; return t[v < 0 ? 0 : v > 1 ? 1 : v]; }
inline const char* const ours56[] = {"true", "false"};
inline const char* tx56(int v) { static const char* const t[] = {"1", "5"}; return t[v < 0 ? 0 : v > 1 ? 1 : v]; }
inline const char* const ours57[] = {"off", "overworld", "dungeons", "all"};
inline const char* tx57(int v) { static const char* const t[] = {"Off", "Overworld only", "Dungeons only", "Everywhere"}; return t[v < 0 ? 0 : v > 3 ? 3 : v]; }
inline const char* hn57(int v, int variant) { static const char* const t[] = {"Original items.", "Only outside dungeons.", "Only inside dungeons.", "All of them."}; return variant <= 0 && v >= 0 && v < 4 && t[v][0] ? t[v] : nullptr; }
inline const char* const ours58[] = {"off", "overworld", "dungeons", "all"};
inline const char* tx58(int v) { static const char* const t[] = {"Off", "Overworld only", "Dungeons only", "Everywhere"}; return t[v < 0 ? 0 : v > 3 ? 3 : v]; }
inline const char* hn58(int v, int variant) { static const char* const t[] = {"Original items.", "Only outside dungeons.", "Only inside dungeons.", "All of them."}; return variant <= 0 && v >= 0 && v < 4 && t[v][0] ? t[v] : nullptr; }
inline const char* const ours59[] = {"off", "overworld", "dungeons", "all"};
inline const char* tx59(int v) { static const char* const t[] = {"Off", "Overworld only", "Dungeons only", "Everywhere"}; return t[v < 0 ? 0 : v > 3 ? 3 : v]; }
inline const char* hn59(int v, int variant) { static const char* const t[] = {"Original items.", "Only outside dungeons.", "Only inside dungeons.", "All of them."}; return variant <= 0 && v >= 0 && v < 4 && t[v][0] ? t[v] : nullptr; }
inline const char* const ours60[] = {"off", "overworld", "dungeons", "all"};
inline const char* tx60(int v) { static const char* const t[] = {"Off", "Overworld only", "Dungeons only", "Everywhere"}; return t[v < 0 ? 0 : v > 3 ? 3 : v]; }
inline const char* hn60(int v, int variant) { static const char* const t[] = {"Original items.", "Only outside dungeons.", "Only inside dungeons.", "All of them."}; return variant <= 0 && v >= 0 && v < 4 && t[v][0] ? t[v] : nullptr; }
inline const char* const ours61[] = {"false", "true"};
inline const char* tx61(int v) { static const char* const t[] = {"Off", "On"}; return t[v < 0 ? 0 : v > 1 ? 1 : v]; }
inline const char* const ours63[] = {"off", "stone", "medal", "any"};
inline const char* tx63(int v) { static const char* const t[] = {"No reward", "A Spiritual Stone", "A Medallion", "Either"}; return t[v < 0 ? 0 : v > 3 ? 3 : v]; }
inline const char* hn63(int v, int variant) { static const char* const t[] = {"None.", "A Spiritual Stone.", "A Medallion.", "Either one."}; return variant <= 0 && v >= 0 && v < 4 && t[v][0] ? t[v] : nullptr; }
inline const char* const ours64[] = {"false", "true"};
inline const char* tx64(int v) { static const char* const t[] = {"Off", "On"}; return t[v < 0 ? 0 : v > 1 ? 1 : v]; }
inline const char* const ours65[] = {"off", "story", "all"};
inline const char* tx65(int v) { static const char* const t[] = {"Vanilla", "Opening and credits", "All locks, fewer talks"}; return t[v < 0 ? 0 : v > 2 ? 2 : v]; }
inline const char* hn65(int v, int variant) { static const char* const t[] = {"Locked cutscenes stay locked.", "Also skip the opening and credits movies.", "Unlock them all, and cut a few long talks."}; return variant <= 0 && v >= 0 && v < 3 && t[v][0] ? t[v] : nullptr; }
inline const char* const ours66[] = {"false", "true"};
inline const char* tx66(int v) { static const char* const t[] = {"Off", "On"}; return t[v < 0 ? 0 : v > 1 ? 1 : v]; }
inline const char* const ours67[] = {"false", "true"};
inline const char* tx67(int v) { static const char* const t[] = {"Off", "On"}; return t[v < 0 ? 0 : v > 1 ? 1 : v]; }
inline const char* const ours68[] = {"false", "true"};
inline const char* tx68(int v) { static const char* const t[] = {"Off", "On"}; return t[v < 0 ? 0 : v > 1 ? 1 : v]; }
inline const char* const ours69[] = {"false", "true"};
inline const char* tx69(int v) { static const char* const t[] = {"Off", "On"}; return t[v < 0 ? 0 : v > 1 ? 1 : v]; }
inline const char* const ours70[] = {"false", "true"};
inline const char* tx70(int v) { static const char* const t[] = {"Off", "On"}; return t[v < 0 ? 0 : v > 1 ? 1 : v]; }
inline const char* const ours71[] = {"false", "true"};
inline const char* tx71(int v) { static const char* const t[] = {"Off", "On"}; return t[v < 0 ? 0 : v > 1 ? 1 : v]; }
inline const char* const ours72[] = {"false", "true"};
inline const char* tx72(int v) { static const char* const t[] = {"Off", "On"}; return t[v < 0 ? 0 : v > 1 ? 1 : v]; }
inline const char* const ours73[] = {"false", "true"};
inline const char* tx73(int v) { static const char* const t[] = {"Off", "On"}; return t[v < 0 ? 0 : v > 1 ? 1 : v]; }
inline const char* const ours74[] = {"false", "true"};
inline const char* tx74(int v) { static const char* const t[] = {"Off", "On"}; return t[v < 0 ? 0 : v > 1 ? 1 : v]; }
inline const char* const ours75[] = {"false", "true"};
inline const char* tx75(int v) { static const char* const t[] = {"Off", "On"}; return t[v < 0 ? 0 : v > 1 ? 1 : v]; }
inline const char* const ours76[] = {"false", "true"};
inline const char* tx76(int v) { static const char* const t[] = {"Off", "On"}; return t[v < 0 ? 0 : v > 1 ? 1 : v]; }
inline const char* const ours77[] = {"false", "true"};
inline const char* tx77(int v) { static const char* const t[] = {"Off", "On"}; return t[v < 0 ? 0 : v > 1 ? 1 : v]; }
inline const char* const ours78[] = {"off", "dungeons", "everywhere"};
inline const char* tx78(int v) { static const char* const t[] = {"Off", "Dungeons", "Dungeons and overworld"}; return t[v < 0 ? 0 : v > 2 ? 2 : v]; }
inline const char* hn78(int v, int variant) { static const char* const t[] = {"Off.", "Back to the dungeon entrance.", "Also Kokiri Forest as a child, or the Temple of Time as an adult."}; return variant <= 0 && v >= 0 && v < 3 && t[v][0] ? t[v] : nullptr; }
inline const char* const ours79[] = {"off", "speed", "jump"};
inline const char* tx79(int v) { static const char* const t[] = {"No effect", "Faster running", "Faster running and longer jumps"}; return t[v < 0 ? 0 : v > 2 ? 2 : v]; }
inline const char* hn79(int v, int variant) { static const char* const t[] = {"No effect.", "Run 1.5x faster.", "Run faster and jump further."}; return variant <= 0 && v >= 0 && v < 3 && t[v][0] ? t[v] : nullptr; }
inline const char* const ours80[] = {"false", "true"};
inline const char* tx80(int v) { static const char* const t[] = {"Off", "On"}; return t[v < 0 ? 0 : v > 1 ? 1 : v]; }
inline const char* const ours81[] = {"false", "true"};
inline const char* tx81(int v) { static const char* const t[] = {"Off", "On"}; return t[v < 0 ? 0 : v > 1 ? 1 : v]; }
inline const char* const ours82[] = {"false", "true"};
inline const char* tx82(int v) { static const char* const t[] = {"Off", "On"}; return t[v < 0 ? 0 : v > 1 ? 1 : v]; }
inline const char* const ours83[] = {"false", "true"};
inline const char* tx83(int v) { static const char* const t[] = {"Off", "On"}; return t[v < 0 ? 0 : v > 1 ? 1 : v]; }
inline const char* const ours86[] = {"normal", "double", "quadruple", "one_hit"};
inline const char* tx86(int v) { static const char* const t[] = {"Normal", "Double", "Quadruple", "One hit kills"}; return t[v < 0 ? 0 : v > 3 ? 3 : v]; }
inline const char* hn86(int v, int variant) { static const char* const t[] = {"Usual damage.", "Twice the damage.", "Four times the damage.", "Any hit kills. A bottled fairy still saves you."}; return variant <= 0 && v >= 0 && v < 4 && t[v][0] ? t[v] : nullptr; }
inline const char* const ours88[] = {"false", "true"};
inline const char* tx88(int v) { static const char* const t[] = {"Off", "On"}; return t[v < 0 ? 0 : v > 1 ? 1 : v]; }
inline const char* const ours89[] = {"false", "true"};
inline const char* tx89(int v) { static const char* const t[] = {"Off", "On"}; return t[v < 0 ? 0 : v > 1 ? 1 : v]; }
inline const char* const ours91[] = {"false", "true"};
inline const char* tx91(int v) { static const char* const t[] = {"Off", "On"}; return t[v < 0 ? 0 : v > 1 ? 1 : v]; }
inline const char* const ours92[] = {"off", "mild", "wild"};
inline const char* tx92(int v) { static const char* const t[] = {"Off", "Mild", "Wild"}; return t[v < 0 ? 0 : v > 2 ? 2 : v]; }
inline const char* hn92(int v, int variant) { static const char* const t[] = {"Usual size.", "0.75x to 1.5x.", "0.5x to 2.5x."}; return variant <= 0 && v >= 0 && v < 3 && t[v][0] ? t[v] : nullptr; }
inline const char* const ours93[] = {"false", "true"};
inline const char* tx93(int v) { static const char* const t[] = {"Off", "On"}; return t[v < 0 ? 0 : v > 1 ? 1 : v]; }
inline const char* const ours94[] = {"false", "true"};
inline const char* tx94(int v) { static const char* const t[] = {"Off", "On"}; return t[v < 0 ? 0 : v > 1 ? 1 : v]; }
inline const char* const ours95[] = {"false", "true"};
inline const char* tx95(int v) { static const char* const t[] = {"Off", "On"}; return t[v < 0 ? 0 : v > 1 ? 1 : v]; }
inline const char* const ours96[] = {"false", "true"};
inline const char* tx96(int v) { static const char* const t[] = {"Off", "On"}; return t[v < 0 ? 0 : v > 1 ? 1 : v]; }
inline const char* const ours97[] = {"false", "true"};
inline const char* tx97(int v) { static const char* const t[] = {"Off", "On"}; return t[v < 0 ? 0 : v > 1 ? 1 : v]; }
inline const char* const ours98[] = {"false", "true"};
inline const char* tx98(int v) { static const char* const t[] = {"Off", "On"}; return t[v < 0 ? 0 : v > 1 ? 1 : v]; }
inline const char* const ours99[] = {"false", "true"};
inline const char* tx99(int v) { static const char* const t[] = {"Off", "On"}; return t[v < 0 ? 0 : v > 1 ? 1 : v]; }
inline const char* const ours100[] = {"false", "true"};
inline const char* tx100(int v) { static const char* const t[] = {"Off", "On"}; return t[v < 0 ? 0 : v > 1 ? 1 : v]; }
inline const char* const ours101[] = {"false", "true"};
inline const char* tx101(int v) { static const char* const t[] = {"Off", "On"}; return t[v < 0 ? 0 : v > 1 ? 1 : v]; }
inline const char* const ours102[] = {"off", "three_quarters", "half"};
inline const char* tx102(int v) { static const char* const t[] = {"Off", "75%", "50%"}; return t[v < 0 ? 0 : v > 2 ? 2 : v]; }
inline const char* hn102(int v, int variant) { static const char* const t[] = {"Usual time.", "Three quarters of the time.", "Half the time."}; return variant <= 0 && v >= 0 && v < 3 && t[v][0] ? t[v] : nullptr; }
inline const char* const ours103[] = {"false", "true"};
inline const char* tx103(int v) { static const char* const t[] = {"Off", "On"}; return t[v < 0 ? 0 : v > 1 ? 1 : v]; }
inline const char* const ours104[] = {"false", "true"};
inline const char* tx104(int v) { static const char* const t[] = {"Off", "On"}; return t[v < 0 ? 0 : v > 1 ? 1 : v]; }
inline const char* const ours105[] = {"false", "true"};
inline const char* tx105(int v) { static const char* const t[] = {"Off", "On"}; return t[v < 0 ? 0 : v > 1 ? 1 : v]; }
inline const char* const ours106[] = {"false", "true"};
inline const char* tx106(int v) { static const char* const t[] = {"Off", "On"}; return t[v < 0 ? 0 : v > 1 ? 1 : v]; }
inline const char* const ours107[] = {"false", "true"};
inline const char* tx107(int v) { static const char* const t[] = {"Off", "On"}; return t[v < 0 ? 0 : v > 1 ? 1 : v]; }
inline const char* const ours108[] = {"false", "true"};
inline const char* tx108(int v) { static const char* const t[] = {"Off", "On"}; return t[v < 0 ? 0 : v > 1 ? 1 : v]; }
inline const char* const ours109[] = {"false", "true"};
inline const char* tx109(int v) { static const char* const t[] = {"Off", "On"}; return t[v < 0 ? 0 : v > 1 ? 1 : v]; }
inline const char* const ours110[] = {"false", "true"};
inline const char* tx110(int v) { static const char* const t[] = {"Off", "On"}; return t[v < 0 ? 0 : v > 1 ? 1 : v]; }
inline const char* const ours111[] = {"false", "true"};
inline const char* tx111(int v) { static const char* const t[] = {"Off", "On"}; return t[v < 0 ? 0 : v > 1 ? 1 : v]; }
inline const char* const ours112[] = {"false", "true"};
inline const char* tx112(int v) { static const char* const t[] = {"Off", "On"}; return t[v < 0 ? 0 : v > 1 ? 1 : v]; }
inline const char* tx_number(int v) { static thread_local char b[16]; snprintf(b, sizeof b, "%d", v); return b; }
inline int values[kCount > 0 ? kCount : 1] = {0, 0, 1, 0, 0, 0, 1, 9, 6, 1, 0, 1, 0, 2, 1, 0, 0, 0, 0, 0, 9, 6, 1, 6, 0, 2, 1, 2, 0, 0, 0, 1, 0, 0, 1, 0, 0, 0, 6, 0, 1, 0, 0, 10, 0, 0, 10, 0, 10, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 3, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 2, 0, 0, 0, 0, 0, 100, 100, 0, 100, 0, 0, 100, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
inline const Setting kSettings[kCount > 0 ? kCount : 1] = {
    {"full_wallets", kChoice, 2, ours0, 0, 'b'},
    {"plant_beans", kChoice, 2, ours1, 0, 'b'},
    {"skip_epona_race", kChoice, 2, ours2, 1, 'b'},
    {"night_skulls_suns_song", kChoice, 2, ours3, 0, 'b'},
    {"nocturne_trigger", kChoice, 2, ours4, 0, 's'},
    {"prelude_trigger", kChoice, 2, ours5, 0, 's'},
    {"shuffle_ganon_bosskey", kChoice, 9, ours6, 1, 's'},
    {"lacs_rewards", kNumber, 0, nullptr, 9, 'n'},
    {"lacs_medallions", kNumber, 0, nullptr, 6, 'n'},
    {"open_forest", kChoice, 2, ours9, 1, 's'},
    {"skip_child_zelda", kChoice, 2, ours10, 0, 'b'},
    {"open_kakariko", kChoice, 2, ours11, 1, 's'},
    {"door_of_time_condition", kChoice, 4, ours12, 0, 's'},
    {"door_of_time_escape", kChoice, 3, ours13, 2, 's'},
    {"door_of_time_song", kChoice, 2, ours14, 1, 'b'},
    {"zora_fountain", kChoice, 2, ours15, 0, 's'},
    {"jabu_open", kChoice, 2, ours16, 0, 'b'},
    {"gerudo_fortress", kChoice, 3, ours17, 0, 's'},
    {"gerudo_bridge_open", kChoice, 2, ours18, 0, 'b'},
    {"bridge", kChoice, 3, ours19, 0, 's'},
    {"bridge_rewards", kNumber, 0, nullptr, 9, 'n'},
    {"bridge_medallions", kNumber, 0, nullptr, 6, 'n'},
    {"skip_ganon_trials", kChoice, 2, ours22, 1, 'b'},
    {"trials", kNumber, 0, nullptr, 6, 'n'},
    {"shuffle_entrances", kChoice, 2, ours24, 0, 's'},
    {"shuffle_mapcompass", kChoice, 6, ours25, 2, 's'},
    {"shuffle_smallkeys", kChoice, 4, ours26, 1, 's'},
    {"shuffle_bosskeys", kChoice, 7, ours27, 2, 's'},
    {"shuffle_dungeon_rewards", kChoice, 3, ours28, 0, 's'},
    {"shuffle_silver_rupees", kChoice, 2, ours29, 0, 'b'},
    {"shuffle_songs", kChoice, 3, ours30, 0, 's'},
    {"song_harp_colors", kChoice, 2, ours31, 1, 'b'},
    {"shuffle_ocarinas", kChoice, 2, ours32, 0, 'b'},
    {"shuffle_kokiri_sword", kChoice, 2, ours33, 0, 'b'},
    {"shuffle_gerudo_card", kChoice, 2, ours34, 1, 'b'},
    {"shuffle_skulltulas", kChoice, 2, ours35, 0, 's'},
    {"shuffle_freestanding_items", kChoice, 2, ours36, 0, 's'},
    {"shuffle_ice_traps", kChoice, 2, ours37, 0, 'b'},
    {"ice_trap_count", kNumber, 0, nullptr, 6, 'n'},
    {"shuffle_shops", kChoice, 7, ours39, 0, 's'},
    {"shopsanity_prices", kChoice, 4, ours40, 1, 's'},
    {"shuffle_scrubs_a", kChoice, 2, ours41, 0, 'b'},
    {"scrub_prices", kChoice, 3, ours42, 0, 's'},
    {"scrub_price_fixed", kNumber, 0, nullptr, 10, 'n'},
    {"shuffle_merchants", kChoice, 4, ours44, 0, 's'},
    {"merchant_prices", kChoice, 3, ours45, 0, 's'},
    {"merchant_price_fixed", kNumber, 0, nullptr, 10, 'n'},
    {"fairy_prices", kChoice, 3, ours47, 0, 's'},
    {"fairy_price_fixed", kNumber, 0, nullptr, 10, 'n'},
    {"shuffle_treasure_reward", kChoice, 2, ours49, 0, 'b'},
    {"shuffle_potion_shop", kChoice, 2, ours50, 0, 'b'},
    {"shuffle_weird_egg", kChoice, 2, ours51, 1, 'b'},
    {"adult_trade_shuffle", kChoice, 2, ours52, 0, 'b'},
    {"shuffle_cows", kChoice, 2, ours53, 0, 'b'},
    {"shuffle_frog_songs", kChoice, 2, ours54, 0, 'b'},
    {"shuffle_frog_bug_heart", kChoice, 2, ours55, 0, 'b'},
    {"big_poe_one", kChoice, 2, ours56, 1, 'b'},
    {"shuffle_pots", kChoice, 4, ours57, 0, 's'},
    {"shuffle_crates", kChoice, 4, ours58, 0, 's'},
    {"shuffle_rocks", kChoice, 4, ours59, 0, 's'},
    {"shuffle_grass", kChoice, 4, ours60, 0, 's'},
    {"shuffle_beehives", kChoice, 2, ours61, 0, 'b'},
    {"starting_hearts", kNumber, 0, nullptr, 3, 'n'},
    {"start_reward", kChoice, 4, ours63, 0, 's'},
    {"skip_intro", kChoice, 2, ours64, 1, 'b'},
    {"skip_cutscenes", kChoice, 3, ours65, 0, 's'},
    {"faster_chests", kChoice, 2, ours66, 0, 'b'},
    {"skip_first_pickup_text", kChoice, 2, ours67, 0, 'b'},
    {"skip_area_intros", kChoice, 2, ours68, 0, 'b'},
    {"skip_mask_quest", kChoice, 2, ours69, 0, 'b'},
    {"anju_one_cucco", kChoice, 2, ours70, 0, 'b'},
    {"skulls_by_day", kChoice, 2, ours71, 0, 'b'},
    {"free_scarecrow", kChoice, 2, ours72, 0, 'b'},
    {"deku_bridge_safe", kChoice, 2, ours73, 0, 'b'},
    {"skip_tower_escape", kChoice, 2, ours74, 0, 'b'},
    {"owl_warps", kChoice, 2, ours75, 0, 'b'},
    {"faster_blocks", kChoice, 2, ours76, 0, 'b'},
    {"early_beds", kChoice, 2, ours77, 0, 'b'},
    {"navi_return", kChoice, 3, ours78, 2, 's'},
    {"bunny_hood", kChoice, 3, ours79, 0, 's'},
    {"disable_low_health_warnings", kChoice, 2, ours80, 0, 'b'},
    {"gossip_hints", kChoice, 2, ours81, 0, 'b'},
    {"chests_match_contents", kChoice, 2, ours82, 0, 'b'},
    {"scrub_hint_text", kChoice, 2, ours83, 0, 'b'},
    {"enemy_health", kNumber, 0, nullptr, 100, 'n'},
    {"enemy_damage", kNumber, 0, nullptr, 100, 'n'},
    {"damage_taken", kChoice, 4, ours86, 0, 's'},
    {"enemy_speed", kNumber, 0, nullptr, 100, 'n'},
    {"enemy_regen", kChoice, 2, ours88, 0, 'b'},
    {"enemy_backup", kChoice, 2, ours89, 0, 'b'},
    {"more_enemies", kNumber, 0, nullptr, 100, 'n'},
    {"enemy_randomizer", kChoice, 2, ours91, 0, 'b'},
    {"enemy_sizes", kChoice, 3, ours92, 0, 's'},
    {"enemy_sizes_health", kChoice, 2, ours93, 0, 'b'},
    {"enemies_respawn_sooner", kChoice, 2, ours94, 0, 'b'},
    {"enemy_gates", kChoice, 2, ours95, 0, 'b'},
    {"volvagia_roams", kChoice, 2, ours96, 0, 'b'},
    {"no_z_targeting", kChoice, 2, ours97, 0, 'b'},
    {"lose_heart_on_death", kChoice, 2, ours98, 0, 'b'},
    {"random_fuses", kChoice, 2, ours99, 0, 'b'},
    {"cucco_revenge", kChoice, 2, ours100, 0, 'b'},
    {"fireball_storms", kChoice, 2, ours101, 0, 'b'},
    {"shorter_timers", kChoice, 3, ours102, 0, 's'},
    {"no_heart_drops", kChoice, 2, ours103, 0, 'b'},
    {"no_ammo_drops", kChoice, 2, ours104, 0, 'b'},
    {"no_gossip_fairies", kChoice, 2, ours105, 0, 'b'},
    {"no_bottles_in_combat", kChoice, 2, ours106, 0, 'b'},
    {"no_dupe_items", kChoice, 2, ours107, 0, 'b'},
    {"fairy_helps_enemies", kChoice, 2, ours108, 0, 'b'},
    {"boss_minibosses", kChoice, 2, ours109, 0, 'b'},
    {"boss_minions", kChoice, 2, ours110, 0, 'b'},
    {"unbreakable_bowling_grass", kChoice, 2, ours111, 0, 'b'},
    {"harder_talon_cuccos", kChoice, 2, ours112, 0, 'b'},
};
}   // namespace rando_rows

// (the rows themselves, vk_menu.cpp's rows[]: its MENU_HEADING, tx_onoff, TAB_RANDO)
#define RANDO_ROWS \
    MENU_HEADING(TAB_RANDO, "Logic / Goal: Logic"), \
    {TAB_RANDO, "Full Wallets", &rando_rows::values[0], 0, 1, 1, tx_onoff, "Wallets start full, and every wallet upgrade comes full.", nullptr, false, true, -1, false, "rr_full_wallets"}, \
    {TAB_RANDO, "Skip Planting Beans", &rando_rows::values[1], 0, 1, 1, tx_onoff, "Every bean patch starts planted, so the adult bean platforms are there from the start. The Magic Bean is taken out of the item pool.", nullptr, false, true, -1, false, "rr_plant_beans"}, \
    {TAB_RANDO, "Skip Epona Race", &rando_rows::values[2], 0, 1, 1, rando_rows::tx2, "Epona's Song is enough to call Epona. No race against Ingo.", nullptr, false, true, -1, false, "rr_skip_epona_race"}, \
    {TAB_RANDO, "Night Gold Skulltulas expect Sun's Song", &rando_rows::values[3], 0, 1, 1, tx_onoff, "The logic won't expect night-only Gold Skulltulas until you have the Sun's Song.", nullptr, false, true, -1, false, "rr_night_skulls_suns_song"}, \
    {TAB_RANDO, "Nocturne Trigger", &rando_rows::values[4], 0, 1, 1, rando_rows::tx4, "What makes Kakariko burn and Sheik teach the Nocturne of Shadow. Untested in game.", rando_rows::hn4, false, true, -1, false, "rr_nocturne_trigger"}, \
    {TAB_RANDO, "Prelude Trigger", &rando_rows::values[5], 0, 1, 1, rando_rows::tx5, "What makes Sheik teach the Prelude of Light. Untested in game.", rando_rows::hn5, false, true, -1, false, "rr_prelude_trigger"}, \
    MENU_HEADING(TAB_RANDO, "Logic / Goal: Goal"), \
    {TAB_RANDO, "Ganon's Boss Key", &rando_rows::values[6], 0, 8, 1, rando_rows::tx6, "Where Ganon's Boss Key is.\n\nVanilla - Its usual spot.\n\nOwn dungeon - Anywhere in Ganon's Castle.\n\nStart with - You start with it.\n\nAny dungeon - Inside any dungeon.\n\nOverworld - Outside dungeons.\n\nAnywhere - Anywhere.\n\nTrigger - Given once you have the set number of Stones, Medallions, rewards, cleared dungeons, Skulltula tokens or Triforce Pieces.\n\nLACS - Dungeon Rewards - Zelda gives it in the Light Arrows Cutscene once you hold the set number of Stones and Medallions. Untested in game.\n\nLACS - Medallions - The same, counting only Medallions. Untested in game.\n\nSame Region - In Ganon's Castle or an area near it.", nullptr, false, true, -1, false, "rr_shuffle_ganon_bosskey"}, \
    {TAB_RANDO, "Rewards for the Light Arrows Cutscene", &rando_rows::values[7], 1, 9, 1, rando_rows::tx_number, "How many Stones and Medallions start the Light Arrows Cutscene.", nullptr, false, true, -1, false, "rr_lacs_rewards"}, \
    {TAB_RANDO, "Medallions for the Light Arrows Cutscene", &rando_rows::values[8], 1, 6, 1, rando_rows::tx_number, "How many Medallions start the Light Arrows Cutscene. Untested in game.", nullptr, false, true, -1, false, "rr_lacs_medallions"}, \
    MENU_HEADING(TAB_RANDO, "World: Area Access"), \
    {TAB_RANDO, "Kokiri Forest", &rando_rows::values[9], 0, 1, 1, rando_rows::tx9, "Open - The forest exit and the Deku Tree are open.\n\nClosed - They open with the story.\n\nSkip Zelda Meeting needs Open.", nullptr, false, true, -1, false, "rr_open_forest"}, \
    {TAB_RANDO, "Skip Zelda Meeting", &rando_rows::values[10], 0, 1, 1, tx_onoff, "Start after the castle visit. You get Zelda's and Impa's items right away, and the Kakariko gate is open. Needs Kokiri Forest set to Open.", nullptr, false, true, -1, false, "rr_skip_child_zelda"}, \
    {TAB_RANDO, "Kakariko Gate", &rando_rows::values[11], 0, 1, 1, rando_rows::tx11, "Whether the Kakariko gate to Death Mountain starts open.", rando_rows::hn11, false, true, -1, false, "rr_open_kakariko"}, \
    {TAB_RANDO, "Door of Time", &rando_rows::values[12], 0, 3, 1, rando_rows::tx12, "What opens the Door of Time. For the Closed choices, play the Song of Time at the altar once you meet the requirement.\n\nClosed - Vanilla - Clear Dodongo's Cavern and Jabu-Jabu's Belly.\n\nClosed - Classic - Hold all three Spiritual Stones.\n\nClosed - Song Only - Just play the Song of Time.\n\nOpen - The door is already open.", nullptr, false, true, -1, false, "rr_door_of_time_condition"}, \
    {TAB_RANDO, "Zelda's Escape", &rando_rows::values[13], 0, 2, 1, rando_rows::tx13, "When Zelda escapes and drops the Ocarina of Time in the moat. Used with Door of Time set to Open or Song Only.", rando_rows::hn13, false, true, -1, false, "rr_door_of_time_escape"}, \
    {TAB_RANDO, "Additionally requires Song of Time", &rando_rows::values[14], 0, 1, 1, tx_onoff, "On, play the Song of Time at the altar to open the door. Off, it opens by itself once you meet the requirement.", nullptr, false, true, -1, false, "rr_door_of_time_song"}, \
    {TAB_RANDO, "Zora's Fountain", &rando_rows::values[15], 0, 1, 1, rando_rows::tx15, "Closed - Show Ruto's Letter to King Zora as a child to move him.\n\nClosed as child - Only the child needs the letter. As an adult he has already moved.\n\nOpen - King Zora has already moved. Ruto's Letter is taken out of the item pool.", nullptr, false, true, -1, false, "rr_zora_fountain"}, \
    {TAB_RANDO, "Jabu-Jabu", &rando_rows::values[16], 0, 1, 1, rando_rows::tx16, "Closed - Jabu-Jabu needs a fish.\n\nOpen - Jabu-Jabu's mouth is already open.", nullptr, false, true, -1, false, "rr_jabu_open"}, \
    {TAB_RANDO, "Fortress Carpenters", &rando_rows::values[17], 0, 2, 1, rando_rows::tx17, "How many carpenters you rescue in Gerudo Fortress.\n\nNormal - All four.\n\nFast - Just one. The last rescue gives the Membership Card check.\n\nOpen - None. You start with the Membership Card, and its check is at the first jail cell.\n\nGerudo Fortress Keyrings need Normal.", nullptr, false, true, -1, false, "rr_gerudo_fortress"}, \
    {TAB_RANDO, "Gerudo Valley Bridge", &rando_rows::values[18], 0, 1, 1, rando_rows::tx18, "Vanilla - The Gerudo Valley bridge is broken until the carpenters are rescued.\n\nRepaired - The bridge is fixed from the start. Untested in game.", nullptr, false, true, -1, false, "rr_gerudo_bridge_open"}, \
    {TAB_RANDO, "Rainbow Bridge", &rando_rows::values[19], 0, 2, 1, rando_rows::tx19, "What opens the Rainbow Bridge to Ganon's Castle.\n\nVanilla - The Shadow and Spirit Medallions and the Light Arrows.\n\nAlways open - Nothing.\n\nStones - The set number of Spiritual Stones.\n\nMedallions - The set number of Medallions.\n\nDungeon rewards - The set number of Stones and Medallions together.\n\nDungeons - The set number of cleared dungeons (step into the blue warp).\n\nTokens - The set number of Skulltula tokens.\n\nGreg - Find Greg the Green Rupee.", nullptr, false, true, -1, false, "rr_bridge"}, \
    {TAB_RANDO, "Rewards for the bridge", &rando_rows::values[20], 0, 9, 1, rando_rows::tx_number, "How many Stones and Medallions open the bridge.", nullptr, false, true, -1, false, "rr_bridge_rewards"}, \
    {TAB_RANDO, "Medallions for the bridge", &rando_rows::values[21], 0, 6, 1, rando_rows::tx_number, "How many Medallions open the bridge.", nullptr, false, true, -1, false, "rr_bridge_medallions"}, \
    {TAB_RANDO, "Ganon's Trials", &rando_rows::values[22], 0, 1, 1, rando_rows::tx22, "Skip - No trials.\n\nSet Number - Clear the set number of trials, any of the six.", nullptr, false, true, -1, false, "rr_skip_ganon_trials"}, \
    {TAB_RANDO, "Ganon's Trials Count", &rando_rows::values[23], 0, 6, 1, rando_rows::tx_number, "How many of Ganon's six trials you need to clear.", nullptr, false, true, -1, false, "rr_trials"}, \
    MENU_HEADING(TAB_RANDO, "World: Entrances"), \
    {TAB_RANDO, "Shuffle Dungeon Entrances", &rando_rows::values[24], 0, 1, 1, tx_onoff, "Shuffle the dungeon entrances, including Bottom of the Well, Ice Cavern and Gerudo Training Ground. Ganon's Castle has its own option. Some dungeons also open to both ages.", nullptr, false, true, -1, false, "rr_shuffle_entrances"}, \
    MENU_HEADING(TAB_RANDO, "Dungeons: Dungeon Items"), \
    {TAB_RANDO, "Maps/Compasses", &rando_rows::values[25], 0, 5, 1, rando_rows::tx25, "Start with - You start with all of them.\n\nVanilla - Their usual spots.\n\nOwn dungeon - Inside their own dungeon.\n\nAny dungeon - Inside any dungeon.\n\nOverworld - Outside dungeons.\n\nAnywhere - Anywhere.\n\nSame Region - In their dungeon or a nearby area.", nullptr, false, true, -1, false, "rr_shuffle_mapcompass"}, \
    {TAB_RANDO, "Small Key Shuffle", &rando_rows::values[26], 0, 3, 1, rando_rows::tx26, "Start with - You start with all of them.\n\nVanilla - Their usual spots.\n\nOwn dungeon - Inside their own dungeon.\n\nAny dungeon - Inside any dungeon.\n\nOverworld - Outside dungeons.\n\nAnywhere - Anywhere.\n\nKeys found outside their own dungeon are coloured by dungeon.", nullptr, false, true, -1, false, "rr_shuffle_smallkeys"}, \
    {TAB_RANDO, "Boss Key Shuffle", &rando_rows::values[27], 0, 6, 1, rando_rows::tx27, "Start with - You start with all of them.\n\nVanilla - Their usual spots.\n\nOwn dungeon - Inside their own dungeon.\n\nAny dungeon - Inside any dungeon.\n\nOverworld - Outside dungeons.\n\nAnywhere - Anywhere.\n\nSame Region - In their dungeon or a nearby area.", nullptr, false, true, -1, false, "rr_shuffle_bosskeys"}, \
    {TAB_RANDO, "Dungeon Rewards", &rando_rows::values[28], 0, 2, 1, rando_rows::tx28, "Where the Spiritual Stones and Medallions are.\n\nVanilla - Each boss and Rauru give their usual one.\n\nEnd of dungeons - Shuffled among the bosses and Rauru.\n\nAnywhere - Anywhere, and the bosses and Rauru can give any item.", nullptr, false, true, -1, false, "rr_shuffle_dungeon_rewards"}, \
    MENU_HEADING(TAB_RANDO, "Dungeons: Silver Rupees"), \
    {TAB_RANDO, "Silver rupees", &rando_rows::values[29], 0, 1, 1, tx_onoff, "The silver rupees of five rooms become items: the Forest and Light Trials in Ganon's Castle, the Ice Cavern push block room, the Bottom of the Well basement and the Gerudo Training Ground slopes room. Each room has five Silver Rupee items that are found in chests anywhere, and the room opens when you have found all five. The spots where the silver rupees hung hold other rupees. Needs Chests shuffled, because the Silver Rupee items are only found in chests. Needs Return with Navi, because the Well basement door stays shut from inside until the fifth item. Experimental.", nullptr, false, true, -1, false, "rr_shuffle_silver_rupees"}, \
    MENU_HEADING(TAB_RANDO, "Shuffle: Items"), \
    {TAB_RANDO, "Songs", &rando_rows::values[30], 0, 2, 1, rando_rows::tx30, "Shuffle the songs taught by NPCs and Sheik. Scarecrow's Song stays where it is. Untested in game.", rando_rows::hn30, false, true, -1, false, "rr_shuffle_songs"}, \
    {TAB_RANDO, "Harp colour by song", &rando_rows::values[31], 0, 1, 1, tx_onoff, "Song items show Sheik's harp in the song's colour, so you can tell them apart. Untested in game.", nullptr, false, true, -1, false, "rr_song_harp_colors"}, \
    {TAB_RANDO, "Ocarina Shuffle", &rando_rows::values[32], 0, 1, 1, tx_onoff, "Put both Ocarinas in the item pool: Saria's gift and the one Zelda drops in the moat. Needs NPC rewards shuffled.", nullptr, false, true, -1, false, "rr_shuffle_ocarinas"}, \
    {TAB_RANDO, "Kokiri Sword Shuffle", &rando_rows::values[33], 0, 1, 1, tx_onoff, "Put the Kokiri Sword in the item pool. Needs overworld chests shuffled.", nullptr, false, true, -1, false, "rr_shuffle_kokiri_sword"}, \
    {TAB_RANDO, "Gerudo Membership Card", &rando_rows::values[34], 0, 1, 1, tx_onoff, "Put the Gerudo Membership Card in the item pool. The guard gives a random item instead.", nullptr, false, true, -1, false, "rr_shuffle_gerudo_card"}, \
    {TAB_RANDO, "Gold Skulltulas", &rando_rows::values[35], 0, 1, 1, rando_rows::tx35, "Off - Gold Skulltulas drop their tokens.\n\nDungeons - Gold Skulltulas in dungeons drop random items.\n\nOverworld - Gold Skulltulas outside dungeons drop random items.\n\nEverywhere - Every Gold Skulltula drops a random item.", nullptr, false, true, -1, false, "rr_shuffle_skulltulas"}, \
    {TAB_RANDO, "Freestanding Items", &rando_rows::values[36], 0, 1, 1, rando_rows::tx36, "Items lying on the ground. Pieces of Heart are always shuffled.\n\nOff - Only Pieces of Heart.\n\nDungeons - Inside dungeons.\n\nOverworld - Outside dungeons.\n\nEverywhere - All of them.", nullptr, false, true, -1, false, "rr_shuffle_freestanding_items"}, \
    {TAB_RANDO, "Ice Traps", &rando_rows::values[37], 0, 1, 1, tx_onoff, "Some junk items become Ice Traps that look like key items and freeze Link. The trap chests in the Spirit Temple, Gerudo Training Ground and Ganon's Castle become normal chests.", nullptr, false, true, -1, false, "rr_shuffle_ice_traps"}, \
    {TAB_RANDO, "Number of Ice Traps", &rando_rows::values[38], 1, 10, 1, rando_rows::tx_number, "How many junk items become Ice Traps.", nullptr, false, true, -1, false, "rr_ice_trap_count"}, \
    MENU_HEADING(TAB_RANDO, "Shuffle: Shops"), \
    {TAB_RANDO, "Shopsanity", &rando_rows::values[39], 0, 6, 1, rando_rows::tx39, "Off - Shops sell their usual items.\n\n0 Items - Shop items are shuffled between shops.\n\n1-4 Items - Also 1 to 4 special deals per shop.\n\nRandom - Also 0 to 4 special deals per shop.\n\nA special deal sells a random item once. Untested in game.", nullptr, false, true, -1, false, "rr_shuffle_shops"}, \
    {TAB_RANDO, "Shopsanity Prices", &rando_rows::values[40], 0, 3, 1, rando_rows::tx40, "What special deals cost.\n\nAffordable - 10 rupees each.\n\nCheap - Up to 95 rupees.\n\nAdult Wallet - Up to 500 rupees.\n\nGiant's Wallet - Up to 995 rupees.", nullptr, false, true, -1, false, "rr_shopsanity_prices"}, \
    {TAB_RANDO, "Shuffle Scrubs", &rando_rows::values[41], 0, 1, 1, rando_rows::tx41, "Off - Only the Hyrule Field grotto scrub.\n\nOne-Time Sales - Also the Death Mountain Crater scrub and the two Lost Woods upgrade scrubs.\n\nAll - Also the two ammo scrubs. Not built yet.", nullptr, false, true, -1, false, "rr_shuffle_scrubs_a"}, \
    {TAB_RANDO, "Scrubs Prices", &rando_rows::values[42], 0, 2, 1, rando_rows::tx42, "Vanilla - The usual price.\n\nCheap Balanced - 0 to 95 rupees.\n\nFixed - The price set below.\n\nBalanced, Range and Set By Wallet aren't built yet.", nullptr, false, true, -1, false, "rr_scrub_prices"}, \
    {TAB_RANDO, "Scrubs Fixed Price", &rando_rows::values[43], 0, 99, 1, rando_rows::tx_number, "What every shuffled scrub costs when Scrubs Prices is Fixed.", nullptr, false, true, -1, false, "rr_scrub_price_fixed"}, \
    {TAB_RANDO, "Shuffle Merchants", &rando_rows::values[44], 0, 3, 1, rando_rows::tx44, "Which merchants sell a random item.\n\nBean Merchant Only - The Bean Salesman.\n\nAll But Beans - Medigoron. Granny and the Carpet Salesman aren't built yet.\n\nAll - Both.\n\nThe Bean Salesman needs Skip Planting Beans on.", nullptr, false, true, -1, false, "rr_shuffle_merchants"}, \
    {TAB_RANDO, "Merchant Prices", &rando_rows::values[45], 0, 2, 1, rando_rows::tx45, "Vanilla - The usual price.\n\nCheap Balanced - 0 to 95 rupees.\n\nFixed - The price set below.\n\nBalanced, Range and Set By Wallet aren't built yet.", nullptr, false, true, -1, false, "rr_merchant_prices"}, \
    {TAB_RANDO, "Merchant Fixed Price", &rando_rows::values[46], 0, 99, 1, rando_rows::tx_number, "What every shuffled merchant charges when Merchant Prices is Fixed.", nullptr, false, true, -1, false, "rr_merchant_price_fixed"}, \
    {TAB_RANDO, "Great Fairy Prices", &rando_rows::values[47], 0, 2, 1, rando_rows::tx47, "What Great Fairies ask for.\n\nVanilla - Their usual offering.\n\nCheap Balanced - 0 to 95 rupees.\n\nFixed - The price set below.\n\nBalanced, Range and Set By Wallet aren't built yet. Untested in game.", nullptr, false, true, -1, false, "rr_fairy_prices"}, \
    {TAB_RANDO, "Great Fairy Fixed Price", &rando_rows::values[48], 0, 99, 1, rando_rows::tx_number, "What every Great Fairy asks when Great Fairy Prices is Fixed.", nullptr, false, true, -1, false, "rr_fairy_price_fixed"}, \
    MENU_HEADING(TAB_RANDO, "Shuffle: Rewards"), \
    {TAB_RANDO, "Treasure Chest Game reward", &rando_rows::values[49], 0, 1, 1, tx_onoff, "The Treasure Chest Game's Piece of Heart holds a random item. Only the first win gives it.", nullptr, false, true, -1, false, "rr_shuffle_treasure_reward"}, \
    {TAB_RANDO, "Market Potion Shop bottle and Red Potion", &rando_rows::values[50], 0, 1, 1, tx_onoff, "The Market Potion Shop's free bottle and Red Potion hold random items. Go as a child, by day, after meeting Zelda, carrying an empty bottle.", nullptr, false, true, -1, false, "rr_shuffle_potion_shop"}, \
    {TAB_RANDO, "Shuffle Weird Egg", &rando_rows::values[51], 0, 1, 1, tx_onoff, "The Weird Egg can be anywhere, and Malon gives a random item. You still need the egg's cucco to wake Talon. Not available with Skip Zelda Meeting.", nullptr, false, true, -1, false, "rr_shuffle_weird_egg"}, \
    {TAB_RANDO, "Adult trade quest checks", &rando_rows::values[52], 0, 1, 1, tx_onoff, "The ten adult trade items can be anywhere, and each trade gives a random item. Press A on the trade slot to switch between the trade items you hold.", nullptr, false, true, -1, false, "rr_adult_trade_shuffle"}, \
    {TAB_RANDO, "Shuffle Cows", &rando_rows::values[53], 0, 1, 1, tx_onoff, "Each of the eight cows gives a random item the first time you talk to it. Milk works as usual.", nullptr, false, true, -1, false, "rr_shuffle_cows"}, \
    {TAB_RANDO, "Zora's River frog songs", &rando_rows::values[54], 0, 1, 1, tx_onoff, "The Zora's River frogs give a random item for each song you play them.", nullptr, false, true, -1, false, "rr_shuffle_frog_songs"}, \
    {TAB_RANDO, "Zora's River frog bug game Heart Piece", &rando_rows::values[55], 0, 1, 1, tx_onoff, "The first win of the frogs' bug game gives a random item in place of the Piece of Heart.", nullptr, false, true, -1, false, "rr_shuffle_frog_bug_heart"}, \
    {TAB_RANDO, "Big Poe Target Count", &rando_rows::values[56], 0, 1, 1, rando_rows::tx56, "How many Big Poes the Poe collector wants.", nullptr, false, true, -1, false, "rr_big_poe_one"}, \
    MENU_HEADING(TAB_RANDO, "Experimental: Sanities"), \
    {TAB_RANDO, "Pots", &rando_rows::values[57], 0, 3, 1, rando_rows::tx57, "Pots, including flying pots, can hold random items. An item you don't pick up is gone for good, so save first. Untested in game.", rando_rows::hn57, false, true, -1, false, "rr_shuffle_pots"}, \
    {TAB_RANDO, "Crates", &rando_rows::values[58], 0, 3, 1, rando_rows::tx58, "Crates can hold random items. An item you don't pick up is gone for good, so save first. Untested in game.", rando_rows::hn58, false, true, -1, false, "rr_shuffle_crates"}, \
    {TAB_RANDO, "Small Rocks", &rando_rows::values[59], 0, 3, 1, rando_rows::tx59, "Small rocks can hold random items. Child and adult rocks are separate. An item you don't pick up is gone for good, so save first. Untested in game.", rando_rows::hn59, false, true, -1, false, "rr_shuffle_rocks"}, \
    {TAB_RANDO, "Grass", &rando_rows::values[60], 0, 3, 1, rando_rows::tx60, "Grass can hold random items. An item you don't pick up is gone for good, so save first. Untested in game.", rando_rows::hn60, false, true, -1, false, "rr_shuffle_grass"}, \
    {TAB_RANDO, "Beehives", &rando_rows::values[61], 0, 1, 1, tx_onoff, "The seven beehives in Kakariko's covered hole can hold random items. An item you don't pick up is gone for good, so save first. Untested in game.", nullptr, false, true, -1, false, "rr_shuffle_beehives"}, \
    MENU_HEADING(TAB_RANDO, "Starting inventory: Start"), \
    {TAB_RANDO, "Starting hearts", &rando_rows::values[62], 1, 20, 1, rando_rows::tx_number, "How many hearts you start with.", nullptr, false, true, -1, false, "rr_starting_hearts"}, \
    {TAB_RANDO, "Start with a reward", &rando_rows::values[63], 0, 3, 1, rando_rows::tx63, "Start with one random Spiritual Stone or Medallion. Its usual copy still exists.", rando_rows::hn63, false, true, -1, false, "rr_start_reward"}, \
    MENU_HEADING(TAB_RANDO, "Time savers: Cutscenes"), \
    {TAB_RANDO, "Skip the opening cutscenes", &rando_rows::values[64], 0, 1, 1, tx_onoff, "Skip the opening movie and the wake-up scene.", nullptr, false, true, -1, false, "rr_skip_intro"}, \
    {TAB_RANDO, "Skippable cutscenes", &rando_rows::values[65], 0, 2, 1, rando_rows::tx65, "Lets you skip cutscenes that are normally locked.", rando_rows::hn65, false, true, -1, false, "rr_skip_cutscenes"}, \
    {TAB_RANDO, "Faster item pickups", &rando_rows::values[66], 0, 1, 1, tx_onoff, "Shorter chest and item-get scenes. Big chests open like small ones.", nullptr, false, true, -1, false, "rr_faster_chests"}, \
    {TAB_RANDO, "Skip first pickup text", &rando_rows::values[67], 0, 1, 1, tx_onoff, "No \"You got X!\" box the first time you pick up rupees, hearts, ammo and the like.", nullptr, false, true, -1, false, "rr_skip_first_pickup_text"}, \
    {TAB_RANDO, "Skip area intros", &rando_rows::values[68], 0, 1, 1, tx_onoff, "Skip the scene that shows off an area the first time you enter it.", nullptr, false, true, -1, false, "rr_skip_area_intros"}, \
    MENU_HEADING(TAB_RANDO, "Time savers: Side quests"), \
    {TAB_RANDO, "Skip the mask trading quest", &rando_rows::values[69], 0, 1, 1, tx_onoff, "Every mask can be borrowed as soon as the Happy Mask Shop opens. Untested in game.", nullptr, false, true, -1, false, "rr_skip_mask_quest"}, \
    {TAB_RANDO, "Anju needs one cucco", &rando_rows::values[70], 0, 1, 1, tx_onoff, "Anju only needs one cucco in the pen.", nullptr, false, true, -1, false, "rr_anju_one_cucco"}, \
    {TAB_RANDO, "Skulltulas by day", &rando_rows::values[71], 0, 1, 1, tx_onoff, "Night-only Gold Skulltulas are out at any time.", nullptr, false, true, -1, false, "rr_skulls_by_day"}, \
    {TAB_RANDO, "Free Scarecrow's Song", &rando_rows::values[72], 0, 1, 1, tx_onoff, "Start with Scarecrow's Song. Take out the Ocarina at a scarecrow spot and Pierre appears.", nullptr, false, true, -1, false, "rr_free_scarecrow"}, \
    MENU_HEADING(TAB_RANDO, "Time savers: Dungeons"), \
    {TAB_RANDO, "Deku Tree bridge never breaks", &rando_rows::values[73], 0, 1, 1, tx_onoff, "The Deku Tree's wooden bridge never breaks. Untested in game.", nullptr, false, true, -1, false, "rr_deku_bridge_safe"}, \
    {TAB_RANDO, "Skip the tower escape", &rando_rows::values[74], 0, 1, 1, tx_onoff, "Skip the escape down Ganon's Tower and go straight to the Ganon fight. The Longshot isn't needed to finish.", nullptr, false, true, -1, false, "rr_skip_tower_escape"}, \
    MENU_HEADING(TAB_RANDO, "Time savers: Travel"), \
    {TAB_RANDO, "More owl rides", &rando_rows::values[75], 0, 1, 1, tx_onoff, "The Death Mountain and Lake Hylia owls fly you every time, and a new Kakariko owl flies you to Kokiri Forest. Child only.", nullptr, false, true, -1, false, "rr_owl_warps"}, \
    MENU_HEADING(TAB_RANDO, "Time savers: Puzzles"), \
    {TAB_RANDO, "Faster sliding blocks", &rando_rows::values[76], 0, 1, 1, tx_onoff, "Blocks slide twice as fast.", nullptr, false, true, -1, false, "rr_faster_blocks"}, \
    MENU_HEADING(TAB_RANDO, "Tweaks: Time of day"), \
    {TAB_RANDO, "Beds before Zelda", &rando_rows::values[77], 0, 1, 1, tx_onoff, "Beds let you sleep until morning or night before you meet Zelda.", nullptr, false, true, -1, false, "rr_early_beds"}, \
    MENU_HEADING(TAB_RANDO, "Tweaks: Link and Navi"), \
    {TAB_RANDO, "Return with Navi", &rando_rows::values[78], 0, 2, 1, rando_rows::tx78, "Call Navi with the D-pad to warp back to the dungeon entrance, Kokiri Forest as a child or the Temple of Time as an adult. Untested in game.", rando_rows::hn78, false, true, -1, false, "rr_navi_return"}, \
    {TAB_RANDO, "Bunny Hood effect", &rando_rows::values[79], 0, 2, 1, rando_rows::tx79, "The Bunny Hood makes Link faster, like in Majora's Mask.", rando_rows::hn79, false, true, -1, false, "rr_bunny_hood"}, \
    {TAB_RANDO, "Disable low-health warnings", &rando_rows::values[80], 0, 1, 1, tx_onoff, "Turn off the low-health beep, the flashing hearts and Link's tired look.", nullptr, false, true, -1, false, "rr_disable_low_health_warnings"}, \
    MENU_HEADING(TAB_RANDO, "Hints"), \
    {TAB_RANDO, "Gossip stone hints", &rando_rows::values[81], 0, 1, 1, tx_onoff, "Gossip stones tell you where important items are. No Mask of Truth needed.", nullptr, false, true, -1, false, "rr_gossip_hints"}, \
    {TAB_RANDO, "Chest size matches contents", &rando_rows::values[82], 0, 1, 1, tx_onoff, "Big chests hold important items, small chests hold the rest. Untested in game.", nullptr, false, true, -1, false, "rr_chests_match_contents"}, \
    {TAB_RANDO, "Scrub Hint Text", &rando_rows::values[83], 0, 1, 1, tx_onoff, "Shuffled scrubs say what they really sell, not Mystery Item.", nullptr, false, true, -1, false, "rr_scrub_hint_text"}, \
    MENU_HEADING(TAB_RANDO, "Difficulty: Enemies"), \
    {TAB_RANDO, "Enemy health", &rando_rows::values[84], 50, 500, 1, rando_rows::tx_number, "Enemy and boss health, from 0.5x to 5x.", nullptr, false, true, -1, false, "rr_enemy_health"}, \
    {TAB_RANDO, "Enemy damage", &rando_rows::values[85], 50, 500, 1, rando_rows::tx_number, "How hard enemies hit, from 0.5x to 5x.", nullptr, false, true, -1, false, "rr_enemy_damage"}, \
    {TAB_RANDO, "Damage Link takes", &rando_rows::values[86], 0, 3, 1, rando_rows::tx86, "How much damage Link takes. Stacks with Enemy damage.", rando_rows::hn86, false, true, -1, false, "rr_damage_taken"}, \
    {TAB_RANDO, "Enemy speed", &rando_rows::values[87], 75, 200, 1, rando_rows::tx_number, "How fast enemies move, from 0.75x to 2x. Most enemies ignore it so far.", nullptr, false, true, -1, false, "rr_enemy_speed"}, \
    {TAB_RANDO, "Enemies regen health", &rando_rows::values[88], 0, 1, 1, tx_onoff, "Enemies heal if you stop hitting them.", nullptr, false, true, -1, false, "rr_enemy_regen"}, \
    {TAB_RANDO, "Enemies call for backup", &rando_rows::values[89], 0, 1, 1, tx_onoff, "An enemy you fight too long calls in one weaker helper.", nullptr, false, true, -1, false, "rr_enemy_backup"}, \
    {TAB_RANDO, "More enemies", &rando_rows::values[90], 100, 1000, 1, rando_rows::tx_number, "More enemies in each area, up to 10x, with new kinds from 5x. Towns and boss rooms are left alone.", nullptr, false, true, -1, false, "rr_more_enemies"}, \
    {TAB_RANDO, "Enemy randomizer", &rando_rows::values[91], 0, 1, 1, tx_onoff, "Enemies are swapped for other kinds.", nullptr, false, true, -1, false, "rr_enemy_randomizer"}, \
    {TAB_RANDO, "Random enemy sizes (not working yet)", &rando_rows::values[92], 0, 2, 1, rando_rows::tx92, "Enemies get random sizes. Not working yet.", rando_rows::hn92, false, true, -1, false, "rr_enemy_sizes"}, \
    {TAB_RANDO, "Health follows size (not working yet)", &rando_rows::values[93], 0, 1, 1, tx_onoff, "Bigger enemies get more health. Not working yet.", nullptr, false, true, -1, false, "rr_enemy_sizes_health"}, \
    {TAB_RANDO, "Enemies respawn sooner", &rando_rows::values[94], 0, 1, 1, tx_onoff, "Beaten enemies come back when you leave a room and return. Untested in game.", nullptr, false, true, -1, false, "rr_enemies_respawn_sooner"}, \
    {TAB_RANDO, "Enemies block the way", &rando_rows::values[95], 0, 1, 1, tx_onoff, "Barriers block ten narrow paths until you beat their guards. Off with shuffled entrances.", nullptr, false, true, -1, false, "rr_enemy_gates"}, \
    {TAB_RANDO, "Volvagia roams Hyrule Field (Functional WIP)", &rando_rows::values[96], 0, 1, 1, tx_onoff, "As an adult, Volvagia flies around Hyrule Field and breathes fire at you. Work in progress. Untested in game.", nullptr, false, true, -1, false, "rr_volvagia_roams"}, \
    MENU_HEADING(TAB_RANDO, "Difficulty: Player"), \
    {TAB_RANDO, "No Z-targeting", &rando_rows::values[97], 0, 1, 1, tx_onoff, "You can't lock on to enemies.", nullptr, false, true, -1, false, "rr_no_z_targeting"}, \
    {TAB_RANDO, "Lose heart on death", &rando_rows::values[98], 0, 1, 1, tx_onoff, "Each game over costs a heart container, down to three.", nullptr, false, true, -1, false, "rr_lose_heart_on_death"}, \
    {TAB_RANDO, "Random fuses", &rando_rows::values[99], 0, 1, 1, tx_onoff, "Bombs, Bombchus and lit Deku Sticks get random fuse times.", nullptr, false, true, -1, false, "rr_random_fuses"}, \
    MENU_HEADING(TAB_RANDO, "Difficulty: Environment"), \
    {TAB_RANDO, "Short-Tempered Cuccos", &rando_rows::values[100], 0, 1, 1, tx_onoff, "Hit a Cucco once and the whole flock attacks.", nullptr, false, true, -1, false, "rr_cucco_revenge"}, \
    {TAB_RANDO, "Fireball storms", &rando_rows::values[101], 0, 1, 1, tx_onoff, "Fireballs rain down in parts of Hyrule Field, the desert, Death Mountain Trail and the castle garden.", nullptr, false, true, -1, false, "rr_fireball_storms"}, \
    {TAB_RANDO, "Shorter timers", &rando_rows::values[102], 0, 2, 1, rando_rows::tx102, "Timed switches and torches give you less time. Eye switches are untested.", rando_rows::hn102, false, true, -1, false, "rr_shorter_timers"}, \
    MENU_HEADING(TAB_RANDO, "Difficulty: Drops and healing"), \
    {TAB_RANDO, "No heart drops", &rando_rows::values[103], 0, 1, 1, tx_onoff, "Enemies, pots and grass never drop hearts.", nullptr, false, true, -1, false, "rr_no_heart_drops"}, \
    {TAB_RANDO, "Limited ammo", &rando_rows::values[104], 0, 1, 1, tx_onoff, "Enemies, pots and grass never drop ammo, except in some boss fights. Untested in game.", nullptr, false, true, -1, false, "rr_no_ammo_drops"}, \
    {TAB_RANDO, "No gossip fairies", &rando_rows::values[105], 0, 1, 1, tx_onoff, "Gossip stones don't give fairies.", nullptr, false, true, -1, false, "rr_no_gossip_fairies"}, \
    {TAB_RANDO, "No bottles during combat", &rando_rows::values[106], 0, 1, 1, tx_onoff, "No bottles during battles or boss fights. A bottled fairy still revives you.", nullptr, false, true, -1, false, "rr_no_bottles_in_combat"}, \
    {TAB_RANDO, "No dupe items", &rando_rows::values[107], 0, 1, 1, tx_onoff, "Two bottles can't hold the same thing.", nullptr, false, true, -1, false, "rr_no_dupe_items"}, \
    {TAB_RANDO, "Fairies help enemies too", &rando_rows::values[108], 0, 1, 1, tx_onoff, "Using a fairy heals every awake enemy and boss too.", nullptr, false, true, -1, false, "rr_fairy_helps_enemies"}, \
    MENU_HEADING(TAB_RANDO, "Difficulty: Boss fights"), \
    {TAB_RANDO, "Bosses spawn minibosses", &rando_rows::values[109], 0, 1, 1, tx_onoff, "A Stalfos or Dinolfos joins some boss fights. Only tested with Gohma and Phantom Ganon.", nullptr, false, true, -1, false, "rr_boss_minibosses"}, \
    {TAB_RANDO, "Bosses spawn minions", &rando_rows::values[110], 0, 1, 1, tx_onoff, "Bosses bring Keese, Biri or Baby Dodongos. Only tested with Gohma and Phantom Ganon.", nullptr, false, true, -1, false, "rr_boss_minions"}, \
    MENU_HEADING(TAB_RANDO, "Difficulty: Minigames"), \
    {TAB_RANDO, "Unbreakable Bombchu Bowling grass", &rando_rows::values[111], 0, 1, 1, tx_onoff, "Bombchu Bowling grass can't be broken.", nullptr, false, true, -1, false, "rr_unbreakable_bowling_grass"}, \
    {TAB_RANDO, "Harder cucco game at Lon Lon Ranch", &rando_rows::values[112], 0, 1, 1, tx_onoff, "Talon's cucco game has more cuccos and only 20 seconds.", nullptr, false, true, -1, false, "rr_harder_talon_cuccos"}, \

