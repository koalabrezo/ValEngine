using CUE4Parse.UE4.Assets.Exports.StaticMesh;
using CUE4Parse.UE4.Objects.Core.Math;

// The spike already planted, and the device that defuses it. Goes only to the local data folder.
sealed partial class Weapon {
    // "TRS3"; textures; materials; paints; planted spike (model, idle, the pulse added to it, how it opens, its two poses while it is
    // defused and how it closes); material slot of its core, and what that slot wears while somebody defuses it and once defused; the
    // ring of its reach and the cracks under it, each with its place; bomb sites (map, letter and corners); defuser (in the hands of the player, of the others, its screen and
    // the numbers of the screen from the start to the end of the defuse); arms (names, parents, pose, start, loop and stop); effects;
    // sounds, each voice with how much its volume varies and its volume by distance.
    const string Bomb = "/Game/Equippables/Bomb/S0/", RadianiteVfx = "/Game/VFX/Radianite/";
    // Seconds between the beeps, from the calmest: the light of each one lasts as long.
    static readonly float[] Beeps = [1, .5f, .25f, .15f];
    static readonly string[] SpikeSounds = ["Play_Bomb_Beep", "Play_Bomb_Beep_Long", "Play_Rad_Trans_Stage_1", "Play_Rad_Trans_Stage_2",
        "Play_Rad_Trans_Stage_3", "Play_Rad_Trans_Stage_4", "Play_Rad_Trans_Stage_5", "Play_Rad_Bomb_Explosion", "Play_Bomb_Explo",
        "Play_Rad_Bomb_Ring", "Play_Spike_Defuse_Start", "Play_Bomb_Defuse_Shut_Down", "Play_Rad_Bomb_Kill_1P", "Play_Rad_Bomb_Kill_3P"];

    // Where the logic of the effects names each particle, by the name of its file.
    string? ParticleOf(string fxc, string name) => Uses(fxc).FirstOrDefault(u => Brief(u).Equals(name, StringComparison.OrdinalIgnoreCase));

    // Where the spike may be planted on each map this app has: the volumes of the game mode, a box from their corner.
    void WriteSites(BinaryWriter w) {
        string[] maps = ["Ascent", "Bonsai", "Triad", "Duality", "Port", "Foxtrot", "Canyon", "Pitt", "Jam", "Juliett", "Infinity", "Rook", "Plummet"];
        var sites = new List<(string Map, string Name, FVector From, FVector To)>();
        foreach (var map in maps) {
            var folder = $"/Maps/{map}/";
            var pkg = game.Files.Keys.FirstOrDefault(k => k.Contains(folder, StringComparison.OrdinalIgnoreCase)
                && (k.EndsWith("_Mode_BombMode.umap", StringComparison.OrdinalIgnoreCase)
                    || k.EndsWith("_Modes_BombMode.umap", StringComparison.OrdinalIgnoreCase)
                    || k.EndsWith("_BombGameMode_Only.umap", StringComparison.OrdinalIgnoreCase)));
            if (pkg == null) continue;
            var parts = game.LoadPackage("/Game" + pkg["ShooterGame/Content".Length..^".umap".Length]).GetExports().ToArray();
            var mapSites = new List<(string Name, FVector From, FVector To)>();
            foreach (var volume in parts.Where(e => e.ExportType == "BP_BombDestinationVolume_C" && !e.Name.StartsWith("Default__"))) {
                var root = parts.FirstOrDefault(e => e.Name == "TheScene" && e.Outer?.Name == volume.Name);
                var trigger = parts.FirstOrDefault(e => e.Name == "TriggerBox" && e.Outer?.Name == volume.Name);
                if (root == null || trigger == null) continue;
                var rootLoc = root.GetOrDefault("RelativeLocation", FVector.ZeroVector);
                var rootRot = root.GetOrDefault("RelativeRotation", new FRotator(0, 0, 0)).Quaternion();
                var rootScale = root.GetOrDefault("RelativeScale3D", FVector.OneVector);
                var trigLoc = trigger.GetOrDefault("RelativeLocation", FVector.ZeroVector);
                var trigRot = trigger.GetOrDefault("RelativeRotation", new FRotator(0, 0, 0)).Quaternion();
                var trigScale = trigger.GetOrDefault("RelativeScale3D", FVector.OneVector);
                var side = new FVector(rootScale.X * trigScale.X * 100, rootScale.Y * trigScale.Y * 100, rootScale.Z * trigScale.Z * 100);
                var baseLoc = rootLoc + rootRot.RotateVector(new FVector(trigLoc.X * rootScale.X, trigLoc.Y * rootScale.Y, trigLoc.Z * rootScale.Z));
                var rot = rootRot * trigRot;
                var min = new FVector(float.PositiveInfinity, float.PositiveInfinity, float.PositiveInfinity);
                var max = new FVector(float.NegativeInfinity, float.NegativeInfinity, float.NegativeInfinity);
                for (var ix = 0; ix < 2; ix++)
                    for (var iy = 0; iy < 2; iy++)
                        for (var iz = 0; iz < 2; iz++) {
                            var p = baseLoc + rot.RotateVector(new FVector(ix * side.X, iy * side.Y, iz * side.Z));
                            min = new FVector(Math.Min(min.X, p.X), Math.Min(min.Y, p.Y), Math.Min(min.Z, p.Z));
                            max = new FVector(Math.Max(max.X, p.X), Math.Max(max.Y, p.Y), Math.Max(max.Z, p.Z));
                        }
                var siteProp = volume.Properties.FirstOrDefault(p => p.Name.Text.Contains("Site", StringComparison.OrdinalIgnoreCase))?.Tag?.GenericValue?.ToString();
                var m = System.Text.RegularExpressions.Regex.Match(siteProp ?? "", @"(?:^|::|Site|_)([ABC])$", System.Text.RegularExpressions.RegexOptions.IgnoreCase);
                if (!m.Success) m = System.Text.RegularExpressions.Regex.Match(volume.Name, @"(?:Site|_)([ABC])(?:_|\d|$)", System.Text.RegularExpressions.RegexOptions.IgnoreCase);
                var label = m.Success ? m.Groups[1].Value.ToUpperInvariant() : "";
                mapSites.Add((label, min, max));
            }
            // Some maps (e.g. Icebox A site) leave one site's volumes without a letter in their name: infer the missing A/B letter.
            var known = mapSites.Select(s => s.Name).Where(n => n.Length > 0).ToHashSet();
            var fallback = !known.Contains("A") ? "A" : !known.Contains("B") ? "B" : "C";
            foreach (var s in mapSites) sites.Add((map, s.Name.Length > 0 ? s.Name : fallback, s.From, s.To));
        }
        if (sites.Count == 0) throw new InvalidDataException("no bomb sites");
        w.Write(sites.Count);
        foreach (var (map, name, from, to) in sites) {
            Text(w, map);
            Text(w, name);
            foreach (var f in new[] { from.X, from.Y, from.Z, to.X, to.Y, to.Z }) w.Write((float)f);
            Log.Step("Bomb site", $"{map} {name}: {from} to {to}");
        }
    }

    public void Spike(string output) {
        MaterialFields.CheckWeaponLayout(game);
        mats.Largest = 1024;
        const string mode = "/Game/GameModes/Bomb/";
        using var body = new MemoryStream();
        using var w = new BinaryWriter(body);
        var spike = Open(Bomb + "1P/Models/EQ_Bomb_S0_Skelmesh");
        who = 1;
        Write(w, spike, null);
        who = 0;
        foreach (var clip in new[] { "Plant_Idle", "Plant_Idle_Add", "Plant_Intro", "Defuse01_Idle", "Defuse02_Idle", "Plant_Outro" })
            WriteClip(w, SequenceAt($"{Bomb}3P/Anims/EQTP_Core_Bomb_S0_{clip}"), [spike]);
        const int core = 2;
        w.Write(owners.First(o => o.Place == core).Mat);
        owners.Clear();
        foreach (var state in new[] { "Bomb_S0_Temp_Emissive_Half", "Bomb_S0_Temp_Emissive" }) {
            w.Write(allReady.Count);
            Material($"{Bomb}1P/Materials/{state}.{state}");
        }
        // DefuseRangeIndicator and SuperGrid_Plane, of PlantedBomb
        WriteMagazine(w, RadianiteVfx + "Meshes/RadianiteBomb_Whiteline",
            [RadianiteVfx + "Materials/RadianiteBomb_WhiteRing_Inst.RadianiteBomb_WhiteRing_Inst"], 11);
        Write(w, new Pose(System.Numerics.Quaternion.Identity, System.Numerics.Vector3.Zero, new(6, 6, 4)));
        WriteMagazine(w, "/Game/SuperGrid/Source/Meshes/SuperGrid_Plane", ["/Game/VFX/Materials/Cracks_Bomb_Mat_Inst.Cracks_Bomb_Mat_Inst"], 12);
        var around = new FRotator(0, 40.00012, 0).Quaternion();
        Write(w, new Pose(new((float)around.X, (float)around.Y, (float)around.Z, (float)around.W), new(-3.9408455f, -70.03951f, 1.1688881f),
            System.Numerics.Vector3.One));
        WriteSites(w);

        var defuser = Open(Bomb + "1P/Models/EQ_Bomb_Defuser_S0_Skelmesh");
        Write(w, defuser, [RadianiteVfx + "Materials/mi_defuserOverlay_01.mi_defuserOverlay_01"]);
        Write(w, defuser, null);
        var screen = allReady.Count;
        WriteMagazine(w, Bomb + "1P/Models/geo_defuserScreen_01", [], 10);
        var q = new FRotator(0, -90, -62).Quaternion();
        Write(w, new Pose(new((float)q.X, (float)q.Y, (float)q.Z, (float)q.W), new(-.75f, 0, 11.25f), System.Numerics.Vector3.One));
        const int steps = 57;  // eight for each second
        var frames = paints[screen]?.Rebuild is {} f ? Enumerable.Range(0, steps)
            .Select(k => f(new() { ["Defusing"] = k / (steps - 1f) }, [])).ToArray() : [];
        w.Write(screen);
        w.Write(frames.Length);
        w.Write(frames.Length > 0 ? frames[0].Length : 0);
        foreach (var n in frames.SelectMany(x => x)) w.Write(n);
        Log.Step("Defuser read", $"screen with {frames.Length} steps");

        var arms = Open("/Game/Characters/Wushu/S0/1P/Models/FP_Wushu_S0_Skelmesh");
        w.Write(arms.Bones.Length);
        for (var i = 0; i < arms.Bones.Length; i++) {
            Text(w, arms.Bones[i]);
            w.Write(arms.Parents[i]);
            Write(w, arms.Base[i]);
        }
        foreach (var clip in new[] { "Start", "Loop", "Stop" })
            WriteClip(w, SequenceAt($"{Bomb}1P/Anims/FP_Core_Bomb_S0_Defusal_{clip}"), [arms]);

        // The activation animates two different skeletons in sync.
        foreach (var clip in new[] { "Equip", "Activate" }) {
            WriteClip(w, SequenceAt($"{Bomb}1P/Anims/FP_Core_Bomb_S0_{clip}"), [arms]);
            WriteClip(w, SequenceAt($"{Bomb}1P/Anims/EQ_Core_Bomb_S0_{clip}"), [spike]);
        }
        // Keep the locally installed map artwork alongside the map-specific site coordinates.
        var radar = new Materials(game) { OfWeapon = true };
        const string plan = "/Game/UI/InGame/Minimap/Maps/Ascent/TX_Map_Ascent_Revealed_tga_Update";
        if (game.TryLoadPackageObject<CUE4Parse.UE4.Assets.Exports.Texture.UTexture2D>(plan, out var tex)) radar.Tex(tex);
        Map.WriteMaterials(w, radar.Textures, []);
        var part = new Effects(game);
        void Add(string action, string fxc, string name, string point = "Root", Dictionary<string, (float T, float V)[]>? enters = null) {
            if (ParticleOf(fxc, name) is {} file) part.Newer(action, file, point, [0, 0, 0], [0, 0, 0, 1], [1, 1, 1], 0, 0, -1, enters);
            else Log.Step("Notice", $"effect of the spike not found: {name} in {Brief(fxc)}");
        }
        for (var k = 0; k < Beeps.Length; k++)
            foreach (var (red, name) in new[] { (false, "beep"), (true, "beepred") }) {
                var enters = new Dictionary<string, (float, float)[]> { ["Lifetime"] = [(0, Beeps[k])] };
                if (red) enters["EffectColor"] = [(0, 1), (1, .1f), (2, .1f)];  // red, green and blue
                Add($"{name}.{k}", mode + "FXC_Bomb_Beeps", "Amb_BlinkLight_Bomb_VFX", "Top", enters);
                Add($"{name}.{k}", mode + "FXC_Bomb_Beeps", "Amb_BlinkLight_Bomb_Lower_VFX", "Root", enters);
            }
        foreach (var (action, name) in new[] { ("on", "Bomb_Plant_TurnOn"), ("stage.1", "Radianite_Bomb_Charge_LV1"),
            ("stage.2", "Radianite_Bomb_Charge_LV2"), ("stage.3", "Radianite_Bomb_Charge_LV3"),
            ("stage.4", "Radianite_Bomb_Charge_LV4_groundtear"), ("stage.5", "Radianite_Bomb_Charge_LV4"),
            ("stage.6", "Radianite_Bomb_Charge_Finish") }) Add(action, mode + "FXC_Bomb_Ticking_Effects", name, "Ground");
        Add("defused", mode + "FXC_Bomb_Defused", "Bomb_Defuse_Effects");
        Add("explosion", mode + "FXC_BombDetonation_TwoStage", "Radianite_Explosion_Dome", "Ground");
        Add("defusing", "/Game/Equippables/Bomb/FXC_DefuseBomb_Defuser", "ps_defuse_rays_01");
        // who it kills: the body that comes apart, and the image of who was that body
        Add("kills", mode + "FXC_RadianiteBombKill", "Character_Dissolve", "Body");
        Add("killed", mode + "FXC_RadianiteBombKill", "ps_hitBomb_01", "Eyes");
        w.Write(0);
        part.Write(w, Text, OfParticle, WriteMesh);
        w.Write(0);
        w.Write(0);

        w.Write(SpikeSounds.Length);
        foreach (var name in SpikeSounds) {
            var voices = new Sounds(game) { Surface = 0, Enemy = true }.Voices(name).Where(v => v.Variants.Count > 0).ToList();
            Text(w, name);
            WriteVoices(w, voices);
            foreach (var v in voices) {
                w.Write(v.Quieter);
                w.Write(v.Louder);
                foreach (var g in v.Curve) w.Write(g);
            }
            Log.Step("Sound of the spike", $"{name}: {string.Join(", ", voices.Select(v => $"{v.Lag:0.00} s + {v.Variants.Max(x => x.Pcm.Length / (float)(x.Channels * x.Rate)):0.0} s at {v.Db:0.0} dB"))}");
        }
        var tmp = output + ".parcial";
        using (var o = new BinaryWriter(File.Create(tmp, 1 << 20, FileOptions.SequentialScan))) {
            o.Write("TRS3"u8);
            Map.WriteMaterials(o, mats.Textures, allReady);
            Paints.Write(o, paints);
            body.WriteTo(o.BaseStream);
        }
        File.Move(tmp, output, true);
        foreach (var (k, n) in mats.Notices.Concat(original.Notices)) Log.Step("Notice", $"{k}: {n}");
        Log.Step("Spike ready", $"{new FileInfo(output).Length / 1048576.0:0.0} MB in {output}");
    }
}
