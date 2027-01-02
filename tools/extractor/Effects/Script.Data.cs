using CUE4Parse.FileProvider;
using CUE4Parse.UE4.Assets.Exports;
using CUE4Parse.UE4.Assets.Objects;
using CUE4Parse.UE4.Kismet;
using CUE4Parse.UE4.Objects.Core.Math;
using CUE4Parse.UE4.Objects.UObject;

// Reading of the data the logic uses.
sealed partial class Script {
    // Bone each part of an actor is attached to by its logic: part -> bone.
    public static Dictionary<string, string> AttachedTo(DefaultFileProvider game, string package) {
        var r = new Dictionary<string, string>();
        var before = game.ReadScriptData;
        game.ReadScriptData = true;
        try {
            foreach (var f in game.LoadPackage(package).GetExports().OfType<UStruct>())
                foreach (var e in f.ScriptBytecode ?? [])
                    if ((e switch { EX_Let a => a.Assignment, EX_LetBase b => b.Assignment, _ => e }) is EX_Context {
                        ObjectExpression: EX_VariableBase part, ContextExpression: EX_FinalFunction call }
                        && call.StackNode?.Name == "K2_AttachToComponent"
                        && call.Parameters.OfType<EX_NameConst>().FirstOrDefault() is {} bone)
                        r[Field(part.Variable)] = bone.Value.Text;
        } finally { game.ReadScriptData = before; }
        return r;
    }

    // Numbers the logic of an animation program hands to its nodes: (field, node) -> value. Only simple math: constant, variable,
    // conversion and fixed choice.
    public static Dictionary<(string Field, string Owner), double> Delivered(DefaultFileProvider game, string package) {
        var r = new Dictionary<(string, string), double>();
        var before = game.ReadScriptData;
        game.ReadScriptData = true;
        try {
            var ex = game.LoadPackage(package).GetExports().ToArray();
            var standard = Stats.Inheritance(ex.First(e => e.Name.StartsWith("Default__")));
            double? Valid(KismetExpression? e) => e switch { EX_FloatConst c => c.Value, EX_DoubleConst c => c.Value,
                EX_IntConst c => c.Value, EX_True => 1, EX_False => 0, EX_Cast c => Valid(c.Target),
                EX_VariableBase v => r.TryGetValue(("", Field(v.Variable)), out var x) ? x
                : Stats.Value(standard, Field(v.Variable)) is float or double or int
                ? Convert.ToDouble(Stats.Value(standard, Field(v.Variable))) : null,
                EX_FinalFunction { Parameters.Length: 3 } f when f.StackNode?.Name == "SelectFloat" => Valid(f.Parameters[2]) == 1
                ? Valid(f.Parameters[0]) : Valid(f.Parameters[1]),
                // a switch nobody turned on is off
                EX_FinalFunction { Parameters.Length: 1 } f when f.StackNode?.Name == "Conv_BoolToDouble" => Valid(f.Parameters[0]) ?? 0,
                _ => null };
            void Per(KismetExpression? where, KismetExpression? v) {
                if (where is EX_VariableBase s) {
                    if (Valid(v) is {} x) r[("", Field(s.Variable))] = x;
                } else if (where is EX_StructMemberContext { StructExpression: EX_VariableBase d } m) {
                    var owner = Field(d.Variable);
                    if (Valid(v) is {} x) r[(Field(m.Property), owner)] = x;
                    else if (v is EX_VariableBase from)
                        foreach (var ((c, q), y) in r.ToArray())
                            if (q == Field(from.Variable) && c != "") r[(c, owner)] = y;
                }
            }
            foreach (var f in ex.OfType<UStruct>().Where(s => s.Name.StartsWith("ExecuteUbergraph")))
                foreach (var e in f.ScriptBytecode ?? [])
                    if (e is EX_Let a) Per(a.Variable, a.Assignment);
                    else if (e is EX_LetBase b)
                        Per(b.Variable, b.Assignment);
        } finally { game.ReadScriptData = before; }
        return r;
    }

    // Materials an attachment puts on itself when the weapon wears one of these skins: (slot, field or file). The Spectrum sight
    // is a fixed red until its logic sees level 3 and hands it the material that changes color.
    public static List<(int Slot, string Field, string File)> MaterialsForSkin(DefaultFileProvider game, string file,
        HashSet<string>? skins) {
        var r = new List<(int, string, string)>();
        var before = game.ReadScriptData;
        game.ReadScriptData = true;
        try {
            foreach (var s in game.LoadPackage(file).GetExports().OfType<UStruct>()) {
                var on = false;
                foreach (var e in s.ScriptBytecode ?? []) {
                    var v = e switch { EX_LetBool l => l.Assignment, EX_LetBase l => l.Assignment, EX_Let l => l.Assignment, _ => null };
                    if (v is EX_FinalFunction f && f.StackNode?.Name == "EqualEqual_ClassClass")
                        on = f.Parameters.OfType<EX_ObjectConst>().Any(c => skins == null || skins.Contains(c.Value?.ResolvedObject?.Package?.Name ?? ""));
                    if (!on || e is not EX_Context { ContextExpression: {} call }) continue;
                    var (name, ps) = call switch { EX_FinalFunction g => (g.StackNode?.Name, g.Parameters),
                        EX_VirtualFunction g => (g.VirtualFunctionName.Text, g.Parameters), _ => (null, null) };
                    if (name != "SetMaterial" || ps is not { Length: 2 } || ps[0] is not EX_IntConst slot) continue;
                    if (ps[1] is EX_VariableBase m) r.Add((slot.Value, Field(m.Variable), ""));
                    else if (ps[1] is EX_ObjectConst c) r.Add((slot.Value, "", c.Value?.ResolvedObject?.GetPathName() ?? ""));
                }
            }
        } finally { game.ReadScriptData = before; }
        return r;
    }

    // Files an attachment changes when it is on one of the skins it names: the Phaseguard Ghost and the Prelude to Chaos Phantom
    // already have the silencer in the weapon's own model, and hide this one with a transparent copy.
    public static Dictionary<string, string> ForSkin(DefaultFileProvider game, string file, HashSet<string> skins) {
        var r = new Dictionary<string, string>();
        var before = game.ReadScriptData;
        game.ReadScriptData = true;
        try {
            var all = game.LoadPackage(file).GetExports().OfType<UStruct>().SelectMany(s => s.ScriptBytecode ?? []).ToArray();
            bool Named(KismetExpression? e) => e switch {
                EX_Let a => Named(a.Assignment), EX_LetBase a => Named(a.Assignment), EX_Context c => Named(c.ContextExpression),
                EX_FinalFunction f => f.Parameters.Any(Named), EX_VirtualFunction f => f.Parameters.Any(Named),
                EX_SoftObjectConst s => Named(s.Value), EX_StringConst s => skins.Contains(s.Value.Split('.')[0]), _ => false };
            if (!all.Any(Named)) return r;
            foreach (var e in all) {
                var (where, v) = e switch { EX_Let a => (a.Variable, a.Assignment), EX_LetBase a => (a.Variable, a.Assignment),
                    _ => (null, null) };
                if (where is EX_VariableBase to && v is EX_ObjectConst { Value: { IsNull: false } o }
                    && o.ResolvedObject?.Package?.Name is {} which)
                    r[Field(to.Variable)] = which;
            }
        } finally { game.ReadScriptData = before; }
        return r;
    }

    static string Field(FKismetPropertyPointer? p) => p?.New?.Path.LastOrDefault().Text ?? "";

    // Value stored in a game file, in the format we use here.
    readonly Dictionary<string, Dictionary<string, double>?> lists = [];

    // A name from a game option list ("Ego2_State_Enum::NewEnumerator2") becomes the number the logic compares.
    object? OfList(string n) {
        var i = n.IndexOf("::");
        if (i <= 0) return n;
        var which = n[..i];
        if (which == "EAresParticleVariantColor")
            // the game's own list, without a file: the number is in the name (AresVariant1Color = 1). Without it the Phaseguard
            // camouflage is purple on every variant
            return n.EndsWith("Color") && char.IsDigit(n[^6]) ? (double)(n[^6] - '0') : 0.0;
        if (!lists.TryGetValue(which, out var l)) {
            l = null;
            if (AssetNames.Find(game, which) is {} f && game.TryLoadPackage(f[..^".uasset".Length], out var p)
                && p.GetExports().OfType<UEnum>().FirstOrDefault() is {} u) {
                l = [];
                foreach (var (a, b) in u.Names) l.TryAdd(a.Text, b);
            }
            lists[which] = l;
        }
        return l != null && l.TryGetValue(n, out var x) ? x : n;
    }

    object? OfFile(object? v) => v switch { null => null, bool b => b, float f => (double)f, double d => d,
        int or uint or byte or short or long => Convert.ToDouble(v), FName n => OfList(n.Text), string s => s,
        FStructFallback d => Data(d), FSoftObjectPath s => s.AssetPathName.Text is "" or "None" ? null
        : new Thing("File") { Name = s.AssetPathName.Text },
        FTransform t => new Thing("Data") { V = { ["Translation"] = OfFile(t.Translation), ["Rotation"] = OfFile(t.Rotation),
        ["Scale3D"] = OfFile(t.Scale3D) } }, FQuat k => new double[] { k.X, k.Y, k.Z, k.W },
        FRotator g => new double[] { g.Pitch, g.Yaw, g.Roll },
        UScriptArray a => a.Properties.Select(p => OfFile(p.GenericValue)).ToList(),
        UScriptMap m => new Thing("Map") { V = { ["pairs"] =
        m.Properties.Select(p => (K: OfFile(p.Key.GenericValue), V: OfFile(p.Value?.GenericValue))).ToList() } },
        FScriptStruct s => OfFile(s.StructType), FColor c => new Byte4(c.R, c.G, c.B, c.A),
        FLinearColor c => new double[] { c.R, c.G, c.B, c.A }, FVector c => new double[] { c.X, c.Y, c.Z },
        FPackageIndex p => p.IsNull ? null : new Thing("File") { Name = p.ResolvedObject?.GetPathName() ?? p.Name,
        Curve = p.Name.EndsWith("_Curve") ? p.Load() : null }, _ => Nd };

    Thing Data(FStructFallback d) {
        var r = new Thing("Data");
        foreach (var p in d.Properties) r.V[p.Name.Text] = OfFile(p.Tag?.GenericValue);
        return r;
    }

    static bool IsLeader(string n) => n is "Champion" or "AttackingChampion" or "DefendingChampion";

    object? Read(Thing c, string n) {
        if (n == "") return Nd;
        if (n == "MyKills" && c.C == null) return (double)deaths;
        if (c.C == null && IsLeader(n))
            return leader ? champion : null;  // whoever leads in kills (MVP): separate state, which the training menu turns on and off
        if (c.V.TryGetValue(n, out var v)) return v;
        if (c.C != null) {
            if (Timeline(c, n) is {} t) return c.V[n] = t;
            if (c.Type == "Eu" && n.StartsWith("Comp_FXC_MaterialSwitcher_") && Piece1(c, n) is {} co)
                return c.V[n] = co;
            foreach (var o in c.C.Defaults)
                if (o.Properties.FirstOrDefault(p => p.Name.Text.Equals(n, StringComparison.OrdinalIgnoreCase)) is {} p)
                    return c.V[n] = OfFile(p.Tag?.GenericValue);
        }
        if (c.Type == "Eu" && n == "bCurrentPerspectiveIsFirstPerson") return true;
        if (c.Type == "Eu" && n.StartsWith("Comp_FXC_AudioSpectralVisualizer")) {
            var fx = c.C?.Levels.SelectMany(x => x.Ex).Where(e => e.Name == n + "_GEN_VARIABLE")
                .Select(e => (Stats.Value([e], "RTPCValues") as UScriptArray)?.Properties.Select(p =>
                Stats.Package(p.GenericValue)?.Split('/')[^1].Split('.')[0]).ToArray()).FirstOrDefault(x => x != null)
                ?? ["SpectrumBand_20_50", "SpectrumBand_156_228", "SpectrumBand_626_1066", "SpectrumBand_3388_4978"];
            return c.V[n] = new Thing("Meter") { V = { ["DesireUpdateInterval"] = 1.0 / 60, ["spans"] = fx } };
        }
        if (n == "RTPCOutput" && c.Type == "Meter" && Meter != null && c.V["spans"] is string?[] fs1)
            return fs1.Select(f => Meter(f ?? "", clock) is {} mv ? (object?)(double)mv : Nd).ToList();
        if (n == "RTPCOutput")
            return new List<object?> { Nd, Nd, Nd, Nd };  // meter of the playing audio: only exists with the game open
        if (c.Type == "Eu" && c.C != null && c.C.Levels.SelectMany(x => x.Ex)
            .Where(e => e.Name.Equals(n + "_GEN_VARIABLE", StringComparison.OrdinalIgnoreCase))
            .Select(e => Stats.Package(Stats.Value([e], "AkAudioEvent"))).FirstOrDefault(x => x != null) is {} ak)
            return c.V[n] = new Thing("Sound") { Name = ak };
        if (c.Type == "Eu" && n == "Comp_FXC_Equippable_Particle")
            return c.V[n] = new Thing("Spawns") { V = { ["SpawnedParticlesMap"] =
                new Thing("Map") { V = { ["pairs"] = (c.C?.Levels.SelectMany(x => x.Ex).Where(e => e.Name == n + "_GEN_VARIABLE")
                .Select(e => OfFile(e.Properties.FirstOrDefault(p => p.Name.Text
                == "ParticleInfo")?.Tag?.GenericValue) as List<object?>).FirstOrDefault(l => l != null) ?? [])
                .Select((x, i) => (K: (object?)(double)i, V: (object?)(x is Thing d
                && Member(d, "Particle") is Thing { Name: {} a } ? Psc(a.Split('.')[0]) : null))).ToList() } } } };
        Thing Mesh(int q) => (Thing)(c.V[n] = new Thing("Mesh") { Who = q, Name = n });
        if (c.Type == "Skin" && n == "VFX Spawned Meshes") return Meshes();
        if (c.Type == "Weapon") {
            if (n.Contains("Magazine", StringComparison.OrdinalIgnoreCase))
                return n.Contains("3P", StringComparison.OrdinalIgnoreCase) ? Nd : Mesh(2);
            if (n.Contains("Mesh", StringComparison.OrdinalIgnoreCase)) return n.Contains("3P") ? Nd : Mesh(1);
        }
        if (c.Type == "Piece" && n == "VFX Spawned Meshes")
            return AttachedOnes.Where(x => x.Piece == c.Who).Select(x => (object?)new Thing("Mesh") { Who = x.Who }).ToList();
        if (c.Type == "Piece" && n.Contains("Mesh", StringComparison.OrdinalIgnoreCase))
            // the piece others see does not touch the one in hand: it locked the Dolmir sight color
            return n.Contains("3P", StringComparison.OrdinalIgnoreCase) ? Nd : Mesh(c.Who);
        if (c.Type is "Eu" or "Comp") {
            if (n.StartsWith("Comp_FXC_Game_Events")) return c.V[n] = new Thing("Other") { Name = n };
            if (Variable(c, n) is {} type)
                return type is "BoolProperty" ? false : type.Contains("Object") || type.Contains("Interface") ? WeaponName(n)
                    ? weapon : n.Contains("Owning") || n.Contains("Character") ? c.V[n] = person : null : type is "ArrayProperty"
                    ? c.V[n] = new List<object?>() : type is "StructProperty" ? null : 0.0;
            return WeaponName(n) ? weapon : null;
        }
        if (c.C != null && Variable(c, n) is {} tv) {
            // no value in the file, zero applies
            if (tv == "BoolProperty") return false;
            if (tv is "IntProperty" or "FloatProperty" or "DoubleProperty" or "ByteProperty" or "Int64Property")
                return 0.0;
            if (tv == "ArrayProperty") return c.V[n] = new List<object?>();
            // An effect the skin keeps in a variable, with none in it yet: the logic asks before spawning it (the symbol inside
            // the Champions 2023 Vandal). The ones that come with the class have a template and are not empty.
            if (KeepsParticles(c, n)) return null;
        }
        if (c.Type == "Bullets" && n.EndsWith("Array"))
            return c.V[n] = new List<object?> { new Thing("Mesh") { Who = 5, Name = n } };
        if (c.Type is "Other" or "Context" or "Person" && WeaponName(n)) return weapon;
        return c.V[n] = new Thing("Other") { Name = n };
    }

    // Component of an effect: its class, with the values the effect (and those it inherits from) puts on top.
    Thing? Piece1(Thing owner, string n) {
        var ms = owner.C!.Levels.Select(x => x.Ex.FirstOrDefault(e => e.Name.Equals(n + "_GEN_VARIABLE",
            StringComparison.OrdinalIgnoreCase))).OfType<UObject>().ToArray();
        if (ms.Length == 0 || Stats.Inheritance(ms[^1]) is not { Count: > 0 } h || ms[^1].Class?.Package?.Name is not {} pk)
            return null;
        var c = Open(pk);
        var r = new Thing("Comp") { Name = n, C = new Category {
            Levels = c.Levels, F = c.F, ByName = c.ByName, Names = c.Names, Defaults = [.. ms, .. h, .. c.Defaults] } };
        r.V["owner"] = owner;
        return r;
    }

    static bool WeaponName(string n) => n.Contains("Equippable", StringComparison.OrdinalIgnoreCase)
        || n.EndsWith("Gun", StringComparison.OrdinalIgnoreCase);

    static bool KeepsParticles(Thing c, string n) => c.C!.Levels.SelectMany(x => x.Ex)
        .OfType<CUE4Parse.UE4.Objects.Engine.UBlueprintGeneratedClass>()
        .SelectMany(s => s.ChildProperties ?? []).OfType<FObjectProperty>()
        .Any(p => p.Name.Text.Equals(n, StringComparison.OrdinalIgnoreCase)
            && p.PropertyClass.Name.EndsWith("ParticleSystemComponent"))
        && !c.C.Levels.SelectMany(x => x.Ex).Any(e => e.Name.Equals(n + "_GEN_VARIABLE", StringComparison.OrdinalIgnoreCase));

    static string? Variable(Thing c, string n) {
        foreach (var (_, ex) in c.C!.Levels)
            foreach (var s in ex.OfType<UStruct>())
                if (s is CUE4Parse.UE4.Objects.Engine.UBlueprintGeneratedClass
                    && s.ChildProperties?.FirstOrDefault(p => p.Name.Text.Equals(n, StringComparison.OrdinalIgnoreCase)) is {} f)
                    return f.GetType().Name.TrimStart('F');
        return null;
    }
}
