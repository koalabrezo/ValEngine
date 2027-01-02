// What is seen and heard of the abilities of an agent. Goes only to the local data folder.
sealed partial class Weapon {
    // "TRJ7"; textures; materials; paints; bones of the arms and of what the ability holds in front of them (names,
    // parents and pose); how many things it holds, each one on the bone "Knife" and its number, and their model; for the hands while they hold something (the first word
    // of the name of its clips), the two springs the camera pulls (strength and damping) and the two sets of poses they blend (change per
    // second and degrees); clips: name,
    // seconds it takes to come in and to go out, times its speed, whether it repeats, on the arms and, if it has one, on what they hold;
    // events, which are the names the rules use (src/game/abilities): clip, sounds that stop, sounds that start and from where, effects it ends; effects,
    // with the action of the event they start with; sounds, each one with the seconds it takes to go, and each voice with how much its
    // volume varies, its volume by distance, the seconds it takes to come in, the cents it bends and its volume while the player looks
    // straight ahead and while turning; what the agent says: the events that bring it, its priority, the seconds before it and the
    // seconds it may wait for its turn, its sound and how much the volume of each voice varies; walls made while playing (AbilityWall):
    // name, height, top and end borders, pieces between two points, and for the material of the inside and then of the border, its
    // number and what the rules change in it: role, and each number it moves, with how (index, times, plus); beams stretched every
    // frame (AbilityBeam): their event, the one of the air, the bones it sits on and starts from, the event of its hit, the FXC's
    // "lock" (x, y, z), the share of the way, its reach, the seconds between hits, and for each number of the collection it drives:
    // role, how many numbers, and each place (material, block, index); what shots leave on walls (AbilityImpact): event and the
    // curve of its size by distance (distance, size); meshes in front of the camera (AbilityScreen): name, how far ahead, the model,
    // its material and what the view moves in it, as for the walls; post processes (AbilityPost): name, the texture and the numbers.
    // An effect in the world has "@" and a number after the name, so that two of the same can end apart.
    const int InWorld = 4;
    sealed record AbilityClip(string Name, string Arms, string? Held = null, float Enters = 0, float Leaves = 0, float Rate = 1, bool Repeats = false);
    enum From { Self, Place, Thrown }
    sealed record AbilityEvent(string Name, string Clip = "", string[]? Starts = null, string[]? Stops = null, From From = From.Self,
        string[]? Ends = null);
    // Point: "Camera", "Ground" (the feet), "Held" (where it leaves the hands); World: where the event says, facing where it says, and
    // Ends turns it off ("!" before the name: takes it away at once). Yaw (degrees) and Sizes (x, y, z): its place on what carries it.
    sealed record AbilityEffect(string Action, string File, string Point = "Camera", float Ahead = 0, float Scale = 1, bool World = false,
        float Yaw = 0, float[]? Sizes = null);
    // from the EffectAbilityVOComponent of the ability, or from the voice component of the character
    sealed record AbilityLine(string Sound, string[] Events, int Priority, float Delay = 0, float Patience = 0);
    // A wall that the game's code builds along a line (WallMesh): the actor with its numbers, its component, the material of its inside
    // and of its border. Roles: the game's parameters that the rules change while it stands.
    sealed record AbilityWall(string Name, string Actor, string Component, string Inner, string Rim, (string Role, string Parameter)[] Roles,
        (string Parameter, string From)[] Fixed);
    // A beam that the logic of an FXC stretches every frame (FXC_Sprinter_X_Beam_Ability): on from the event Action until an event
    // ends it. Its effects of Action show on the ground and those of Air in the air (the FXC hides the first and shows the second
    // while the movement mode is falling). The effect on the point "Beam" sits at Share of the way from the FXC's "lock" to where
    // the view meets something within the FXC's TraceDistance, on the bone Root; the numbers of Collection named in Drives get what
    // the rules and the view know ("start": the bone Start, "end": that point, "ammo": the share of the magazine left). Hit is spawned
    // at that point, at most once every Every seconds.
    sealed record AbilityBeam(string Action, string Air, string Fxc, string Root, string Start, string Hit, float Share, float Every,
        string Collection, (string Role, string Parameter)[] Drives);
    // What a shot leaves where it meets a wall: the particle of an FXC's ImpactParticleMap, facing the wall, sized by the curve of
    // its distance.
    sealed record AbilityImpact(string Action, string Fxc);
    // A mesh that an FXC keeps in front of the camera (attached to the camera's TransformComponent, first person, without the changes
    // of the field of view): the mesh, the material it is drawn with (null: the mesh's own), how far ahead (the offset the FXC's
    // logic gives it, written here), the game's parameters the view moves (roles, found in the material as the walls' numbers are)
    // and the colors the FXC sets once.
    sealed record AbilityScreen(string Name, string Mesh, string? Material, float Ahead, (string Role, string Parameter)[] Roles,
        (string Parameter, float R, float G, float B)[]? Colors = null);
    // A post process material (MD_PostProcess) an FXC blends over the picture. The engine repeats its program (Renderer::post); from
    // the material come its first texture and the defaults of the scalar parameters named here.
    sealed record AbilityPost(string Name, string Material, string[] Numbers);
    // Held and Alone: null when nothing is held besides the arms
    sealed record AbilitySet(string? Held, string? Alone, int Many, AbilityClip[] Clips, AbilityEvent[] Events, AbilityEffect[] Effects, (string Name, string Equippable)[] Sways, string Tracer,
        AbilityLine[] Lines, AbilityWall[]? Walls = null, AbilityBeam[]? Beams = null, AbilityImpact[]? Impacts = null,
        AbilityScreen[]? Screens = null, AbilityPost[]? Posts = null);

    // Being concussed, the same for every character (Comp_Actor_Concussable, Buff_Global_Concuss): what the player sees and hears of
    // it, for the agents whose abilities concuss the one who uses them. FXC_Global_ConcussedWavy_Prototype: the loop while it lasts
    // and the sweep at level 0.85 (Comp_FXC_Audio_Loop, Comp_FXC_AudioBasic), the HUD particle 17 ahead (Comp_FXC_HUD_Particle), the
    // border (ConcussBorder, K2_SetRelativeLocation X 17) and the flat overlay (Blind, X 16.99, Screen_Color set to 0.9 grey in
    // UpdateMaterialParameters) on the camera, and Concuss_Post over the picture.
    const string Buffs = "/Game/VFX/BuffsDebuffs/";
    static readonly AbilityEvent[] ConcussEvents = [
        new("concussed", "", ["Play_Buff_Concuss_Base"]), new("concussed.fading", "", ["Play_Buff_Concuss_Base_Sweep"]),
        new("concussed.end", "", null, ["Play_Buff_Concuss_Base", "Play_Buff_Concuss_Base_Sweep"], Ends: ["concussed"]),
    ];
    static readonly AbilityEffect[] ConcussEffects = [new("concussed", Buffs + "Concuss", "Camera", Ahead: 17)];
    static readonly AbilityScreen[] ConcussScreens = [
        new("concuss.border", Buffs + "Meshes/Concuss_Border", null, 17, [("amount", "Concuss_Border")]),
        new("concuss.blind", Buffs + "Meshes/FullScreen_Overlay", Buffs + "Materials/FullScreen.FullScreen", 16.99f,
            [("alpha", "Screen_Alpha")], [("Screen_Color", .9f, .9f, .9f)]),
    ];
    static readonly AbilityPost[] ConcussPosts = [new("concuss", Buffs + "Materials/Concuss_Post", ["Warp", "Warp2"])];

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
    // Neon holds nothing but the arms. "sprint" and "held" are the poses of High Gear and of the gun of Overdrive (Neon::pose).
    // The gun of Overdrive has no model: WeaponMesh1P and WeaponMesh3P of Gun_Sprinter_X_HeavyLightningGun_Production have no mesh,
    // its only one is the hidden 3pScreen it keeps from the HMG, and its GunAnims1P are the HMG's clips for a gun that is not there.
    // What is seen in the hands is the arms and the beam that leaves from them.
    static AbilitySet Neon() {
        const string root = "/Game/Characters/Sprinter/S0/", beam = root + "Ability_X/FXC_Sprinter_X_Beam_Ability";
        string Fp(string folder, string clip) => $"{root}{folder}/1P/Anims/FP_Sprinter_S0_{clip}";
        string S(string name) => "Play_Sprinter_" + name;
        string[] sides = ["East", "West", "North", "South"];
        return new(null, null, 0,
        [
            new("lane", Fp("Ability_4", "4_Wall")),
            new("bolt", Fp("Ability_Q", "Q_Concuss")),
            new("sprint.equip", Fp("Ability_E", "E_Equip")),
            new("slide", Fp("Ability_E", "E_CrouchIn")), new("slide.held", Fp("Ability_X", "X_SlideIn")),
            new("sprint", Fp("Ability_E", "E_IdlePose"), Repeats: true), new("sprint.idle", Fp("Ability_E", "E_Idle"), Repeats: true),
            new("sprint.run", Fp("Ability_E", "E_Sprint_Add")), new("sprint.walk", Fp("Ability_E", "E_Walk")),
            new("sprint.jump", Fp("Ability_E", "E_Jump")), new("sprint.jumpland", Fp("Ability_E", "E_JumpLand")),
            .. "EWNS".Select(side => new AbilityClip("sprint.aim." + side, Fp("Ability_E", "E_Aim_" + side))),
            .. "EWNS".Select(side => new AbilityClip("sprint.aim2." + side, Fp("Ability_E", "E_Aim2_" + side))),
            new("equip", Fp("Ability_X", "X_Equip")), new("again", Fp("Ability_X", "X_ReEquip")),
            new("fire", Fp("Ability_X", "X_Fire"), Repeats: true), new("stop", Fp("Ability_X", "X_StopFiring")),
            new("nofuel", Fp("Ability_X", "X_NoFuel")),
            new("held", Fp("Ability_X", "X_IdlePose_Both"), Repeats: true), new("held.idle", Fp("Ability_X", "X_Idle_Both"), Repeats: true),
            new("held.run", Fp("Ability_X", "X_SprintAdd")), new("held.walk", Fp("Ability_X", "X_WalkAdd")),
            new("held.jump", Fp("Ability_X", "X_Jump")), new("held.jumpland", Fp("Ability_X", "X_JumpLand")),
            .. sides.Select(side => new AbilityClip("held.aim." + side[0], Fp("Ability_X", "X_Aim_" + side))),
            .. sides.Select(side => new AbilityClip("held.aim2." + side[0], Fp("Ability_X", $"X_Aim_{side}_Rot"))),
        ],
        [
            new("lane.throw", "lane", [S("AbilC_Cast"), S("AbilC_Projectile")]),
            new("lane.up", "", [S("AbilC_Form_L"), S("AbilC_Form_R"), S("AbilC_Loop_L"), S("AbilC_Loop_R")], From: From.Place),
            new("lane.down", "", [S("AbilC_Decay_Longer_L"), S("AbilC_Decay_Longer_R")], [S("AbilC_Loop_L"), S("AbilC_Loop_R")], From.Place, ["lane.up"]),
            // the dart that is seen ends where the lane does; the floor marks stop with the walls and go with the actor
            new("lane.land", "", Ends: ["lane.fly"]),
            new("lane.decals.off", "", Ends: ["lane.decal"]), new("lane.gone", "", Ends: ["!lane.decal"]),
            new("bolt.throw", "bolt", [S("AbilQ_Cast")]),
            new("bolt.fly", "", [S("AbilQ_ProjectileLoop")], From: From.Thrown),
            new("bolt.hit", "", [S("AbilQ_ProjectileBounce")], From: From.Place),
            new("bolt.last", "", null, [S("AbilQ_ProjectileLoop")], From.Self, ["bolt.fly", "bolt.hit"]),
            new("bolt.sphere", "", [S("AbilQ_SphereWindup")], From: From.Place),
            new("bolt.blast", "", [S("AbilQ_SphereExplode")], [S("AbilQ_SphereWindup")], From.Place, ["bolt.sphere"]),
            new("sprint.start", "sprint.equip", [S("AbilE_Cast")]), new("sprint.back", "sprint.equip"),
            new("slide", "slide", [S("Slide")]), new("slide.held", "slide.held", [S("Slide")]),
            new("beam.summon", "equip", [S("AbilX_Cast")]), new("beam.again", "again", [S("AbilX_ReEquip")]), new("beam.back", "again"),
            // the beam's FXC is a continuous effect of the gun, stopped when it stops firing (StopContinuousEffect of FXC_ID_Beam)
            new("beam.start", "fire", [S("AbilX_Loop_Start")]),
            new("beam.stop", "stop", [S("AbilX_Loop_Stop")], [S("AbilX_Loop_Start")], From.Self, ["beam.start", "beam.air"]),
            new("beam.overheat", "stop", [S("AbilX_Ammo_Out"), S("AbilX_Loop_Stop")], [S("AbilX_Loop_Start")], From.Self, ["beam.start", "beam.air"]),
            new("beam.over", "nofuel", null, [S("AbilX_Loop_Start")], From.Self, ["beam.start", "beam.air"]),
            .. ConcussEvents,  // Relay Bolt catches her too
        ],
        [
            new("lane.throw", ParticleNamed("Sprinter_C_Cast_1P_Hand01"), "Held"),
            new("lane.throw", ParticleNamed("Sprinter_C_Cast_1P_LArm01"), "Held"),
            new("lane.throw", ParticleNamed("Sprinter_C_Cast_1P_RArm01"), "Held"),
            new("lane.up", ParticleNamed("Sprinter_C_Dolorean"), World: true),
            // Projectile_Neon_C_Tunnel_Cosmetic: its particle and the two legs, turned 90 each way and squeezed as its components are
            new("lane.fly", ParticleNamed("Sprinter_C_Projectile"), World: true),
            new("lane.fly", ParticleNamed("Sprinter_C_ProjectileLegs"), World: true, Yaw: 90, Sizes: [1, .5f, 0]),
            new("lane.fly", ParticleNamed("Sprinter_C_ProjectileLegs"), World: true, Yaw: -90, Sizes: [1, .5f, 1]),
            new("lane.impact", ParticleNamed("Sprinter_C_WallImpact"), World: true),  // FXC_Sprinter_4_ProjectileImpact
            new("lane.decal", ParticleNamed("Sprinter_C_GroundDecals"), World: true),  // GroundDecalLeft and GroundDecalRight
            new("bolt.throw", ParticleNamed("Sprinter_Q_Cast_1P_LHand01"), "Held"),
            new("bolt.throw", ParticleNamed("Sprinter_Q_Cast_1P_RHand01"), "Held"),
            new("bolt.fly", ParticleNamed("Sprinter_Q_Projectile"), World: true),
            new("bolt.sphere", ParticleNamed("Sprinter_Q_WindUp"), World: true),
            new("bolt.blast", ParticleNamed("Sprinter_Q_Blast"), World: true),
            new("bolt.hit", ParticleNamed("Sprinter_Q_WallImpact"), World: true),
            new("sprint.start", ParticleNamed("Sprinter_E_Equip_1P_RHand01"), "Held"),
            new("sprint.start", ParticleNamed("Sprinter_E_1P_Equip_Swoosh01"), "Camera"),
            new("slide", ParticleNamed("Sprinter_E_1P_Slide_Forward"), "Camera"),
            new("slide.held", ParticleNamed("Sprinter_E_1P_Slide_Forward"), "Camera"),
            new("beam.summon", ParticleNamed("Sprinter_X_Equip_1P_LHand01"), "Held"),
            new("beam.summon", ParticleNamed("Sprinter_X_Equip_1P_RHand01"), "Held"),
            new("beam.summon", ParticleNamed("Sprinter_X_1P_Equip_HUD01"), "Camera"),
            new("beam.overheat", ParticleNamed("Sprinter_X_OutOfAmmo_1P_LHand01"), "Held"),
            // FXC_Sprinter_X_Beam_Ability, which the gun plays on R_WeaponPoint of the arms: its beam, its muzzle on the ground and the
            // scattered one in the air, each where its component is; and the hit it spawns where the beam ends
            new("beam.start", FromEffect(beam, "ParticleSystem_1P"), "Beam"),
            new("beam.start", FromEffect(beam, "Sprinter_X_1P_MuzzleFlash01"), "R_WeaponPoint"),
            new("beam.air", FromEffect(beam, "Sprinter_X_1P_MuzzleFlash01_Scatter"), "R_WeaponPoint"),
            new("beam.hit", ParticleNamed("Sprinter_X_BeamHit"), World: true),
            .. ConcussEffects,
        ],
        [("held", root + "Ability_X/Gun_Sprinter_X_HeavyLightningGun_Production"), ("sprint", root + "Ability_E/Ability_Sprinter_E_Sprint_Production")],
        root + "Ability_X/Sprinter_X_Tracer_1P_Solo",
        [
            new("Play_VO_Sprinter_E04_AbilityCCast_01", ["lane.throw"], 3, .1f), new("Play_VO_Sprinter_E04_AbilityQCast_01", ["bolt.throw"], 1, .2f),
            new("Play_VO_Sprinter_E04_AbilityECast_01", ["sprint.start"], 1), new("Play_VO_Sprinter_E04_AbilityXCast_01", ["beam.summon"], 4, .1f),
            new("Play_VO_Sprinter_E04_AbilityEOutOfFuel_01", ["fuel.empty"], 1),
        ],
        [
            // GameObject_Sprinter_4_Tunnel: even sections take the _Opaque instance and the others the masked one; DeactivateTimeline
            // gives all of them the masked one. At activation it sets SpawnTime to the game's time and IsOpening to 1; at creation
            // OpenDistancePerSecond to WallOpenSpeed; Rotation to where the actor faces; EndTelegraphTimeline its parameter and
            // DeactivateTimeline DissolveEnd.
            new("lane", root + "Ability_4/GameObject_Sprinter_4_Tunnel", "WallMesh_Left",
                root + "VFX/Materials/work/Sprinter_4_wallnew_Inst_Ally_Opaque.Sprinter_4_wallnew_Inst_Ally_Opaque",
                root + "VFX/Materials/work/Sprinter_4_wallnew_Inst_Ally.Sprinter_4_wallnew_Inst_Ally",
                [("open", "SpawnTime"), ("dissolve", "DissolveEnd"), ("tell", "Opacity Layer 4 UVScale Offset V"), ("way", "Rotation")],
                [("OpenDistancePerSecond", "WallOpenSpeed"), ("IsOpening", "1")]),
        ],
        // FXC_Sprinter_X_Beam_Ability: the gun plays it with NameConst(R_WeaponPoint); StartPosition is Mesh1P.GetSocketLocation(R_Index3);
        // its tick puts ParticleSystem_1P at lock + (BeamEndPoint - lock) * 0.3 and its hit waits on a Delay of 0.1 s
        [new("beam.start", "beam.air", beam, "R_WeaponPoint", "R_Index3", "beam.hit", .3f, .1f, "Sprinter_X_CustomBeam_Parameter",
            [("start", "StartPosition"), ("end", "EndPosition"), ("ammo", "Ammo")])],
        // ImpactEffects of Projectile_Sprinter_HeavyLightningGun
        [new("beam.impact", root + "Ability_X/FXC_Sprinter_X_LightningGun_Impact")],
        // FXC_Sprinter_4_Tunnel_Blind draws a wall's overlay with Comp_PlayerCharacter_SmokeOverlays: FullScreen_Overlay 10 ahead
        // of the camera (K2_AddLocalOffset), with its DynamicMaterialTemplate, whose Alpha and two colors it sets
        [.. ConcussScreens, new("veil", Buffs + "Meshes/FullScreen_Overlay",
            Buffs + "Materials/Character_Smoke_Transition_Inst.Character_Smoke_Transition_Inst", 10,
            [("alpha", "Alpha"), ("main", "Smoke_Color"), ("fringe", "Smoke_Color_Fringe")])],
        ConcussPosts);
    }
    // written by its name alone: looked for in the effects of the agent
    static string ParticleNamed(string name) => "?" + name;
    // the particle of a component of an FXC, with its place, turn and size on it
    static string FromEffect(string fxc, string component) => "&" + fxc + ":" + component;

    void WriteWall(BinaryWriter w, AbilityWall wall) {
        var exports = game.LoadPackage(wall.Actor).GetExports().ToList();
        var actor = exports.FirstOrDefault(e => e.Name.StartsWith("Default__")) ?? throw new InvalidDataException("no defaults in " + wall.Actor);
        var mesh = exports.FirstOrDefault(e => e.Name == wall.Component + "_GEN_VARIABLE")
            ?? throw new InvalidDataException($"no {wall.Component} in {wall.Actor}");
        // the component's are floats; the Blueprint's own variables, doubles
        float Number(CUE4Parse.UE4.Assets.Exports.UObject o, string n) => o.TryGetValue(out float v, n) ? v
            : o.TryGetValue(out double d, n) ? (float)d : throw new InvalidDataException($"{n} is not in {o.Name}");
        var (high, top, end) = (Number(mesh, "WallHeight"), Number(mesh, "MaskedTopOffset"), Number(mesh, "MaskedSideOffset"));
        var pieces = mesh.TryGetValue(out int p, "ClientNumSubdivisions") ? p : throw new InvalidDataException("ClientNumSubdivisions is not in " + mesh.Name);
        Text(w, wall.Name);
        foreach (var f in new[] { high, top, end }) w.Write(f);
        w.Write(pieces);
        var fixedOnes = wall.Fixed.ToDictionary(f => f.Parameter, f => float.TryParse(f.From, System.Globalization.CultureInfo.InvariantCulture, out var v) ? v
            : Number(actor, f.From));
        Log.Step("Wall", $"{wall.Name}: {high} high, borders {top} at the top and {end} at the ends, {pieces} pieces between points, " +
            string.Join(", ", fixedOnes.Select(f => $"{f.Key} {f.Value}")));
        foreach (var name in new[] { wall.Inner, wall.Rim }) {
            var at = allReady.Count;
            Material(name, rigid: true);
            w.Write(at);
            if (paints[at] is not { Rebuild: {} rebuild } paint) {
                Log.Step("Notice", "the material of a wall was not read: " + Brief(name));
                w.Write(0);
                continue;
            }
            var dials = Dials(at, name, paint, rebuild, fixedOnes, [], wall.Roles);
            WriteDials(w, dials);
            Log.Step("Wall material", $"{Brief(name)}: {string.Join(", ", dials.Select(d => $"{d.Role} {d.At.Count}"))}");
        }
    }

    // What each role moves in the numbers of a material (index, times, plus), found by trying three values of its parameter: it
    // has to move them in a straight line. A vector parameter gives a role for each axis (".x", ".y", ".z"). Fixed: parameters the
    // rules or the FXC set once, kept in its numbers.
    List<(string Role, List<(int, float, float)> At)> Dials(int at, string name, Paint paint,
        Func<Dictionary<string, float>, Dictionary<string, CUE4Parse.UE4.Objects.Core.Math.FLinearColor>, float[]> rebuild,
        Dictionary<string, float> fixedOnes, Dictionary<string, CUE4Parse.UE4.Objects.Core.Math.FLinearColor> fixedColors,
        (string Role, string Parameter)[] roles) {
        paints[at] = paint with { Stats = rebuild(fixedOnes, fixedColors) };
        var dials = new List<(string Role, List<(int, float, float)> At)>();
        foreach (var (role, parameter) in roles) {
            List<(int, float, float)> Moved(Func<float, float[]> value) {
                var (a, b, c) = (value(0), value(1), value(2));
                var r = new List<(int, float, float)>();
                for (var i = 0; i < Math.Min(a.Length, Math.Min(b.Length, c.Length)); i++) {
                    if (a[i] == b[i] && b[i] == c[i]) continue;
                    var k = b[i] - a[i];
                    if (MathF.Abs(c[i] - a[i] - 2 * k) > 1e-4f * (1 + MathF.Abs(k)))
                        throw new InvalidDataException($"{parameter} of {Brief(name)} does not move number {i} in a straight line");
                    r.Add((i, k, a[i]));
                }
                return r;
            }
            var isVector = paint.Color?.Invoke(parameter) != null && paint.Number?.Invoke(parameter) == null;
            if (isVector)
                foreach (var (axis, k) in new[] { ("x", 0), ("y", 1), ("z", 2) })
                    dials.Add(($"{role}.{axis}", Moved(v => rebuild(fixedOnes, new(fixedColors) {
                        [parameter] = new CUE4Parse.UE4.Objects.Core.Math.FLinearColor(k == 0 ? v : 0, k == 1 ? v : 0, k == 2 ? v : 0, 0) }))));
            else dials.Add((role, Moved(v => rebuild(new(fixedOnes) { [parameter] = v }, fixedColors))));
            if (dials[^1].At.Count == 0) Log.Step("Notice", $"{Brief(name)} has no {parameter}: setting it changes nothing");
        }
        return dials;
    }

    void WriteDials(BinaryWriter w, List<(string Role, List<(int, float, float)> At)> dials) {
        w.Write(dials.Count);
        foreach (var (role, list) in dials) {
            Text(w, role);
            w.Write(list.Count);
            foreach (var (i, k, plus) in list) {
                w.Write((float)i);
                w.Write(k);
                w.Write(plus);
            }
        }
    }

    // A mesh in front of the camera: its model, as the extra pieces of a weapon are written, and the dials of its first material.
    void WriteScreen(BinaryWriter w, AbilityScreen screen) {
        Text(w, screen.Name);
        w.Write(screen.Ahead);
        var at = allReady.Count;
        WriteMagazine(w, screen.Mesh, screen.Material == null ? [] : [screen.Material], 10);
        var name = paths.Count > at ? paths[at] : screen.Material ?? screen.Mesh;
        w.Write(at);
        if (allReady.Count > at + 1) Log.Step("Notice", $"{Brief(screen.Mesh)} has {allReady.Count - at} materials: only the first one is moved");
        if (allReady.Count <= at || paints[at] is not { Rebuild: {} rebuild } paint) {
            Log.Step("Notice", "the material of a screen was not read: " + Brief(name));
            w.Write(0);
            return;
        }
        var colors = (screen.Colors ?? []).ToDictionary(c => c.Parameter, c => new CUE4Parse.UE4.Objects.Core.Math.FLinearColor(c.R, c.G, c.B, 1));
        var dials = Dials(at, name, paint, rebuild, [], colors, screen.Roles);
        WriteDials(w, dials);
        Log.Step("Screen", $"{screen.Name}: {Brief(name)} {screen.Ahead} ahead, {string.Join(", ", dials.Select(d => $"{d.Role} {d.At.Count}"))}");
    }

    void WritePost(BinaryWriter w, AbilityPost post) {
        var m = game.LoadPackage(post.Material).GetExports().OfType<CUE4Parse.UE4.Assets.Exports.Material.UMaterial>().First();
        var data = m.CachedExpressionData ?? throw new InvalidDataException("no CachedExpressionData in " + post.Material);
        var entries = data.GetOrDefault<CUE4Parse.UE4.Assets.Objects.FStructFallback>("RuntimeEntries");
        var names = entries?.GetOrDefault<CUE4Parse.UE4.Assets.Objects.FStructFallback[]>("ParameterInfoSet")?.Select(q => q.GetOrDefault<CUE4Parse.UE4.Objects.UObject.FName>("Name").Text).ToList() ?? [];
        var values = data.GetOrDefault<float[]>("ScalarValues") ?? [];
        var texture = m.ReferencedTextures.Select(t => t?.Load()).OfType<CUE4Parse.UE4.Assets.Exports.Texture.UTexture2D>().FirstOrDefault();
        Text(w, post.Name);
        w.Write(mats.Tex(texture));
        w.Write(post.Numbers.Length);
        foreach (var n in post.Numbers) {
            var i = names.IndexOf(n);
            if (i < 0 || i >= values.Length) throw new InvalidDataException($"no {n} in {post.Material}");
            w.Write(values[i]);
        }
        Log.Step("Post", $"{post.Name}: {Brief(post.Material)}, {texture?.Name ?? "no texture"}, {string.Join(", ", post.Numbers.Select(n => $"{n} {values[names.IndexOf(n)]}"))}");
    }

    void WriteBeam(BinaryWriter w, AbilityBeam b, Model arms) {
        var fxc = Stats.Inheritance(Stats.Standard(game, b.Fxc));
        var reach = Stats.Num(fxc, "TraceDistance", 0);
        if (reach <= 0) throw new InvalidDataException("no TraceDistance in " + b.Fxc);
        if (Effects.Inside(Stats.Value(Stats.Component(fxc, "lock"), "RelativeLocation")) is not CUE4Parse.UE4.Objects.Core.Math.FVector at)
            throw new InvalidDataException("no lock in " + b.Fxc);
        foreach (var bone in new[] { b.Root, b.Start })
            if (!arms.Bones.Contains(bone)) Log.Step("Notice", $"the arms have no {bone}: the beam of {b.Action} is not placed");
        foreach (var t in new[] { b.Action, b.Air, b.Root, b.Start, b.Hit }) Text(w, t);
        foreach (var f in new[] { (float)at.X, (float)at.Y, (float)at.Z, b.Share, reach, b.Every }) w.Write(f);
        w.Write(b.Drives.Length);
        foreach (var (role, parameter) in b.Drives) {
            // each block of global values of each material that is this collection
            var places = new List<(int Mat, int Block, int At)>();
            var size = 0;
            for (var m = 0; m < paints.Count; m++)
                for (var k = 0; k < (paints[m]?.Globals.Count ?? 0); k++)
                    if (original.Owners.TryGetValue(paints[m]!.Globals[k], out var c) && c.Name == b.Collection && c.Where(parameter) is { At: >= 0 } q) {
                        places.Add((m, k, q.At));
                        size = q.Size;
                    }
            Text(w, role);
            w.Write(size);
            w.Write(places.Count);
            foreach (var (m, k, q) in places) {
                w.Write(m);
                w.Write(k);
                w.Write(q);
            }
            Log.Step(places.Count > 0 ? "Beam" : "Notice", $"{b.Action}: {role} is {parameter} of {b.Collection} in {places.Count} materials");
        }
        Log.Step("Beam", $"{b.Action}: on {b.Root} from {b.Start}, lock {at.X} {at.Y} {at.Z}, at {b.Share} of {reach}, {b.Hit} every {b.Every} s");
    }

    public void Abilities(string agent, string output) {
        mats.Largest = 1024;
        var set = agent switch { "Wushu" => Jett(), "Sprinter" => Neon(), _ => throw new InvalidDataException("no abilities known for " + agent) };
        using var body = new MemoryStream();
        using var w = new BinaryWriter(body);
        var arms = Open($"/Game/Characters/{agent}/S0/1P/Models/FP_{agent}_S0_Skelmesh");
        var held = set.Held == null ? null : Open(set.Held);  // only bones: each thing in the hands is the same model, on its own one
        foreach (var m in new[] { arms, held }) {
            w.Write(m?.Bones.Length ?? 0);
            if (m == null) continue;
            for (var i = 0; i < m.Bones.Length; i++) {
                Text(w, m.Bones[i]);
                w.Write(m.Parents[i]);
                Write(w, m.Base[i]);
            }
        }
        w.Write(set.Many);
        WriteMagazine(w, set.Alone, [], 10);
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
            WriteClip(w, SequenceAt(c.Arms), [arms]);
            w.Write(c.Held == null ? 0 : 1);
            if (c.Held != null) WriteClip(w, SequenceAt(c.Held), [held!]);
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
            double[] sizes = e.Sizes is {} z ? [.. z.Select(v => (double)(v * e.Scale))] : [e.Scale, e.Scale, e.Scale];
            double[] spin = e.Yaw == 0 ? [0, 0, 0, 1] : [0, e.Yaw, 0];  // pitch, yaw, roll of an Unreal rotator
            double[] at = [e.Ahead, 0, 0];
            if (file[0] == '?') {
                if (!vfx.TryGetValue(file[1..], out var found)) {
                    Log.Step("Notice", "effect not found: " + file[1..]);
                    continue;
                }
                file = "/Game/" + found[(found.IndexOf("Content/") + 8)..^7];
            } else if (file[0] == '&') {
                var (fxc, name) = (file[1..file.LastIndexOf(':')], file[(file.LastIndexOf(':') + 1)..]);
                var c = Stats.Component(Stats.Inheritance(Stats.Standard(game, fxc)), name);
                if (Stats.Package(Stats.Value(c, "Template")) is not {} template) {
                    Log.Step("Notice", $"no particle in {name} of {Brief(fxc)}");
                    continue;
                }
                file = template;
                var (place, turn, size) = (Stats.Value(c, "RelativeLocation"), Stats.Value(c, "RelativeRotation"), Stats.Value(c, "RelativeScale3D"));
                // the beam's place is set every frame (K2_SetWorldLocation): only its turn and size stay
                if (e.Point != "Beam" && Effects.Inside(place) is CUE4Parse.UE4.Objects.Core.Math.FVector v) at = [v.X, v.Y, v.Z];
                if (Effects.Inside(turn) is CUE4Parse.UE4.Objects.Core.Math.FRotator r) spin = [r.Pitch, r.Yaw, r.Roll];
                if (Effects.Inside(size) is CUE4Parse.UE4.Objects.Core.Math.FVector q) sizes = [q.X * e.Scale, q.Y * e.Scale, q.Z * e.Scale];
                Log.Step("Effect", $"{e.Action}: {Brief(file)} on {e.Point} at {string.Join(" ", at)}, turned {string.Join(" ", spin)}, sized {string.Join(" ", sizes)}");
            }
            foreach (var k in Enumerable.Range(0, e.World ? InWorld : 1))
                part.Newer(e.World ? $"{e.Action}@{k}" : e.Action, file, e.Point, at, spin, sizes, 0, 0);
        }
        // what shots leave on walls: every surface of the map should have the same particle; if not, the one of concrete
        var impacts = new List<(string Action, float[] Curve)>();
        foreach (var i in set.Impacts ?? []) {
            object? C(object? v, string n) => Effects.Field(Effects.Inside(v) as CUE4Parse.UE4.Assets.Objects.FStructFallback ?? new(), n);
            var map = Effects.Map(Stats.Value(Stats.Inheritance(Stats.Standard(game, i.Fxc)), "ImpactParticleMap")).ToList();
            var files = map.Select(q => Stats.Package(C(q.Item2, "ParticleSystem"))).Distinct().ToList();
            if (map.Count == 0 || files.Contains(null)) {
                Log.Step("Notice", "no impact particle in " + Brief(i.Fxc));
                continue;
            }
            var one = map.FirstOrDefault(q => q.Item1.EndsWith("::Concrete")) is { Item1: not null } concrete ? concrete : map[0];
            if (files.Count > 1) Log.Step("Notice", $"{Brief(i.Fxc)} has {files.Count} impact particles: the one of {one.Item1} is used");
            if (C(one.Item2, "Orientation")?.ToString()?.EndsWith("Normal") != true)
                Log.Step("Notice", $"{Brief(i.Fxc)} faces its impact {C(one.Item2, "Orientation")}, it is drawn facing the wall");
            var file = Stats.Package(C(one.Item2, "ParticleSystem"))!;
            foreach (var k in Enumerable.Range(0, InWorld)) part.Newer($"{i.Action}@{k}", file, "Camera", [0, 0, 0], [0, 0, 0, 1], [1, 1, 1], 0, 0);
            impacts.Add((i.Action, PointsOfCurve(C(one.Item2, "ScaleDistance"))));
            Log.Step("Impact", $"{i.Action}: {Brief(file)}, size by distance {string.Join(" ", impacts[^1].Curve)}");
        }
        if (Tracers.Read(Stats.Inheritance(Stats.Standard(game, set.Tracer))) is {} tracer) {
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
        w.Write(set.Walls?.Length ?? 0);
        foreach (var wall in set.Walls ?? []) WriteWall(w, wall);
        w.Write(set.Beams?.Length ?? 0);
        foreach (var b in set.Beams ?? []) WriteBeam(w, b, arms);
        w.Write(impacts.Count);
        foreach (var (action, curve) in impacts) {
            Text(w, action);
            w.Write(curve.Length / 2);
            foreach (var f in curve) w.Write(f);
        }
        w.Write(set.Screens?.Length ?? 0);
        foreach (var screen in set.Screens ?? []) WriteScreen(w, screen);
        w.Write(set.Posts?.Length ?? 0);
        foreach (var post in set.Posts ?? []) WritePost(w, post);
        var tmp = output + ".partial";
        using (var o = new BinaryWriter(File.Create(tmp, 1 << 20, FileOptions.SequentialScan))) {
            o.Write("TRJ7"u8);
            Map.WriteMaterials(o, mats.Textures, allReady);
            Paints.Write(o, paints);
            body.WriteTo(o.BaseStream);
        }
        File.Move(tmp, output, true);
        foreach (var (k, n) in mats.Notices.Concat(original.Notices)) Log.Step("Notice", $"{k}: {n}");
        Log.Step("Abilities ready", $"{new FileInfo(output).Length / 1048576.0:0.0} MB in {output}");
    }
}
