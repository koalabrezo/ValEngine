using System.Numerics;
using CUE4Parse.FileProvider;
using CUE4Parse.UE4.Assets.Exports;
using CUE4Parse.UE4.Assets.Exports.Animation;
using CUE4Parse.UE4.Assets.Objects;
using CUE4Parse.UE4.Objects.UObject;

// First person arms of the agents. In the game every agent moves the same hidden skeleton, which also holds the weapon, and the
// agent's own model copies it bone by bone, by name. So each agent is only a model with its materials: animations and weapons are
// the same for all.
// "TRH4"; textures; materials; paints; model; what moves by itself.
sealed partial class Weapon {
    sealed record Agent(string Name, string File, string Mesh, string Graph, string[] Materials, string Body, string BodyGraph, string Core, string Character,
        string Icon, string Face);

    // The agents one can play, by the name they have in the game.
    static List<Agent> Agents(DefaultFileProvider game) {
        var r = new List<Agent>();
        foreach (var k in game.Files.Keys.Where(k => System.Text.RegularExpressions.Regex.IsMatch(k,
            @"/Content/Characters/\w+/\w+_(Base)?PrimaryAsset\.uasset$"))) {
            var c = Stats.Inheritance(Stats.Standard(game, "/Game" + k["ShooterGame/Content".Length..^".uasset".Length]));
            if (Stats.Value(c, "bIsPlayableCharacter") is not true || Stats.Package(Stats.Value(c, "Character")) is not {} body
                || Stats.Package(Stats.Value(c, "UIData")) is not {} ui) continue;
            var arms = Stats.Inner(Stats.Inheritance(Stats.Standard(game, body)), "CosmeticCharacterMesh1P");
            if (Stats.Package(Stats.Value(arms, "SkeletalMesh") ?? Stats.Value(arms, "SkinnedAsset")) is not {} mesh) continue;
            var shown = Stats.Inheritance(Stats.Standard(game, ui));
            var name = Stats.Value(shown, "DisplayName")?.ToString() ?? k.Split('/')[^2];
            // the character can dress the model with other materials than its own; an empty place keeps the model's
            var over = Stats.Value(arms, "OverrideMaterials") is UScriptArray l
                ? l.Properties.Select(p => (p.GenericValue as FPackageIndex)?.ResolvedObject?.GetPathName() ?? "").ToArray() : [];
            var whole = Stats.Inner(Stats.Inheritance(Stats.Standard(game, body)), "CosmeticCharacterMesh3P");
            var core = Stats.Inner(Stats.Inheritance(Stats.Standard(game, body)), "CharacterMesh0");
            string Model(List<UObject> part) => Stats.Package(Stats.Value(part, "SkeletalMesh") ?? Stats.Value(part, "SkinnedAsset")) ?? "";
            r.Add(new(name, k.Split('/')[^2], mesh, Stats.Package(Stats.Value(arms, "AnimClass")) ?? "", over, Model(whole),
                Stats.Package(Stats.Value(whole, "AnimClass")) ?? "", Model(core), body,
                Stats.Package(Stats.Value(shown, "DisplayIcon")) ?? "",
                Stats.Package(Stats.Value(shown, "KillfeedPortrait")) ?? ""));
        }
        return [.. r.OrderBy(a => a.Name, StringComparer.OrdinalIgnoreCase)];
    }

    static bool Passes(Agent a, string? filter, bool whole) => filter == null || (whole ? a.File == filter : a.Name.Contains(filter, StringComparison.OrdinalIgnoreCase));

    // Every agent, or those with this part in the name, and the list the application shows.
    // whole: the filter is the name of the file of one of them.
    public static int Hands(DefaultFileProvider game, string data, string? filter, bool whole = false) {
        var folder = Directory.CreateDirectory(Path.Combine(data, "hands")).FullName;
        var all = Agents(game);
        var failed = 0;
        Parallel.ForEach(all.Where(a => Passes(a, filter, whole)),
            new ParallelOptions { MaxDegreeOfParallelism = 3 }, a => {
            try { new Weapon(game, ofPerson: true).WriteHands(a, Path.Combine(folder, a.File + ".hands"));
                Versions.Done(Path.Combine(folder, a.File + ".hands"));
            } catch (Exception e) {
                Interlocked.Increment(ref failed);
                Log.Step("Notice", $"hands of {a.Name} not read: {e.Message}");
            }
        });
        // the list comes last: it says the reading is complete
        var list = Path.Combine(folder, "list.txt");
        File.WriteAllLines(list + ".parcial", all.Where(a => File.Exists(Path.Combine(folder, a.File + ".hands")))
            .Select(a => $"{a.Name}\t{a.File}"));
        File.Move(list + ".parcial", list, true);
        return failed > 0 ? 1 : 0;
    }

    // What moves on the arms of each agent by itself: its own bones, its animation program and its loose animations.
    public static void StudyArms(DefaultFileProvider game) {
        var shared = game.LoadPackage("/Game/Characters/_Core/1P/Models/FP_Core_Skeleton").GetExports().OfType<USkeleton>().First()
            .ReferenceSkeleton.FinalRefBoneInfo.Select(b => b.Name.Text).ToHashSet(StringComparer.OrdinalIgnoreCase);
        foreach (var a in Agents(game)) {
            var m = new Weapon(game, ofPerson: true).Open(a.Mesh);
            var used = Used(m);
            Console.WriteLine($"{a.Name}\t{a.File}\t{Brief(a.Graph)}");
            Console.WriteLine("   bones " + string.Join(" ", used.Where(i => !shared.Contains(m.Bones[i]))
                .Select(i => m.Bones[i] + "<" + (m.Parents[i] < 0 ? "" : m.Bones[m.Parents[i]]))));
            if (a.Graph != "") {
                var g = new Graph(game, a.Graph);
                foreach (var n in g.Nodes)
                    if (n != null && n.Type is not ("Root" or "SaveCachedPose" or "UseCachedPose" or "StateResult" or "TransitionResult"
                        or "ConvertLocalToComponentSpace" or "ConvertComponentToLocalSpace" or "LinkedInputPose" or "CopyPoseFromMesh"))
                        Console.WriteLine($"   node {n.Name} {string.Join(" ", n.Data.Properties.Select(q => $"{q.Name.Text}={Study.T(q.Tag?.GenericValue)}"))}");
            }
            var pack = game.LoadPackage(a.Character);
            foreach (var n in pack.GetExports().Where(e => e.ExportType == "SCS_Node")) {
                var c = n.GetOrDefault<FPackageIndex>("ComponentTemplate")?.Load();
                if (c == null || c.ExportType.Contains("Audio")) continue;
                Console.WriteLine($"   part {c.ExportType} {c.Name} on {n.GetOrDefault<FName>("ParentComponentOrVariableName").Text} at {n.GetOrDefault<FName>("AttachToName").Text} {string.Join(" ", c.Properties.Where(q => q.Name.Text is "Template" or "SkeletalMesh" or "SkinnedAsset" or "StaticMesh" or "Asset" or "bAutoActivate" or "RelativeLocation" or "RelativeRotation" or "RelativeScale3D").Select(q => $"{q.Name.Text}={Study.T(q.Tag?.GenericValue)}"))}");
            }
            foreach (var q in ((CUE4Parse.UE4.Assets.IoPackage)pack).ImportedPackages.Value)
                if (q != null && q.Name.Contains("/Characters/") && !q.Name.Contains("_Core") && !q.Name.Contains("Audio"))
                    Console.WriteLine("   uses " + q.Name);
            var folder = a.Mesh[..a.Mesh.LastIndexOf("/Models/", StringComparison.Ordinal)] + "/Anims/";
            foreach (var f in game.Files.Keys.Where(k => ("/Game" + k["ShooterGame/Content".Length..]).StartsWith(folder)
                && k.EndsWith(".uasset")).ToArray())
                foreach (var s in game.LoadPackage(f[..^7]).GetExports().OfType<UAnimSequence>()) {
                    var (q, ad, dur) = Animate(s, m);
                    var moved = used.Where(i => q.Any(p => Quaternion.Dot(p[i].R, q[0][i].R) is < .99999f and > -.99999f
                        || (p[i].T - q[0][i].T).Length() > .02f)).ToArray();
                    var placed = ad ? [] : used.Where(i => !shared.Contains(m.Bones[i]) && ((q[0][i].T - m.Base[i].T).Length() > .1f
                        || MathF.Abs(Quaternion.Dot(q[0][i].R, m.Base[i].R)) < .999f)).ToArray();
                    Console.WriteLine($"   anim {s.Name} {dur:0.00}s {(ad ? "additive" : "")} moves {string.Join(" ", moved.Select(i => m.Bones[i]))} placed {string.Join(" ", placed.Select(i => m.Bones[i]))}");
                }
        }
    }

 void WriteYoruHandMaterial(){
    Material("/Game/Characters/Stealth/S0/VFX/Materials/mi_ultimate_X_materialOverlay_1P_01");
    allReady[^1]=allReady[^1] with {Name="Stealth.DriftHands"};
    const string root="/Game/Characters/Stealth/S0/1P/Materials/";
    int T(string n)=>mats.Tex(game.LoadPackageObject<CUE4Parse.UE4.Assets.Exports.Texture.UTexture2D>(root+n));
    allReady.Add(new Material("Stealth.DriftHandsFallback",Mode.Opaque,T("FP_Stealth_S0_DF"),T("FP_Stealth_S0_NM"),T("FP_Stealth_S0_MRAE"),.001092f,.002694f,.5f));paints.Add(null);
 }

    void WriteHands(Agent a, string output) {
        var m = Open(a.Mesh);
        using var body = new MemoryStream();
        using var w = new BinaryWriter(body);
        Write(w, m, a.Materials, Used(m));
        WriteOwnMoves(w, a, m);
        if(a.File=="Vampire")WriteVampireHandMaterials();if(a.File=="Sprinter")WriteNeonHandMaterial();if(a.File=="Stealth")WriteYoruHandMaterial();if(a.File=="Pine")WritePineHandMaterials();
        var tmp = output + ".parcial";
        using (var f = new BinaryWriter(File.Create(tmp))) {
            f.Write("TRH4"u8);
            Map.WriteMaterials(f, mats.Textures, allReady);
            Paints.Write(f, paints);
            f.Write(body.ToArray());
        }
        File.Move(tmp, output, true);
        foreach (var (k, n) in mats.Notices.Concat(original.Notices)) Log.Step("Notice", $"{a.Name}: {k}: {n}");
        Log.Step("Hands ready", $"{a.Name}: {new FileInfo(output).Length / 1048576.0:0.0} MB, {Used(m).Length} of {m.Bones.Length} bones");
    }

    // The bones that hold some vertex, and those above them. Some agents have more bones than fit in one drawing, most of them for
    // their abilities.
    static int[] Used(Model m) {
        var lod = m.Mesh.LODModels!.First(l => !l.SkipLod);
        var vb = lod.VertexBufferGPUSkin;
        CUE4Parse.UE4.Assets.Exports.SkeletalMesh.FSkelMeshVertexBase[] v = vb.VertsFloat.Length > 0 ? vb.VertsFloat : vb.VertsHalf;
        var uses = new bool[m.Bones.Length];
        foreach (var s in lod.Sections)
            for (var i = s.BaseVertexIndex; i < s.BaseVertexIndex + s.NumVertices; i++)
                for (var k = 0; k < v[i].Infs!.BoneIndex.Length; k++)
                    if (v[i].Infs!.BoneWeight[k] > 0)
                        for (int b = s.BoneMap[v[i].Infs!.BoneIndex[k]]; b >= 0 && !uses[b]; b = m.Parents[b]) uses[b] = true;
        return [.. Enumerable.Range(0, uses.Length).Where(i => uses[i])];
    }
}