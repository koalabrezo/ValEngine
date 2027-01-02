// What is seen and heard of the abilities of an agent. Goes only to the local data folder.
using CUE4Parse.UE4.Assets.Exports;
using CUE4Parse.UE4.Assets.Exports.Animation;
using CUE4Parse.UE4.Objects.UObject;
using CUE4Parse.UE4.Objects.Core.Math;
using System.Numerics;
sealed partial class Weapon {
    // "TRJ4"; textures; materials; paints; bones of the arms and of what the ability holds in front of them (names,
    // parents and pose); how many things it holds, each one on the bone "Knife" and its number, and their model; for the hands while they hold something (the first word
    // of the name of its clips), the two springs the camera pulls (strength and damping) and the two sets of poses they blend (change per
    // second and degrees); clips: name,
    // seconds it takes to come in and to go out, times its speed, whether it repeats, on the arms and, if it has one, on what they hold;
    // events, which are the names the rules use (src/game/abilities): clip, sounds that stop, sounds that start and from where, effects it ends; effects,
    // with the action of the event they start with; sounds, each one with the seconds it takes to go, and each voice with how much its
    // volume varies, its volume by distance, the seconds it takes to come in, the cents it bends and its volume while the player looks
    // straight ahead and while turning; what the agent says: the events that bring it, its priority, the seconds before it and the
    // seconds it may wait for its turn, its sound and how much the volume of each voice varies.
    // An effect in the world has "@" and a number after the name, so that two of the same can end apart.
    const int InWorld = 4;
    sealed record AbilityClip(string Name, string Arms, string? Held = null, float Enters = 0, float Leaves = 0, float Rate = 1, bool Repeats = false);
    enum From { Self, Place, Thrown }
    sealed record AbilityEvent(string Name, string Clip = "", string[]? Starts = null, string[]? Stops = null, From From = From.Self,
        string[]? Ends = null);
    // Point: "Camera", "Ground" (the feet), "Held" (where it leaves the hands); World: where the event says, and Ends turns it off
    sealed record AbilityEffect(string Action, string File, string Point = "Camera", float Ahead = 0, float Scale = 1, bool World = false,double[]? Offset=null,double[]? Rotation=null,float Lag=0,bool InCamera=false);
    // from the EffectAbilityVOComponent of the ability, or from the voice component of the character
    sealed record AbilityLine(string Sound, string[] Events, int Priority, float Delay = 0, float Patience = 0);
    sealed record AbilitySet(string Held, string Alone, int Many, AbilityClip[] Clips, AbilityEvent[] Events, AbilityEffect[] Effects, (string Name, string Equippable)[] Sways, string Tracer,
        AbilityLine[] Lines, string PropSocket = "", float[]? PropRotation = null);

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
    // written by its name alone: looked for in the effects of the agent
    static string ParticleNamed(string name) => "?" + name;

    string ClipPath(string path) { if(!path.StartsWith("?"))return path; var found=game.Files.Keys.First(f=>f.Contains("/Characters/_Core/",StringComparison.OrdinalIgnoreCase)&&Path.GetFileNameWithoutExtension(f).Equals(path[1..],StringComparison.OrdinalIgnoreCase)&&f.EndsWith(".uasset")); return "/Game/"+found[(found.IndexOf("Content/")+8)..^7]; }
    public void Abilities(string agent, string output) {
        mats.Largest = 1024;
        var agentParts = agent.Split(':');
        var set = agent == "Wushu" ? Jett() : agentParts.Length == 2 && agentParts[1].Length == 1 ? agentParts[0] switch { "Hunter" => Hunter(agentParts[1][0]), "Clay" => Clay(agentParts[1][0]), "Wraith" => Wraith(agentParts[1][0]), "Phoenix" => Phoenix(agentParts[1][0]), "Vampire" => Vampire(agentParts[1][0]), "Thorne" => Thorne(agentParts[1][0]), "Sarge" => Sarge(agentParts[1][0]), "Pandemic" => Pandemic(agentParts[1][0]), "Killjoy" => Killjoy(agentParts[1][0]), "Gumshoe" => Gumshoe(agentParts[1][0]), "Breach" => Breach(agentParts[1][0]), "Guide" => Guide(agentParts[1][0]), "Grenadier" => Grenadier(agentParts[1][0]), "BountyHunter" => BountyHunter(agentParts[1][0]), "Deadeye" => Deadeye(agentParts[1][0]), "AggroBot" => AggroBot(agentParts[1][0]), "Mage" => Mage(agentParts[1][0]), "Rift" => Rift(agentParts[1][0]), "Smonk" => Smonk(agentParts[1][0]), "Stealth" => Stealth(agentParts[1][0]), "Sprinter" => Sprinter(agentParts[1][0]), "Sequoia" => Sequoia(agentParts[1][0]), "Cashew" => Cashew(agentParts[1][0]), "Paprika" => Paprika(agentParts[1][0]), "Nox" => Nox(agentParts[1][0]), "Terra" => Terra(agentParts[1][0]), "Pine" => Pine(agentParts[1][0]), "Iris" => Iris(agentParts[1][0]), "Cable" => Cable(agentParts[1][0]), _ => throw new InvalidDataException("no abilities known for " + agent) } : throw new InvalidDataException("no abilities known for " + agent);
        agent = agentParts[0];
        using var body = new MemoryStream();
        using var w = new BinaryWriter(body);
        var arms = Open(agent=="Breach" ? "/Game/Characters/Breach/S0/1P/Models/FP_Breach_New_S0_Skelmesh" : $"/Game/Characters/{agent}/S0/1P/Models/FP_{agent}_S0_Skelmesh");
        var held = set.Held.Length==0?arms:Open(set.Held);  // only bones: each thing in the hands is the same model, on its own one
        foreach (var m in new[] { arms, held }) {
            w.Write(m.Bones.Length);
            for (var i = 0; i < m.Bones.Length; i++) {
                Text(w, m.Bones[i]);
                w.Write(m.Parents[i]);
                Write(w, m.Base[i]);
            }
        }
        w.Write(set.Many);
        if(set.Many==-6){w.Write(0);} else if(set.Many==-7){if(agent=="Pine"&&agentParts[1]=="E")WritePineTargeter(w);else w.Write(0);w.Write("CQEX".IndexOf(agentParts[1][0]));var spec=set.Alone.Split('|');int old=allReady.Count;if(agent=="Pine"&&agentParts[1]=="Q")WritePineTrap(w);else if(agent=="Pine"&&agentParts[1]=="E"){w.Write(1);Write(w,Open("/Game/Characters/Pine/S0/VFX/E/SKL/Pine_E_VFX_SKL_v2"),null);}else WriteMagazine(w,spec[0],spec.Length>1?[spec[1]]:[],30);if(agent=="Sprinter")WriteNeonQuadMaterials(agentParts[1][0],old);if(agent=="Mage"&&agentParts[1]=="Q"){const string v="/Game/Characters/Mage/S0/VFX/_Textures/";int T(string n)=>mats.Tex(game.LoadPackageObject<CUE4Parse.UE4.Assets.Exports.Texture.UTexture2D>(n));for(int i=old;i<allReady.Count;i++){allReady[i]=new Material("Mage.HighTide",Mode.Opaque,T(v+"Mage_Water_TFX"),T(v+"Mage_Thread_Wall_TFX"),T(v+"Mage_Sand_Comp_TFX"),.03f,.25f,.28f){Color2=T("/Game/VFX/Textures/ColorGradient/LUT_Mage_Wall_TEX"),Options=32};paints[i]=null;}}} else if(set.Many==-4||set.Many==-8){w.Write(0);w.Write("CQEX".IndexOf(agentParts[1][0]));w.Write(1);Write(w,Open(set.Alone),null);} else if (set.Many < 0) {
            w.Write(1); Write(w, held, null);
            if (set.Many <= -2) {
                var socket = new[]{arms.Mesh, (UObject?)arms.Mesh.Skeleton?.Load(), game.LoadPackage("/Game/Characters/_Core/1P/Models/FP_Core_Skeleton").GetExports().OfType<USkeleton>().FirstOrDefault()}
                  .Where(x=>x!=null).SelectMany(o=>o!.GetOrDefault<FPackageIndex[]>("Sockets",[]).Select(x=>x?.Load()).OfType<UObject>())
                  .FirstOrDefault(x=>x.GetOrDefault<FName>("SocketName").Text.Equals(set.PropSocket,StringComparison.OrdinalIgnoreCase));
                if(socket==null&&arms.Bones.Contains(set.PropSocket)){Text(w,set.PropSocket);Write(w,new Pose(Quaternion.Identity,Vector3.Zero,Vector3.One));var rr=set.PropRotation??[0,0,0];var qlocal=new FRotator(rr[0],rr[1],rr[2]).Quaternion();Write(w,new Pose(new((float)qlocal.X,(float)qlocal.Y,(float)qlocal.Z,(float)qlocal.W),Vector3.Zero,Vector3.One));}else{if(socket==null) throw new InvalidDataException("Missing original attachment socket "+set.PropSocket+" on "+agent);
                var bone=socket.GetOrDefault<FName>("BoneName").Text; if(!arms.Bones.Contains(bone))throw new InvalidDataException("Missing attachment bone "+bone);
                var q=socket.GetOrDefault<FRotator>("RelativeRotation").Quaternion();
                var t=socket.GetOrDefault<FVector>("RelativeLocation");var sc=socket.GetOrDefault("RelativeScale",FVector.OneVector);
                Text(w,bone); Write(w,new Pose(new((float)q.X,(float)q.Y,(float)q.Z,(float)q.W),new((float)t.X,(float)t.Y,(float)t.Z),new((float)sc.X,(float)sc.Y,(float)sc.Z)));
                var r=set.PropRotation??[0,0,0];var local=new FRotator(r[0],r[1],r[2]).Quaternion();
                Write(w,new Pose(new((float)local.X,(float)local.Y,(float)local.Z,(float)local.W),Vector3.Zero,Vector3.One));
                Log.Step("Original socket",set.PropSocket+" -> "+bone);}
                if(set.Many==-3||set.Many==-5){w.Write("CQEX".IndexOf(agentParts[1][0])); if(set.Alone.Length==0) w.Write(0); else {var spec=set.Alone.Split('|');if(agent=="Deadeye"&&agentParts[1][0]=='C'){w.Write(1);WriteDeadeyeTrapAssembly(w);} else if(game.LoadPackage(spec[0]).GetExports().OfType<CUE4Parse.UE4.Assets.Exports.SkeletalMesh.USkeletalMesh>().Any()) {w.Write(1);Write(w,Open(spec[0]),null);} else WriteMagazine(w,spec[0],spec.Length>1?[spec[1]]:[],30);}}
            }
        } else if(set.Alone.StartsWith("gaswall:"))WriteFlameWall(w,set.Alone[8..],true); else if(set.Alone.StartsWith("wall:"))WriteFlameWall(w,set.Alone[5..]); else if(set.Alone.StartsWith("cocoon:"))WriteMagazine(w,set.Alone[7..],["/Game/Characters/Thorne/S0/Ability_X/3P/Materials/AB_Thorne_X_Body_Inst"],10); else if(set.Alone.StartsWith("barrier:"))WriteMagazine(w,set.Alone[8..],["/Game/Characters/Thorne/S0/Ability_E/3P/Materials/AB_Thorne_E_Wall_Styled_Inst"],10); else WriteMagazine(w, set.Alone.Length==0?null:set.Alone, [], 10);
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
            Log.Step("Ability clip",c.Name+": "+c.Arms+(c.Held==null?"":" + "+c.Held));
            if(c.Arms.EndsWith("FP_Clay_S0_X_RocketLauncher_Timeout_Montage_TEMP",StringComparison.OrdinalIgnoreCase))WriteOriginalClayTimeout(w,c.Arms,arms);else WriteClip(w, SequenceAt(ClipPath(c.Arms)), [arms]);
            w.Write(c.Held == null ? 0 : 1);
            if (c.Held != null) WriteClip(w, SequenceAt(c.Held), [set.Many==-5&&c.Name.StartsWith("world.")?Open(set.Alone):held]);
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
            string point=e.Point;
            double[] offset=e.Offset??[e.Ahead,0,0], rotation=e.Rotation??[0,0,0,1], scale=[e.Scale,e.Scale,e.Scale];
            if(point.StartsWith("Socket:")){
                string want=point[7..];
                var socket=new[]{arms.Mesh,(UObject?)arms.Mesh.Skeleton?.Load(),game.LoadPackage("/Game/Characters/_Core/1P/Models/FP_Core_Skeleton").GetExports().OfType<USkeleton>().FirstOrDefault()}
                    .Where(x=>x!=null).SelectMany(o=>o!.GetOrDefault<FPackageIndex[]>("Sockets",[]).Select(x=>x?.Load()).OfType<UObject>())
                    .FirstOrDefault(x=>x.GetOrDefault<FName>("SocketName").Text.Equals(want,StringComparison.OrdinalIgnoreCase));
                if(socket==null)throw new InvalidDataException("Missing original VFX socket "+want);
                var bone=socket.GetOrDefault<FName>("BoneName").Text;if(!arms.Bones.Contains(bone))throw new InvalidDataException("Missing VFX attachment bone "+bone);
                var q=socket.GetOrDefault<FRotator>("RelativeRotation").Quaternion();var t=socket.GetOrDefault<FVector>("RelativeLocation");var sc=socket.GetOrDefault("RelativeScale",FVector.OneVector);
                var local=Vector3.Transform(new((float)(offset[0]*sc.X),(float)(offset[1]*sc.Y),(float)(offset[2]*sc.Z)),new Quaternion((float)q.X,(float)q.Y,(float)q.Z,(float)q.W));
                offset=[t.X+local.X,t.Y+local.Y,t.Z+local.Z];rotation=[q.X,q.Y,q.Z,q.W];scale=[sc.X*e.Scale,sc.Y*e.Scale,sc.Z*e.Scale];point="Bone:"+bone;
                Log.Step("Original VFX socket",want+" -> "+bone);
            }
            // Native FXC_Wraith_E_TeleportTargeter sets this particle vector parameter.
            Dictionary<string,(float T,float V)[]>? enters=agent=="Wraith"&&e.Action=="C.targetBlocked"
                ?new(){["Arrow"]=[(0,0),(0,1),(0,.267361f)]}:null;
            foreach (var k in Enumerable.Range(0, e.World ? ((agent=="Sprinter"||(agent=="Nox"&&e.Action=="C.patch")||(agent=="Breach"&&e.Action=="E.waveWall"))?32:(agent=="Rift"||agent=="Smonk"||(agent=="Cable"&&e.Action=="C.snared")||(agent=="Breach"&&(e.Action=="E.warn"||e.Action=="E.wave"||e.Action=="X.warn"||e.Action=="X.wave")))?8:InWorld) : 1))
                part.Newer(e.World ? $"{e.Action}@{k}" : e.Action, file, point, offset, rotation, scale, 0, e.Lag,enters:enters,inCamera:e.InCamera);
        }
        if (set.Tracer.Length > 0 && Tracers.Read(Stats.Inheritance(Stats.Standard(game, set.Tracer))) is {} tracer) {
            Log.Step("Tracer", tracer.ToString() + " " + string.Join(" ", tracer.Effects));
            part.Trace(Names.Tracer, tracer);
        } else Log.Step("Notice", "tracer without a beam: " + set.Tracer);
        w.Write(0);
        part.Write(w, Text, OfParticle, WriteMesh);
        w.Write(0);
        w.Write(0);

        // reading a sound bank takes long: all of a kind come from the same reader
        Sounds reader = new(game) { Surface = 0, Whole = true };
        var actions = sounds.Concat(sounds.Select(s => "Stop" + s[4..])).Distinct(StringComparer.Ordinal).ToDictionary(s => s, s => reader.Actions(s.Split('#')[0]));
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
        if(agent=="Sarge"&&agentParts[1][0]=='Q')WritePatchSurface("Sarge");
        if(agent=="Sarge"&&agentParts[1][0]=='X')WriteSargeOrbitalMaterial();
        if(agent=="Thorne"&&agentParts[1][0]=='Q')WritePatchSurface("Thorne"); if(agent=="Thorne"&&agentParts[1][0]=='C'){allReady.Add(mats.Read("/Game/Characters/Thorne/S0/Ability_E/3P/Materials/AB_Thorne_E_Wall_Styled_forming_Inst"));paints.Add(null);}
        if(agent=="Sprinter"&&agentParts[1][0]=='Q')WriteNeonRelayDecal();
        if(agent=="Iris"&&agentParts[1][0]=='X'){
            int T(string path)=>mats.Tex(game.LoadPackageObject<CUE4Parse.UE4.Assets.Exports.Texture.UTexture2D>(path));
            allReady.Add(new Material("Iris.XProjectedCone",Mode.Opaque,
                T("/Game/VFX/Textures/AlphaGradient/T_Mask_Ramp_Bar_Vertical_Thin_Middle"),
                T("/Game/Characters/Iris/S0/VFX/X/Textures/Iris_X_ThinLineInner_TFX"),
                T("/Game/Characters/Iris/S0/VFX/_Shared/WIP/IRIS_Noise01B_TFX"),1,1,1)
                {Color2=T("/Game/Characters/Iris/S0/VFX/X/Textures/IRIS_X_RawEnergy_LUT")});paints.Add(null);
        }
        if(agent=="Pandemic"&&agentParts[1][0]=='C')WritePandemicPatch();if(agent=="Pine"&&agentParts[1][0]=='C')WritePinePreviewMaterial();
        if(agent=="Deadeye"&&agentParts[1][0]=='C')WriteDeadeyeHolograms('C');if(agent=="Deadeye"&&agentParts[1][0]=='X'){int mask=mats.Tex(game.LoadPackageObject<CUE4Parse.UE4.Assets.Exports.Texture.UTexture2D>("/Game/Characters/Deadeye/S0/VFX/Texture/Chamber_RiflePattern_Dissolve"));allReady.Add(new Material("Deadeye.XDissolve",Mode.Opaque,mask,-1,-1,1,1,1));paints.Add(null);
            // The native X_WeaponEquip_Inst binds these exact source maps; the generic weapon
            // fallback is not its dynamic material. Keep a dedicated textured formation material.
            const string rifle="/Game/Characters/Deadeye/S0/Ability_X/1P/Materials/AB_Deadeye_S0_Rifle_";
            int T(string n)=>mats.Tex(game.LoadPackageObject<CUE4Parse.UE4.Assets.Exports.Texture.UTexture2D>(rifle+n));
            allReady.Add(new Material("Deadeye.XFormation",Mode.Opaque,T("DF"),T("NM"),T("MRS"),1,1,1){Color2=mask});paints.Add(null);}
        if(agent=="Cable"){
            const string v="/Game/Characters/Cable/S0/VFX/_Textures/";
            int T(string p)=>mats.Tex(game.LoadPackageObject<CUE4Parse.UE4.Assets.Exports.Texture.UTexture2D>(p));
            if(agentParts[1][0]=='E'){
                allReady.Add(new Material("Cable.BarrierWires",Mode.Opaque,T(v+"Cable_E_WallWires_BLUR_TFX"),T(v+"Cable_Wire_Dissolve_TFX"),T("/Game/Characters/Cable/S0/VFX/Temp/AntialiasingTest/ValReflections_blurredMIPMAP_TFX"),1,1,1){Color2=T(v+"Cable_ColorPalette_LuT")});paints.Add(null);
                // Native Node_Master_M uses these original strip/normal/chaos textures and the agent palette.
                allReady.Add(new Material("Cable.BarrierNode",Mode.Opaque,T(v+"Cable_StripOffset_2_GS_Subst_TFX"),T(v+"Cable_StripOffset_2_Nrm_Subst_TFX"),T(v+"Cable_StripOffset_2_GS_Chaos_TFX"),1,1,1){Color2=T(v+"Cable_ColorPalette_LuT"),Options=32});paints.Add(null);
            }else if(agentParts[1][0]=='X'){
                allReady.Add(new Material("Cable.UltTether",Mode.Opaque,T(v+"Difference_Tether_Clouds_N"),T("/Game/VFX/Textures/NoiseDissolve/Voronoi_TFX"),T("/Game/VFX/Textures/NoiseDissolve/T_Noise_Contrast_High_Blurry_Grayscale"),1,1,1){Color2=T(v+"Cable_ColorPalette_LuT")});paints.Add(null);
            }
        }
        if(agent=="Rift"){
            const string r="/Game/Characters/Rift/S0/VFX/Textures/";
            int T(string n)=>mats.Tex(game.LoadPackageObject<CUE4Parse.UE4.Assets.Exports.Texture.UTexture2D>(r+n));
            if(agentParts[1][0]=='X'){
                allReady.Add(new Material("Rift.CosmicMaterial",Mode.Opaque,T("OrbitsPacked2"),T("Orbits4"),T("T_Sky_Stars"),.173851f,.002991f,.723958f){Color2=T("Wraith_4Xtile_blur")});paints.Add(null);
            }else if(agentParts[1][0]=='Q'){
                allReady.Add(new Material("Rift.NovaGround",Mode.Opaque,T("Radianite_radial_burst"),T("RiftPlexus"),T("OrbitsPacked2"),.173851f,.002991f,.723958f));paints.Add(null);
            }
        }
        var tmp = output + ".partial";
        using (var o = new BinaryWriter(File.Create(tmp))) {
            o.Write("TRJ4"u8);
            Map.WriteMaterials(o, mats.Textures, allReady);
            Paints.Write(o, paints);
            o.Write(body.ToArray());
        }
        File.Move(tmp, output, true);
        foreach (var (k, n) in mats.Notices.Concat(original.Notices)) Log.Step("Notice", $"{k}: {n}");
        Log.Step("Abilities ready", $"{new FileInfo(output).Length / 1048576.0:0.0} MB in {output}");
    }
}
