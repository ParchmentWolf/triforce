/* (Triforce) FasterQuest's Skips that are the game's own "already seen" flags (gpu/vk/vk_api.h HOS_OPT_SKIP_AREA_INTROS,
   HOS_OPT_SKIP_TUTORIALS, HOS_OPT_SKIP_FIRST_PICKUP, and HOS_OPT_SKIP_STORY's plain cuts). The scenes they skip give nothing: each is played only while its flag is
   clear, so with a row on its flags are set twice a second while a save plays (host/hos_main.c oot_inventory_refresh), through
   the game's own SetBool (hos_oot_flag_named_set): saved with the save, as the scene would have left them. A row switched off
   sets nothing more; what it set stays set, as the scenes themselves would have. The lists are the ones OOTRR's settings set at
   a new game (github.com/ootrando/ootrr v0.9.1, MIT: area_intros.rs, no_tutorials.rs, first_pickups.rs), here written as the
   save plays instead, so each takes the moment a row is switched on.

   - Area intros: each look round's HavePlayedEvent.<event>. The look round also shows the area's name, which marks it visited
     (IsVisitLocation.<area>, the N64 menu's map shows it): that is set once Link is in the area, not before.
   - Tutorials: every action guide's ActionGuide_IsEnd.<guide>, and Navi's two Hylian Shield hints.
   - First pickup text: each pickup's HavePlayedGetEvent.<item>. The first nuts, sticks, seeds, arrows and bombs Link picks up
     give him their bag as their first time box plays, so theirs are set only once he has the bag. */
#include "hos.h"
#include "../gpu/vk/vk_api.h"
#include <stdio.h>
#include <string.h>

int rx_option(int id, int otherwise);
int hos_oot_flag_named(Ctx *c, const char *name);
int hos_oot_flag_named_set(Ctx *c, const char *name, int on);
int hos_oot_discord_map(char *out, size_t cap);

/* (each look round and the area it shows, NULL a dungeon entrance's that is no place of the map) */
static const struct { const char *event, *area; } kIntros[] = {
    {"Dm_DeathMtTrail_0000", "DeathMountainTrail"}, {"Dm_DeathMtCrater_0000", "DeathMountainCrater"},
    {"Dm_DeathMtCrater_0000_FromTop", NULL},        {"Dm_DodongoCave_0000", "DodongoCavern"},
    {"Dm_FireTemple_0000", NULL},                   {"Dm_GanonCastle_0000", "GanonCastle"},
    {"Dm_InsideGanonCastle_0000", NULL},            {"Dm_GerudoValley_0000", "GerudoValley"},
    {"Dm_Gerudo_0000", "GerudoFortress"},           {"Dm_Goron_0000", "GoronCity"},
    {"Dm_Graveyard_0000", "Graveyard"},             {"Dm_HrlCastle_0000", "HyruleCastle"},
    {"Dm_Kakariko_0000", "KakarikoVillage"},        {"Dm_LakeHrl_0000", "LakeHylia"},
    {"Dm_SacredForest_0000", NULL},                 {"Dm_ZoraFountain_0000", "ZoraFountain"},
    {"Goto_FireTemple", "FireTemple"},              {"Goto_GerudoTrainingGround", "GerudoTrainingGround"},
    {"Goto_IceCave", "IceCavern"},                  {"Goto_KakarikoWells", "BottomOfTheWell"},
    {"Goto_SacredForest", "SacredForestMeadow"},    {"Goto_ShadowTemple", "ShadowTemple"},
    {"Goto_SpritTemple", "SpiritTemple"},           {"Goto_WaterTemple", "WaterTemple"},
    {"Goto_ZoraRiver", "ZoraRiver"},
};
static const char *const kGuides[] = {
    "ActivationAmiibo", "AgonyStone", "AlarmCucco", "Amiibo", "Backflip", "Bomb", "Bombchu", "Boomerang", "BootShortcut",
    "Bottle", "Bow", "DekuNut", "DekuStick", "DinFire", "EquipmentMenu", "EquipmentMenuForBoot", "EquipmentMenuForHeadArmor",
    "FaroreWind", "FireArrow", "FishingRod", "GoronGauntlet", "Hammer", "HeadShortcut", "Hookshot", "HorizontalSlash",
    "IceArrow", "ItemMenu", "ItemShortcut", "JumpSlash", "LightArrow", "LockOn", "LockOnShield", "LockOnSideMove", "Longshot",
    "MagicBean", "Navi", "NayruLove", "Ocarina", "OcarinaSongEstimate", "RollAttack", "RotarySlash", "Save",
    "ScrubBusinessSeed", "SideJump", "SinkingLure", "SlingShot", "SystemMinus", "Thrust", "TimeTrail", "VerticalSlash",
    "Weapon_Shield_Hylian", "Weapon_Shield_Mirror", "ZeldaLetter",
};
/* (Story Scenes' plain cuts: the child Temple of Time's first visit and altar, and the owls the maps start on their own (Hyrule
   Field's three, Zora's River after Saria's Song): their scenes write nothing but these, OOTRR's story_skip.rs TEMPLE_FLAGS and
   OWL_FLAGS; the owls in story flows are cut there, scripts/add_anims/story_skip.py) */
static const char *const kStory[] = {
    "HavePlayedEvent.Dm_TimeTemple_0000", "HavePlayedEvent.Dm_TimeTemple_0020", "Market_Child_TimeTemple_DeleteLightShaft_FirstTime_00",
    "Market_Child_FoundMasterSword", "HavePlayedEvent.Dm_HrlField_0030", "HavePlayedEvent.Dm_HrlField_0040",
    "HavePlayedEvent.Dm_HrlField_0050", "HavePlayedEvent.Dm_ZoraRiver_0005",
};
static const char *const kShieldHints[] = {"HavePlayedEvent.NaviHint_Shield_Hylian", "HavePlayedEvent.NaviHint_Shield_Hylian_BuyShop"};
/* (each pickup and the bag it needs, NULL none) */
static const struct { const char *item, *bag; } kPickups[] = {
    {"Obj_Rupee_Green", NULL},          {"Obj_Rupee_Blue", NULL},           {"Obj_Rupee_Red", NULL},
    {"Obj_Rupee_Purple", NULL},         {"Obj_Heart", NULL},                {"Obj_MagicJar_Small", NULL},
    {"Obj_MagicJar_Large", NULL},       {"Obj_ArrowBundle_Small", "Quiver"}, {"Obj_ArrowBundle_Medium", "Quiver"},
    {"Obj_ArrowBundle_Large", "Quiver"}, {"Obj_DekuSeed", "BulletBag"},     {"Item_DekuSeed", "BulletBag"},
    {"Item_Bomb", "BombBag"},           {"Item_Bombchu", "BombBag"},        {"Item_DekuNut", "NutBag"},
    {"Item_DekuStick", "StickBag"},
};

static int has_bag(Ctx *c, const char *bag) {
    static const char *const sizes[] = {"Small", "Medium", "Large"};
    char key[64];
    for (size_t i = 0; i < sizeof sizes / sizeof sizes[0]; i++) {
        snprintf(key, sizeof key, "IsGet.Item_%s_%s", bag, sizes[i]);
        if (hos_oot_flag_named(c, key) == 1) return 1;
    }
    return 0;
}

/* (a flag of two parts' name set when clear: 1 set now) */
static int set2(Ctx *c, const char *a, const char *b) {
    char key[96];
    snprintf(key, sizeof key, "%s%s", a, b);
    return hos_oot_flag_named(c, key) == 0 && hos_oot_flag_named_set(c, key, 1);
}

void hos_oot_skips_tick(Ctx *c) {
    const int intros = rx_option(HOS_OPT_SKIP_AREA_INTROS, 0) > 0, guides = rx_option(HOS_OPT_SKIP_TUTORIALS, 0) > 0;
    const int pickups = rx_option(HOS_OPT_SKIP_FIRST_PICKUP, 0) > 0, story = rx_option(HOS_OPT_SKIP_STORY, 0) > 0;
    if (!intros && !guides && !pickups && !story) return;
    int set = 0;
    if (intros) {
        char here[96] = "";
        hos_oot_discord_map(here, sizeof here);
        for (size_t i = 0; i < sizeof kIntros / sizeof kIntros[0]; i++) {
            set += set2(c, "HavePlayedEvent.", kIntros[i].event);
            if (kIntros[i].area && !strcmp(here, kIntros[i].area)) set += set2(c, "IsVisitLocation.", kIntros[i].area);
        }
    }
    if (guides) {
        for (size_t i = 0; i < sizeof kGuides / sizeof kGuides[0]; i++) set += set2(c, "ActionGuide_IsEnd.", kGuides[i]);
        for (size_t i = 0; i < sizeof kShieldHints / sizeof kShieldHints[0]; i++) set += set2(c, kShieldHints[i], "");
    }
    if (story)
        for (size_t i = 0; i < sizeof kStory / sizeof kStory[0]; i++) set += set2(c, kStory[i], "");
    if (pickups)
        for (size_t i = 0; i < sizeof kPickups / sizeof kPickups[0]; i++)
            if (!kPickups[i].bag || has_bag(c, kPickups[i].bag)) set += set2(c, "HavePlayedGetEvent.", kPickups[i].item);
    if (set) hos_log("skips: %d of the game's \"already seen\" flags set (area intros %d, tutorials %d, first pickup text %d, story %d)",
                     set, intros, guides, pickups, story);
}
