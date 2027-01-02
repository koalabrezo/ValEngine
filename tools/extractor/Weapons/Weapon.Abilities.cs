using System.Numerics;
using CUE4Parse.UE4.Objects.Core.Math;
using CUE4Parse.UE4.Assets.Objects;
using CUE4Parse.UE4.Objects.UObject;

// What is seen and heard of the abilities of an agent. Goes only to the local data folder.
sealed partial class Weapon {
    // "TRJ6"; textures; materials; paints; bones of the arms and of what the ability holds in front of them (names,
    // parents and pose); how many things it holds, each one on the bone "Knife" and its number, and their model; the
    // bone of the hand they hang from, or nothing when they are in front of the camera; the other looks of what hangs there, with the first
    // word of the clips that show each; the pieces of what stays in the world: whose they are, how they
    // turn, their place and their model; for the hands while they hold something (the first word
    // of the name of its clips), the two springs the camera pulls (strength and damping) and the two sets of poses they blend (change per
    // second and degrees); clips: name,
    // seconds it takes to come in and to go out, times its speed, whether it repeats, when it hides what is held, on the arms and, if it has one, on what they hold;
    // events, which are the names the rules use (src/game/abilities): clip, sounds that stop, sounds that start and from where, effects it ends; effects,
    // with the action of the event they start with; sounds, each one with the seconds it takes to go, and each voice with how much its
    // volume varies, its volume by distance, the seconds it takes to come in, the cents it bends and its volume while the player looks
    // straight ahead and while turning; what the agent says: the events that bring it, its priority, the seconds before it and the
    // seconds it may wait for its turn, its sound and how much the volume of each voice varies;
    // what paints the ground: whose it is, its material, half of the side of its image around the center, which of its numbers are the x, the y
    // and the z of the center, and its four curves along its life: which numbers, scale and start of the time, values.
    // An effect in the world has "@" and a number after the name, so that two of the same can end apart.
    const int InWorld = 4;
    sealed record AbilityClip(string Name, string Arms, string? Held = null, float Enters = 0, float Leaves = 0, float Rate = 1, bool Repeats = false,
        float Hides = 0);
    enum From { Self, Place, Thrown }
    sealed record AbilityEvent(string Name, string Clip = "", string[]? Starts = null, string[]? Stops = null, From From = From.Self,
        string[]? Ends = null);
    // Point: "Camera", "Ground" (the feet), "Held" (where it leaves the hands); World: where the event says, and Ends turns it off
    sealed record AbilityEffect(string Action, string File, string Point = "Camera", float Ahead = 0, float Scale = 1, bool World = false,
        float Lag = 0, float Pitch = 0, float Tall = 0, FLinearColor? Color = null, float Aside = 0, float Shows = 0);
    // Tall: another scale upwards; Shows: the seconds its parameter "Opacity" takes to come in
    // Turns: 0 stays still, 1 to the sides, 2 also up and down. Color: of its parameter "BaseColor"
    sealed record AbilityPiece(string Of, string Model, string Material, int Turns, Pose At, FLinearColor? Color = null);
    // Reach: of the field, in the color the particle gives the material
    sealed record AbilityGround(string Of, string Particle, float Reach);
    // from the EffectAbilityVOComponent of the ability, or from the voice component of the character
    sealed record AbilityLine(string Sound, string[] Events, int Priority, float Delay = 0, float Patience = 0);
    // Alone: the model of each thing in the hands, or null when it is Held itself, with Paints over its materials ("" keeps the one it has)
    sealed record AbilitySet(string Held, string? Alone, int Many, AbilityClip[] Clips, AbilityEvent[] Events, AbilityEffect[] Effects, (string Name, string Equippable)[] Sways, string? Tracer,
        AbilityLine[] Lines, string[]? Paints = null, string Hangs = "", AbilityPiece[]? Pieces = null,
        (string Word, string[] Paints)[]? Others = null, AbilityGround[]? Grounds = null);

    static AbilitySet Jett() {
        const string root = "/Game/Characters/Wushu/S0/", vfx = root + "VFX/", x = root + "Ability_X/1P/";
        string Fp(string folder, string clip) => $"{root}{folder}/1P/Anims/FP_Wushu_S0_{clip}";
        string S(string name) => "Play_Wushu_" + name;
        AbilityClip Both(string name, string clip, float enters, float leaves, float rate = 1) =>
            new(name, Fp("Ability_X", "X_" + clip), $"{x}Anims/AB_Wushu_S0_X_{clip}", enters, leaves, rate);
        return new(x + "Models/AB_Wushu_S0_X_Skelmesh", x + "Models/AB_Wushu_S0_X_Staticmesh", 5,
        [
            new("smoke", Fp("Ability_4", "4_Smoke_Grenade_Intro")), new("smoke.hold", Fp("Ability_4", "4_Smoke_Loop"), Repeats: true),
            new("smoke.end", Fp("Ability_4", "4_Smoke_Grenade_Outro"), Enters: .2f),
            .. "EWNS".Select(side => new AbilityClip("smoke.aim." + side, Fp("Ability_4", "4_Aim" + side))),
            new("updraft", Fp("Ability_Q", "Q_CycloneBoost_Activate")),
            new("dash.forward", Fp("Ability_E", "E_DashN"), Leaves: .05f), new("dash.right", Fp("Ability_E", "E_DashE"), Leaves: .05f),
            new("dash.reverse", Fp("Ability_E", "E_DashS"), Leaves: .05f, Rate: 1.1f), new("dash.left", Fp("Ability_E", "E_DashW"), Leaves: .05f),
            Both("equip", "Equip", 0, .2f), Both("again", "Quick_Equip", 0, .2f, .75f), Both("back", "Quick_Equip", 0, .2f, 2.5f),
            .. Enumerable.Range(1, 5).Select(k => Both("throw" + k, $"Attack0{k}", k > 1 ? 0 : .05f, .2f)),
            new("burst", Fp("Ability_X", "X_RightClickAttack"), $"{x}Anims/AB_Wushu_S0_X_Attack05", 0, .2f),
            // under everything while they are out: the pose, and what is added to it
            new("held", Fp("Ability_X", "X_IdlePose"), $"{x}Anims/AB_Wushu_S0_X_Idle", Repeats: true),
            new("held.idle", Fp("Ability_X", "X_Idle"), Repeats: true),
            .. new[] { "Run", "Walk", "Jump", "Jumpland" }.Select(k => new AbilityClip("held." + k.ToLowerInvariant(), Fp("Ability_X", "X_" + k),
                $"{x}Anims/AB_Wushu_S0_X_Knives_{k}")),
            // what the spring of the camera blends: "Look" and "Look2" of the knives
            .. new[] { "Aim", "Aim2" }.SelectMany(set => "EWNS".Select(side => new AbilityClip($"held.{set.ToLowerInvariant()}.{side}",
                Fp("Ability_X", "X_" + set + side), $"{x}Anims/AB_Wushu_S0_X_Knives_{set}{side}"))),
        ],
        [
            new("smoke.throw", "smoke", [S("Grenade_Throw")]), new("smoke.letgo", "smoke.end"),
            new("smoke.fly", "", [S("Abil4_Projectile_Loop")], From: From.Thrown),
            new("smoke.open", "", [S("Grenade_PreExplode"), S("Grenade_Explode"), S("Grenade_Loop")], [S("Abil4_Projectile_Loop")], From.Place, ["smoke.fly"]),
            new("smoke.closes", "", [S("Grenade_Explode_Decay")], [S("Grenade_Loop")], From.Place, ["smoke.open"]),
            new("updraft", "updraft", [S("AbilQ_Cast")]),
            new("dash.prime", "", [S("AbilE_Cast_Start")]), new("dash.ready", "", [S("AbilE_Cast_Ready"), S("AbilE_Loop")], [S("AbilE_Cast_Start")], Ends: ["dash.prime"]),
            new("dash.warning", "", [S("AbilE_End_Warning")]), new("dash.over", "", [S("AbilE_End")], [S("AbilE_Loop")], Ends: ["dash.prime", "dash.ready", "dash.bonus"]),
            new("dash.bonus", "", Ends: ["dash.ready"]),
            new("dash.forward", "dash.forward", [S("AbilE_Cast"), S("AbilE_Cast_Forward")], [S("AbilE_Loop"), S("AbilE_End_Warning")], Ends: ["dash.prime", "dash.ready", "dash.bonus"]),
            new("dash.reverse", "dash.reverse", [S("AbilE_Cast"), S("AbilE_Cast_Back")], [S("AbilE_Loop"), S("AbilE_End_Warning")], Ends: ["dash.prime", "dash.ready", "dash.bonus"]),
            new("dash.left", "dash.left", [S("AbilE_Cast"), S("AbilE_Cast_Strafe")], [S("AbilE_Loop"), S("AbilE_End_Warning")], Ends: ["dash.prime", "dash.ready", "dash.bonus"]),
            new("dash.right", "dash.right", [S("AbilE_Cast"), S("AbilE_Cast_Strafe")], [S("AbilE_Loop"), S("AbilE_End_Warning")], Ends: ["dash.prime", "dash.ready", "dash.bonus"]),
            new("dash.arrive", "", [S("AbilE_Arrive")]),
            new("glide.jump", "", [S("AbilP_Jump")]), new("glide.land", "", [S("AbilP_Land")]),
            new("glide.start", "", [S("AbilP_Glide")]), new("glide.end", "", null, [S("AbilP_Glide")], Ends: ["glide.start"]),
            new("knives.first", "equip", [S("AbilX_Equip_Main")]), new("knives.again", "again", [S("AbilX_Equip_FromWeapon")]),
            new("knives.back", "back", [S("AbilX_Equip_FromDash")]), // after a kill they are back with nothing seen or heard: the last throw goes on to its end
            .. Enumerable.Range(1, 5).Select(k => new AbilityEvent("knives.throw" + k, "throw" + k, [S("AbilX_Cast_Dagger")])),
            // the more knives are left, the bigger it sounds
            .. Enumerable.Range(1, 5).Select(k => new AbilityEvent("knives.burst" + k, "burst", [S("AbilX_Cast_Dagger_Multi#" + k)])),
        ],
        [
            new("smoke.fly", vfx + "Ability_C/Wushu_4_SmokeBall_Proj", World: true),
            new("smoke.open", vfx + "Ability_C/Wushu_4_SmokeBall_ALLY", Scale: 1.03f, World: true),
            new("smoke.ends", vfx + "Ability_C/Wushu_4_SmokeBall_Telegraph", Scale: 1.03f, World: true),
            new("smoke.closes", vfx + "Ability_C/Wushu_4_SmokeBall_Outro", Scale: 1.03f, World: true),
            new("updraft", vfx + "Ability_Q/Wushu_Q_1P_PopUpGround", "Ground"),
            new("dash.forward", vfx + "Ability_E/Wushu_E_1P_Forward", Ahead: 150), new("dash.left", vfx + "Ability_E/Wushu_E_1P_Left", Ahead: 150),
            new("dash.right", vfx + "Ability_E/Wushu_E_1P_Right", Ahead: 150), new("dash.reverse", vfx + "Ability_E/Wushu_E_1P_Reverse", Ahead: 150),
            new("dash.prime", ParticleNamed("Proto_HUD_WushuDashCharge1P_VFX")), new("dash.ready", ParticleNamed("Proto_HUD_WushuDashState1P_VFX")),
            new("dash.bonus", ParticleNamed("Proto_HUD_WushuDashEnd1P_VFX")),
            new("glide.start", vfx + "Ability_Passive/HUD_WushuGlide1P_VFX"),
            new("knives.first", vfx + "old/Wushu_X_1P_Equip"),
            .. Enumerable.Range(1, 5).Select(k => new AbilityEffect("knives.throw" + k, ParticleNamed("Wushu_X_1P_DaggerBurst"), "Held")),
            .. Enumerable.Range(1, 5).Select(k => new AbilityEffect("knives.burst" + k, ParticleNamed("Wushu_X_1P_DaggerBurst"), "Held")),
        ], [("held", root + "Ability_X/Ability_Wushu_X_Dagger_Production"), ("smoke", root + "Ability_4/Ability_Wushu_4_Smoke")], root + "Ability_X/Tracer_Wushu_X_Dagger_Production",
        [
            new("Play_VO_Wushu_GrenadeCast", ["smoke.throw"], 3, .1f), new("Play_VO_Wushu_AbilityQCast", ["updraft"], 1, .2f),
            new("Play_VO_Wushu_AbilityECast", ["dash.forward", "dash.reverse", "dash.left", "dash.right"], 1),
            new("Play_VO_Wushu_AbilityXCast", ["knives.first"], 4, .1f),
            // the knives thrown one by one have none
            new("Play_VO_Wushu_AbilityXExert", [.. Enumerable.Range(1, 5).Select(k => "knives.burst" + k)], 3),
            new("Play_VO_Wushu_UltReady", ["ultimate.ready"], 1, 0, 15),
        ]);
    }
    // His guns are read as weapons (OfAbilities); here, the two cards, what they leave and what he says. The card goes on the bone "R_WeaponPoint" of the arms (EquippableAttachPoint1P), and not in front of the camera like
    // the knives.
    static AbilitySet Chamber() {
        const string root = "/Game/Characters/Deadeye/S0/", trap = root + "Ability_4/", vfx = root + "VFX/Ability_4/", card = trap + "1P/Models/AB_Deadeye_S0_4_DefaultCard_Skelmesh";
        string Fp(string clip) => $"{trap}1P/Anims/FP_Deadeye_S0_4_WallTrap_{clip}";
        string S(string name) => "Play_Deadeye_" + name;
        // the times are those of the montages, and the speed the one of FXC_Deadeye_4_PlaceTrap
        AbilityClip Both(string name, string clip, float enters, float leaves, float rate = 1) =>
            new(name, Fp(clip), $"{trap}1P/Anims/AB_Deadeye_S0_4_WallTrap_{clip}", enters, leaves, rate);
        // the other card, of the anchor
        const string anims = root + "Ability_E/1P/Anims/", fe = root + "VFX/Ability_E/", mi = root + "VFX/Material/";
        string Ep(string clip) => $"{anims}FP_Deadeye_S0_E_TetherTP_{clip}";
        string Card(string clip) => $"{anims}AB_Deadeye_S0_E_TetherTP_{clip}";
        string Paint(string name) => $"{mi}{name}.{name}";
        AbilityPiece Anchor(string of, string material, FLinearColor? color = null) =>
            new(of, root + "Ability_E/1P/Models/AB_Deadeye_S0_E_Teleport_Staticmesh", mi + material, 1, new(Quaternion.Identity, Vector3.Zero, new(1.25f)), color);
        // the StaticMeshRangeZone of who is aiming: a cylinder that only shows where it crosses something, high around the middle
        AbilityPiece Zone(string of, float radius, float high, float middle, FLinearColor color) =>
            new(of, "/Game/VFX/Meshes/UU_Cylinder128_STAT", mi + "DE_TPZone_RDF_MI", 0, new(Quaternion.Identity, new(0, 0, middle), new(radius, radius, high)), color);
        FLinearColor can = new(0, .150527f, .815f, 1), cannot = new(.8f, .014822f, 0, 1);
        // GameObject_Deadeye_E_Trap: the eye is on the piece that turns, which is three times its size
        var thrice = new Vector3(3);
        AbilityPiece[] Trap(string of, string still, string moves, FLinearColor? color = null) => [
            new(of, trap + "1P/Models/AB_Deadeye_S0_4_Trap_Skelmesh", still, 0, new(Quaternion.Identity, Vector3.Zero, thrice), color),
            new(of, trap + "1P/Models/AB_Deadeye_S0_4_Trap_Rotator_Skelmesh", moves, 1, new(Quaternion.Identity, Vector3.Zero, thrice), color),
            new(of, trap + "1P/Models/AB_Deadeye_S0_4_Trap_Eye_Skelmesh", moves, 2, new(Quaternion.Identity, new(0, 0, 8.732f * 3), thrice), color)];
        string paint = trap + "1P/Materials/AB_Deadeye_S0_Trap_MI", holo = root + "VFX/Material/DE_Trap_HoloPlacement_MI", under = root + "VFX/Material/DE_TrapBase_HoloPlacement_MI";
        return new(card, null, 1,
        [
            Both("trap.equip", "Equip", 0, .35f), Both("trap.place", "Place", .03f, .1f, .8f) with { Hides = .098f }, // its NotifyState_HideEquippable
            new("trap.recall", anims + "FP_Deadeye_S0_E_Teleport_Recall"),
            new("trap.change", $"{trap}1P/Anims/FP_Deadeye_S0_4_TetherTP_TPtoTrap", $"{trap}1P/Anims/AB_Deadeye_S0_4_TetherTP_TPtoTrap", Leaves: .03f),
            new("anchor.equip", Ep("Equip"), Card("Equip"), .015f, .35f), new("anchor.again", Ep("FastEquip"), Card("FastEquip"), Leaves: .35f),
            new("anchor.change", Ep("TraptoTP"), Card("TraptoTP"), Leaves: .15f),
            // the card is not seen from .1019 s on: its NotifyState_HideEquippable starts there
            new("anchor.place", anims + "FP_Deadeye_S0_E_First_Place_ArmsDown", Card("First_Place"), Leaves: .15f, Hides: 1.1666666f - 1.0647196f),
            new("anchor.depart", Ep("Depart")), new("anchor.arrive", Ep("Arrive")),
            new("anchor", Ep("Idle_Base"), Repeats: true), new("anchor.idle", Ep("Idle"), Repeats: true),
            new("anchor.run", Ep("Run")), new("anchor.walk", Ep("Walk")), new("anchor.jump", Ep("JumpStart")), new("anchor.jumpland", Ep("JumpLand")),
            .. "EWNS".Select(side => new AbilityClip("anchor.aim." + side, Ep("Aim" + side))),
            .. "EWNS".Select(side => new AbilityClip("anchor.aim2." + side, Ep("CardAim" + side))),
            // under everything while the card is out: the pose, and what is added to it
            new("trap", Fp("Idle_Base"), Repeats: true), new("trap.idle", Fp("Idle"), Repeats: true),
            new("trap.run", Fp("Run")), new("trap.walk", Fp("Walk")), new("trap.jump", Fp("JumpStart")), new("trap.jumpland", Fp("JumpLand")),
            // "Look" and "Look2" of the equippable
            .. "EWNS".Select(side => new AbilityClip("trap.aim." + side, Fp("Aim" + side))),
            .. "EWNS".Select(side => new AbilityClip("trap.aim2." + side, Fp("CardAim" + side))),
        ],
        [
            new("trap.equip", "trap.equip", [S("Trap_Equip")]), new("trap.place", "trap.place", [S("Trap_Cast")]),
            new("trap.fly", From: From.Thrown), new("trap.lands", From: From.Place, Ends: ["trap.fly"]), new("trap.form", "", [S("Trap_Formation")], From: From.Place),
            new("trap.enabled", "", [S("Trap_Enabled")], From: From.Place), new("trap.idle", "", [S("Trap_Idle_LP")], From: From.Place),
            // FXC_DeadEye_4_Trap_EnemyDetected is for its owner, wherever the trap is
            new("trap.detected", "", [S("Trap_EnemyDetected")]),
            new("trap.charge", "", [S("Trap_Charging")], From: From.Place), new("trap.cancel", "", [S("Trap_StopCharging")], [S("Trap_Charging")], From.Place),
            new("trap.disabled", "", null, [S("Trap_Idle_LP"), S("Trap_Charging")], From.Place, ["trap.zone"]), // its owner died
            new("trap.fire", "", [S("Trap_Fire")], [S("Trap_Idle_LP")], From.Place, ["trap.stands", "trap.zone"]),
            new("trap.destroyed", "", [S("Trap_Destroyed")], [S("Trap_Idle_LP"), S("Trap_Charging")], From.Place, ["trap.stands", "trap.zone"]),
            new("trap.recall", "trap.recall"), new("trap.recalled", "", [S("Trap_Recall")], [S("Trap_Idle_LP"), S("Trap_Charging")], From.Place, ["trap.stands", "trap.zone"]),
            new("trap.zone", From: From.Place),
            new("slow.open", "", [S("DebuffZone_LP")], From: From.Place), new("slow.closes", "", null, [S("DebuffZone_LP")], From.Place, ["slow.open"]),
            new("trap.change", "trap.change", [S("TPtoTrap_1P")]),
            new("anchor.equip", "anchor.equip", [S("Teleport_Equip")]), new("anchor.again", "anchor.again"), new("anchor.change", "anchor.change", [S("TraptoTP")]),
            new("anchor.place", "anchor.place", [S("Teleport_Cast")]), new("anchor.fly", From: From.Thrown), new("anchor.lands", From: From.Place, Ends: ["anchor.fly"]),
            new("anchor.form", "", ["Play_DeadEye_TeleportZone_Create"], From: From.Place), new("anchor.stands", From: From.Place),
            new("anchor.disabled", From: From.Place, Ends: ["anchor.zone"]),
            new("anchor.destroyed", "", [S("Teleport_Destroyed")], From: From.Place, Ends: ["anchor.stands", "anchor.zone"]),
            // its owner comes into its reach and can use it, or not any more
            new("anchor.near", "", [S("Teleport_Ready")]), new("anchor.away", "", [S("Teleport_Inactive")], Ends: ["anchor.near"]),
            new("anchor.recall", "trap.recall"),
            new("anchor.recalled", "", [S("Teleport_Recalled")], From: From.Place, Ends: ["anchor.stands", "anchor.zone"]),
            // what its owner is told: it was destroyed, they are not on the ground, or too far
            new("anchor.alert", "", [S("Teleport_DestroyedAlert")]), new("anchor.grounded", "", [S("Teleport_DestroyedAlert")]), new("anchor.far", "", [S("Teleport_OutOfRange")]),
            new("anchor.depart", "anchor.depart", [S("Teleport_1P")]), new("anchor.left", From: From.Place), new("anchor.arrive", "anchor.arrive"), new("anchor.there", From: From.Place),
        ],
        [
            new("trap.equip", root + "VFX/Ability_E/DE_1p_TapCardEquip_VFX", Lag: .2f),
            new("trap.fly", vfx + "Chamber_Trap_Trail", World: true), new("trap.form", vfx + "DE_Trap_Form_VFX", Scale: .7f, World: true),
            new("trap.stands", ParticleNamed("Chamber_Trap_Shadow_Base"), Scale: 2.6f, World: true, Pitch: 90),
            // ours: the game only shows its reach on the minimap. The ring of the anchor, as wide as DetectionRadius2D
            new("trap.zone", fe + "DE_Teleport_RangeZone_VFX", Scale: 1000, World: true, Tall: 21 * 50, Color: new(1, .665387f, .162029f, 1)),
            new("trap.fire", vfx + "Chamber_Trap_Fire_Base", World: true), new("trap.destroyed", vfx + "Chamber_TrapDestroy", World: true),
            new("trap.recalled", root + "VFX/Ability_E/DE_Teleport_AnchorRange_Recall_VFX", Scale: .6f, World: true),
            // as its owner sees it
            new("slow.open", vfx + "Deadeye_SlowPatch_FriendlyParticle", World: true), new("slow.open", vfx + "Deadeye_Trap_Patch_Friend", World: true),
            new("slow.open", vfx + "Deadeye_SlowPerimiterRing_Particle", World: true),
            new("anchor.equip", fe + "DE_1p_Flick_TechtooCoaster_VFX", Lag: .7f), new("anchor.change", fe + "DE_1p_Flick_TechtooCoaster_VFX", Lag: .75f),
            new("anchor.fly", vfx + "Chamber_Trap_Trail", World: true),
            // GameObject_Deadeye_E_Teleporter_Tether: what stands on it, and where it reaches
            new("anchor.stands", fe + "DE_Teleport_AnchorRange_VFX", Scale: 1.25f, World: true),
            // the particle is a child of its cylinder, 36, 36 and 50 times as large; its BaseColor is FFD570 on the screen, here in linear light
            new("anchor.zone", fe + "DE_Teleport_RangeZone_VFX", Scale: 50 * 36, World: true, Tall: 21 * 50, Color: new(1, .665387f, .162029f, 1)),
            new("anchor.near", fe + "DE_TP_1P_InOut_VFX", Aside: 50, Shows: 1),
            new("anchor.destroyed", fe + "DE_Teleport_Destroy_VFX", World: true), new("anchor.disabled", fe + "DE_Deact_Util_VFX", World: true),
            new("anchor.recalled", fe + "DE_Teleport_AnchorRange_Recall_VFX", World: true),
            new("anchor.depart", fe + "DE_1P_Teleport_VFX"), new("anchor.left", fe + "DE_Teleport_PointA_VFX", World: true),
            new("anchor.there", fe + "DE_Teleport_PointB_VFX", World: true),
        ], [("trap", trap + "Ability_Deadeye_4_Trap"), ("anchor", root + "Ability_E/Ability_Deadeye_E_Teleporter_Tethers")], null,
        [
            // DataTable_Deadeye_C_VOLines
            new("Play_VO_Deadeye_AbilityCPlace", ["trap.place"], 3), new("Play_VO_Deadeye_AbilityCHitConfirm", ["trap.hit"], 3, 1),
            new("Play_VO_Deadeye_AbilityCDestroyed", ["trap.destroyed"], 3),
            // DataTable_Deadeye_E_VOLines and DataTable_Deadeye_X_VOLines
            new("Play_VO_Deadeye_AbilityEPlace", ["anchor.place"], 3, .2f), new("Play_VO_Deadeye_AbilityEOutOfRange", ["anchor.far"], 3),
            new("Play_VO_Deadeye_AbilityEReady", ["anchor.ready"], 3), new("Play_VO_Deadeye_AbilityEDestroyed", ["anchor.destroyed"], 3),
            new("Play_VO_Deadeye_E03_AbilityXCast", ["sniper.first"], 4, .1f), new("Play_VO_Deadeye_E03_AbilityXReady", ["ultimate.ready"], 1, 0, 15),
        ], ["", root + "VFX/Material/Deadeye_Card_TrapE_Shellmesh_MI.Deadeye_Card_TrapE_Shellmesh_MI"], // FXC_Deadeye_4_Equip puts it on
        "R_WeaponPoint",
        [
            .. Trap("trap", paint, paint),
            // where it would go (FXC_Deadeye_4_Trap_LineTargeting), and where it cannot
            .. Trap("trap.aim", under, holo, can), .. Trap("trap.cannot", under, holo, cannot),
            Zone("trap.aim", 1000, 1000, 0, can), Zone("trap.cannot", 1000, 1000, 0, cannot),
            // what the card throws to the ground, and what the trap throws to who it finds: turned 90 up and 180 around
            new("trap.fly", trap + "1P/Models/AB_Deadeye_S0_4_Trap_Eye_Skelmesh", paint, 1,
                new(new((float)Math.Sqrt(.5), 0, (float)Math.Sqrt(.5), 0), Vector3.Zero, new(2))),
            Anchor("anchor", "DE_TP_Marker_MI"),
            // FXC_Deadeye_E_Targeting_Tethers
            Anchor("anchor.aim", "DE_TP_HoloPlacement_MI", can), Anchor("anchor.cannot", "DE_TP_HoloPlacement_MI", cannot),
            Zone("anchor.aim", 1800, 200, 12, can), Zone("anchor.cannot", 1800, 200, 12, cannot),
        ],
        [("anchor", [Paint("Deadeye_Card_Teleport_MI"), Paint("Deadeye_Card_Shellmesh_M")])], // FXC_Deadeye_E_Teleport_Equip puts them on
        // what Patch_Deadeye_E_Slow_Large puts on the ground, as its owner sees it, and its ClampedRadius
        [new("slow.open", vfx + "Deadeye_Trap_Patch_Friend", 600)]);
    }
    // written by its name alone: looked for in the effects of the agent
    static string ParticleNamed(string name) => "?" + name;

    public void Abilities(string agent, string output) {
        mats.Largest = 1024;
        var set = agent switch {
            "Wushu" => Jett(),
            "Deadeye" => Chamber(),
            _ => throw new InvalidDataException("no abilities known for " + agent),
        };
        using var body = new MemoryStream();
        using var w = new BinaryWriter(body);
        var arms = Open($"/Game/Characters/{agent}/S0/1P/Models/FP_{agent}_S0_Skelmesh");
        var held = Open(set.Held);  // with Alone, only bones: each thing in the hands is the same model, on its own one
        foreach (var m in new[] { arms, held }) {
            w.Write(m.Bones.Length);
            for (var i = 0; i < m.Bones.Length; i++) {
                Text(w, m.Bones[i]);
                w.Write(m.Parents[i]);
                Write(w, m.Base[i]);
            }
        }
        w.Write(set.Many);
        if (set.Alone != null) WriteMagazine(w, set.Alone, [], 10);
        else {
            w.Write(1);
            Write(w, held, set.Paints);
        }
        Text(w, set.Hangs);
        w.Write(set.Others?.Length ?? 0);
        foreach (var (rest, paint) in set.Others ?? []) {
            Text(w, rest);
            Write(w, held, paint);
        }
        w.Write(set.Pieces?.Length ?? 0);
        foreach (var p in set.Pieces ?? []) {
            Text(w, p.Of);
            w.Write(p.Turns);
            Write(w, p.At);
            recolored = p.Color is {} c ? new(null, [], new() { ["BaseColor"] = c }, []) : null;
            var paint = $"{p.Material}.{Brief(p.Material)}";
            if (game.LoadPackage(p.Model).GetExports().Any(x => x is CUE4Parse.UE4.Assets.Exports.StaticMesh.UStaticMesh)) WriteMagazine(w, p.Model, [paint], 10);
            else {
                w.Write(1);
                var m = Open(p.Model);
                Write(w, m, [.. m.Mesh.SkeletalMaterials.Select(_ => paint)]);
            }
        }
        recolored = null;
        w.Write(set.Sways.Length);
        foreach (var (name, equippable) in set.Sways) {
            Text(w, name);
            var sway = new Stats(game, equippable).ReadSway();
            foreach (var n in new[] { Names.StatSpring1, Names.StatSpring2, Names.Look1, Names.Look2 }) {
                float[] two = [.. sway.GetValueOrDefault(n, [0, 90]).Take(2)];
                Log.Step("Sway", $"{name}, {n}: {string.Join(" ", two)}");
                foreach (var v in two) w.Write(v);
            }
        }
        w.Write(set.Clips.Length);
        foreach (var c in set.Clips) {
            Text(w, c.Name);
            w.Write(c.Enters);
            w.Write(c.Leaves);
            w.Write(c.Rate);
            w.Write(c.Repeats ? 1 : 0);
            w.Write(c.Hides);
            WriteClip(w, SequenceAt(c.Arms), [arms]);
            w.Write(c.Held == null ? 0 : 1);
            if (c.Held != null) WriteClip(w, SequenceAt(c.Held), [held]);
        }
        var sounds = set.Events.SelectMany(e => (e.Starts ?? []).Concat(e.Stops ?? [])).Distinct().ToArray();
        w.Write(set.Events.Length);
        foreach (var e in set.Events) {
            Text(w, e.Name);
            Text(w, e.Clip);
            w.Write((int)e.From);
            foreach (var l in new[] { e.Stops ?? [], e.Starts ?? [] }) {
                w.Write(l.Length);
                foreach (var s in l) w.Write(Array.IndexOf(sounds, s));
            }
            w.Write(e.Ends?.Length ?? 0);
            foreach (var n in e.Ends ?? []) Text(w, n);
        }

        var part = new Effects(game);
        var vfx = game.Files.Keys.Where(f => f.Contains($"Characters/{agent}/", StringComparison.OrdinalIgnoreCase) && f.EndsWith(".uasset"))
            .GroupBy(f => Path.GetFileNameWithoutExtension(f), StringComparer.OrdinalIgnoreCase).ToDictionary(g => g.Key, g => g.First(), StringComparer.OrdinalIgnoreCase);
        foreach (var e in set.Effects) {
            var file = e.File;
            if (file[0] == '?') {
                if (!vfx.TryGetValue(file[1..], out var found)) {
                    Log.Step("Notice", "effect not found: " + file[1..]);
                    continue;
                }
                file = "/Game/" + found[(found.IndexOf("Content/") + 8)..^7];
            }
            foreach (var k in Enumerable.Range(0, e.World ? InWorld : 1))
                part.Newer(e.World ? $"{e.Action}@{k}" : e.Action, file, e.Point, [e.Ahead, e.Aside, 0], [0, 0 - MathF.Sin(e.Pitch * MathF.PI / 360), 0, MathF.Cos(e.Pitch * MathF.PI / 360)], [e.Scale, e.Scale, e.Tall > 0 ? e.Tall : e.Scale], 0, e.Lag,
                    enters: e.Color is {} c ? new() { ["BaseColor"] = [(0, c.R), (0, c.G), (0, c.B)] } : e.Shows > 0 ? new() { ["Opacity"] = [(0, 0), (e.Shows, 1)] } : null);
        }
        if (set.Tracer == null) Log.Step("Tracer", "none");
        else if (Tracers.Read(Stats.Inheritance(Stats.Standard(game, set.Tracer))) is {} tracer) {
            Log.Step("Tracer", tracer.ToString() + " " + string.Join(" ", tracer.Effects));
            part.Trace(Names.Tracer, tracer);
        } else Log.Step("Notice", "tracer without a beam: " + set.Tracer);
        w.Write(0);
        part.Write(w, Text, OfParticle, WriteMesh);
        w.Write(0);
        w.Write(0);

        // reading a sound bank takes long: all of a kind come from the same reader
        Sounds reader = new(game) { Surface = 0, Whole = true };
        var actions = sounds.Concat(sounds.Select(s => "Stop" + s[4..])).ToDictionary(s => s, s => reader.Actions(s.Split('#')[0]));
        string[] numbers = ["one", "two", "three", "four", "five"];
        w.Write(sounds.Length);
        foreach (var name in sounds) {
            var parts = name.Split('#');
            if (parts.Length > 1) reader.Choices[Sounds.KnivesLeft] = Sounds.Hash(numbers[int.Parse(parts[1]) - 1]);
            var voices = reader.Voices(parts[0]).Where(v => v.Variants.Count > 0).ToList();
            var turns = name.EndsWith("AbilP_Glide") ? voices.Count : 0;
            voices.AddRange(voices.Take(turns).Select(Sounds.WhileTurning).ToList());
            var goes = actions.Values.SelectMany(a => a.Stops).Where(p => actions[name].Plays.Contains(p.Key)).Select(p => p.Value).DefaultIfEmpty().Max();
            Text(w, name);
            WriteVoices(w, voices);
            w.Write(goes);
            foreach (var (k, v) in voices.Index()) {
                w.Write(v.Quieter);
                w.Write(v.Louder);
                foreach (var g in v.Curve) w.Write(g);
                w.Write(v.Enters);
                w.Write(v.Bends);
                w.Write(turns > 0 && k >= turns ? 0f : 1f);
                w.Write(turns > 0 && k < turns ? 0f : 1f);
            }
            Log.Step("Sound", $"{name}: {string.Join(", ", voices.Select(v => $"{v.Lag:0.00} s + {v.Variants.Max(x => x.Pcm.Length / (float)(x.Channels * x.Rate)):0.0} s at {v.Db:0.0} dB{(v.Recovery > 0 ? " repeats" : "")}{(v.Enters > 0 ? $" enters in {v.Enters:0.00} s" : "")}{(v.Bends != 0 ? $" bends {v.Bends:0} cents" : "")}"))}, goes in {goes:0.00} s");
        }
        Sounds speech = new(game) { Surface = 0 };
        w.Write(set.Lines.Length);
        foreach (var l in set.Lines) {
            w.Write(l.Events.Length);
            foreach (var e in l.Events) Text(w, e);
            w.Write(l.Priority);
            w.Write(l.Delay);
            w.Write(l.Patience);
            var voices = speech.Voices(l.Sound).Where(v => v.Variants.Count > 0).ToList();
            Text(w, l.Sound);
            WriteVoices(w, voices);
            foreach (var v in voices) {
                w.Write(v.Quieter);
                w.Write(v.Louder);
            }
            Log.Step("Line", $"{l.Sound}: {string.Join(", ", voices.Select(v => $"{v.Variants.Count} ways at {v.Db:0.0} dB"))}");
        }
        w.Write(set.Grounds?.Length ?? 0);
        foreach (var g in set.Grounds ?? []) {
            // the emitter that the game spreads over the ground (TypeDataPatch), and not the decals it replaced, which are off
            var level = game.LoadPackage(g.Particle).GetExports().First(e => e.ExportType == "ParticleLODLevel" && e.GetOrDefault("bEnabled", true)
                && e.GetOrDefault<FPackageIndex>("TypeDataModule")?.Load()?.ExportType == "ParticleModuleTypeDataPatch");
            var modules = level.GetOrDefault<FPackageIndex[]>("Modules", []).Select(x => x.Load()!).ToArray();
            var material = level.GetOrDefault<FPackageIndex>("RequiredModule").Load()!.GetOrDefault<FPackageIndex>("Material").ResolvedObject!.GetPathName();
            var curves = modules.First(x => x.ExportType == "ParticleModuleParameterDynamic").GetOrDefault<FStructFallback[]>("DynamicParams")
                .Select(x => x.GetOrDefault<FStructFallback>("ParamValue").GetOrDefault<FStructFallback>("Table")).ToArray();
            // what it gives to the material: its center and its radius are the color, and the four curves the dynamic parameter
            Dictionary<string, FLinearColor> At(int axis, float[] c) => new() { ["DecalColor"] = new(axis == 0 ? 1 : 0, axis == 1 ? 1 : 0, axis == 2 ? 1 : 0, g.Reach), ["DecalDynamicParameter"] = new(c[0], c[1], c[2], c[3]) };
            var mat = OfParticle(material, Paints.FromMesh, new(null, [], new(At(-1, [0, 0, 0, 0])), []));
            if (paints[mat] is not { Rebuild: {} rebuild } paint) throw new InvalidDataException("the paint of the ground was not read");
            var still = rebuild([], At(-1, [0, 0, 0, 0]));
            // the parameter itself and what the material makes of it, which is what its program reads
            int[] Changed(float[] to) {
                var changed = Enumerable.Range(0, still.Length).Where(k => still[k] != to[k]).ToArray();
                return changed.All(k => MathF.Abs(to[k] - still[k] - 1) < 1e-4f) ? changed : throw new InvalidDataException("the ground does more with a number than keeping it");
            }
            Text(w, g.Of);
            w.Write(mat);
            w.Write(level.GetOrDefault<FPackageIndex>("TypeDataModule").Load()!.GetOrDefault<float>("MaterialRadius"));
            for (var axis = 0; axis < 3; axis++) {
                var places = Changed(rebuild([], At(axis, [0, 0, 0, 0])));
                w.Write(places.Length);
                foreach (var k in places) w.Write(k);
                Log.Step("Ground", $"{g.Of}: center, {"xyz"[axis]}: {string.Join(", ", places)}");
            }
            for (var c = 0; c < 4; c++) {
                var places = Changed(rebuild([], At(-1, [.. Enumerable.Range(0, 4).Select(k => k == c ? 1f : 0)])));
                var values = curves[c].GetOrDefault<float[]>("Values", []);
                w.Write(places.Length);
                foreach (var k in places) w.Write(k);
                w.Write(curves[c].GetOrDefault<float>("TimeScale"));
                w.Write(curves[c].GetOrDefault<float>("TimeBias"));
                w.Write(values.Length);
                foreach (var v in values) w.Write(v);
                Log.Step("Ground", $"{g.Of}: numbers {string.Join(", ", places)} from {values[0]} to {values[^1]}");
            }
            Log.Step("Ground", $"{g.Of}: each piece {paint.Number?.Invoke("Radius")}");  // kPiece in chamber.cpp
        }
        var tmp = output + ".partial";
        using (var o = new BinaryWriter(File.Create(tmp, 1 << 20, FileOptions.SequentialScan))) {
            o.Write("TRJ6"u8);
            Map.WriteMaterials(o, mats.Textures, allReady);
            Paints.Write(o, paints);
            body.WriteTo(o.BaseStream);
        }
        File.Move(tmp, output, true);
        foreach (var (k, n) in mats.Notices.Concat(original.Notices)) Log.Step("Notice", $"{k}: {n}");
        Log.Step("Abilities ready", $"{new FileInfo(output).Length / 1048576.0:0.0} MB in {output}");
    }
}
