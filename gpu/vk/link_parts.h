/* ((Triforce) Link's colours) The parts of him a colour can be picked for, by the launcher's ids (LinkColors.cs), and where each lies:
   a texture, and the hues of it that are the part (none: all of it; a texel takes the first part that has it). For the game's dye
   (host/oot_cosmetics.c) and the Cosmetics page's picture of him (gpu/vk/link_preview.cpp). The hues are the randomizer's, which
   the launcher's colours are made with, as Nyx3D's live cosmetics lists them. C and C++.
   Playable Linkle (ThatGuyOnCops' mod) has her own, as the launcher's Linkle.cs: her textures have his names for other things */
#pragma once
typedef struct { const char *age, *part, *tex; float hue_lo, hue_hi, sat, val; int areas; float area[4][4]; } LinkPiece;   /* (val: no darker; areas: there alone, each left, top, right, bottom of the texture) */
#define LINKLE_MODEL "Model/Npc_Kokiri_WC_002.Player_Linkle_Child.bfres.zs"   /* (her mod's alone) */
/* (the Iron and the Hover Boots, the Master and Biggoron's Swords, the gauntlets and the bracelet, whoever has them: a part without hues is what the ones before it leave) */
#define LINK_GEAR \
    {"adult", "iron_boots", "Mt_Boots_Armor_Adult_HeavyBoot_Alb", 12, 62, 0.2f}, \
    {"adult", "iron_cloth", "Mt_Boots_Armor_Adult_HeavyBoot_Alb", 310, 371, 0.1f}, \
    {"adult", "iron_metal", "Mt_Boots_Armor_Adult_HeavyBoot_Alb", 0, 0, 0}, \
    {"adult", "hover_boots", "Mt_Boots_Armor_Adult_HoverBoot_Alb", 38, 70, 0.2f}, \
    {"adult", "hover_leather", "Mt_Boots_Armor_Adult_HoverBoot_Alb", 8, 38, 0.1f}, \
    {"adult", "hover_cloth", "Mt_Boots_Armor_Adult_HoverBoot_Alb", 250, 340, 0.08f}, \
    {"adult", "hover_wings", "Mt_Boots_Armor_Adult_HoverBoot_Alb", 0, 0, 0}, \
    {"adult", "hover_shell", "Mt_Boots_TransParent_Armor_Adult_HoverBoot_Alb", 0, 0, 0}, \
    {"adult", "master_gem", "Mt_Weapon_Sword_Master_Alb", 25, 55, 0.3f}, \
    {"adult", "master_grip", "Mt_Weapon_Sword_Master_Alb", 65, 130, 0.12f}, \
    {"adult", "master_blade", "Mt_Weapon_Sword_Master_Alb", 0, 0, 0}, \
    {"adult", "biggoron_sword", "Mt_Weapon_Sword_Biggoron_Alb.00", 200, 245, 0.35f}, \
    {"adult", "biggoron_gold", "Mt_Weapon_Sword_Biggoron_Alb.00", 26, 55, 0.48f}, \
    {"adult", "biggoron_grip", "Mt_Weapon_Sword_Biggoron_Alb.00", 8, 60, 0.14f}, \
    {"adult", "biggoron_blade", "Mt_Weapon_Sword_Biggoron_Alb.00", 0, 0, 0}, \
    {"adult", "gauntlet_straps", "Mt_Glove_Armor_Adult_Gauntlet_Silver_Alb", 345, 371, 0.4f}, \
    {"adult", "gauntlet_metal", "Mt_Glove_Armor_Adult_Gauntlet_Silver_Alb", 0, 0, 0}, \
    {"adult", "silver_gauntlets", "Mt_Silver_Armor_Adult_Gauntlet_Silver_Alb", 0, 0, 0}, \
    {"adult", "golden_gauntlets", "Mt_Gold_Armor_Adult_Gauntlet_Gold_Alb", 0, 0, 0}, \
    {"adult", "bracelet_gem", "Mt_Item_Gauntlet_Goron_Alb", 325, 372, 0.3f}, \
    {"adult", "bracelet_gem", "Mt_Item_Gauntlet_Goron_Emc", 0, 0, 0}, \
    {"adult", "goron_bracelet", "Mt_Item_Gauntlet_Goron_Alb", 0, 0, 0},
#define LINK_CHILD_OWN \
    {"child", "kokiri", "Mt_Vest_Player_Child_Alb", 60, 140, 0.06f}, \
    {"child", "kokiri", "Mt_Cloth_Parts_Player_Child_Alb", 60, 140, 0.06f}, \
    {"child", "kokiri", "Angin_Tile_A_Alb", 0, 0, 0}, \
    {"child", "kokiri_pants", "Mt_PantsParts_Player_Child_Alb", 60, 140, 0.06f}, \
    {"child", "feathers", "Mt_Feather_Player_Child_Alb", 0, 0, 0}, \
    {"child", "leather_trim", "Mt_Leather_Player_Child_Alb", 353, 366, 0.2f}, \
    {"child", "kokiri_belt", "Mt_Leather_Player_Child_Alb", 15, 36, 0.08f},
#define LINK_ADULT_OWN \
    {"adult", "kokiri", "Mt_Vest_Player_Adult_Alb", 60, 140, 0.06f}, \
    {"adult", "kokiri", "Mt_Angin_Acs_Player_Adult_Alb", 60, 140, 0.06f}, \
    {"adult", "kokiri", "Angin_Tile_A_Alb", 0, 0, 0}, \
    {"adult", "kokiri_shirt", "Mt_Inner_Player_Adult_Alb", 0, 0, 0}, \
    {"adult", "feathers", "Mt_Feather_Player_Adult_Alb", 0, 0, 0}, \
    {"adult", "feathers", "Mt_Feather_Armor_Adult_Zora_Alb", 0, 0, 0}, \
    {"adult", "leather_trim", "Mt_Leater_Upper_Player_Adult_Alb", 353, 366, 0.2f}, \
    {"adult", "kokiri_belt", "Mt_Leater_Upper_Player_Adult_Alb", 15, 36, 0.08f}, \
    {"adult", "leather_trim", "Mt_Boots_Player_Adult_Alb", 353, 366, 0.2f}, \
    {"adult", "boots", "Mt_Boots_Player_Adult_Alb", 15, 36, 0.08f}, \
    {"adult", "leather_trim", "Mt_Glove_Player_Adult_Alb", 353, 366, 0.2f}, \
    {"adult", "gloves", "Mt_Glove_Player_Adult_Alb", 15, 36, 0.08f}, \
    {"adult", "gloves", "Mt_Glove_Armor_Adult_Gauntlet_Silver_Alb", 15, 36, 0.08f},
#define LINK_TUNICS \
    {"adult", "goron", "Mt_Vest_Armor_Adult_Goron_Alb", 338, 370, 0.1f}, \
    {"adult", "goron", "Mt_Angin_Armor_Adult_Goron_Alb", 338, 370, 0.1f}, \
    {"adult", "goron_trim", "Mt_Angin_Armor_Adult_Goron_Alb", 30, 46, 0.1f}, \
    {"adult", "goron", "Mt_Inner_Armor_Adult_Goron_Alb", 338, 370, 0.1f}, \
    {"adult", "goron_trim", "Mt_HoodAcs_Armor_Adult_Goron_Alb", 30, 46, 0.1f}, \
    {"adult", "goron_belt", "Mt_Leater_Upper_Armor_Adult_Goron_Alb", 15, 36, 0.08f}, \
    {"adult", "goron_beads", "Mt_Beads_Armor_Adult_Goron_Alb", 0, 0, 0}, \
    {"adult", "goron_beads", "Mt_Beads_B_Armor_Adult_Goron_Alb", 0, 0, 0}, \
    {"adult", "zora", "Mt_Vest_Armor_Adult_Zora_Alb", 202, 242, 0.08f}, \
    {"adult", "zora", "Mt_Angin_Armor_Adult_Zora_Alb", 202, 242, 0.08f}, \
    {"adult", "zora", "Mt_Angin_Acs_Armor_Adult_Zora_Alb", 202, 242, 0.08f}, \
    {"adult", "zora_shirt", "Mt_Inner_Armor_Adult_Zora_Alb", 0, 0, 0}, \
    {"adult", "zora_belt", "Mt_Leater_Upper_Armor_Adult_Zora_Alb", 291, 319, 0.08f}, \
    {"adult", "zora_scales", "Mt_Parts_Armor_Adult_Zora_Alb", 188, 212, 0.08f},
#define LINK_NAVI \
    {"adult", "navi", "Npc_Navi_Wings_Alb.00", 0, 0, 0}, \
    {"adult", "navi", "Npc_Navi_Wings_Emc.00", 0, 0, 0}, \
    {"adult", "navi", "Npc_Navi_Wings_Emc.01", 0, 0, 0}, \
    {"adult", "navi", "Mt_Body_Npc_Navi2_Alb", 0, 0, 0},
#define LINK_ARMS \
    {"adult", "kokiri_sword", "Mt_Weapon_Sword_Kokiri_Alb", 330, 368, 0.3f},   /* (the swords and shields, whoever has them: a part without hues is what the ones before it leave) */ \
    {"adult", "kokiri_hilt", "Mt_Weapon_Sword_Kokiri_Alb", 8, 60, 0.16f}, \
    {"adult", "kokiri_blade", "Mt_Weapon_Sword_Kokiri_Alb", 0, 0, 0}, \
    {"adult", "deku_shield", "Mt_Body_Weapon_Shield_Deku_Alb", 340, 373, 0.42f}, \
    {"adult", "deku_wood", "Mt_Body_Weapon_Shield_Deku_Alb", 0, 0, 0}, \
    {"adult", "hylian_shield", "Mt_Weapon_Shield_Hylian_Alb", 210, 255, 0.3f}, \
    {"adult", "hylian_bird", "Mt_Weapon_Shield_Hylian_Alb", 340, 374, 0.42f}, \
    {"adult", "hylian_gold", "Mt_Weapon_Shield_Hylian_Alb", 34, 56, 0.45f}, \
    {"adult", "hylian_strap", "Mt_Weapon_Shield_Hylian_Alb", 12, 50, 0.16f}, \
    {"adult", "hylian_trim", "Mt_Weapon_Shield_Hylian_Alb", 0, 0, 0}, \
    {"adult", "mirror_shield", "Mt_Weapon_Shield_Mirror_Alb", 340, 371, 0.6f}, \
    {"adult", "mirror_face", "Mt_Weapon_Shield_Mirror_Alb", 170, 320, 0.05f}, \
    {"adult", "mirror_face", "Mt_Weapon_Shield_Mirror_Sphere_Emc", 0, 0, 0}, \
    {"adult", "mirror_back", "Mt_Weapon_Shield_Mirror_Alb", 8, 50, 0.14f},
static const LinkPiece link_pieces[] = {
    LINK_CHILD_OWN
    {"child", "hair", "Player_Child_Hairs_Gn0", 0, 0, 0},   /* (a ramp his hair is coloured by: the game has no colour map of it) */
    {"child", "hair", "Player_Child_Hairs_Alb", 0, 0, 0},   /* (a mod's) */
    {"child", "eyes", "Eye_Inner_Iris_CmnTex_Chara_Eye_Alb", 0, 0, 0},
    LINK_ADULT_OWN
    {"adult", "hair", "Mt_Hairs_Player_Adult_Alb", 0, 0, 0},
    {"adult", "eyes", "Eye_Inner_Iris_CmnTex_Chara_Eye_Alb", 0, 0, 0},
    LINK_TUNICS
    LINK_NAVI
    LINK_GEAR
    LINK_ARMS
};
/* (young Linkle in the Goron or the Zora Tunic, Timeless Equipment's: the grown one's are whole bodies, so she keeps her own clothes,
   in these where no colour of hers is set) */
#define LINKLE_CHILD_GORON 0x6c1218
#define LINKLE_CHILD_ZORA 0x2f5290
static const LinkPiece linkle_pieces[] = {
    {"child", "kokiri", "CmnTex_Chara_Mt_Cloth_Npc_Kokiri_WC_001_Alb.01", 65, 178, 0.08f},   /* (the Kokiri's own cloth and shoes: on her alone) */
    {"child", "kokiri_belt", "CmnTex_Chara_Mt_Cloth_Npc_Kokiri_WC_001_Alb.01", 5, 45, 0.15f},
    {"child", "shoes", "CmnTex_Chara_Mt_Shoes_Npc_Kokiri_WC_001_Alb.03", 0, 0, 0},
    {"child", "hair", "Mt_Cloth_Parts_Player_Child_Alb", 30, 62, 0.15f},
    {"child", "hair", "Mt_PantsParts_Player_Child_Alb", 28, 62, 0.25f},
    {"child", "eyes", "Mt_Feather_Player_Child_Alb", 0, 0, 0},
    {"adult", "eyes", "Mt_EyeIris_Linkle_Adult_Alb", 0, 0, 0},
    {"adult", "navi", "Mt_Hair_Dm_Npc_Liri_Alb", 0, 0, 0},   /* (Liri, her fairy: her body, her wings and their glow) */
    {"adult", "navi", "Npc_Liri_Wings_Alb.00", 0, 0, 0},
    {"adult", "navi", "Npc_Liri_Wings_Emc.00", 0, 0, 0},
    {"adult", "kokiri", "Mt_Vest_Player_Adult_Alb", 70, 130, 0.15f, 0.0f, 4, {{0, 0.24f, 0.47f, 0.555f}, {0.62f, 0, 0.97f, 0.26f}, {0, 0.555f, 0.28f, 0.885f}, {0.285f, 0.555f, 0.49f, 0.8f}}},   /* (one sheet for the whole of her, laid out alike for each tunic) */
    {"adult", "skirt", "Mt_Vest_Player_Adult_Alb", 0, 50, 0.3f, 0.1f, 1, {{0.48f, 0.555f, 0.85f, 0.68f}}},
    {"adult", "kokiri_shirt", "Mt_Vest_Player_Adult_Alb", 0, 360, 0, 0.1f, 2, {{0.46f, 0.25f, 0.685f, 0.555f}, {0.685f, 0.35f, 0.855f, 0.555f}}},
    {"adult", "hair", "Mt_Vest_Player_Adult_Alb", 28, 62, 0.15f, 0.0f, 1, {{0.375f, 0, 0.625f, 0.25f}}},
    {"adult", "boots", "Mt_Vest_Player_Adult_Alb", 0, 360, 0, 0.0f, 4, {{0.83f, 0.665f, 0.95f, 0.96f}, {0.95f, 0.62f, 1, 0.96f}, {0.28f, 0.8f, 0.525f, 0.895f}, {0.32f, 0.755f, 0.46f, 0.8f}}},
    {"adult", "gloves", "Mt_Vest_Player_Adult_Alb", 0, 360, 0, 0.0f, 3, {{0, 0.875f, 0.243f, 1}, {0.243f, 0.9f, 0.4f, 1}, {0.055f, 0.82f, 0.13f, 0.885f}}},
    {"adult", "kokiri_belt", "Mt_Vest_Player_Adult_Alb", 0, 360, 0, 0.0f, 3, {{0.4f, 0.94f, 0.865f, 1}, {0.515f, 0.845f, 0.66f, 0.895f}, {0.13f, 0.815f, 0.24f, 0.885f}}},
    {"adult", "goron", "Mt_Vest_Armor_Adult_Goron_Alb", 335, 382, 0.3f, 0.0f, 4, {{0, 0.24f, 0.47f, 0.555f}, {0.62f, 0, 0.97f, 0.26f}, {0, 0.555f, 0.28f, 0.885f}, {0.285f, 0.555f, 0.49f, 0.8f}}},
    {"adult", "skirt", "Mt_Vest_Armor_Adult_Goron_Alb", 0, 50, 0.3f, 0.1f, 1, {{0.48f, 0.555f, 0.85f, 0.68f}}},
    {"adult", "kokiri_shirt", "Mt_Vest_Armor_Adult_Goron_Alb", 0, 360, 0, 0.1f, 2, {{0.46f, 0.25f, 0.685f, 0.555f}, {0.685f, 0.35f, 0.855f, 0.555f}}},
    {"adult", "hair", "Mt_Vest_Armor_Adult_Goron_Alb", 28, 62, 0.15f, 0.0f, 1, {{0.375f, 0, 0.625f, 0.25f}}},
    {"adult", "boots", "Mt_Vest_Armor_Adult_Goron_Alb", 0, 360, 0, 0.0f, 4, {{0.83f, 0.665f, 0.95f, 0.96f}, {0.95f, 0.62f, 1, 0.96f}, {0.28f, 0.8f, 0.525f, 0.895f}, {0.32f, 0.755f, 0.46f, 0.8f}}},
    {"adult", "gloves", "Mt_Vest_Armor_Adult_Goron_Alb", 0, 360, 0, 0.0f, 3, {{0, 0.875f, 0.243f, 1}, {0.243f, 0.9f, 0.4f, 1}, {0.055f, 0.82f, 0.13f, 0.885f}}},
    {"adult", "kokiri_belt", "Mt_Vest_Armor_Adult_Goron_Alb", 0, 360, 0, 0.0f, 3, {{0.4f, 0.94f, 0.865f, 1}, {0.515f, 0.845f, 0.66f, 0.895f}, {0.13f, 0.815f, 0.24f, 0.885f}}},
    {"adult", "zora", "Mt_Angin_Armor_Adult_Zora_Alb", 185, 250, 0.15f, 0.0f, 4, {{0, 0.24f, 0.47f, 0.555f}, {0.62f, 0, 0.97f, 0.26f}, {0, 0.555f, 0.28f, 0.885f}, {0.285f, 0.555f, 0.49f, 0.8f}}},
    {"adult", "skirt", "Mt_Angin_Armor_Adult_Zora_Alb", 0, 50, 0.3f, 0.1f, 1, {{0.48f, 0.555f, 0.85f, 0.68f}}},
    {"adult", "kokiri_shirt", "Mt_Angin_Armor_Adult_Zora_Alb", 0, 360, 0, 0.1f, 2, {{0.46f, 0.25f, 0.685f, 0.555f}, {0.685f, 0.35f, 0.855f, 0.555f}}},
    {"adult", "hair", "Mt_Angin_Armor_Adult_Zora_Alb", 28, 62, 0.15f, 0.0f, 1, {{0.375f, 0, 0.625f, 0.25f}}},
    {"adult", "boots", "Mt_Angin_Armor_Adult_Zora_Alb", 0, 360, 0, 0.0f, 4, {{0.83f, 0.665f, 0.95f, 0.96f}, {0.95f, 0.62f, 1, 0.96f}, {0.28f, 0.8f, 0.525f, 0.895f}, {0.32f, 0.755f, 0.46f, 0.8f}}},
    {"adult", "gloves", "Mt_Angin_Armor_Adult_Zora_Alb", 0, 360, 0, 0.0f, 3, {{0, 0.875f, 0.243f, 1}, {0.243f, 0.9f, 0.4f, 1}, {0.055f, 0.82f, 0.13f, 0.885f}}},
    {"adult", "kokiri_belt", "Mt_Angin_Armor_Adult_Zora_Alb", 0, 360, 0, 0.0f, 3, {{0.4f, 0.94f, 0.865f, 1}, {0.515f, 0.845f, 0.66f, 0.895f}, {0.13f, 0.815f, 0.24f, 0.885f}}},
    {"adult", "kokiri_sword", "Mt_Weapon_Sword_Kokiri_Alb", 75, 170, 0.2f},   /* (her dagger and her shields) */
    {"adult", "kokiri_hilt", "Mt_Weapon_Sword_Kokiri_Alb", 8, 50, 0.16f},
    {"adult", "kokiri_blade", "Mt_Weapon_Sword_Kokiri_Alb", 0, 0, 0},
    {"adult", "deku_shield", "Mt_Body_Weapon_Shield_Deku_Alb", 345, 372, 0.5f},
    {"adult", "deku_wood", "Mt_Body_Weapon_Shield_Deku_Alb", 0, 0, 0},
    {"adult", "hylian_shield", "Mt_Weapon_Shield_Hylian_Alb", 75, 170, 0.25f},
    {"adult", "hylian_bird", "Mt_Weapon_Shield_Hylian_Alb", 345, 372, 0.5f},
    {"adult", "hylian_gold", "Mt_Weapon_Shield_Hylian_Alb", 18, 56, 0.3f, 0.25f},
    {"adult", "hylian_strap", "Mt_Weapon_Shield_Hylian_Alb", 12, 50, 0.16f},
    {"adult", "hylian_trim", "Mt_Weapon_Shield_Hylian_Alb", 0, 0, 0},
    {"adult", "mirror_shield", "Mt_Weapon_Shield_Mirror_Alb", 330, 370, 0.35f},
    {"adult", "mirror_back", "Mt_Weapon_Shield_Mirror_Alb", 8, 50, 0.14f},
    {"adult", "mirror_face", "Mt_Weapon_Shield_Mirror_Alb", 0, 0, 0},
    {"adult", "gloves", "Mt_Glove_Armor_Adult_Gauntlet_Silver_Alb", 15, 36, 0.08f},
    LINK_GEAR
};
/* (Playable Ruto (RutoJoueuse): the Gerudo's textures her mod gives her) */
static const LinkPiece ruto_pieces[] = {
    {"child", "markings", "Mt_Skin_Npc_Hylia_WU_Gerud_Child_Alb", 150, 215, 0.28f},
    {"child", "fins", "Mt_Skin_Npc_Hylia_WU_Gerud_Child_Alb", 320, 375, 0.14f},
    {"child", "skin", "Mt_Skin_Npc_Hylia_WU_Gerud_Child_Alb", 0, 0, 0},
    {"child", "markings", "Mt_Face_Npc_Hylia_WU_Gerud_Child_Alb", 150, 215, 0.28f},
    {"child", "fins", "Mt_Face_Npc_Hylia_WU_Gerud_Child_Alb", 320, 375, 0.14f},
    {"child", "skin", "Mt_Face_Npc_Hylia_WU_Gerud_Child_Alb", 0, 0, 0},
    {"child", "gems", "Mt_Panie_Npc_Hylia_WU_Gerud_Child_Alb", 290, 375, 0.35f},
    {"child", "jewelry", "Mt_Panie_Npc_Hylia_WU_Gerud_Child_Alb", 0, 0, 0},
    {"child", "jewelry", "Mt_Metal_Npc_Hylia_WU_Zelda_Child_Alb", 0, 0, 0},
    {"adult", "markings", "Mt_Skin_Npc_Hylia_WU_Gerud_Adult_Alb", 150, 215, 0.28f},
    {"adult", "fins", "Mt_Skin_Npc_Hylia_WU_Gerud_Adult_Alb", 320, 375, 0.14f},
    {"adult", "skin", "Mt_Skin_Npc_Hylia_WU_Gerud_Adult_Alb", 0, 0, 0},
    {"adult", "markings", "Mt_Face_Npc_Hylia_WU_Gerud_Adult_Alb", 150, 215, 0.28f},
    {"adult", "fins", "Mt_Face_Npc_Hylia_WU_Gerud_Adult_Alb", 320, 375, 0.14f},
    {"adult", "skin", "Mt_Face_Npc_Hylia_WU_Gerud_Adult_Alb", 0, 0, 0},
    {"adult", "fins", "Mt_Satin_Npc_Hylia_WU_Gerud_Adult_Alb", 0, 0, 0},
    {"adult", "gems", "Mt_Metal_Npc_Hylia_WU_Gerud_Adult_Alb", 0, 360, 0.3f},
    {"adult", "jewelry", "Mt_Metal_Npc_Hylia_WU_Gerud_Adult_Alb", 0, 0, 0},
    {"child", "eyes", "Eye_Inner_Iris_GerTex_Chara_Eye_Alb", 0, 0, 0},
    {"adult", "eyes", "Eye_Inner_Iris_GerTex_Chara_Eye_Alb", 0, 0, 0},
    LINK_NAVI
    LINK_GEAR
    LINK_ARMS
};
/* (Playable Zelda: the game's own Zelda's, dyed on her alone) */
static const LinkPiece zelda_pieces[] = {
    {"child", "dress", "Mt_Cloth_Npc_Hylia_WU_Zelda_Child_Alb", 270, 350, 0.25f},
    {"child", "tabard", "Mt_Cloth_Npc_Hylia_WU_Zelda_Child_Alb", 180, 250, 0.12f},
    {"child", "dress_light", "Mt_Cloth_Npc_Hylia_WU_Zelda_Child_Alb", 0, 0, 0},
    {"child", "dress", "Mt_Skirt_Npc_Hylia_WU_Zelda_Child_Alb", 270, 350, 0.25f},
    {"child", "jewelry", "Mt_Skirt_Npc_Hylia_WU_Zelda_Child_Alb", 25, 60, 0.2f},
    {"child", "dress_light", "Mt_Skirt_Npc_Hylia_WU_Zelda_Child_Alb", 0, 0, 0},
    {"child", "dress_light", "Mt_Panie_Npc_Hylia_WU_Zelda_Child_Alb", 0, 0, 0},
    {"child", "jewelry", "Mt_Metal_Npc_Hylia_WU_Zelda_Child_Alb", 0, 0, 0},
    {"child", "hair", "Npc_Hylia_WU_Zelda_Child_Hairs_Alb", 0, 0, 0},
    {"child", "hair", "Mt_Face_Npc_Hylia_WU_Zelda_Child_Alb", 35, 65, 0.35f},
    {"adult", "dress", "Mt_Cloth_Npc_Hylia_WU_Zelda_Adult_Alb", 270, 350, 0.3f},
    {"adult", "tabard", "Mt_Cloth_Npc_Hylia_WU_Zelda_Adult_Alb", 200, 260, 0.2f},
    {"adult", "dress_light", "Mt_Cloth_Npc_Hylia_WU_Zelda_Adult_Alb", 0, 0, 0},
    {"adult", "jewelry", "Mt_Satin_Npc_Hylia_WU_Zelda_Adult_Alb", 25, 60, 0.25f},
    {"adult", "dress", "Mt_Satin_Npc_Hylia_WU_Zelda_Adult_Alb", 270, 350, 0.3f},
    {"adult", "dress_light", "Mt_Satin_Npc_Hylia_WU_Zelda_Adult_Alb", 0, 0, 0},
    {"adult", "jewelry", "Mt_Metal_Npc_Hylia_WU_Zelda_Adult_Alb", 0, 0, 0},
    {"adult", "hair", "Mt_Hair_Npc_Hylia_WU_Zelda_Adult_Alb", 0, 0, 0},
    {"adult", "hair", "Mt_Face_Npc_Hylia_WU_Zelda_Adult_Alb", 35, 65, 0.35f},
    {"child", "eyes", "Eye_Inner_Iris_CmnTex_Chara_Eye_Alb", 0, 0, 0},
    {"adult", "eyes", "Eye_Inner_Iris_CmnTex_Chara_Eye_Alb", 0, 0, 0},
    LINK_NAVI
    LINK_GEAR
    LINK_ARMS
};
/* (Playable Malon in Link's tunic: her hair and dress, his clothes) */
static const LinkPiece malon_pieces[] = {
    {"child", "hair", "Mt_Hair_Npc_Hylia_WC_Malon_Child_Alb", 0, 0, 0},
    {"child", "hair", "Mt_Face_Npc_Hylia_WC_Malon_Child_Alb", 5, 32, 0.55f},
    {"adult", "hair", "Mt_Hair_Npc_Hylia_WN_Malon_Adult_Alb", 0, 0, 0},
    {"adult", "hair", "Mt_Face_Npc_Hylia_WN_Malon_Adult_Alb", 5, 32, 0.55f},
    {"adult", "skirt", "Mt_Cloth_Npc_Hylia_WN_Malon_Adult_Alb", 255, 320, 0.2f},
    {"child", "eyes", "Eye_Inner_Iris_CmnTex_Chara_Eye_Alb", 0, 0, 0},
    {"adult", "eyes", "Eye_Inner_Iris_CmnTex_Chara_Eye_Alb", 0, 0, 0},
    LINK_CHILD_OWN
    LINK_ADULT_OWN
    LINK_TUNICS
    LINK_NAVI
    LINK_GEAR
    LINK_ARMS
};
/* (Playable Revali: his feathers, on the Gerudo's textures as Ruto's are) */
static const LinkPiece revali_pieces[] = {
    {"child", "scarf", "Mt_Skin_Npc_Hylia_WU_Gerud_Child_Alb", 90, 175, 0.3f},
    {"child", "blue", "Mt_Skin_Npc_Hylia_WU_Gerud_Child_Alb", 180, 215, 0.45f},
    {"child", "gold", "Mt_Skin_Npc_Hylia_WU_Gerud_Child_Alb", 25, 65, 0.3f},
    {"child", "red", "Mt_Skin_Npc_Hylia_WU_Gerud_Child_Alb", 340, 375, 0.4f},
    {"child", "feathers", "Mt_Skin_Npc_Hylia_WU_Gerud_Child_Alb", 200, 270, 0.15f},
    {"child", "plumage", "Mt_Skin_Npc_Hylia_WU_Gerud_Child_Alb", 0, 0, 0},
    {"child", "scarf", "Mt_Face_Npc_Hylia_WU_Gerud_Child_Alb", 90, 175, 0.3f, 0.0f, 1, {{0, 0, 1, 0.78f}}},
    {"child", "blue", "Mt_Face_Npc_Hylia_WU_Gerud_Child_Alb", 180, 215, 0.45f},
    {"child", "gold", "Mt_Face_Npc_Hylia_WU_Gerud_Child_Alb", 25, 65, 0.3f},
    {"child", "red", "Mt_Face_Npc_Hylia_WU_Gerud_Child_Alb", 340, 375, 0.4f},
    {"child", "feathers", "Mt_Face_Npc_Hylia_WU_Gerud_Child_Alb", 200, 270, 0.15f},
    {"child", "plumage", "Mt_Face_Npc_Hylia_WU_Gerud_Child_Alb", 0, 0, 0},
    {"child", "scarf", "Mt_Panie_Npc_Hylia_WU_Gerud_Child_Alb", 90, 175, 0.3f, 0.0f, 1, {{0, 0, 1, 0.78f}}},
    {"child", "blue", "Mt_Panie_Npc_Hylia_WU_Gerud_Child_Alb", 180, 215, 0.45f},
    {"child", "gold", "Mt_Panie_Npc_Hylia_WU_Gerud_Child_Alb", 25, 65, 0.3f},
    {"child", "red", "Mt_Panie_Npc_Hylia_WU_Gerud_Child_Alb", 340, 375, 0.4f},
    {"child", "feathers", "Mt_Panie_Npc_Hylia_WU_Gerud_Child_Alb", 200, 270, 0.15f},
    {"child", "plumage", "Mt_Panie_Npc_Hylia_WU_Gerud_Child_Alb", 0, 0, 0},
    {"child", "scarf", "Mt_Skirt_Npc_Hylia_WU_Gerud_Child_Alb", 90, 175, 0.3f},
    {"child", "blue", "Mt_Skirt_Npc_Hylia_WU_Gerud_Child_Alb", 180, 215, 0.45f},
    {"child", "gold", "Mt_Skirt_Npc_Hylia_WU_Gerud_Child_Alb", 25, 65, 0.3f},
    {"child", "red", "Mt_Skirt_Npc_Hylia_WU_Gerud_Child_Alb", 340, 375, 0.4f},
    {"child", "feathers", "Mt_Skirt_Npc_Hylia_WU_Gerud_Child_Alb", 200, 270, 0.15f},
    {"child", "plumage", "Mt_Skirt_Npc_Hylia_WU_Gerud_Child_Alb", 0, 0, 0},
    {"adult", "scarf", "Mt_Cloth_Npc_Hylia_WU_Gerud_Adult_Alb", 90, 175, 0.3f},
    {"adult", "blue", "Mt_Cloth_Npc_Hylia_WU_Gerud_Adult_Alb", 180, 215, 0.45f},
    {"adult", "gold", "Mt_Cloth_Npc_Hylia_WU_Gerud_Adult_Alb", 25, 65, 0.3f},
    {"adult", "red", "Mt_Cloth_Npc_Hylia_WU_Gerud_Adult_Alb", 340, 375, 0.4f},
    {"adult", "feathers", "Mt_Cloth_Npc_Hylia_WU_Gerud_Adult_Alb", 200, 270, 0.15f},
    {"adult", "plumage", "Mt_Cloth_Npc_Hylia_WU_Gerud_Adult_Alb", 0, 0, 0},
    {"adult", "scarf", "Mt_Face_Npc_Hylia_WU_Gerud_Adult_Alb", 90, 175, 0.3f, 0.0f, 1, {{0, 0, 1, 0.78f}}},
    {"adult", "blue", "Mt_Face_Npc_Hylia_WU_Gerud_Adult_Alb", 180, 215, 0.45f},
    {"adult", "gold", "Mt_Face_Npc_Hylia_WU_Gerud_Adult_Alb", 25, 65, 0.3f},
    {"adult", "red", "Mt_Face_Npc_Hylia_WU_Gerud_Adult_Alb", 340, 375, 0.4f},
    {"adult", "feathers", "Mt_Face_Npc_Hylia_WU_Gerud_Adult_Alb", 200, 270, 0.15f},
    {"adult", "plumage", "Mt_Face_Npc_Hylia_WU_Gerud_Adult_Alb", 0, 0, 0},
    {"adult", "scarf", "Mt_Metal_Npc_Hylia_WU_Gerud_Adult_Alb", 90, 175, 0.3f, 0.0f, 1, {{0, 0, 1, 0.78f}}},
    {"adult", "blue", "Mt_Metal_Npc_Hylia_WU_Gerud_Adult_Alb", 180, 215, 0.45f},
    {"adult", "gold", "Mt_Metal_Npc_Hylia_WU_Gerud_Adult_Alb", 25, 65, 0.3f},
    {"adult", "red", "Mt_Metal_Npc_Hylia_WU_Gerud_Adult_Alb", 340, 375, 0.4f},
    {"adult", "feathers", "Mt_Metal_Npc_Hylia_WU_Gerud_Adult_Alb", 200, 270, 0.15f},
    {"adult", "plumage", "Mt_Metal_Npc_Hylia_WU_Gerud_Adult_Alb", 0, 0, 0},
    {"adult", "scarf", "Mt_Skin_Npc_Hylia_WU_Gerud_Adult_Alb", 90, 175, 0.3f},
    {"adult", "blue", "Mt_Skin_Npc_Hylia_WU_Gerud_Adult_Alb", 180, 215, 0.45f},
    {"adult", "gold", "Mt_Skin_Npc_Hylia_WU_Gerud_Adult_Alb", 25, 65, 0.3f},
    {"adult", "red", "Mt_Skin_Npc_Hylia_WU_Gerud_Adult_Alb", 340, 375, 0.4f},
    {"adult", "feathers", "Mt_Skin_Npc_Hylia_WU_Gerud_Adult_Alb", 200, 270, 0.15f},
    {"adult", "plumage", "Mt_Skin_Npc_Hylia_WU_Gerud_Adult_Alb", 0, 0, 0},
    {"child", "eyes", "Eye_Inner_Iris_GerTex_Chara_Eye_Alb", 0, 0, 0},
    {"adult", "eyes", "Eye_Inner_Iris_GerTex_Chara_Eye_Alb", 0, 0, 0},
    LINK_NAVI
    LINK_GEAR
    LINK_ARMS
};
#define LINK_PIECES ((int)(sizeof link_pieces / sizeof link_pieces[0]))
#define LINKLE_PIECES ((int)(sizeof linkle_pieces / sizeof linkle_pieces[0]))
/* ((Triforce) who is played, by the mod whose model is in: Link (none), Linkle, Ruto, Zelda, Malon, Revali. Ruto's and Revali's mods
   both give theirs as the Gerudo's: Ruto's is told by a file of hers alone, beside the model (host/oot_cosmetics.c hero) */
enum { HERO_LINK, HERO_LINKLE, HERO_RUTO, HERO_ZELDA, HERO_MALON, HERO_REVALI, HEROES };
#define RUTO_MODEL "Model/Npc_Hylia_WU_Zelda_Child.Player_Gerud_Child.bfres.zs"
#define RUTO_OWN "Model/Dm_SageRoom_0010_Npc_Zora_ZU_Ruto_Adult.anim.bfres.zs"
#define ZELDA_MODEL "Model/Npc_Hylia_WU_Zelda_Child.Player_Zelda_Child.bfres.zs"
#define MALON_MODEL "Model/Npc_Hylia_WC_Malon_Child.Player_Malon_Child.bfres.zs"
typedef struct { const char *key, *name; const LinkPiece *pieces; int npieces; } LinkHero;   /* (key: the colours file's, its ages "key:child"; Link's "child") */
#define HERO_OF(k, n, p) {k, n, p, (int)(sizeof p / sizeof p[0])}
static const LinkHero link_heroes[HEROES] = {HERO_OF("", "Link", link_pieces), HERO_OF("linkle", "Linkle", linkle_pieces), HERO_OF("ruto", "Ruto", ruto_pieces),
                                             HERO_OF("zelda", "Zelda", zelda_pieces), HERO_OF("malon", "Malon", malon_pieces), HERO_OF("revali", "Revali", revali_pieces)};
