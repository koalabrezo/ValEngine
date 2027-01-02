using CUE4Parse.FileProvider;
using CUE4Parse.UE4.Assets.Exports.Animation;
using CUE4Parse.UE4.Assets.Objects;
using CUE4Parse.UE4.Objects.UObject;

// Sounds that depend on the surface: the steps, jumps and landings of each agent and the bullets on walls. In the game an agent has
// a shoe, which sounds different on each surface, and a layer of its own, with what it wears. Each knife has a sound of its own too.
// surfaces/<event>.sounds, and <event>.enemy.sounds for the steps of an enemy: "TRV2"; how many different sounds; for each surface, which of them, or -1 for silence; the sounds, and
// after each one, by voice, how much the volume varies and the volume by distance.
// surfaces/list.txt: "agent", "weapon", "impact" or "knife", who, the moment and the event; and the numbers of the steps.
// "path" is how much a wall muffles by how much longer the way around it is, every 75 uu; "rule" is how distance and walls change a
// sound (see Sounds.Muffled), and "muffled" says which rule each step has, and the shots of the weapons.
sealed partial class Weapon {
    static Dictionary<int, string> surfaceNames = [];
    public static string SurfaceName(int i) => surfaceNames.GetValueOrDefault(i, "?");

    static readonly (string Moment, string Agent, string Weapon)[] Moments = [("run", "RunFootstepEvents", "FootstepEvent"),
        ("jump", "JumpTakeOffEvents", "JumpEvent"), ("land", "JumpLandingEvents", "LandEvent")];

    public static int Surfaces(DefaultFileProvider game, string data) {
        surfaceNames = game.MappingsForGame!.Enums["EAresSurfaceType"].ToDictionary(k => (int)k.Key, k => k.Value);
        var count = surfaceNames.First(k => k.Value == "Count").Key;
        var folder = Directory.CreateDirectory(Path.Combine(data, "surfaces")).FullName;
        var lines = new List<string>();
        var core = Stats.Inheritance(Stats.Standard(game, "/Game/Characters/_Core/BasePlayerCharacter"));
        FormattableString fall = $"landing\t{Stats.Num(core, "JumpFallDistanceRequiredForLandingSound", 105)}", pace = $"pace\t{Pace(game)}";
        lines.Add(FormattableString.Invariant(fall));
        lines.Add(FormattableString.Invariant(pace));
        foreach (var a in Agents(game)) {
            var steps = Stats.Component(Stats.Inheritance(Stats.Standard(game, a.Character)), "Footsteps");
            foreach (var m in Moments)
                foreach (var e in Stats.Packages(Stats.Value(steps, m.Agent)).Where(e => e != ""))
                    lines.Add($"agent\t{a.File}\t{m.Moment}\t{Brief(e)}");
        }
        foreach (var a in All.Select(x => (x.Name, Primary: Weapons + x.Primary)).Concat(OfAbilities.Select(x => (x.Name, x.Primary)))) {
            var own = Stats.Inheritance(Stats.Standard(game, a.Primary));
            foreach (var m in Moments)
                if (Stats.Package(Stats.Value(own, m.Weapon)) is {} e) lines.Add($"weapon\t{a.Name}\t{m.Moment}\t{Brief(e)}");
        }
        // the light and the heavy bullets sound like the common one
        for (var k = 0; k < BulletClasses.Length; k++)
            if (Stats.Package(Stats.Value(Stats.Inheritance(Stats.Standard(game, "/Game/Blueprints/Weapons/" + BulletClasses[k])),
                "ImpactEffectAudioEvent")) is {} e) lines.Add($"impact\t{k}\thit\t{Brief(e)}");
        foreach (var e in KnifeHits(game)) lines.Add($"knife\t-\thit\t{e}");
        var failed = 0;
        var events = lines.Select(l => l.Split('\t')).Where(l => l.Length == 4).ToList();
        var stepEvents = events.Where(l => l[0] == "agent").Select(l => l[3]).Distinct().ToArray();
        var work = events.Select(l => l[3]).Distinct().ToArray();
        Parallel.ForEach(work, new ParallelOptions { MaxDegreeOfParallelism = Math.Clamp(Environment.ProcessorCount / 3, 1, 4) }, e => {
            var sounds = new Sounds(game) { Surface = 0 };
            void Write(bool enemy) {
                sounds.Enemy = enemy;
                try { WriteSurfaces(sounds, e, count, Path.Combine(folder, e + (enemy ? ".enemy.sounds" : ".sounds"))); }
                catch (Exception x) {
                    Interlocked.Increment(ref failed);
                    Log.Step("Notice", $"{e} not read: {x.Message}");
                }
            }
            Write(false);
            if (stepEvents.Contains(e)) Write(true);
        });
        lines.AddRange(Muffling(game, new Sounds(game), stepEvents));
        // the list comes last: it says the reading is complete
        var list = Path.Combine(folder, "list.txt");
        File.WriteAllLines(list + ".parcial", lines.Prepend("TRV3"));
        File.Move(list + ".parcial", list, true);
        Log.Step("Surface sounds ready", $"{lines.Count} lines, {failed} failed");
        return failed > 0 ? 1 : 0;
    }

    static List<string> Muffling(DefaultFileProvider game, Sounds reader, string[] steps) {
        static string All(IEnumerable<float> v) => string.Join(' ', v.Select(x => x.ToString("0.###", System.Globalization.CultureInfo.InvariantCulture)));
        var keys = Lines.Keys(game.LoadPackage("/Game/Audio/Core/FloatCurve_OcclusionByPathDifference").GetExports()
            .Select(e => e.GetOrDefault<FStructFallback>("FloatCurve")).First());
        var r = new List<string> { "path\t" + All(Enumerable.Range(0, 81).Select(i => Lines.Curve(keys, i * 75))) };
        var rules = new List<string>();
        reader.Enemy = true;
        reader.Surface = surfaceNames.First(k => k.Value == "Concrete").Key;
        foreach (var e in steps.Append(new Weapon(game, "Vandal").ReadBotGun("Vandal").Sound)) {
            reader.Voices(e);
            if (reader.Muffled() is not {} m) continue;
            var rule = $"{All(m.Dull)}\t{All(m.Low)}\t{All(m.High)}\t{All(m.Gain)}";
            if (!rules.Contains(rule)) rules.Add(rule);
            r.Add($"muffled\t{(steps.Contains(e) ? e : "shot")}\t{rules.IndexOf(rule)}");
        }
        r.AddRange(rules.Select((x, i) => $"rule\t{i}\t{x}"));
        return r;
    }

    // The sound of every knife on a wall: the common one and those of the skins.
    static string[] KnifeHits(DefaultFileProvider game) => [.. game.Files.Keys
        .Where(k => k.Contains("/Equippables/Melee/") && k.EndsWith(".uasset") && Path.GetFileName(k).StartsWith("FXC_")
            && Path.GetFileName(k).Contains("Impact"))
        .Select(k => k[..^7]).Prepend("/Game/Blueprints/Weapons/FXC_Impact_Melee")
        .SelectMany(k => {
            try { return game.LoadPackage(k).GetExports().Select(e => Stats.Package(Stats.Value([e], "ImpactAudioSkinEvent"))); }
            catch { return []; }
        }).OfType<string>().Select(Brief).Distinct(StringComparer.OrdinalIgnoreCase).Order()];

    // Seconds between two steps: the instants when each foot touches the ground, in the run the game uses for everyone.
    static float Pace(DefaultFileProvider game) {
        var run = game.LoadPackage("/Game/Characters/_Core/3P/Anims/TP_Core_RunN_LB").GetExports().OfType<UAnimSequence>().First();
        float Down(string foot) => run.GetOrDefault<FStructFallback[]>("Notifies", [])
            .First(n => n.GetOrDefault<FName>("NotifyName").Text == foot + "FootDownState").GetOrDefault<float>("LinkValue");
        return MathF.Round(MathF.Abs(Down("Right") - Down("Left")), 3);
    }

    static void WriteSurfaces(Sounds reader, string name, int count, string output) {
        var which = new int[count];
        var different = new List<List<Sounds.Voice>>();
        for (var s = 0; s < count; s++) {
            // no defined type: concrete, as in the marks of the bullets (our choice)
            reader.Surface = SurfaceName(s) == "Default" ? surfaceNames.First(k => k.Value == "Concrete").Key : s;
            var voices = reader.Voices(name).Where(v => v.Variants.Count > 0).ToList();
            if (!reader.KnowsSurface) {
                Array.Fill(which, voices.Count > 0 ? 0 : -1);
                different = voices.Count > 0 ? [voices] : [];
                break;
            }
            which[s] = voices.Count > 0 ? different.Count : -1;
            if (voices.Count > 0) different.Add(voices);
        }
        var tmp = output + ".parcial";
        using (var w = new BinaryWriter(new BufferedStream(File.Create(tmp), 1 << 20))) {
            w.Write("TRV2"u8);
            w.Write(count);
            foreach (var i in which) w.Write(i);
            w.Write(different.Count);
            foreach (var voices in different) {
                Text(w, name);
                WriteVoices(w, voices);
            }
            foreach (var v in different.SelectMany(q => q)) {
                w.Write(v.Quieter);
                w.Write(v.Louder);
                foreach (var g in v.Curve) w.Write(g);
            }
        }
        File.Move(tmp, output, true);
    }
}
