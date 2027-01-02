using System.Numerics;
using CUE4Parse.FileProvider;
using CUE4Parse.UE4.Assets.Exports.Animation;
using CUE4Parse.UE4.Assets.Exports.Texture;
using CUE4Parse.UE4.Assets.Objects;
using CUE4Parse.UE4.Objects.Core.Math;
using CUE4Parse.UE4.Objects.UObject;

// Whole body of the agents, as the others see them. In the game every agent moves one of two hidden bodies (Weapon.Bot.cs), which
// also have the hitboxes and hold the weapon, and the agent's own model copies it bone by bone, by name. So each agent is only a
// model with its materials: the animations are the same for all.
// "TRA5"; textures; materials; paints; model; which of the two bodies it copies; which texture is its portrait, or -1; effects it
// always has on (the face of KAY/O); highlight.
sealed partial class Weapon {
    // Every agent, or those with this part in the name, and the list the application shows.
    public static int AgentBodies(DefaultFileProvider game, string data, string? filter, bool whole = false) {
        var folder = Directory.CreateDirectory(Path.Combine(data, "agents")).FullName;
        var all = Agents(game);
        var failed = 0;
        // one at a time, and only those missing: the person may be playing meanwhile
        foreach (var a in all.Where(a => Passes(a, filter, whole))) {
            var file = Path.Combine(folder, a.File + ".agent");
            if (filter == null && Ready(file) && Versions.IsCurrent(file)) continue;
            try { new Weapon(game, ofPerson: true).WriteAgent(a, file);
                Versions.Done(file);
            } catch (Exception e) {
                failed++;
                Log.Step("Notice", $"{a.Name} not read: {e.Message}");
            }
            // the bots use each agent as soon as it is ready
            var list = Path.Combine(folder, "list.txt");
            File.WriteAllLines(list + ".partial", all.Where(a => Ready(Path.Combine(folder, a.File + ".agent")))
                .Select(a => $"{a.Name}\t{a.File}"));
            File.Move(list + ".partial", list, true);
        }
        return failed > 0 ? 1 : 0;
    }

    static bool Ready(string file) {
        if (!File.Exists(file)) return false;
        using var f = File.OpenRead(file);
        var mark = new byte[AgentMark.Length];
        return f.ReadAtLeast(mark, mark.Length, false) == mark.Length && mark.AsSpan().SequenceEqual(AgentMark);
    }

    static ReadOnlySpan<byte> AgentMark => "TRA5"u8;

    void WriteAgent(Agent a, string output) {
        var m = Open(a.Body);
        m.Rest = Rest(m, a.BodyGraph);
        var core = Array.FindIndex(Bodies, b => b.Equals(a.Core, StringComparison.OrdinalIgnoreCase));
        if (core < 0) {
            Log.Step("Notice", $"{a.Name}: unknown body {a.Core}");
            core = 0;
        }
        using var body = new MemoryStream();
        using var w = new BinaryWriter(body);
        // the materials the character declares for this model are those of its abilities (the dash of Jett): the model's own apply
        Write(w, m, null, Used(m));
        w.Write(core);
        var icon = a.Icon == "" ? -1 : mats.Tex(game.LoadPackageObject<UTexture2D>(a.Icon));
        w.Write(icon);
        var part = new Effects(game);
        Face(a, part);
        // only the effects: no points, materials it replaces nor glows
        w.Write(0);
        part.Write(w, Text, OfParticle, WriteMesh);
        w.Write(0);
        w.Write(0);
        WriteHighlight(w);
        var tmp = output + ".partial";
        using (var f = new BinaryWriter(File.Create(tmp, 1 << 20, FileOptions.SequentialScan))) {
            f.Write(AgentMark);
            Map.WriteMaterials(f, mats.Textures, allReady);
            Paints.Write(f, paints);
            body.WriteTo(f.BaseStream);
        }
        File.Move(tmp, output, true);
        foreach (var (k, n) in mats.Notices.Concat(original.Notices)) Log.Step("Notice", $"{a.Name}: {k}: {n}");
        Log.Step("Agent ready", $"{a.Name}: {new FileInfo(output).Length / 1048576.0:0.0} MB, {Used(m).Length} of {m.Bones.Length} bones, body {core}");
    }

    // The highlight of an enemy. For each material: how many numbers it has, or 0 when the game gives it none (eyes, glass), and, for red,
    // purple and yellow, its numbers without the highlight and with it.
    void WriteHighlight(BinaryWriter w) {
        // red is the color the materials already have (Globals names another, FF0000, as DefaultEnemyColor); the others are the colors for color blindness
        var of = Stats.Inheritance(Stats.Standard(game, "/Game/Globals/Globals"));
        FLinearColor Named(string name) => (Stats.Value(of, "Accessibility." + name) as FScriptStruct)?.StructType is FColor c
            ? new(Effects.Straight(c.R), Effects.Straight(c.G), Effects.Straight(c.B), 1) : throw new InvalidDataException($"without {name}");
        FLinearColor?[] colors = [null, Named("TritanopiaEnemyColor"), Named("DeuteranopiaEnemyColor")];
        var total = 0;
        w.Write(paints.Count);
        foreach (var p in paints) {
            if (p?.Rebuild == null || p.OnEnemy(null, 0).AsSpan().SequenceEqual(p.OnEnemy(null, 1))) {
                w.Write(0);
                continue;
            }
            total++;
            w.Write(p.Stats.Length);
            foreach (var color in colors)
                foreach (var amount in new[] { 0, 1 })
                    foreach (var x in p.OnEnemy(color, amount)) w.Write(x);
        }
        if (total == 0) Log.Step("Notice", "no material has the highlight of the enemies");
    }

    // A face that is an effect and not a part of the model: the animation of the face at rest turns it on. The game always puts it on
    // the head.
    void Face(Agent a, Effects part) {
        var state = Stats.Inner(Stats.Inheritance(Stats.Standard(game, a.Character)), "AnimationState_GEN_VARIABLE");
        foreach (var (slot, anim) in Effects.Map(Stats.Value(state, "AnimsFace3P"))) {
            if (!slot.Contains("FaceIdleAnimSlot3P") || Stats.Package(anim) is not {} file) continue;
            foreach (var turnsOn in game.LoadPackage(file).GetExports().Where(e => e.ExportType.StartsWith("AnimNotifyState")))
                if (Stats.Package(turnsOn.GetOrDefault<FPackageIndex>("ParticleSystem")) is {} system) {
                    part.Newer(Names.Always, system, "Head", [0, 0, 0], [0, 0, 0, 1], [1, 1, 1], 0, 0);
                    Log.Step("Face", $"{a.Name}: {system}");
                }
        }
    }

    // Pieces of its own that the animation program keeps in a pose: always the same (the bracelet of Killjoy, small until she uses
    // it), or the one a state machine starts in (the mask of Viper, off her face until her ultimate).
    Pose[] Rest(Model m, string graph) {
        var r = m.Base.ToArray();
        if (graph == "") return r;
        try {
            var g = new Graph(game, graph);
            var layers = new List<(Pose[] Pose, bool Additive, float[] Weights)>();
            foreach (var layer in g.Nodes.Where(n => n?.Type == "LayeredBoneBlend")) {
                var link = layer!.Data.GetOrDefault<FStructFallback[]>("BlendPoses", []).FirstOrDefault()?.GetOrDefault("LinkID", -1) ?? -1;
                var from = g.At(link) switch {
                    { Type: "Slot" } slot when slot.Data.GetOrDefault<FName>("SlotName").Text == "DefaultSlot"
                        => Graph.TurnsOn(slot.Data, "Source"),
                    { Type: "StateMachine" } machine => g.Starts(machine), _ => -1 };
                if (g.At(from) is not { Type: "SequencePlayer" or "SequenceEvaluator" } plays
                    || plays.Data.GetOrDefault<FPackageIndex>("Sequence")?.Load<UAnimSequence>() is not {} a) continue;
                var (q, additive, _) = Animate(a, m);
                if (q.Length == 0) continue;
                layers.Add((q[0], additive, g.Weights(layer, m.Bones, m.Parents)));
                Log.Step("Own pose", $"{m.Name}: {a.Name}{(additive ? ", added" : "")}");
            }
            foreach (var (pose, additive, weights) in layers.OrderBy(l => l.Additive))
                for (var i = 0; i < r.Length; i++)
                    if (weights[i] >= .5f)
                        r[i] = additive ? new(Quaternion.Normalize(pose[i].R * r[i].R), r[i].T + pose[i].T,
                            r[i].S * (Vector3.One + pose[i].S)) : pose[i];
            // and those it moves from there, always the same (the hood of Astra, off her head)
            foreach (var n in g.Always().Where(n => n.Type == "ModifyBone")) {
                var d = n.Data;
                var i = Array.IndexOf(m.Bones, d.GetOrDefault<FStructFallback>("BoneToModify")?.GetOrDefault<FName>("BoneName").Text);
                string Way(string field) => d.GetOrDefault<FName>(field).Text;
                bool Moves(string part) => !Way(part + "Mode").EndsWith("Ignore");
                // in the space of the bone itself, replacing and adding are the same
                if (i < 0 || d.GetOrDefault("Alpha", 1f) < 1 || new[] { "Translation", "Rotation", "Scale" }.Any(p => Moves(p)
                    && !Way(p + "Space").EndsWith("BCS_BoneSpace"))) continue;
                var t = Moves("Translation") ? d.GetOrDefault<FVector>("Translation") : default;
                var q = Moves("Rotation") ? d.GetOrDefault<FRotator>("Rotation").Quaternion() : new(0, 0, 0, 1);
                var scale = Moves("Scale") ? d.GetOrDefault("Scale", new FVector(1, 1, 1)) : new(1, 1, 1);
                var o = r[i];
                r[i] = new(Quaternion.Normalize(o.R * new Quaternion((float)q.X, (float)q.Y, (float)q.Z, (float)q.W)),
                    o.T + Vector3.Transform(o.S * new Vector3((float)t.X, (float)t.Y, (float)t.Z), o.R),
                    o.S * new Vector3((float)scale.X, (float)scale.Y, (float)scale.Z));
            }
        } catch (Exception e) { Log.Step("Notice", $"{m.Name}: own pose not read: {e.Message}"); }
        return r;
    }
}
