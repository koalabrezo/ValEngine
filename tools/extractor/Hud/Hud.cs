using System.Text;
using CUE4Parse.FileProvider;
using CUE4Parse.UE4.Assets.Exports.Engine.Font;
using CUE4Parse.UE4.Assets.Exports.Texture;

// The drawings, fonts and countdown of the game's own HUD, in one file. The places, sizes, colors and animations of each panel are in the
// application (src/app/game_hud), next to what they show; the command "widget" prints them from the game.
// "TRUl"; images: name, whether it holds linear numbers, format, width, height, mips; fonts: name, file;
// the sounds: the last three seconds before a round, a round won, a round lost and a new line in the chat, and those of the menus.
static class Hud {
    const string Panels = "/Game/UI/InGame/HUD/", Shared = Panels + "Shared/Textures/", Feed = Panels
        + "KillCallout/KillFeed_Assists/Textures/", Vfx = "/Game/VFX/Textures/",
        Charges = Shared + "AbilityCharges/TX_UI_AbilityCharge", Abilities = Panels + "Abilities/assets/NormalNew/TX_Hud_", Shipping = Panels + "Abilities/assets/ShippingIcons/", Keys = Panels + "AbiltyContainer/Prototype/assets/", Modes = "/Game/UI/Textures/GameModes/TX_UI_GameMode_",
        FreeForAll = Panels + "GameInfoHUD/FFA/Assets/TX_FFA";
    static readonly (string Name, string File)[] Drawings = [
        ("hit_side", Shared + "TX_ScreenHit_sides"), ("hit_bottom", Shared + "TX_ScreenHit_topBottom"),
        ("damage", Shared + "TX_HUD_DmgIndicator2"), ("threat", Shared + "TX_HUD_ThreatIndicator"),
        ("backing", Shared + "TX_hud_bottom_backing"), ("low", Shared + "TX_hud_bottom_lowStateBg"),
        ("outline", Shared + "TX_bottomhud_outline"), ("ornament", Shared + "TX_UI_WeaponWheelOrnament"),
        ("ammo", Panels + "assets/TX_icon_ammo"),
        ("shield", "/Game/UI/Screens/Shared/Icons/Armor/TX_UI_HUD_Shield_ChannelPack"),
        ("top_line", Shared + "TX_top_ornamate_TRGA"), ("top_score", Shared + "TX_character_container_socrebg"),
        ("top_end", Shared + "TX_character_container_endpoint_top"), ("top_clock", Shared + "TX_ammo_health_container"),
        ("top_life", Shared + "TX_Healthbar"),
        ("attackers", Panels + "GameInfoHUD/assets/TX_Symbol_Attackers_2"), ("defenders", Panels + "GameInfoHUD/assets/TX_Symbol_Defenders_2"),
        ("armor", "/Game/UI/Screens/Shared/Icons/Armor/TX_Armor_Icons_ArmorLight"),
        ("feed_point", Feed + "TX_Killfeed_Point"),
        ("feed_me", Feed + "KillfeedIcons/TX_Killfeed_MeBorder"), ("feed_head", Feed + "KillfeedIcons/TX_Kilfeed_Headshot"),
        ("feed_wall", Feed + "KillfeedIcons/TX_Kilfeed_WallPen"),
        ("feed_line", "/Game/UI/Screens/OutOfGame/Pregame/CharacterSelectV2/assets/tx_LtoR_Gradient"),
        ("fire_flames", Vfx + "Flipbook/Sarge_FireFB_C_optimized"), ("fire_smoke", Vfx + "Flipbook/Smoke-3x4"),
        ("fire_noise", Vfx + "NoiseDissolve/tex_tile_01_Grayscale"), ("fire_shape", Vfx + "Mask/tex_flameGradient_01"),
        ("caps", Shared + "TX_AnnouncementEndCaps"), ("glitch", Shared + "TX_GlitchTexture"), ("banner", Shared + "TX_Grad_Backing"),
        ("key", Keys + "TX_Icon_Keyboard_Prompt_Fill"), ("mouse", Keys + "TX_Icon_Mouse_Prompt_FullWhite"),
        ("mouse_left", Keys + "TX_Icon_Mouse_Prompt_M1"), ("mouse_right", Keys + "TX_Icon_Mouse_Prompt_M2"),
        ("mouse_wheel", Keys + "TX_Icon_Mouse_Prompt_M3"),
        ("charge:1_1", Charges + "1_1"), ("charge:2_1", Charges + "2_1"), ("charge:2_2", Charges + "2_2"),
        ("neon:fuel","/Game/Characters/Sprinter/S0/Ability_E/Sprinter_HUD_Fuel_FillImage"),
        ("neon:fuel:slide","/Game/Characters/Sprinter/S0/Ability_E/PrimaryResource_SlideAvailable"),("charge_base", Shared + "AbilityCharges/TX_UI_ChargeBaseOrnament"), ("ability_split", Shared + "TX_bottomhud_seperator"),
        ("ultimate", "/Game/UI/InGame/HUD/GameInfoHUD/assets/TX_Icon_gradiantNav"),
        ("ability_kill", "/Game/UI/Screens/Shared/Icons/MatchOutcomes/TX_Icon_HUD_KillCircle"),
        // of each agent that has them here, in the order of their keys
        ("ability:Wushu:0", Shipping + "Wushu/TX_Wushu_Smoke"), ("ability:Wushu:1", Shipping + "Wushu/TX_Wushu_Boost"),
        ("ability:Wushu:2", Shipping + "Wushu/TX_Wushu_Dash"), ("ability:Wushu:3", Shipping + "Wushu/TX_Wushu_Daggers"),
        ("ability:Hunter:0", Shipping + "Hunter/TX_Hunter_ScoutingDrone"),
        ("ability:Hunter:1", Shipping + "Hunter/TX_Hunter_ShockArrow"),
        ("ability:Hunter:2", Shipping + "Hunter/TX_Hunter_ReconArrow"),
        ("ability:Hunter:3", Shipping + "Hunter/TX_Hunter_BowBlast"),
        ("ability:Clay:0", Shipping + "Clay/TX_Clay_Boomba"),
        ("ability:Clay:1", Shipping + "Clay/TX_Clay_Satchel"),
        ("ability:Clay:2", Shipping + "Clay/TX_Clay_ClusterBomb"),
        ("ability:Clay:3", Shipping + "Clay/TX_Clay_RocketLauncher"),
        ("ability:Wraith:0", Shipping + "Wraith/TX_Wraith_Teleport"),
        ("ability:Wraith:1", Shipping + "Wraith/TX_Wraith_NearsightMissle"),
        ("ability:Wraith:2", Shipping + "Wraith/TX_Wraith_Smoke"),
        ("ability:Wraith:3", Shipping + "Wraith/TX_Wraith_GlobalTeleport"),
        ("ability:Phoenix:0", Shipping + "Phoenix/TX_Pheonix_FireWall"),
        ("ability:Phoenix:1", Shipping + "Phoenix/TX_Pheonix_CurveFlash"),
        ("ability:Phoenix:2", Shipping + "Phoenix/TX_Pheonix_Molotov"),
        ("ability:Phoenix:3", Shipping + "Phoenix/TX_Pheonix_PheonixForm"),
        ("ability:Vampire:0", Shipping + "Vampire/TX_Reyna_C_Leer"),
        ("ability:Vampire:1", Shipping + "Vampire/TX_Reyna_Q_Devour"),
        ("ability:Vampire:2", Shipping + "Vampire/TX_Reyna_E_Dismiss"),
        ("ability:Vampire:3", Shipping + "Vampire/TX_Reyna_X_Empress"),
        ("reyna:charge:0",Shipping+"Vampire/TX_Reyna_0Charges_Large"),
        ("reyna:charge:1g",Shipping+"Vampire/TX_Reyna_1Charges_Large_Green"),("reyna:charge:1r",Shipping+"Vampire/TX_Reyna_1Charges_Large_Red"),
        ("reyna:charge:2g",Shipping+"Vampire/TX_Reyna_2Charges_Large_Green"),("reyna:charge:2r",Shipping+"Vampire/TX_Reyna_2Charges_Large_Red"),
        ("reyna:charge:ult",Shipping+"Vampire/TX_Reyna_2Charges_Large_Pink"),
        ("ability:Thorne:0", Shipping + "Thorne/TX_Thorne_Wall"),
        ("ability:Thorne:1", Shipping + "Thorne/TX_Thorne_SlowField"),
        ("ability:Thorne:2", Shipping + "Thorne/TX_Thorne_Heal"),
        ("ability:Thorne:3", Shipping + "Thorne/TX_Thorne_Ressurect"),
        ("ability:Sarge:0", Shipping + "Sarge/TX_Sarge_SupplyDrop"),
        ("ability:Sarge:1", Shipping + "Sarge/TX_Sarge_MolotovLauncher"),
        ("ability:Sarge:2", Shipping + "Sarge/TX_Sarge_TargetedSmoke"),
        ("ability:Sarge:3", Shipping + "Sarge/TX_Sarge_OrbitalStrike"),
        ("brim:stim:arrow","/Game/Characters/Sarge/S0/VFX/Textures/Sarge_Stimpack_Arrow"),
        ("brim:pattern","/Game/Characters/Sarge/S0/VFX/Textures/Sarge_4_Stimpack_TechPattern"),
        ("brim:pattern-b","/Game/Characters/Sarge/S0/VFX/Textures/Sarge_4_Stimpack_TechPattern_B"),
        ("brim:reticle","/Game/Characters/Sarge/S0/VFX/Textures/Sarge_TargetIcon"),
        ("ability:Killjoy:0", Shipping + "Killjoy/TX_KJ_Bees"),
        ("ability:Killjoy:1", Shipping + "Killjoy/TX_KJ_Alarm"),
        ("ability:Killjoy:2", Shipping + "Killjoy/tx_KJ_turret"),
        ("ability:Killjoy:3", Shipping + "Killjoy/TX_KJ_Lockdown"),
        ("kayo:warning", "/Game/UI/InGame/HUD/KillCallout/KillFeed_Assists/Textures/TX_Gren_Warning"),
        ("kayo:down:cube", "/Game/Characters/Grenadier/S0/VFX/Textures/tex_reviveCorePolys_01"),
        ("kayo:down:circle", "/Game/Characters/Grenadier/S0/VFX/Textures/Sarge_Stimpack_Techpattern_C"),
        ("kayo:down:bar", "/Game/Characters/Grenadier/S0/VFX/Textures/tex_gradientBar_01"),
        ("chamber:minimap:trap:active", "/Game/UI/Shared/Icons/Abilities/Minimap/TX_UI_Minimap_Chamber_C_Active"),
        ("chamber:minimap:trap:inactive", "/Game/UI/Shared/Icons/Abilities/Minimap/TX_UI_Minimap_Chamber_C_Inactive"),
        ("chamber:minimap:trap:selected", "/Game/UI/Shared/Icons/Abilities/Minimap/TX_UI_Minimap_Chamber_C_Selected"),
        ("chamber:scope:mask", "/Game/Characters/Deadeye/S0/VFX/Texture/Deadeye_ADS_Mask"),
        ("chamber:scope:center", "/Game/Characters/Deadeye/S0/VFX/Texture/Deadeye_ADS_Center"),
        ("chamber:scope:lines", "/Game/Characters/Deadeye/S0/VFX/Texture/Deadeye_ADS_CrosshairLine"),
        ("chamber:scope:pattern", "/Game/Characters/Deadeye/S0/VFX/Texture/Deadeye_ADS_Pattern_a"),
        ("ability:Deadeye:0", "/Game/Characters/Deadeye/UI/TX_Chamber_3"),
        ("ability:Deadeye:1", "/Game/Characters/Deadeye/UI/TX_Chamber_4_2"),
        ("ability:Deadeye:2", "/Game/Characters/Deadeye/UI/TX_Chamber_2"),
        ("ability:Deadeye:3", "/Game/Characters/Deadeye/UI/TX_Chamber_1"),
        ("ability:BountyHunter:0", "/Game/Characters/BountyHunter/S0/AbilityIcons/TX_BountyHunter_Prowler"),
        ("ability:BountyHunter:1", "/Game/Characters/BountyHunter/S0/AbilityIcons/TX_BountyHunter_Seize"),
        ("ability:BountyHunter:2", "/Game/Characters/BountyHunter/S0/AbilityIcons/TX_BountyHunter_Haunt"),
        ("ability:BountyHunter:3", "/Game/Characters/BountyHunter/S0/AbilityIcons/TX_BountyHunter_Nightfall"),
        ("ability:Grenadier:0", "/Game/Characters/Grenadier/Grenadier_Icons/TX_Gren_Icon_3"),
        ("ability:Grenadier:1", "/Game/Characters/Grenadier/Grenadier_Icons/TX_Gren_Icon_4"),
        ("ability:Grenadier:2", "/Game/Characters/Grenadier/Grenadier_Icons/TX_Gren_Icon_1"),
        ("ability:Grenadier:3", "/Game/Characters/Grenadier/Grenadier_Icons/TX_Gren_Icon_2"),
        ("ability:Guide:0", Shipping + "Guide/TX_Guide2"),
        ("ability:Guide:1", Shipping + "Guide/TX_Guide4"),
        ("ability:Guide:2", Shipping + "Guide/TX_Guide3"),
        ("ability:Guide:3", Shipping + "Guide/TX_Guide1"),
        ("ability:Breach:0", Shipping + "Breach/TX_Breach_FusionBlast"),
        ("ability:Breach:1", Shipping + "Breach/TX_Breach_BlindingBlast"),
        ("ability:Breach:2", Shipping + "Breach/TX_Breach_Fissure"),
        ("ability:Breach:3", Shipping + "Breach/TX_Breach_BlastWave"),
        ("ability:Gumshoe:0", Shipping + "Gumshoe/TX_Gumshoe_Tripwire"),
        ("ability:Gumshoe:1", Shipping + "Gumshoe/TX_Gumshoe_Cage"),
        ("ability:Gumshoe:2", Shipping + "Gumshoe/TX_Gumshoe_Camera"),
        ("ability:Gumshoe:3", Shipping + "Gumshoe/TX_Gumshoe_Interrogate"),
        ("ability:Rift:0", "/Game/Characters/Rift/S0/Icons/TX_Astra_GravityWell"),
        ("ability:Rift:1", "/Game/Characters/Rift/S0/Icons/TX_Astra_NovaPulse"),
        ("ability:Rift:2", "/Game/Characters/Rift/S0/Icons/TX_Astra_Nebula"),
        ("ability:Rift:3", "/Game/Characters/Rift/S0/Icons/TX_Astra_CosmicDrive"),
        ("astra:passive", "/Game/Characters/Rift/S0/Icons/TX_Astra_Passive"),
        ("ability:Smonk:0","/Game/UI/Shared/Icons/Character/Abilities/Smonk/TX_UI_Smonk_C"),
        ("ability:Smonk:1","/Game/UI/Shared/Icons/Character/Abilities/Smonk/TX_UI_Smonk_Q"),
        ("ability:Smonk:2","/Game/UI/Shared/Icons/Character/Abilities/Smonk/TX_UI_Smonk_E"),
        ("ability:Smonk:3","/Game/UI/Shared/Icons/Character/Abilities/Smonk/TX_UI_Smonk_X"),
        ("ability:Sprinter:0","/Game/Characters/Sprinter/AbilityIcons/TX_Neon_Wall"),
        ("ability:Sprinter:1","/Game/Characters/Sprinter/AbilityIcons/TX_Neon_Bomb"),
        ("ability:Sprinter:2","/Game/Characters/Sprinter/AbilityIcons/TX__Neon_Sprint"),
        ("ability:Sprinter:3","/Game/Characters/Sprinter/AbilityIcons/TX_Neon_Ult"),
        // Clove tactical map & reactive-respawn materials: underlying textures from original local widgets.
        ("clove:map:finelines","/Game/Characters/Smonk/S0/VFX/E/Textures/SMO_E_UI-FineLines_TFX"),
        ("clove:map:smoke","/Game/Characters/Smonk/S0/UI/Textures/TFX_UI_SmonkSmokeTarget"),
        ("clove:res:inner","/Game/Characters/Smonk/S0/Ability_X/ReactiveRes/UIAssets/TX_UI_SmonkRes_InnerRingOrnament"),
        ("clove:res:outer","/Game/Characters/Smonk/S0/Ability_X/ReactiveRes/UIAssets/TX_UI_SmonkRes_OuterRingOrnament"),
        ("clove:res:top","/Game/Characters/Smonk/S0/Ability_X/ReactiveRes/UIAssets/TX_UI_SmonkRes_TopOrnamentMask"),
        ("clove:res:wing","/Game/Characters/Smonk/S0/Ability_X/ReactiveRes/UIAssets/TX_UI_SmonkRes_WingletOrnaments"),
        // Tejo UIData_Cashew_{4,Q,E,X} points to the same original icon folder.
        ("ability:Cashew:0","/Game/Characters/Cashew/Icons/TX_UI_Cashew_C"),
        ("ability:Cashew:1","/Game/Characters/Cashew/Icons/TX_UI_Cashew_Q"),
        ("ability:Cashew:2","/Game/Characters/Cashew/Icons/TX_UI_Cashew_E"),
        ("ability:Cashew:3","/Game/Characters/Cashew/Icons/TX_UI_Cashew_X"),
        ("sova:fury:Charge1", Panels + "Abilities/assets/Hunter/TX_HUD_Abilties_Hunter_ULT_Charge1"),
        ("sova:fury:Charge2", Panels + "Abilities/assets/Hunter/TX_HUD_Abilties_Hunter_ULT_Charge2"),
        ("sova:fury:Charge3", Panels + "Abilities/assets/Hunter/TX_HUD_Abilties_Hunter_ULT_Charge3"),
        ("sova:fury:Charge4", Panels + "Abilities/assets/Hunter/TX_HUD_Abilties_Hunter_ULT_Charge4"),
        ("sova:fury:Charge5", Panels + "Abilities/assets/Hunter/TX_HUD_Abilties_Hunter_ULT_Charge5"),
        ("sova:fury:MeterBacking", Panels + "Abilities/assets/Hunter/TX_HUD_Abilties_Hunter_ULT_MeterBacking"),
        ("sova:fury:MeterFill", Panels + "Abilities/assets/Hunter/TX_HUD_Abilties_Hunter_ULT_MeterFill"),
        ("sova:fury:OverlayArrow", Panels + "Abilities/assets/Hunter/TX_HUD_Abilties_Hunter_ULT_OverlayArrow"),
        ("sova:fury:OverlayLL", Panels + "Abilities/assets/Hunter/TX_HUD_Abilties_Hunter_ULT_OverlayLL"),
        ("sova:fury:OverlayLM", Panels + "Abilities/assets/Hunter/TX_HUD_Abilties_Hunter_ULT_OverlayLM"),
        ("sova:fury:OverlayLMS", Panels + "Abilities/assets/Hunter/TX_HUD_Abilties_Hunter_ULT_OverlayLMS"),
        ("sova:fury:OverlayML", Panels + "Abilities/assets/Hunter/TX_HUD_Abilties_Hunter_ULT_OverlayML"),
        ("sova:fury:OverlayMM", Panels + "Abilities/assets/Hunter/TX_HUD_Abilties_Hunter_ULT_OverlayMM"),
        ("sova:fury:OverlayQuad", Panels + "Abilities/assets/Hunter/TX_HUD_Abilties_Hunter_ULT_OverlayQuad"),
        ("sova:fury:OverlayQuadWarning", Panels + "Abilities/assets/Hunter/TX_HUD_Abilties_Hunter_ULT_OverlayQuadWarning"),
        ("sova:fury:ShadowLL", Panels + "Abilities/assets/Hunter/TX_HUD_Abilties_Hunter_ULT_ShadowLL"),
        ("sova:fury:ShadowLM", Panels + "Abilities/assets/Hunter/TX_HUD_Abilties_Hunter_ULT_ShadowLM"),
        ("sova:fury:ShadowOverlayQuad", Panels + "Abilities/assets/Hunter/TX_HUD_Abilties_Hunter_ULT_ShadowOverlayQuad"),
        ("sova:fury:reticle", Panels + "Crosshairs/TX_Hud_Crosshair_JoulesShot"),
        ("fade:prowler:bend","/Game/UI/Textures/Icons/AbilityIndicators/TX_UI_AbilityIndicator_ControllableBend"),
        ("skye:scout:attack","/Game/UI/Textures/Icons/AbilityIndicators/TX_UI_AbilityIndicator_Throw"),
        ("skye:scout:cancel","/Game/UI/Textures/Icons/AbilityIndicators/TX_UI_AbilityIndicator_Cancel"),
        ("tejo:drone:outer","/Game/Characters/Cashew/S0/UI/assets/Textures/Drone/TX_UI_Drone_OuterReticle"),
        ("tejo:drone:wing","/Game/Characters/Cashew/S0/UI/assets/Textures/Drone/TX_UI_DroneBarWinglet"),
        ("tejo:drone:tech","/Game/Characters/Cashew/S0/UI/assets/Textures/Drone/TX_UI_DroneDecoration_TechBar"),
        ("tejo:drone:top","/Game/Characters/Cashew/S0/UI/assets/Textures/Drone/TX_UI_DroneTopWinglet"),
        ("tejo:drone:progress","/Game/Characters/Cashew/S0/UI/assets/Textures/TX_UI_DroneProgressBarMask"),
        ("tejo:map:e:ornament","/Game/Characters/Cashew/S0/UI/assets/Textures/TX_UI_E_MapOrnament"),
        ("tejo:map:x:ornament","/Game/Characters/Cashew/S0/UI/assets/Textures/TX_UI_X_MapOrnament"),
        ("tejo:map:x:arrow","/Game/Characters/Cashew/S0/UI/assets/Textures/TX_UI_CashewArrow_AOE_X"),
        ("tejo:map:detail:header","/Game/Characters/Cashew/S0/UI/assets/Textures/TX_UI_MapOrnamentDetailHeader"),
        ("tejo:map:detail:text","/Game/Characters/Cashew/S0/UI/assets/Textures/TX_UI_MapOrnamentsDetail"),
        ("tejo:map:missile","/Game/Characters/Cashew/S0/VFX/E/Textures/Cashew_E_Hud_Missile_Flip_TFX"),

        ("ability:Stealth:0","/Game/Characters/Stealth/S0/AbilityIcons/TX_Stealth5"),
        ("ability:Stealth:1","/Game/Characters/Stealth/S0/AbilityIcons/TX_Stealth1"),
        ("ability:Stealth:2","/Game/Characters/Stealth/S0/AbilityIcons/TX_Stealth3"),
        ("ability:Stealth:3","/Game/Characters/Stealth/S0/AbilityIcons/TX_Stealth4"),
        ("ability:Sequoia:0","/Game/UI/InGame/HUD/Abilities/assets/ShippingIcons/Sequoia/TX_Sequoia_Barrier"),
        ("ability:Sequoia:1","/Game/UI/InGame/HUD/Abilities/assets/ShippingIcons/Sequoia/TX_Sequoia_Fragile"),
        ("ability:Sequoia:2","/Game/UI/InGame/HUD/Abilities/assets/ShippingIcons/Sequoia/TX_Sequoia_Wall"),
        ("ability:Sequoia:3","/Game/UI/InGame/HUD/Abilities/assets/ShippingIcons/Sequoia/TX_Sequoia_ArenaDuel"),
        ("ability:Paprika:0","/Game/Characters/Paprika/S0/Icons/TX_UI_Paprika_C"),
        ("ability:Paprika:1","/Game/Characters/Paprika/S0/Icons/TX_UI_Paprika_Q"),
        ("ability:Paprika:2","/Game/Characters/Paprika/S0/Icons/TX_UI_Paprika_E"),
        ("ability:Paprika:3","/Game/Characters/Paprika/S0/Icons/TX_UI_Paprika_X"),
        ("ability:Nox:0","/Game/Characters/Nox/S0/AbilityIcons/TX_UI_Nox_C"),
        ("ability:Nox:1","/Game/Characters/Nox/S0/AbilityIcons/TX_UI_Nox_Q"),
        ("ability:Nox:2","/Game/Characters/Nox/S0/AbilityIcons/TX_UI_Nox_E"),
        ("ability:Nox:3","/Game/Characters/Nox/S0/AbilityIcons/TX_UI_Nox_X"),
        ("ability:Terra:0","/Game/Characters/Terra/S0/Icons/TX_UI_Terra_C"),
        ("ability:Terra:1","/Game/Characters/Terra/S0/Icons/TX_UI_Terra_Q"),
        ("ability:Terra:2","/Game/Characters/Terra/S0/Icons/TX_UI_Terra_E"),
        ("ability:Terra:3","/Game/Characters/Terra/S0/Icons/TX_UI_Terra_X"),
        ("ability:Pine:0","/Game/UI/Shared/Icons/Character/Abilities/Pine/TX_UI_Pine_C"),
        ("ability:Pine:1","/Game/UI/Shared/Icons/Character/Abilities/Pine/TX_UI_Pine_Q"),
        ("ability:Pine:2","/Game/UI/Shared/Icons/Character/Abilities/Pine/TX_UI_Pine_E"),
        ("ability:Pine:3","/Game/UI/Shared/Icons/Character/Abilities/Pine/TX_UI_Pine_X"),
        ("ability:Iris:0","/Game/Characters/Iris/S0/Icons/TX_UI_Iris_C1"),
        ("ability:Iris:1","/Game/Characters/Iris/S0/Icons/TX_UI_Iris_Q"),
        ("ability:Iris:2","/Game/Characters/Iris/S0/Icons/TX_UI_Iris_E"),
        ("ability:Iris:3","/Game/Characters/Iris/S0/Icons/TX_UI_Iris_X"),
        ("ability:Iris:heal","/Game/Characters/Iris/S0/Icons/TX_UI_Iris_C2"),
        ("ability:Paprika:passive","/Game/Characters/Paprika/S0/Icons/TX_UI_Paprika_Passive"),
        ("ability:Cable:0","/Game/UI/InGame/HUD/Abilities/assets/ShippingIcons/Cable/TX_Cable_NetToss"),
        ("ability:Cable:1","/Game/UI/InGame/HUD/Abilities/assets/ShippingIcons/Cable/TX_Cable_SoundSensor"),
        ("ability:Cable:2","/Game/UI/InGame/HUD/Abilities/assets/ShippingIcons/Cable/TX_Cable_CableJam"),
        ("ability:Cable:3","/Game/UI/InGame/HUD/Abilities/assets/ShippingIcons/Cable/TX_Cable_FishingHook"),
        ("ability:Mage:0", "/Game/UI/Shared/Icons/Character/Abilities/Mage/TX_Icon_Mage_ReworkGrenade"),
        ("ability:Mage:1", "/Game/UI/Shared/Icons/Character/Abilities/Mage/TX_Mage_WaterWall"),
        ("ability:Mage:2", "/Game/UI/Shared/Icons/Character/Abilities/Mage/TX_Icon_Mage_ReworkSmoke"),
        ("ability:Mage:3", "/Game/UI/Shared/Icons/Character/Abilities/Mage/TX_Icon_Mage_ReworkWave"),
        ("ability:AggroBot:0", Shipping + "AggroBot/TX_Aggrobot_MoshPit"),
        ("ability:AggroBot:1", Shipping + "AggroBot/TX_Aggrobot_Wingman"),
        ("ability:AggroBot:2", Shipping + "AggroBot/TX_Aggrobot_Dizzy"),
        ("ability:AggroBot:3", Shipping + "AggroBot/TX_Aggrobot_Thrash"),
        ("ability:Pandemic:0", Shipping + "Pandemic/TX_Pandemic_AcidLauncher"),
        ("ability:Pandemic:1", Shipping + "Pandemic/TX_Pandemic_SmokeGrenade"),
        ("ability:Pandemic:2", Shipping + "Pandemic/TX_Pandemic_SmokeWall"),
        ("ability:Pandemic:3", Shipping + "Pandemic/TX_Pandemic_ToxicWorld"),
        ("cypher:cam:TopLeft", Panels + "Abilities/Gumshoe/Camera/TX_Gumshoecamera_TopLeft"),
        ("cypher:cam:TopRight", Panels + "Abilities/Gumshoe/Camera/TX_Gumshoecamera_TopRight"),
        ("cypher:cam:BottomLeft", Panels + "Abilities/Gumshoe/Camera/TX_Gumshoecamera_BottomLeft"),
        ("cypher:cam:BottomRight", Panels + "Abilities/Gumshoe/Camera/TX_Gumshoecamera_BottomRight"),
        ("cypher:cam:Center", Panels + "Abilities/Gumshoe/Camera/TX-Gumshoecamera_Center"),
        ("cypher:cam:Reticle", Panels + "Crosshairs/tx_reticle_Nor_persuader_shotgun"),
        ("sova:drone:E_Battery_Icon", Panels + "Abilities/Hunter/assets/Drone/TX_HUD_Abilties_Hunter_E_Battery_Icon"),
        ("sova:drone:E_CenterReticle_Center", Panels + "Abilities/Hunter/assets/Drone/TX_HUD_Abilties_Hunter_E_CenterReticle_Center"),
        ("sova:drone:E_CenterReticle_normal", Panels + "Abilities/Hunter/assets/Drone/TX_HUD_Abilties_Hunter_E_CenterReticle_normal"),
        ("sova:drone:E_CenterReticle", Panels + "Abilities/Hunter/assets/Drone/TX_HUD_Abilties_Hunter_E_CenterReticle"),
        ("sova:drone:E_CircleFragment", Panels + "Abilities/Hunter/assets/Drone/TX_HUD_Abilties_Hunter_E_CircleFragment"),
        ("sova:drone:E_Dart_Icon", Panels + "Abilities/Hunter/assets/Drone/TX_HUD_Abilties_Hunter_E_Dart_Icon"),
        ("sova:drone:E_Health_Icon", Panels + "Abilities/Hunter/assets/Drone/TX_HUD_Abilties_Hunter_E_Health_Icon"),
        ("sova:drone:E_Hori_line_2px", Panels + "Abilities/Hunter/assets/Drone/TX_HUD_Abilties_Hunter_E_Hori_line_2px"),
        ("sova:drone:hori_Gauge_BG", Panels + "Abilities/Hunter/assets/Drone/TX_HUD_Abilties_Hunter_hori_Gauge_BG"),
        ("sova:drone:hori_Gauge_Fill", Panels + "Abilities/Hunter/assets/Drone/TX_HUD_Abilties_Hunter_hori_Gauge_Fill"),
        ("sova:drone:MainCircle_solo", Panels + "Abilities/Hunter/assets/Drone/TX_HUD_Abilties_Hunter_MainCircle_solo"),
        ("sova:drone:MainCircle", Panels + "Abilities/Hunter/assets/Drone/TX_HUD_Abilties_Hunter_MainCircle"),
        ("sova:drone:Verti_Gauge_BG", Panels + "Abilities/Hunter/assets/Drone/TX_HUD_Abilties_Hunter_Verti_Gauge_BG"),
        ("sova:drone:Verti_Gauge_Fill", Panels + "Abilities/Hunter/assets/Drone/TX_HUD_Abilties_Hunter_Verti_Gauge_Fill"),
        ("sova:bow:bounce0", Panels + "AbiltyContainer/assets/TX_Bounce_0"),
        ("sova:bow:bounce1", Panels + "AbiltyContainer/assets/TX_Bounce_1"),
        ("prompt_crown", Panels + "Abilities/assets/TargetingTextures/TX_Button_Prompt_Crown"), ("prompt_sides", Panels + "Abilities/assets/TargetingTextures/TX_Button_Prompt_Base"),
        ("prompt_base", Panels + "Abilities/assets/TargetingTextures/TX_2ButtonPrompt_Base"),
        ("ability_back", "/Game/UI/Screens/Shared/Magic/Ether_Smoke_Anim"), ("ability_front", "/Game/UI/Screens/Shared/Magic/Ether_Spark_Anim"),
        // what each of the two buttons of the mouse does with one of them in the hands
        ("prompt:Wushu:3:0", Abilities + "Wushu_X_Dagger"), ("prompt:Wushu:3:1", Abilities + "Icons_Abilities_WushuULT"),
        ("kill:Jett:X", Abilities + "Wushu_X_Dagger"),
        ("chat_arrow", "/Game/UI/OutOfGame/MainMenu/Social/assets/TX_icon_chatNotPinned"),
        ("spike", "/Game/UI/Screens/Shared/Icons/Weapons/TX_Icon_Bomb_v2"),
        ("spike_planted", "/Game/UI/Screens/Shared/Icons/Weapons/TX_Icon_Bomb_v2_flipped"),
        // the top of a deathmatch, and its announcements
        ("ffa_card", FreeForAll + "PC_BG"), ("ffa_back", FreeForAll + "_AnnouncmentBGAlpha"),
        ("ffa_color", FreeForAll + "_Announcment_PlayerColor"), ("ffa_border", FreeForAll + "_AnnouncmentBorder"),
        ("ffa_band", Panels + "KillCallout/assets/TX_HUD_CombatReport_BarGradiant"),
        ("mode:Deathmatch", Modes + "Cover_Deathmatch"),
        ("shop_frame", "/Game/UI/InGame/Shop/Assets/Textures/TX_UI_InGameShop_ScreenFrameOrnaments"),
        ("shop_side", "/Game/UI/InGame/Shop/Assets/Textures/TX_UI_Shop_ItemDetailOrnament"),
        ("shop_doll", "/Game/GameModes/_Core/StageLoadouts/Textures/TX_UI_WeaponDetailDoll"),
        ("shop_doll_ring", "/Game/GameModes/_Core/StageLoadouts/Textures/TX_UI_WeaponDetailDollOrnament"),
        // of each place of the main menu, by the name of its map; loading: while it opens
        ("loading:Menu", "/Game/UI/OutOfGame/MainMenu/Backgrounds/UI_HomepageFallback"),
        ("loading:Skins", "/Game/UI/OutOfGame/Transitions/Assets/Loading_Range"),
        ("mode:Rhythm", Modes + "AROS"),
        ("mode:Skins", Modes + "Range")];
    // every map of the game: how its files call it, its name and the picture seen while it opens
    static readonly (string File, string Name, string? Loading)[] Maps = [("Ascent", "Ascent", "Loading_Ascent"), ("Bonsai", "Split", "Loading_Split"),
        ("Triad", "Haven", "Loading_Haven"), ("Duality", "Bind", "Loading_Bind"), ("Port", "Icebox", "Loading_Icebox"), ("Foxtrot", "Breeze", "Valorant_Loading_Breeze"),
        ("Canyon", "Fracture", "Loading_Canyon"), ("Pitt", "Pearl", "Loading_Pearl"), ("Jam", "Lotus", "Loading_Lotus"), ("Juliett", "Sunset", null),
        ("Infinity", "Abyss", "Valorant_Loading_Abyss"), ("Rook", "Corrode", "Valorant_Loading_Corrode"), ("Plummet", "Summit", "Valorant_Loading_Summit")];
    static readonly (string Name, string File)[] Fonts = [("Regular", "DINNext_Regular"), ("Medium", "DINNext_Medium"), ("Bold", "DINNext_Bold"),
        ("Light", "DINNext_Light"), ("Title", "Tungsten-Bold")];


    // Callout regions are game-local data: export a separate optional text file, not hardcoded coordinates or packaged map assets.
    // Each row is map alias, world X/Y/Z of the original minimap text component, then its authored region name.
    static void SaveCallouts(DefaultFileProvider game, string output) {
        var lines = new List<string>();
        static string Owner(Newtonsoft.Json.Linq.JObject item) {
            var name = (string?)item["Outer"]?["ObjectName"] ?? "";
            var split = name.LastIndexOf('.');
            return split<0 ? "" : name[(split+1)..].TrimEnd('\'');
        }
        static double Value(Newtonsoft.Json.Linq.JToken? node, string key, double fallback=0) => (double?)node?[key] ?? fallback;
        foreach (var (file, _, _) in Maps) try {
            var path = game.Files.Keys.FirstOrDefault(p=>p.Contains("/Maps/"+file+"/",StringComparison.OrdinalIgnoreCase) && p.EndsWith(".umap",StringComparison.OrdinalIgnoreCase) && Path.GetFileName(p).Contains("Callout",StringComparison.OrdinalIgnoreCase));
            if(path==null)continue;
            var package="/Game/"+path[(path.IndexOf("Content/",StringComparison.OrdinalIgnoreCase)+8)..^5];
            var exports = game.LoadPackage(package).GetExports().Where(o=>o.ExportType.Contains("CalloutRegion",StringComparison.OrdinalIgnoreCase)||o.ExportType=="SceneComponent"||o.ExportType=="AresFastMinimapTextComponent")
                .Select(o=>Newtonsoft.Json.Linq.JObject.Parse(Newtonsoft.Json.JsonConvert.SerializeObject(o))).ToArray();
            var roots=exports.Where(o=>(string?)o["Type"]=="SceneComponent" && (string?)o["Name"]=="RootComponent").GroupBy(Owner).ToDictionary(g=>g.Key,g=>g.First());
            var text=exports.Where(o=>(string?)o["Type"]=="AresFastMinimapTextComponent").GroupBy(Owner).ToDictionary(g=>g.Key,g=>g.First());
            foreach(var actor in exports.Where(o=>o["Properties"]?["RegionName"]!=null)){
                var name = (string?)actor["Name"]??"";
                var props=actor["Properties"]!;
                var label = (string?)props["RegionName"]?["LocalizedString"] ?? (string?)props["RegionName"]?["SourceString"];
                if(string.IsNullOrWhiteSpace(label)||!roots.TryGetValue(name,out var root))continue;
                var origin=root["Properties"]?["RelativeLocation"];
                if(origin==null)continue;
                var extra=text.TryGetValue(name,out var textComponent)?textComponent["Properties"]?["RelativeLocation"]:null;
                var scale=root["Properties"]?["RelativeScale3D"]; var rotation=root["Properties"]?["RelativeRotation"];
                double dx=Value(extra,"X")*Value(scale,"X",1),dy=Value(extra,"Y")*Value(scale,"Y",1);
                double yaw=Value(rotation,"Yaw")*System.Math.PI/180.0;
                double x=Value(origin,"X")+dx*System.Math.Cos(yaw)-dy*System.Math.Sin(yaw);
                double y=Value(origin,"Y")+dx*System.Math.Sin(yaw)+dy*System.Math.Cos(yaw);
                double z=Value(origin,"Z")+Value(extra,"Z")*Value(scale,"Z",1);
                var super=((string?)props["SuperRegion"]??"").Split("::").Last();
                if((super=="A"||super=="B"||super=="C"||super=="Mid")&&!label.StartsWith(super+" ",StringComparison.OrdinalIgnoreCase)&&!string.Equals(label,super,StringComparison.OrdinalIgnoreCase))
                    label=super+" "+label;
                if(label=="Spawn"&&super=="AttackerSide")label="Attacker Spawn";
                if(label=="Spawn"&&super=="DefenderSide")label="Defender Spawn";
                label=label.Replace('\t',' ').Replace('\r',' ').Replace('\n',' ');
                lines.Add(FormattableString.Invariant($"{file}\t{x:0.###}\t{y:0.###}\t{z:0.###}\t{label}"));
            }
        }catch(Exception e){Log.Step("Notice","Callout regions not read: "+file+" "+e.Message);}
        if(lines.Count>0){
            var part=output+".callouts.partial";File.WriteAllLines(part,lines,new UTF8Encoding(false));File.Move(part,output+".callouts",true);
            Log.Step("Map callout labels",lines.Count.ToString());
        }
    }

    public static int Read(DefaultFileProvider game, string output) {
        var images = Drawings.ToList();
        foreach (var (file, name, loading) in Maps) {
            images.Add(("mode:" + file, $"/Game/UI/Textures/MapBackgrounds/TX_UI_Background_Map_{name}_Lobby"));
            if (loading != null) images.Add(("loading:" + file, "/Game/UI/OutOfGame/Transitions/Assets/" + loading));
        }
        // Original map textures for map-targeted powers: the UI data names the fog-of-war layer for every map.
        foreach (var (file, _, _) in Maps) {
            try {
                var ui = Stats.Inheritance(Stats.Standard(game, $"/Game/Maps/{file}/{file}_UIData"));
                if (Stats.Package(Stats.Value(ui, "DisplayIcon")) is {} map) images.Add(("minimap:" + file, map));
                var revealed=game.Files.Keys.Where(p=>p.Contains("/Minimap/Maps/"+file+"/",StringComparison.OrdinalIgnoreCase)&&p.EndsWith(".uasset",StringComparison.OrdinalIgnoreCase)&&Path.GetFileName(p).Contains("Revealed",StringComparison.OrdinalIgnoreCase)).OrderByDescending(p=>p.Contains("Update",StringComparison.OrdinalIgnoreCase)).FirstOrDefault();if(revealed!=null)images.Add(("brimmap:"+file,"/Game/"+revealed[(revealed.IndexOf("Content/")+8)..^7]));
            } catch (Exception e) { Log.Step("Notice","Minimap not read: "+file+" "+e.Message); }
        }
        images.Add(("omen:map:cursor","/Game/UI/InGame/HUD/Minimap/TX_HUD_minimap_background_512x512"));
        images.Add(("iris:map:lut","/Game/Characters/Iris/S0/VFX/E/Textures/IRIS_E_Color-Minimap_LUT"));
        images.Add(("iris:map:decal","/Game/Characters/Iris/S0/VFX/E/Textures/VFX_Iris_E_decal_TFX"));
        images.Add(("iris:map:bg","/Game/VFX/Textures/AlphaGradient/AlphaGrad_ScrollB"));
        images.Add(("phoenix:flash:core","/Game/VFX/BuffsDebuffs/Textures/GlowA01_DIFF"));
        images.Add(("phoenix:flash:noise","/Game/VFX/Textures/NoiseDissolve/T_Noise_Snow_Grayscale"));
        images.Add(("omen:shadow:toggle","/Game/UI/Textures/Icons/AbilityIndicators/TX_UI_AbilityIndicator_DimensionShift"));
        foreach (var (name, _, _) in Weapon.All) {
            // what the inventory and the killfeed show is on the data of the weapon's interface
            var ui = new Weapon(game, name).Interface();
            if (Stats.Package(Stats.Value(ui, "DisplayIcon")) is {} icon) images.Add(("gun:" + name, icon));
            if (Stats.Package(Stats.Value(ui, "KillStreamIcon")) is {} kill) images.Add(("kill:" + name, kill));
        }
        images.Add(("gun:Knife", "/Game/UI/Screens/Shared/Icons/Weapons/icons/TX_Hud_Knife_Standard"));
        images.Add(("kill:Knife", Panels + "KillCallout/assets/TX_Hud_Knife_Standard_S"));
        // the icon of DmgType_FallDamage
        images.Add(("kill:Fall", Stats.Package(Stats.Value(Stats.Inheritance(Stats.Standard(game, "/Game/DamageTypesShared/DmgType_FallDamage")), "KillIcon.Texture"))!));
        foreach (var (file, feed, icon) in Weapon.Faces(game)) {
            images.Add(("agent:" + file, feed));
            images.Add(("face:" + file, icon));
        }

        using var body = new MemoryStream();
        var good = 0;
        using (var w = new BinaryWriter(body, Encoding.UTF8, true))
            foreach (var (name, file) in images)
                try {
                    var t = new Materials(game) { OfWeapon = true };
                    if (t.Tex(game.LoadPackageObject<UTexture2D>(file)) < 0) throw new InvalidDataException("format not read");
                    var x = t.Textures[0];
                    Weapon.Text(w, name);
                    w.Write(x.Srgb ? 0 : 1);
                    w.Write((int)x.Format);
                    w.Write(x.W);
                    w.Write(x.H);
                    w.Write(x.Mips.Length);
                    foreach (var m in x.Mips) {
                        w.Write(m.Length);
                        w.Write(m);
                    }
                    good++;
                    if (Environment.GetEnvironmentVariable("EXTRACTOR_LOGIC") != null)
                        Console.WriteLine($"{name}\t{x.Format}\t{x.W}x{x.H}\t{(x.Srgb ? "srgb" : "linear")}");
                } catch (Exception e) {
                    Log.Step("Notice", $"{name} not read: {e.Message} ({file})");
                }
        using (var s = new BinaryWriter(File.Create(output + ".partial"))) {
            s.Write("TRUl"u8);
            s.Write(good);
            s.Write(body.ToArray());
            s.Write(Fonts.Length);
            foreach (var (name, f) in Fonts) {
                var data = game.LoadPackageObject<UFontFace>("/Game/UI/Fonts/FinalFonts/" + f).FontFaceData?.Data
                    ?? game.SaveAsset("ShooterGame/Content/UI/Fonts/FinalFonts/" + f + ".ufont");
                Weapon.Text(s, name);
                s.Write(data.Length);
                s.Write(data);
            }
            Weapon.SaveSounds(game, s, ["Play_Ares_Mode_Bomb_BarrierCountdown", "Play_sfx_UI_RoundWon", "Play_sfx_UI_RoundLost", "Play_UI_MainLobby_ChatTick",
                "Play_UI_MainLobby_ButtonHover", "Play_UI_MainLobby_NavBarClick", "Play_UI_Collection_SubNav_Hover",
                "Play_UI_Collection_GunHover", "Play_UI_Collection_GunSelect", "Play_UI_Collection_SkinEquip",
                "Play_UI_CharacterSelect_ChooseHover", "Play_UI_CharacterSelect_Choose",
                "Play_UI_Shop_Open", "Play_UI_Shop_Close", "Play_UI_Shop_Mouseover", "Play_UI_Shop_Item_Buy", "Play_UI_MainLobby_MenuDropDown",
                "Play_UI_MainLobby_ExitPanel_Open", "Play_UI_MainLobby_ExitPanel_Close",
                "UI_ModelViewer_Skins_Pressed", "Play_UI_MatchFound_Sweetener"], layeredFrom: 4);
        }
        File.Move(output + ".partial", output, true);
        try {SaveCallouts(game,output);} catch(Exception e) {Log.Step("Notice","Optional map callouts not written: "+e.Message);}
        Log.Step("HUD of the game ready", $"{good} drawings of {images.Count}, {Fonts.Length} fonts");
        return good == images.Count ? 0 : 1;
    }
}



