using CUE4Parse.FileProvider;
using CUE4Parse.UE4.Assets.Exports.Animation;
using CUE4Parse.UE4.Assets.Objects;
using CUE4Parse.UE4.Objects.UObject;

// Study of the skins: what each one declares on inspection (montages, components) and on the fitted pieces.
static class Study {
    static string Brief(string c) => c[(c.LastIndexOf('/') + 1)..];
    public static string T(object? v, int f = 0) => f > 8 ? "..." : v switch { FScriptStruct s => T(s.StructType, f + 1),
        FInstancedStruct i => T(i.NonConstStruct, f + 1), FStructFallback q => "{" + string.Join(",",
        q.Properties.Select(p => p.Name.Text + "=" + T(p.Tag?.GenericValue, f + 1))) + "}", FPackageIndex i => i.IsNull ? "null"
        : i.Name, FSoftObjectPath p => Brief(p.AssetPathName.Text),
        UScriptArray a => "[" + string.Join(";", a.Properties.Take(12).Select(p => T(p.GenericValue, f + 1))) + "]",
        UScriptMap m => "<" + string.Join(";", m.Properties.Select(p => T(p.Key.GenericValue, f + 1) + ":"
        + T(p.Value?.GenericValue, f + 1))) + ">", _ => v?.ToString() ?? "null" };

    public static string Text(object? v) {
        var s = T(v);
        return s.Length > 160 ? s[..160] + "..." : s;
    }

    public static void Probes(DefaultFileProvider game, string data) {
        foreach (var r in game.LoadPackage(data).GetExports()
            .OfType<CUE4Parse.UE4.Assets.Exports.BuildData.UMapBuildDataRegistry>()) {
            Console.WriteLine($"REGISTRY {r.Name}: {r.MeshBuildData?.Count} meshes, {r.LevelPrecomputedLightVolumeBuildData?.Count} sample volumes, {r.LevelPrecomputedVolumetricLightmapBuildData?.Count} grids, {r.LightBuildData?.Count} lights, {r.ReflectionCaptureBuildData?.Count} reflections");
            foreach (var v in r.LevelPrecomputedLightVolumeBuildData?.Values.ToArray() ?? []) {
                Console.WriteLine($"  VOLUME {v.Bounds.Min} a {v.Bounds.Max}: {v.HighQualitySamples.Length} samples, {v.LowQualitySamples.Length} coarse, {v.NumSHSamples} coefficients");
                var l = v.HighQualitySamples.Where(x => x.Lighting is { Length: 3 }).Select(x => (Y: (x.Lighting[0][0] * .3f + x.Lighting[1][0] * .59f + x.Lighting[2][0] * .11f) * .2820948f, S: x))
                    .OrderBy(x => x.Y).ToArray();
                foreach (var q in new[] { 0, .05, .25, .5, .75, .95, 1 })
                    if (l.Length > 0 && l[(int)(q * (l.Length - 1))] is var x)
                        Console.WriteLine($"  {q:0.00}: {x.Y:0.000} ({string.Join(" ", x.S.Lighting.Select(c => (c[0] * .2820948f).ToString("0.00")))}) radius {x.S.Radius:0} sun {x.S.DirectionalLightShadowing:0.00} at {x.S.Position}");
            }
            foreach (var v in r.LevelPrecomputedVolumetricLightmapBuildData?.Values.ToArray() ?? []) {
                if (v.BrickData?.AmbientVector?.Data is not { Length: > 0 } b) {
                    Console.WriteLine("without probes");
                    continue;
                }
                Console.WriteLine(
                    $"{v.Bounds.Min} a {v.Bounds.Max}; grid {v.IndirectionTextureDimensions}; block {v.BrickSize}; {v.BrickData.AmbientVector.PixelFormatString}; {b.Length / 4} probes; shadow {v.BrickData.DirectionalLightShadowing?.PixelFormatString} {v.BrickData.DirectionalLightShadowing?.Data.Length}");
                static float F(uint x, int m) {
                    var e = (int)(x >> m);
                    var q = (x & ((1u << m) - 1)) / (float)(1 << m);
                    return e == 0 ? q * MathF.Pow(2, -14) : (1 + q) * MathF.Pow(2, e - 15);
                }
                var l = new List<(float Y, float R, float G, float B)>();
                for (var i = 0; i + 4 <= b.Length; i += 4) {
                    var x = BitConverter.ToUInt32(b, i);
                    var (R, G, B) = (F(x & 2047, 6), F(x >> 11 & 2047, 6), F(x >> 22, 5));
                    l.Add((R * .3f + G * .59f + B * .11f, R, G, B));
                }
                l.Sort();
                foreach (var q in new[] { .05, .1, .25, .5, .6, .7, .8, .9, .95, .99 }) {
                    var c = l[(int)(q * (l.Count - 1))];
                    Console.WriteLine(
                        $"{q:0.00}: L0 {c.Y:0.000} ({c.R:0.00} {c.G:0.00} {c.B:0.00}) times 0,282 = {c.Y * .2820948f:0.000}");
                }
            }
        }
    }

    public static void Skins(DefaultFileProvider game, string folder, string only) {
        foreach (var skin in Directory.GetFiles(folder, "*.skins").SelectMany(File.ReadAllLines).Select(l => l.Split('\t'))
            .Where(l => l.Length >= 3).Select(l => l[2]).Distinct()
            .Where(s => s.Contains(only, StringComparison.OrdinalIgnoreCase)))
            try {
                var skinPack = Stats.Inheritance(Stats.Standard(game, skin));
                Console.WriteLine($"SKIN\t{skin}");
                foreach (var o in skinPack)
                    foreach (var p in o.Properties)
                        if (p.Name.Text.Contains("ttach") || p.Name.Text.Contains("uppress") || p.Name.Text.Contains("ilenc"))
                            Console.WriteLine($"  FIELD {Brief(o.Owner!.Name)}.{p.Name.Text} = {T(p.Tag?.GenericValue)}");
                if (Stats.Value(skinPack, "EffectContainerOverrides") is not UScriptMap map) continue;
                foreach (var (k, v) in map.Properties) {
                    var name = T(k.GenericValue);
                    if (!name.Contains("Inspect")) {
                        Console.WriteLine($"  OTHER {name} -> {T(v?.GenericValue)}");
                        continue;
                    }
                    if (Stats.Package(v?.GenericValue) is not {} fx) continue;
                    Console.WriteLine($"  INSPECTION {fx}");
                    var seen = new HashSet<string>();
                    foreach (var o in Stats.Inheritance(Stats.Standard(game, fx)))
                        foreach (var e in o.Owner?.GetExports() ?? []) {
                            if (e.ExportType.StartsWith("Comp_") || e.ExportType.EndsWith("Component_C")
                                || e.ExportType == "TimelineTemplate")
                                Console.WriteLine(
                                    $"    {Brief(o.Owner!.Name)} {e.ExportType} {string.Join(" ", e.Properties.Select(p => p.Name.Text + "=" + T(p.Tag?.GenericValue)))}"[
                                    ..Math.Min(700,
                                    5
                                    + $"    {Brief(o.Owner!.Name)} {e.ExportType} {string.Join(" ", e.Properties.Select(p => p.Name.Text + "=" + T(p.Tag?.GenericValue)))}".Length
                                    - 5)]);
                            if (!e.ExportType.StartsWith("Comp_FXC_PlayAnimation_")) continue;
                            foreach (var c in new[] { "1P_Animation", "1P_Cosmetic_Animation" })
                                if (Stats.Package(e.Properties.FirstOrDefault(p => p.Name.Text == c)?.Tag?.GenericValue) is {} mo
                                    && seen.Add(mo) && game.TryLoadPackage(mo, out var pm))
                                    foreach (var m in pm.GetExports().Where(x => x.ExportType == "AnimMontage")) {
                                        Console.WriteLine(
                                            $"    MONT {Brief(mo)} {m.Name} scale {m.GetOrDefault("RateScale", 1f)}");
                                        foreach (var t in m.GetOrDefault<FStructFallback[]>("SlotAnimTracks", []))
                                            foreach (var s in t.GetOrDefault<FStructFallback>(
                                                "AnimTrack")?.GetOrDefault<FStructFallback[]>("AnimSegments", []) ?? []) {
                                                var a = s.GetOrDefault<FPackageIndex>("AnimReference")?.Load<UAnimSequence>();
                                                Console.WriteLine(
                                                    $"      SEGMENT {t.GetOrDefault<FName>("SlotName")} {a?.Name} pos {s.GetOrDefault<float>("StartPos"):0.00} de {s.GetOrDefault<float>("AnimStartTime"):0.00} a {s.GetOrDefault<float>("AnimEndTime"):0.00} x{s.GetOrDefault("AnimPlayRate", 1f)} laps {s.GetOrDefault("LoopingCount", 1)} lasts {a?.SequenceLength:0.00} esc {a?.RateScale} {a?.CompressedDataStructure?.GetType().Name}");
                                            }
                                        foreach (var c2 in m.GetOrDefault<FStructFallback[]>("CompositeSections", []))
                                            Console.WriteLine(
                                                $"      PART {c2.GetOrDefault<FName>("SectionName")} -> {c2.GetOrDefault<FName>("NextSectionName")} em {c2.GetOrDefault<float>("LinkValue"):0.00}");
                                        foreach (var n in m.GetOrDefault<FStructFallback[]>("Notifies", []))
                                            Console.WriteLine(
                                                $"      NOTIFY {n.GetOrDefault<FName>("NotifyName")} em {n.GetOrDefault<float>("LinkValue"):0.00} lasts {n.GetOrDefault<float>("Duration"):0.00} {n.GetOrDefault<FPackageIndex>("Notify")?.ResolvedObject?.Class?.Name}{n.GetOrDefault<FPackageIndex>("NotifyStateClass")?.ResolvedObject?.Class?.Name}");
                                    }
                        }
                }
            } catch (Exception e) { Console.WriteLine($"FAILED {skin} {e.Message}"); }
    }

    public static void Pieces(DefaultFileProvider game) {
        foreach (var k in game.Files.Keys.Where(k => k.Contains("/Equippables/Guns/", StringComparison.OrdinalIgnoreCase)
            && k.EndsWith(".uasset") && !k.Contains("/VFX/") && !k.Contains("/Anims/")
            && (k.Contains("PrimaryAsset") || k.EndsWith("_Skin.uasset") || k.EndsWith("_Chroma.uasset"))).Order())
            try {
                foreach (var e in game.LoadPackage("/Game" + k["ShooterGame/Content".Length..^7]).GetExports())
                    foreach (var p in e.Properties)
                        if (p.Name.Text.Contains("ttach"))
                            Console.WriteLine(
                                $"{k["ShooterGame/Content/Equippables/Guns/".Length..^7]}\t{e.Name}\t{p.Name.Text}\t{T(p.Tag?.GenericValue)}");
            } catch (Exception e) { Console.WriteLine($"FAILED {k} {e.Message}"); }
    }

    // Each piece the skins replace: its own fields and the models its file mentions.
    public static void Swaps(DefaultFileProvider game) {
        var owners = new SortedSet<string>();
        foreach (var k in game.Files.Keys.Where(k => k.Contains("/Equippables/Guns/", StringComparison.OrdinalIgnoreCase)
            && k.EndsWith("_PrimaryAsset.uasset")))
            try {
                if (Stats.Value([Stats.Standard(game, "/Game" + k["ShooterGame/Content".Length..^7])],
                    "AttachmentOverrides") is UScriptMap m)
                    foreach (var (a, b) in m.Properties)
                        if (Stats.Package(b?.GenericValue) is {} y) owners.Add(y);
            } catch {}
        foreach (var d in owners)
            try {
                var o = Stats.Standard(game, d);
                var io = (CUE4Parse.UE4.Assets.IoPackage)o.Owner!;
                Console.WriteLine(
                    $"{Brief(d)}\tPAI {o.Template?.Name}\t{string.Join(" ", o.Properties.Select(p => p.Name.Text + "=" + T(p.Tag?.GenericValue)))}\tCITA {string.Join(" ", io.ImportedPackages.Value.Where(q => q != null && q.Name.Contains("Model")).Select(q => q!.Name))}\tPARTES {string.Join(" ", o.Owner!.GetExports().Where(e => e.ExportType.Contains("Mesh")).Select(e => e.ExportType + ":" + e.Name + T(new FStructFallbackV(e).V)))}");
            } catch (Exception e) { Console.WriteLine($"FAILED {d} {e.Message}"); }
    }

    readonly struct FStructFallbackV(CUE4Parse.UE4.Assets.Exports.UObject o) {
        public string V => "(" + string.Join(",", o.Properties.Select(p => p.Name.Text + "=" + T(p.Tag?.GenericValue))) + ")";
    }

    // A blueprint's logic as short text: one line per instruction, with its address.
    static string X(object? e, int f = 0) {
        if (e == null || f > 12) return "?";
        if (e is not CUE4Parse.UE4.Kismet.KismetExpression) return T(e);
        string A(IEnumerable<CUE4Parse.UE4.Kismet.KismetExpression> l) => string.Join(", ", l.Select(q => X(q, f + 1)));
        switch (e) {
            case CUE4Parse.UE4.Kismet.EX_VariableBase v:
                return v.Variable.New?.Path.LastOrDefault().Text ?? "?";
            case CUE4Parse.UE4.Kismet.EX_Context c:
                return X(c.ObjectExpression, f + 1) + "." + X(c.ContextExpression, f + 1);
            case CUE4Parse.UE4.Kismet.EX_FinalFunction q:
                return q.StackNode.Name + "(" + A(q.Parameters) + ")";
            case CUE4Parse.UE4.Kismet.EX_VirtualFunction q:
                return q.VirtualFunctionName.Text + "(" + A(q.Parameters) + ")";
            case CUE4Parse.UE4.Kismet.EX_Let q:
                return X(q.Variable, f + 1) + " = " + X(q.Assignment, f + 1);
            case CUE4Parse.UE4.Kismet.EX_LetBase q:
                return X(q.Variable, f + 1) + " = " + X(q.Assignment, f + 1);
            case CUE4Parse.UE4.Kismet.EX_SwitchValue q:
                return "Choice(" + X(q.IndexTerm, f + 1) + ": " + string.Join(", ",
                    q.Cases.Select(c => X(c.CaseIndexValueTerm, f + 1) + "=>" + X(c.CaseTerm, f + 1))) + ", senao "
                    + X(q.DefaultTerm, f + 1) + ")";
        }
        var r = new List<string>();
        foreach (var m in e.GetType().GetFields().Cast<System.Reflection.MemberInfo>().Concat(e.GetType().GetProperties())
            .DistinctBy(m => m.Name)) {
            if (m.Name is "Token" or "StatementIndex") continue;
            object? v = null;
            try {
                v = m is System.Reflection.FieldInfo a ? a.GetValue(e) : ((System.Reflection.PropertyInfo)m).GetValue(e);
            } catch { continue; }
            r.Add(v is CUE4Parse.UE4.Kismet.KismetExpression k ? X(k, f + 1)
                : v is IEnumerable<CUE4Parse.UE4.Kismet.KismetExpression> l ? "[" + A(l) + "]"
                : v is System.Collections.IEnumerable and not string ? "[..]" : T(v));
        }
        return e.GetType().Name[3..] + (r.Count > 0 ? "(" + string.Join(", ", r) + ")" : "");
    }

    public static void Logic(DefaultFileProvider game, string file) {
        game.ReadScriptData = true;
        Console.WriteLine("== " + file);
        foreach (var o in game.LoadPackage(file).GetExports()) {
            if (o is CUE4Parse.UE4.Objects.UObject.UStruct { ScriptBytecode.Length: > 0 } s) {
                Console.WriteLine($"FUNCTION {o.Name}");
                foreach (var e in s.ScriptBytecode)
                    if (e.GetType().Name is not ("EX_Nothing" or "EX_EndOfScript" or "EX_WireTracepoint" or "EX_Tracepoint"))
                        Console.WriteLine($"  {e.StatementIndex}: {X(e)}");
            } else if (o.Name.StartsWith("Default__"))
                Console.WriteLine(
                    $"DEFAULT {string.Join(" ", o.Properties.Select(p => p.Name.Text + "=" + T(p.Tag?.GenericValue)))}");
        }
        game.ReadScriptData = false;
    }

    public static void Panels(DefaultFileProvider game) {
        foreach (var k in game.Files.Keys.Where(k => k.Contains("/Attachments/") && !k.Contains("/Chromas/")
            && k.EndsWith("_VFX.uasset") && k.Contains("/FXC_") && !k.Contains("Idle")).OrderBy(k => k)) {
            CUE4Parse.UE4.Assets.IPackage pa;
            try { pa = game.LoadPackage(k); } catch { continue; }
            foreach (var e in pa.GetExports())
                foreach (var pr in e.Properties.Where(x => x.Name.Text == "Weapon Particle Info"))
                    if (pr.Tag?.GenericValue is UScriptArray ar)
                        foreach (var it in ar.Properties) {
                            if ((it.GenericValue as FScriptStruct)?.StructType is not FStructFallback f) continue;
                            object? C(string n) => f.Properties.FirstOrDefault(x => x.Name.Text.StartsWith(n))?.Tag?.GenericValue;
                            var bone = C("VFXAttachPoint")?.ToString();
                            if (bone != "Lens") continue;
                            var ps = Stats.Package(C("Particle_"));
                            if (ps == null || !game.TryLoadPackage(ps, out var pp)) continue;
                            var r = (C("ParticleSpawnRotationOffset") as FScriptStruct)?.StructType;
                            var lines = new HashSet<string>();
                            foreach (var t in pp.GetExports().Where(x => x.ExportType == "ParticleModuleTypeDataMesh")) {
                                var me = t.GetOrDefault<CUE4Parse.UE4.Assets.Exports.StaticMesh.UStaticMesh?>("Mesh");
                                var b = me?.RenderData?.Bounds?.BoxExtent;
                                var fx = t.GetOrDefault<FStructFallback?>(
                                    "RollPitchYawRange")?.GetOrDefault<CUE4Parse.UE4.Objects.Core.Math.FVector>("MinValueVec");
                                lines.Add(
                                    $"{me?.Name} half({b?.X:0.0} {b?.Y:0.0} {b?.Z:0.0}) spin({fx?.X:0} {fx?.Y:0} {fx?.Z:0}) enc={t.GetOrDefault("bCameraFacing", false)}");
                            }
                            Console.WriteLine(
                                $"{Path.GetFileNameWithoutExtension(k)[4..]} {ps.Split('/')[^1]} [{r}] {string.Join(" ; ", lines)}");
                        }
        }
    }
}
