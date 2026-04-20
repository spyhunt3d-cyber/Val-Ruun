"""
Valdruun — Batch DataAsset Creator
===================================
Run this inside the UE5 Editor Python console:
  Output Log → Cmd dropdown → switch to "Py" → paste and run

Or from the menu: Tools → Execute Python Script → select this file.

Creates all DataAssets listed in blueprint-wiring-guide.md Parts 3 & 4.
Assets with duplicate names are skipped silently.
"""

import unreal

asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
eal = unreal.EditorAssetLibrary


def make_da(class_path: str, name: str, pkg_path: str) -> bool:
    """Create a single DataAsset. Returns True on success, False if skipped/failed."""
    full_path = f"{pkg_path}/{name}"
    if eal.does_asset_exist(full_path):
        return False  # already exists — skip

    da_class = unreal.load_class(None, class_path)
    if da_class is None:
        unreal.log_warning(f"[DA Creator] Class not found: {class_path}")
        return False

    asset = asset_tools.create_asset(name, pkg_path, da_class, None)
    if asset is None:
        unreal.log_warning(f"[DA Creator] Failed to create: {full_path}")
        return False
    return True


def batch(class_path: str, pkg_path: str, names: list) -> int:
    """Create a batch of DataAssets. Returns count of newly created assets."""
    created = 0
    for name in names:
        if make_da(class_path, name, pkg_path):
            created += 1
    unreal.log(f"[DA Creator] {pkg_path}: {created}/{len(names)} created")
    return created


# ===========================================================================
# PART 3 — BP_DataRegistry assets
# ===========================================================================

# --- Items (35) ---
batch(
    "/Script/VGame.VItemData",
    "/Game/Data/Items",
    [
        "DA_Item_Hearthvial",
        "DA_Item_GreaterHearthvial",
        "DA_Item_Spiritdraft",
        "DA_Item_ReviveDust",
        "DA_Item_AntidoteSalve",
        "DA_Item_Clearstone",
        "DA_Item_NullwardTonic",
        "DA_Item_NullAntidote",
        "DA_Item_ElixirOfHaste",
        "DA_Item_SmokeBomb",
        "DA_Item_Whetstone",
        "DA_Item_LeyCrystalShard",
        "DA_Item_EmergencyWard",
        "DA_Item_BurstTonic",
        "DA_Item_UnveiledSigil",
        "DA_Item_ResonanceDisc",
        "DA_Item_MemoryStone",
        "DA_Item_VethranKey",
        "DA_Item_SoulShellFragment",
        "DA_Item_NullAnchorFragment",
        "DA_Item_FettlewicksCard",
        "DA_Item_KaelsEmber",
        "DA_Item_ElderBramsNote",
        "DA_Item_NoxvaelIntelligenceDossier",
        "DA_Item_VeilboundIDKit",
        "DA_Item_GlacialCrystal",
        "DA_Item_EmberStone",
        "DA_Item_RiftbornShard",
        "DA_Item_ResonantOre",
        "DA_Item_MoonveilSilk",
        "DA_Item_ShadowEssence",
        "DA_Item_Tidecrystal",
        "DA_Item_PrimalFang",
        "DA_Item_NullriteShard",
        "DA_Item_AncientPlate",
    ],
)

# --- Weapons (69): 12 types × 5 tiers + 7 Runesword variants + VoidBlade + BoneLance ---
_weapon_types = [
    "Longsword", "Greatsword", "DualBlades", "Shortbow", "SpiritRifle",
    "ThrowingKnives", "WarHammer", "BattleAxe", "Gauntlets", "Spear",
    "BattleStaff", "OracleStaff",
]
_tiers = ["Iron", "Bronze", "Silver", "Gold", "Resonant"]
_weapon_names = [f"DA_Weapon_{t}_{tier}" for t in _weapon_types for tier in _tiers]
_weapon_names += [
    "DA_Weapon_Runesword_Fire",
    "DA_Weapon_Runesword_Ice",
    "DA_Weapon_Runesword_Lightning",
    "DA_Weapon_Runesword_Shadow",
    "DA_Weapon_Runesword_Light",
    "DA_Weapon_Runesword_Earth",
    "DA_Weapon_Runesword_Void",
    "DA_Weapon_VoidBlade",
    "DA_Weapon_BoneLance",
]
batch("/Script/VGame.VWeaponData", "/Game/Data/Weapons", _weapon_names)

# --- Enemies (38) ---
batch(
    "/Script/VGame.VEnemyData",
    "/Game/Data/Enemies",
    [
        # Riftborn
        "DA_Enemy_HollowWolf", "DA_Enemy_HollowStag", "DA_Enemy_PlagueCrow",
        "DA_Enemy_Ashwolf", "DA_Enemy_GlassbackBear", "DA_Enemy_TideWraith",
        # Veilbound
        "DA_Enemy_VB_Scout", "DA_Enemy_VB_Cultist", "DA_Enemy_VB_Knight", "DA_Enemy_VB_Inquisitor",
        # Seraphveil
        "DA_Enemy_SV_NullSeraph", "DA_Enemy_SV_VeilChoir",
        "DA_Enemy_SV_MirrorSeraph", "DA_Enemy_SV_JudgmentSeraph",
        # Zone Wardens
        "DA_Enemy_WRD_IceSentinel", "DA_Enemy_WRD_CloudbreakSentry",
        "DA_Enemy_WRD_AbyssalWatcher", "DA_Enemy_WRD_NullForgedGolem",
        "DA_Enemy_WRD_DeepveinDreadnought", "DA_Enemy_WRD_ThornColossus",
        "DA_Enemy_WRD_ApexRiftborn", "DA_Enemy_WRD_LordVeilboundCaerus",
        # Zone Lords
        "DA_Enemy_LRD_FrostmotherKaelveth", "DA_Enemy_LRD_VeilCommanderSolarath",
        "DA_Enemy_LRD_DeepRegentsShadow", "DA_Enemy_LRD_EmbralAshenEmperor",
        "DA_Enemy_LRD_TheVeilGateItself", "DA_Enemy_LRD_VerdanisHollow",
        "DA_Enemy_LRD_TheUnlitMonarch", "DA_Enemy_LRD_VoidHerald",
        "DA_Enemy_LRD_NullCrownedAspirant",
        # Archons
        "DA_Enemy_ARCH_Valdris", "DA_Enemy_ARCH_Syreth", "DA_Enemy_ARCH_Thessan",
        "DA_Enemy_ARCH_Kael", "DA_Enemy_ARCH_Morruth", "DA_Enemy_ARCH_Elareth",
        "DA_Enemy_ARCH_Voryn",
    ],
)

# --- Boss Display DataAssets (one per Archon) ---
batch(
    "/Script/VGame.VBossDisplayData",
    "/Game/Data/Bosses",
    [
        "DA_BossDisplay_Valdris", "DA_BossDisplay_Syreth", "DA_BossDisplay_Thessan",
        "DA_BossDisplay_Kael", "DA_BossDisplay_Morruth", "DA_BossDisplay_Elareth",
        "DA_BossDisplay_Voryn",
    ],
)

# --- NPCs (30+) ---
batch(
    "/Script/VGame.VNPCData",
    "/Game/Data/NPCs",
    [
        # Story
        "DA_NPC_ElderBram", "DA_NPC_Dovvan", "DA_NPC_Pelrath",
        # Companions
        "DA_NPC_Keth", "DA_NPC_SerivaThal", "DA_NPC_BrotherVoss", "DA_NPC_Sylara",
        "DA_NPC_Cassin", "DA_NPC_TalvaraAsh", "DA_NPC_EssaWindcall", "DA_NPC_Davan",
        # Kingdom Leaders
        "DA_NPC_FrozenSovereign", "DA_NPC_DeepRegent", "DA_NPC_AshenEmperor",
        "DA_NPC_HighStonelord", "DA_NPC_RadiantQueen", "DA_NPC_UnlitMonarch", "DA_NPC_GreatAlpha",
        # Guild Contacts
        "DA_NPC_GC_AmberCourt", "DA_NPC_GC_CoinAndVeil", "DA_NPC_GC_Hearthpost",
        "DA_NPC_GC_StoneLedger", "DA_NPC_GC_TidalExchange", "DA_NPC_GC_Bloomwatch",
        "DA_NPC_GC_GrayLamp", "DA_NPC_GC_WindPost", "DA_NPC_GC_Pridepost",
        "DA_NPC_GC_CinderRegister",
        # Special
        "DA_NPC_Fettlewick", "DA_NPC_Aveth",
    ],
)

# --- Quests (36) ---
batch(
    "/Script/VGame.VQuestData",
    "/Game/Data/Quests",
    [
        # Story
        "DA_Quest_SmokeOnTheRidge", "DA_Quest_TheMissingMiller", "DA_Quest_ElderBramsSecret",
        "DA_Quest_IntoTheHush", "DA_Quest_TheRoadOpens", "DA_Quest_AKitNamedKeth",
        # Side (20)
        "DA_Quest_HearthpostsDebt", "DA_Quest_CoinVeilExchange", "DA_Quest_ShadowsInAmberCourt",
        "DA_Quest_TheBorderCold", "DA_Quest_CrystallineTrespass", "DA_Quest_GlaciersRecord",
        "DA_Quest_WindAmbassadorsLedger", "DA_Quest_WhatCurrentsCarry", "DA_Quest_RiverTrade",
        "DA_Quest_TidalExchangeFraud", "DA_Quest_CinderRegisterSilence", "DA_Quest_WhatBurnsBeneath",
        "DA_Quest_ContaminatedStock", "DA_Quest_SeventhRingSurvey", "DA_Quest_BloomwatchsBurden",
        "DA_Quest_SilenceOfTheGrove", "DA_Quest_GrayLampsMessage", "DA_Quest_UnlitMonarchsTest",
        "DA_Quest_PridepostsWarning", "DA_Quest_VoiceOfAncientTree",
        # Black Board (10)
        "DA_Quest_BB_AmberCourtDeepSecret", "DA_Quest_BB_CoinOfTwoMasters",
        "DA_Quest_BB_HearthpostReckoning", "DA_Quest_BB_RingSevenFinalSeal",
        "DA_Quest_BB_SunkenIntelligence", "DA_Quest_BB_RadiantQueensFile",
        "DA_Quest_BB_DossierDelivery", "DA_Quest_BB_WindPostCoordinates",
        "DA_Quest_BB_PridepostConvergence", "DA_Quest_BB_AshenDealExposed",
    ],
)

# --- Zones (36) ---
batch(
    "/Script/VGame.VZoneData",
    "/Game/Data/Zones",
    [
        # Selmyra
        "DA_Zone_Firstaria", "DA_Zone_Traderna", "DA_Zone_Fraterna",
        "DA_Zone_DNG_UndercroftFraterna",
        # Rimvael
        "DA_Zone_Frostmark", "DA_Zone_Iceveil", "DA_Zone_Vethkarr",
        "DA_Zone_DNG_VethkarrUnderice",
        # Aethori
        "DA_Zone_Gusthaven", "DA_Zone_Cloudfall", "DA_Zone_Solanthi",
        "DA_Zone_DNG_DriftfallSkyIsland",
        # Maren
        "DA_Zone_Shallowfen", "DA_Zone_Tidegate", "DA_Zone_Thymerel",
        "DA_Zone_DNG_SunkenWound",
        # Embral
        "DA_Zone_Cinderhollow", "DA_Zone_Scorchwall", "DA_Zone_Korratheum",
        "DA_Zone_DNG_CinderhollowVaults",
        # Durmghal
        "DA_Zone_Deepvein", "DA_Zone_Irongate", "DA_Zone_DurmghalDeep",
        "DA_Zone_DNG_RingSeven",
        # Lumaveth
        "DA_Zone_Dawnmere", "DA_Zone_TheFirstlight", "DA_Zone_LumavethPrime",
        "DA_Zone_DNG_WitheringGrove",
        # Noxvael
        "DA_Zone_Veilwatch", "DA_Zone_Duskfall", "DA_Zone_NoxvaelDepths",
        "DA_Zone_DNG_MirroredDeep",
        # Ferakhul
        "DA_Zone_Pridefields", "DA_Zone_Thornreach", "DA_Zone_Maulvast",
        "DA_Zone_DNG_PridefieldsAncientGrounds",
    ],
)

# --- Skills (153): 11 classes × ~14 nodes each ---
# Build from VAllSkillsData.h naming convention: DA_Skill_<Class>_<Tier><N>_<Name>
# Using placeholder tier-node names — fill actual names from VAllSkillsData.h
_skill_classes = [
    "Warden", "Veilblade", "Thornkeeper", "Embermage", "Frostcaller",
    "Tidecaller", "Shadowmark", "Ironvow", "Windchaser", "Nullbinder", "Soulwarden",
]
# Tiers 1–4 with placeholder slot numbers — replace with exact names from VAllSkillsData.h
_skill_names = []
for cls in _skill_classes:
    for tier in range(1, 5):
        for slot in range(1, 5):
            _skill_names.append(f"DA_Skill_{cls}_T{tier}_Slot{slot}")
# Trim to 153 (11 classes × ~14 per class via 4 tiers × 3-4 nodes)
# NOTE: Replace these placeholder names with exact IDs from VAllSkillsData.h before running
batch("/Script/VGame.VSkillNode", "/Game/Data/Skills", _skill_names[:153])


# ===========================================================================
# PART 4 — Standalone DataAssets (assigned directly on actors)
# ===========================================================================

# Boss Dialogue (Voryn)
batch(
    "/Script/VGame.VBossDialogueData",
    "/Game/Data/Dialogue/Bosses",
    ["DA_BossDialogue_Voryn"],
)

# Boss Phase DataAssets (Voryn phases)
batch(
    "/Script/VGame.VBossSkillPhaseData",
    "/Game/Data/Bosses/PhaseData",
    ["DA_BossPhase_Voryn_Phase2", "DA_BossPhase_Voryn_Phase3"],
)

# Ambient Dialogue Banks — 3 archetypes × 9 kingdoms = 27 banks
_kingdoms = [
    "Selmyra", "Rimvael", "Aethori", "Maren", "Embral",
    "Durmghal", "Lumaveth", "Noxvael", "Ferakhul",
]
_archetypes = ["Guard", "Shopkeeper", "Townsfolk"]
batch(
    "/Script/VGame.VAmbientDialogueBank",
    "/Game/Data/Dialogue/AmbientBanks",
    [f"DA_AmbientBank_{arch}_{kgd}" for arch in _archetypes for kgd in _kingdoms],
)

# Campfire Dialogue DataAssets — Phase 89 (5 scenes)
batch(
    "/Script/VGame.VDialogueData",
    "/Game/Data/Dialogue/Campfire",
    [
        "DA_Dialogue_Campfire_Keth_02",
        "DA_Dialogue_Campfire_Voss_02",
        "DA_Dialogue_Campfire_Essa_01",
        "DA_Dialogue_Campfire_Cassin_02",
        "DA_Dialogue_Campfire_Keth_Voss_01",
    ],
)

# Approval-tier Campfire Scenes — 32 scenes (8 companions × 4 tiers)
_approval_scenes = [
    "DA_Dialogue_Campfire_Keth_S03", "DA_Dialogue_Campfire_Keth_S04",
    "DA_Dialogue_Campfire_Keth_S05", "DA_Dialogue_Campfire_Keth_S06",
    "DA_Dialogue_Campfire_Seriva_S01", "DA_Dialogue_Campfire_Seriva_S02",
    "DA_Dialogue_Campfire_Seriva_S03", "DA_Dialogue_Campfire_Seriva_S04",
    "DA_Dialogue_Campfire_Voss_S03", "DA_Dialogue_Campfire_Voss_S04",
    "DA_Dialogue_Campfire_Voss_S05", "DA_Dialogue_Campfire_Voss_S06",
    "DA_Dialogue_Campfire_Sylara_S01", "DA_Dialogue_Campfire_Sylara_S02",
    "DA_Dialogue_Campfire_Sylara_S03", "DA_Dialogue_Campfire_Sylara_S04",
    "DA_Dialogue_Campfire_Cassin_S03", "DA_Dialogue_Campfire_Cassin_S04",
    "DA_Dialogue_Campfire_Cassin_S05", "DA_Dialogue_Campfire_Cassin_S06",
    "DA_Dialogue_Campfire_Talvara_S01", "DA_Dialogue_Campfire_Talvara_S02",
    "DA_Dialogue_Campfire_Talvara_S03", "DA_Dialogue_Campfire_Talvara_S04",
    "DA_Dialogue_Campfire_Essa_S02", "DA_Dialogue_Campfire_Essa_S03",
    "DA_Dialogue_Campfire_Essa_S04", "DA_Dialogue_Campfire_Essa_S05",
    "DA_Dialogue_Campfire_Davan_S01", "DA_Dialogue_Campfire_Davan_S02",
    "DA_Dialogue_Campfire_Davan_S03", "DA_Dialogue_Campfire_Davan_S04",
]
batch("/Script/VGame.VDialogueData", "/Game/Data/Dialogue/Campfire", _approval_scenes)

# Pair Campfire Scenes — 4 scenes
batch(
    "/Script/VGame.VDialogueData",
    "/Game/Data/Dialogue/Campfire",
    [
        "DA_Dialogue_Campfire_SerivaEssa_01",
        "DA_Dialogue_Campfire_CassinSylara_01",
        "DA_Dialogue_Campfire_TalvaraVoss_01",
        "DA_Dialogue_Campfire_DavanKeth_01",
    ],
)

# Quest Dialogue DataAssets (Part 6) — 36 quests
batch(
    "/Script/VGame.VDialogueData",
    "/Game/Data/Dialogue/Quests",
    [
        "DA_Dialogue_Quest_SmokeOnTheRidge",
        "DA_Dialogue_Quest_TheMissingMiller",
        "DA_Dialogue_Quest_IntoTheHush",
        "DA_Dialogue_Quest_TheRoadOpens",
        "DA_Dialogue_Quest_AKitNamedKeth",
        "DA_Dialogue_Quest_HearthpostsDebt",
        "DA_Dialogue_Quest_CoinVeilExchange",
        "DA_Dialogue_Quest_ShadowsInAmberCourt",
        "DA_Dialogue_Quest_TheBorderCold",
        "DA_Dialogue_Quest_CrystallineTrespass",
        "DA_Dialogue_Quest_GlaciersRecord",
        "DA_Dialogue_Quest_WindAmbassadorsLedger",
        "DA_Dialogue_Quest_WhatCurrentsCarry",
        "DA_Dialogue_Quest_RiverTrade",
        "DA_Dialogue_Quest_TidalExchangeFraud",
        "DA_Dialogue_Quest_CinderRegisterSilence",
        "DA_Dialogue_Quest_WhatBurnsBeneath",
        "DA_Dialogue_Quest_ContaminatedStock",
        "DA_Dialogue_Quest_SeventhRingSurvey",
        "DA_Dialogue_Quest_BloomwatchsBurden",
        "DA_Dialogue_Quest_SilenceOfTheGrove",
        "DA_Dialogue_Quest_GrayLampsMessage",
        "DA_Dialogue_Quest_UnlitMonarchsTest",
        "DA_Dialogue_Quest_PridepostsWarning",
        "DA_Dialogue_Quest_VoiceOfAncientTree",
        "DA_Dialogue_Quest_BB_AmberCourtDeepSecret",
        "DA_Dialogue_Quest_BB_CoinOfTwoMasters",
        "DA_Dialogue_Quest_BB_HearthpostReckoning",
        "DA_Dialogue_Quest_BB_RingSevenFinalSeal",
        "DA_Dialogue_Quest_BB_SunkenIntelligence",
        "DA_Dialogue_Quest_BB_RadiantQueensFile",
        "DA_Dialogue_Quest_BB_DossierDelivery",
        "DA_Dialogue_Quest_BB_WindPostCoordinates",
        "DA_Dialogue_Quest_BB_PridepostConvergence",
        "DA_Dialogue_Quest_BB_AshenDealExposed",
    ],
)

# Regional Music DataAssets (9 kingdoms + Overworld + Dungeon)
batch(
    "/Script/VGame.VRegionalMusicData",
    "/Game/Audio/Music",
    [
        "DA_Music_Selmyra", "DA_Music_Rimvael", "DA_Music_Aethori",
        "DA_Music_Maren", "DA_Music_Embral", "DA_Music_Durmghal",
        "DA_Music_Lumaveth", "DA_Music_Noxvael", "DA_Music_Ferakhul",
        "DA_Music_Overworld", "DA_Music_Dungeon",
    ],
)

unreal.log("[DA Creator] All batches complete. Check Output Log for per-batch counts.")
unreal.log("[DA Creator] IMPORTANT: Skill asset names above use placeholder slot numbers.")
unreal.log("[DA Creator] Replace DA_Skill_<Class>_T<N>_Slot<N> with real IDs from VAllSkillsData.h")
