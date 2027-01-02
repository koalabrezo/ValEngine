using CUE4Parse.FileProvider;
using CUE4Parse.UE4.Assets.Exports;
using CUE4Parse.UE4.Assets.Objects;
using CUE4Parse.UE4.Kismet;
using CUE4Parse.UE4.Objects.Core.Math;
using CUE4Parse.UE4.Objects.UObject;

// Engine functions the logic calls.
sealed partial class Script {
    static readonly HashSet<string> Ready = ["GetFirstPersonMaterial", "GetFirstPersonMagazineMaterial",
        "GetFirstPersonMaterials", "GetMagazine", "GetVFXMeshes", "Add VFX Meshes", "PlayClientSimulatedEffect"];

    Thing Mat(int who, int place) {
        var k = $"mat{who}:{place}";
        if (weapon.V.TryGetValue(k, out var m)) return (Thing)m!;
        var r = new Thing("Mat") { Who = who, Place = place };
        weapon.V[k] = r;
        return r;
    }

    // Piece the skin attaches to the weapon at birth (Phaseguard grip).
    public int HandPiece {
        set { if (value >= 0) skin.V["Spawned Bottom Attachment"] = ofHand = new Thing("Mesh") { Who = 10 + value }; }
    }

    Thing? ofHand;
    List<object?> Meshes() => [.. Enumerable.Range(0, extras).Select(i => (object?)new Thing("Mesh") { Who = 10 + i })];
    List<object?> Mats(int who) => [.. Enumerable.Range(0, 16).Select(i => (object?)Mat(who, i))];

    static double Linear(byte b) {
        var x = b / 255.0;
        return x <= .04045 ? x / 12.92 : Math.Pow((x + .055) / 1.055, 2.4);
    }

    static readonly bool traceCalls = Environment.GetEnvironmentVariable("EXTRACTOR_LOGIC") == "4";
    // Function metadata is constant for an instruction. Arguments and the
    // receiving object are still evaluated on every tick.
    readonly Dictionary<EX_FinalFunction, (string Name, string? Package)> calls = new(ReferenceEqualityComparer.Instance);

    (string, KismetExpression[], string?) Target(EX_FinalFunction f, Function caller) {
        if (!calls.TryGetValue(f, out var target)) {
            target = (f.StackNode.Name, f.StackNode.ResolvedObject?.Package?.Name);
            calls.Add(f, target);
        }
        // For a built-in import the parser can report the caller's own package.
        var package = f.StackNode.IsImport && target.Package == caller.Package ? "/Script" : target.Package;
        return (target.Name, f.Parameters, package);
    }

    object? Functions(KismetExpression e, object? from, Frame q) {
        if (e is EX_Context cx) return V(cx, q);
        var (name, ps, package) = e switch { EX_FinalFunction f => Target(f, q.F),
            EX_VirtualFunction f => (f.VirtualFunctionName.Text, f.Parameters,
            null), _ => ("", Array.Empty<KismetExpression>(), null) };
        if (name == "") return Nd;
        object? P(int i) => i < ps.Length ? V(ps[i], q) : null;
        double? D(int i) => N(P(i));
        void Exits(int i, object? v) { if (i < ps.Length) Per(ps[i], v, q); }
        var owner = from as Thing;
        if (traceCalls)
            // study
            Console.WriteLine(
                $"   calls {q.F.S.Name}: {from}.{name}[{e.GetType().Name[3..]} {package}]({string.Join("; ", ps.Take(3).Select(x => V(x, q) is { } z ? z is double[] zs ? string.Join(",", zs) : z.ToString() : "null"))})");
        // Function written in the blueprint itself (the effect's or the skin's): really runs.
        if (e is EX_FinalFunction && (package == null || package.StartsWith("/Script")) && ReferenceEquals(owner, q.Eu)
            && owner?.C != null && Find(owner.C, name) != null)
            return Nd;  // called the game's own version of the same function, and not this one again
        if (owner?.C != null && !Ready.Contains(name)) {
            var comes = package != null && package.StartsWith("/Game") ? package : null;
            if (Find(owner.C, name, comes) is {} fu && !(name is "ReceiveTick"))
                return Call(owner, name, [.. ps.Select(x => V(x, q))], fu.Package, Exits);
        }
        // Blueprint function library (Anomaly_Weapon_Functions: it plays the Divergence timeline). Those that only spawn
        // particles stay out: they are read through the lists.
        if (owner is { Type: "File", C: null } && owner.Name.Contains("/TechArt/") && owner.Name.Contains(".Default__")
            && !name.Contains("Spawn")) {
            var bi = owner.Name.Split('.')[0];
            if (Find(Open(bi), name) != null)
                return Call(new Thing("Library") { C = Open(bi) }, name, [.. ps.Select(x => V(x, q))], null, Exits);
        }
        if (owner?.Type == "Weapon" && !Ready.Contains(name) && skin.C != null && Find(skin.C, name) != null)
            return Call(skin, name, [.. ps.Select(x => V(x, q))], null, Exits);
        if (owner?.Type == "Psc" && name is ("SetVisibility" or "SetHiddenInGame")) {
            if (Yes(P(0)) == (name == "SetVisibility")) hidden.Remove(owner.Name!);
            else hidden.Add(owner.Name!);
            return null;
        }
        if (owner?.Type == "Psc" && name == "SetFloatParameter") {
            if (P(0) is string number && D(1) is {} much) numbers[(owner.Name!, number)] = (float)much;
            return null;
        }
        if (owner?.Type == "Psc" && name is ("GetMaterial" or "CreateDynamicMaterialInstance"))
            return D(0) is {} im2 ? Mat(owner.Who, (int)im2) : null;
        // the same, by the name the effect gives the material: every emitter that uses the name follows the first
        if (owner?.Type == "Psc" && name == "CreateNamedDynamicMaterialInstance") {
            if (P(0) is not string slot || Slot(owner.Name!, slot) is not { Length: > 0 } es) return null;
            var m1 = Mat(owner.Who, es[0]);
            if (es.Length > 1) siblings[(owner.Who, es[0])] = [.. es.Skip(1).Select(k => (owner.Who, k))];
            return m1;
        }
        if (owner?.T is {} t)
            switch (name) {
                case "PlayFromStart" or "Play" or "Reverse" or "ReverseFromEnd":
                    if (name == "PlayFromStart") t.Pos = 0;
                    if (name == "ReverseFromEnd") t.Pos = t.Dur;
                    t.Recovery = name.StartsWith("Rev");
                    t.Walks = t.First = true;
                    if (!durations.Contains(owner)) durations.Add(owner);
                    return null;
                case "Stop":
                    t.Walks = false;
                    return null;
                case "SetPlayRate":
                    t.Pace = (float)(D(0) ?? 1);
                    return null;
                case "SetLooping":
                    t.Loop = Yes(P(0));
                    return null;
                case "SetNewTime" or "SetPlaybackPosition":
                    t.Pos = Math.Clamp((float)(D(0) ?? 0), 0, t.Dur);
                    foreach (var (v, f) in t.Spans) {
                        var x = f.F(t.Pos);
                        ((Thing)owner.V["owner"]!).V[v] = x.Length == 1 ? (double)x[0] : x.Select(z => (double)z).ToArray();
                    }
                    return null;
                case "IsPlaying":
                    return t.Walks;
                case "IsReversing":
                    return t.Recovery;
                case "GetPlaybackPosition":
                    return (double)t.Pos;
                case "GetTimelineLength":
                    return (double)t.Dur;
                case "SetTimelineLength":
                    t.Dur = (float)(D(0) ?? t.Dur);
                    return null;
                case "SetFloatCurve":
                    {
                        if (P(1) is string fx && t.Names.TryGetValue(fx, out var nf)) {
                            var k = Keys(P(0));
                            t.Spans.RemoveAll(f => f.Var == nf.Var);
                            t.Spans.Add((nf.Var, new() { N = 1, F = x => [Lines.Curve(k, x)] }));
                            t.Names[fx] = (nf.Var, k.Length > 0 ? k[^1].Time : 0);
                            if (t.LastKey) t.Dur = t.Names.Values.Max(x => x.End);
                        }
                        return null;
                    }
                default:
                    return Nd;
            }
        // Current value of a material number or a global value: what the logic already changed or what comes from factory.
        if (
            name is "K2_GetScalarParameterValue" or "K2_GetVectorParameterValue" or "GetScalarParameterValue" or "GetVectorParameterValue") {
            var g = ps.Length >= 3;
            if ((g ? P(2) : P(0)) is not string pair) return Nd;
            var (qm, lg) = g ? (-1, Global(P(1))) : owner?.Type == "Mat" ? (owner.Who, owner.Place)
                : owner is { Type: "Loose", Where.Count: > 0 } ? owner.Where[0] : (-9, 0);
            if (qm == -9 || lg < 0) return Nd;
            if (inAction) Loaded.Add(pair);
            var es = now.GetValueOrDefault((qm, lg));
            if (name.Contains("Scalar"))
                return es != null && es.E.TryGetValue(pair, out var f) ? (double)f : Number?.Invoke(qm, lg, pair) is {} f2
                    ? (double)f2 : WasMissing(qm, lg, pair);
            return (es != null && es.C.TryGetValue(pair, out var c) ? c : Color?.Invoke(qm, lg, pair)) is {} c2
                ? new[] { (double)c2.R, c2.G, c2.B, c2.A } : Nd;
        }
        var general = name is "SetScalarParameterValue" or "SetVectorParameterValue" && ps.Length == 4;
        if (name is "SetScalarParameterValue" or "SetVectorParameterValue" && (ps.Length == 2 || general)) {
            if (general) {
                var lg = Global(P(1));
                if (lg < 0) {
                    Leave("global value of an unknown collection");
                    return null;
                }
                owner = new Thing("Mat") { Who = -1, Place = lg };
            }
            if (owner is { Type: "Loose" } only) {
                var ns = P(0) as string;
                var vs = P(1);
                if (ns == null) return null;
                if (only.Where.Count == 0) only.Pend.Add((name, ns, vs));
                else foreach (var (oq, ol) in only.Where) Number1(oq, ol, name, ns, vs, false);
                return null;
            }
            if (owner?.Type != "Mat") {
                if (owner != null)
                    Leave($"material number of unknown owner: {P(0)} em {q.Eu.C?.Names.FirstOrDefault()} ({owner})");
                return null;
            }
            if (P(general ? 2 : 0) is not string pair) return null;
            Number1(owner.Who, owner.Place, name, pair, P(general ? 3 : 1), general);
            if (!general)
                foreach (var (iq, il) in siblings.GetValueOrDefault((owner.Who, owner.Place)) ?? [])
                    Number1(iq, il, name, pair, P(1), false);
            return null;
        }
        switch (name) {
            case "IsServer" or "HasAuthority" or "IsDedicatedServer":
                return false;
            case "GetPawnOwner" or "GetPawnOwnerFromEquippable":
                return person;
            case "IsStandalone" or "IsLocallyControlledOrSpectated" or "IsFirstPerson" or "IsLocallyControlled" or "IsLocallyViewed" or "IsLocalPlayerFirstPerson":
                return true;
            case "IsValid" or "IsValidClass":
                return P(0) is Thing || ps.Length == 0;
            case "Delay" or "RetriggerableDelay" or "AttributeDrivenDelay" when ps.Length > 2:
                {
                    if (V(ps[2], q) is object?[] li && li.Length > 2 && D(1) is {} s) {
                        var player = q.Eu;
                        var target = N(li[0]) ?? -1;
                        var fn = li[2] as string ?? li[1] as string ?? "";
                        if (waits.Count == 0) run.Clear();
                        var ch = (player, fn, target);
                        if (name == "RetriggerableDelay" || run.Add(ch))
                            /* while a wait is running, the game ignores its repeated request */
                            waits.Add((clock + (float)Math.Max(s, 1e-3), () => {
                                run.Remove(ch);
                                if (target >= 0) Call(player, fn, [target]);
                            }));
                    }
                    return null;
                }
            case "K2_SetTimerDelegate" or "K2_SetTimer" or "K2_AttributeDrivenSetTimerDelegate":
                {
                    if (P(0) is not Thing { Type: "Notice" } a || a.V["owner"] is not Thing d || D(1) is not {} s)
                        return Nd;
                    moments.RemoveAll(h => ReferenceEquals(h.Owner, d) && h.F == a.Name);
                    if (s <= 0) return null;
                    var no = new Moment { Owner = d, F = a.Name, Dur = (float)s, Loop = Yes(P(2)) };
                    moments.Add(no);
                    return new Thing("Moment") { V = { ["moment"] = no } };
                }
            case "K2_ClearAndInvalidateTimerHandle" or "K2_ClearTimerHandle":
                if (OfMoment(P(1)) is {} hc) moments.Remove(hc);
                if (name.Contains("Invalidate")) Exits(1, null);
                return null;
            case "K2_PauseTimerHandle":
                if (OfMoment(P(1)) is {} hp) hp.Stopped = true;
                return null;
            case "K2_UnPauseTimerHandle":
                if (OfMoment(P(1)) is {} hu) hu.Stopped = false;
                return null;
            case "K2_IsTimerActiveHandle":
                return OfMoment(P(1)) is {} found && moments.Contains(found) && !found.Stopped;
            case "K2_IsTimerPausedHandle":
                return OfMoment(P(1)) is {} hq && moments.Contains(hq) && hq.Stopped;
            case "K2_TimerExistsHandle":
                return OfMoment(P(1)) is {} hx && moments.Contains(hx);
            case "K2_IsValidTimerHandle":
                return OfMoment(P(0)) != null;
            case "K2_GetTimerElapsedTimeHandle":
                return OfMoment(P(1)) is {} he && moments.Contains(he) ? (double)he.Went : -1.0;
            case "K2_GetTimerRemainingTimeHandle":
                return OfMoment(P(1)) is {} hr && moments.Contains(hr) ? (double)(hr.Dur - hr.Went) : -1.0;
            case "GetFirstPersonMaterial" or "GetFirstPersonMagazineMaterial":
                if (D(0) is {} lu)
                    for (var i = 1; i < ps.Length; i++) Exits(i, Mat(name.Contains("Magazine") ? 2 : 1, (int)lu));
                return null;
            case "GetFirstPersonCosmeticMesh" or "GetFirstPersonMesh" or "GetFirstPersonWeaponMesh" when ps.Length > 0:
                Exits(0, new Thing("Mesh") { Who = 1 });
                return null;
            case "GetFirstPersonMaterials":
                for (var i = 0; i < ps.Length; i++) Exits(i, Mats(1));
                return null;
            case "GetMagazine":
                Exits(0, new Thing("Mesh") { Who = 2 });
                Exits(1, Mats(2));
                return null;
            case "Add VFX Meshes":
                // the extra pieces already exist (Meshes); running again filled the list with empties and the effect wrote to the
                // last
                return null;
            case "AddMeshToMesh" when ofHand != null:
                return ofHand;
            case "GetVFXMeshes":
                Exits(0, Meshes());
                Exits(1, Enumerable.Range(0, extras).SelectMany(i => Mats(10 + i).Take(1)).ToList());
                return null;
            case "ReplaceMaterialWithDynamicMaterial":
                {
                    var m = P(0) is Thing { Type: "Mesh" or "Psc" } ma && D(1) is {} i ? Mat(ma.Who, (int)i) : null;
                    for (var k = 2; k < ps.Length; k++)
                        if (ps[k] is EX_VariableBase) Exits(k, m);
                    return m;
                }
            case "GetMaterials" when owner?.Type == "Mesh":
                return Enumerable.Range(0, 16).TakeWhile(i => Places == null ? i < 8
                    : Enumerable.Range(i, 16 - i).Any(k => Places(owner.Who, k))).Select(i => (object?)Placed(owner.Who, i))
                    .ToList();
            case "GetActorAndChildren":
                Exits(1, inScene.Select(x => (object?)x).ToList());
                return null;
            case "GetOwner" when owner?.Type == "CharacterMesh":
                return person;
            case "GetMaterialSlotNames" when slotNames != null:
                return slotNames;
            case "GetNumMaterials":
                return 16.0;
            case "GetMaterial" when owner?.Type == "Mesh" && D(0) is {} i:
                return Placed(owner.Who, (int)i);
            case "CreateDynamicMaterialInstance" when owner?.Type == "Mesh" && D(0) is {} i:
                {
                    if (P(1) is Thing { Type: "File" } f) return Swap(owner.Who, (int)i, f.Name);
                    return Placed(owner.Who, (int)i);
                }
            case "CreateDynamicMaterialInstance":
                return P(1) is Thing { Type: "File" } isNew ? new Thing("Loose") { Name = isNew.Name } : D(0) != null ? Nd : P(1);
            case "ResolveAresSoftReference" or "LoadAsset_Blocking" or "Conv_SoftObjectReferenceToObject":
                return ps.Length > 1 ? P(1) : P(0);
            case "GetOrCreateDynamicMaterial":
                Exits(3, P(0) is Thing { Type: "Mesh" } mg && D(1) is {} ig ? Placed(mg.Who, (int)ig) : null);
                return null;
            case "GetBulletComponent":
                Exits(0, new Thing("Mesh") { Who = 5 });
                return null;
            case "UpdateBulletMaterials" when owner?.Type == "Mesh":
                {
                    var mb = P(0);
                    for (var i = 0; i < 4; i++) Dress(owner.Who, i, mb);
                    return null;
                }
            case "IsChildOfClass":
                return P(0) is Thing { C: {} cc } && P(1) is string cn && cc.Names.Contains(cn[(cn.LastIndexOf('.') + 1)..]);
            case "GetTimeRange":
                {
                    var k = Keys(owner);
                    Exits(0, k.Length > 0 ? (double)k[0].Time : 0.0);
                    Exits(1, k.Length > 0 ? (double)k[^1].Time : 0.0);
                    return null;
                }
            case "GetShooterGameState" or "GetGameState" when asksMatch:
                return Match;
            case "GetSpawnedCharacter" when owner == null || owner is { Type: "Other", Name: "Target" }:
                return null;
            case "GetPlayerKillNumberThisRound":
                return (double)State;
            case "Get Num Enemies Alive":
                Exits(ps.Length - 1, latest ? 0.0 : 3.0);
                return latest ? 0.0 : 3.0;
            case "Get Num Allies Alive":
                Exits(ps.Length - 1, 3.0);
                return 3.0;
            case "CreateAndSetMaterialInstanceDynamic" when owner?.Type == "Mesh" && D(0) is {} i:
                return Mat(owner.Who, (int)i);
            case "SetMaterial" when owner?.Type == "Mesh" && D(0) is {} i:
                Dress(owner.Who, (int)i, P(1));
                return null;
            case "GetComponentByClass":
                {
                    var c = (P(0) as Thing)?.Name ?? "";
                    if (c.Contains("Weapon_Skin", StringComparison.OrdinalIgnoreCase) || c.Contains("_Skin_C")
                        || c.Contains("_Skin_Base") || c.Contains("Melee_Skin_") || c.StartsWith("/")
                        && skin.C?.Levels.Any(x => x.Package.Split('.')[0].Equals(c.Split('.')[0],
                        StringComparison.OrdinalIgnoreCase)) == true)
                        return skin;
                    if (c.Contains("Reflex") || c.Contains("RedDot") || c.Contains("Scope") || c.Contains("Acog"))
                        return Piece(3);
                    if (c.Contains("Muzzle") || c.Contains("Silencer") || c.Contains("Barrel")) return Piece(4);
                    if (c.Contains("BulletComponent")) return bullets;
                    if (c.Contains("Melee_Chroma")) return null;
                    if (c.Contains("Weapon_Chroma_Base"))
                        return new Thing("Other") { Name = c, V = { ["Variant Color"] = Variant + 1.0 } };
                    if (c.Contains("State_Info", StringComparison.OrdinalIgnoreCase)) {
                        if (!onPlayer.TryGetValue(c, out var ji)) {
                            PlayerColor = c.Split('/')[^1].Split('.')[0];
                            onPlayer[c] = ji = new Thing("Other") { Name = c, V = { ["ColorIndex"] = -1.0 } };
                        }
                        return ji;
                    }
                    return new Thing("Other") { Name = c };
                }
            case "GetCurrentEquippable" or "GetEquippedItem" or "GetCurrentGun" or "GetOwningEquippable":
                return weapon;
            // How open the cone is at the instant of the shot: only the engine knows, so the number waits for it.
            case "GetTotalErrorPercent":
                return new Thing("ShotError");
            case "GetOwner" when owner?.Type is "Skin" or "Piece":
                return weapon;
            case "GetOwner" when owner?.Type == "Weapon":
                return person;
            case "GetWeaponSkinComponent" or "GetSkinComponent":
                return skin;
            case "PlayClientSimulatedEffect" or "PlayContinuousEffect":
                foreach (var x in ps.Select(x => x is EX_ObjectConst ? V(x, q) as Thing : null))
                    if (x is { Name: {} n } && n.Contains("FXC_")) {
                        var pk = n.Split('.')[0];
                        if (!On.Contains(pk)) On.Add(pk);
                        if (ps.Length > 3 && ReferenceEquals(P(3), person)) ofPerson.Add(pk);
                    }
                return Nd;
            case "Get RTPCOut Values":
                Exits(0, Read(owner!, "RTPCOutput"));
                return null;
            case "SetActorTickEnabled" when owner != null:
                owner.V["ticks"] = Yes(P(0));
                return null;
            // Ayakashi inspection music. The game calls back on each marker recorded in the audio
            case "PostAssociatedAkEvent" or "PostAkEvent" when owner is { Type: "Sound", Name: {} sm }:
                if (owner.V.TryGetValue("played", out var tq) && tq is float tq0 && tq0 == clock) return 1.0;
                owner.V["played"] = clock;
                if (P(1) is Thing { Type: "Notice" } vm && vm.V["owner"] is Thing dm)
                    foreach (var x in Marks?.Invoke(sm) ?? []) waits.Add((clock + x, () => Call(dm, vm.Name!, [])));
                return 1.0;
            case "BreakTransform":
                {
                    var tf = P(0) as Thing;
                    Exits(1, tf?.V.GetValueOrDefault("Translation") ?? new double[] { 0, 0, 0 });
                    Exits(2, tf?.V.GetValueOrDefault("Rotation") ?? new double[] { 0, 0, 0 });
                    Exits(3, tf?.V.GetValueOrDefault("Scale3D") ?? new double[] { 1, 1, 1 });
                    return null;
                }
            case "GetAttachComponent" when owner?.Type == "Spawns":
                Exits(ps.Length - 1, new Thing("Mesh") { Who = Yes(P(0)) ? 900 : 1 });
                return null;
            case "SpawnEmitterAttached":
                {
                    if (P(0) is not Thing { Type: "File", Name: {} file }) return null;
                    file = file.Split('.')[0];
                    // on the character's own mesh: the arms (the ORA reload swirl follows the view, not the weapon)
                    var nx = new Spawned(spawnTurn, clock, file, P(1) is Thing { Who: 900 } or Thing { Type: "Other", Name: "Mesh1P" },
                        P(2) as string ?? "",
                        P(3) as double[] ?? [0, 0, 0], P(4) as double[] ?? [0, 0, 0], P(5) as double[] ?? [1, 1, 1]);
                    // spawned asleep (bAutoActivate off): only shows once the logic turns it on
                    if (P(9) is not false) Spawns(nx);
                    var px = Psc(file);
                    px.V["spawned"] = nx;
                    return px;
                }
            // Effect that was already attached to the weapon, off, and that the logic lights on the spot (the kill ones of
            // Champions 2023 and Midas).
            case "SetActive" or "Activate" or "ActivateSystem" when owner is { Type: "Psc" }
                && owner.V.GetValueOrDefault("spawned") is Spawned already:
                if (name != "SetActive" || Yes(P(0))) off.Remove(already.FilePath);
                else off.Add(already.FilePath);
                if (name == "SetActive" && !Yes(P(0)))
                    /* spawned and turned off at the same instant */
                    spawned.RemoveAll(x => x.Turn == spawnTurn && x.T == clock && x.FilePath == already.FilePath
                        && x.Point == already.Point);
                if ((name != "SetActive" || Yes(P(0))) && (NoEnd?.Invoke(already.FilePath) != true
                    || permanent?.Any(x => x.FilePath == already.FilePath && x.Point == already.Point) != true))
                    Spawns(already with { Turn = spawnTurn, T = clock });
                return null;
            case "Array_Get":
                Exits(2, P(0) is List<object?> l1 && D(1) is {} g && g >= 0 && g < l1.Count ? l1[(int)g] : null);
                return null;
            // Only for what spawns: the materials of the next variant come from its own copy.
            case "Array_Find" when spawning || slotNames != null:
                return P(0) is List<object?> l0 ? (double)l0.FindIndex(x => AreEqual(x, P(1))) : -1.0;
            case "Array_Length":
                return P(0) is List<object?> l2 ? (double)l2.Count : 0.0;
            case "Array_LastIndex":
                return P(0) is List<object?> l3 ? l3.Count - 1.0 : -1.0;
            case "Array_IsValidIndex":
                return P(0) is List<object?> l4 && D(1) is {} h && h >= 0 && h < l4.Count;
            case "Array_Clear":
                Exits(0, new List<object?>());
                return null;
            case "Array_Add" or "Array_AddUnique":
                {
                    var l = P(0) as List<object?> ?? [];
                    if (name == "Array_AddUnique" && l.Any(x => AreEqual(x, P(1)))) return (double)l.Count;
                    l = [.. l, P(1)];
                    Exits(0, l);
                    return l.Count - 1.0;
                }
            case "RandomInteger":
                return D(0) is {} n1 && n1 >= 1 ? (double)Pick((int)n1) : 0.0;
            case "RandomIntegerInRange":
                return D(0) + Pick(Math.Max(1, (int)((D(1) ?? 0) - (D(0) ?? 0)) + 1));
            case "RandomIntegerInRangeFromStream":
                {
                    var ini = ps.Length > 2 && ps[0] is not (EX_IntConst or EX_IntZero or EX_IntOne) ? 1 : 0;
                    return (D(ini) ?? 0) + Pick(Math.Max(1, (int)((D(ini + 1) ?? 0) - (D(ini) ?? 0)) + 1));
                }
            case "GetKills" or "GetPlayerKillNumberInRound":
                if (inAction) ByKills.Add(playing);
                return (double)deaths;
            case "IsAlly" or "IsAllied" or "AreAllies":
                return false;
            case "IsZoomed" or "IsInZoom" or "IsAltModeActive":
                asksSight = true;
                return whileAiming;
            case "RandomFloat" or "RandomFloatFromStream":
                return chance?.Invoke() ?? .5;
            case "RandomFloatInRange":
                return D(0) + (D(1) - D(0)) * (chance?.Invoke() ?? .5);
            case "RandomBool":
                return true;
            case "GetGameTimeInSeconds" or "GetTimeSeconds" or "GetRealTimeSeconds":
                return (double)clock;
            case "GetWorldDeltaSeconds":
                return (double)dtStep;
            case "Conv_LinearColorToColor":
                {
                    if (P(0) is not double[] { Length: >= 3 } a) return Nd;
                    byte B(double x) => (byte)Math.Round(255 * (x <= .0031308 ? Math.Max(0, x) * 12.92
                        : 1.055 * Math.Pow(Math.Min(1, x), 1 / 2.4) - .055));
                    return new Byte4(B(a[0]), B(a[1]), B(a[2]),
                        (byte)Math.Round(255 * Math.Clamp(a.Length > 3 ? a[3] : 1, 0, 1)));
                }
            case "Conv_ColorToLinearColor":
                return P(0) is Byte4 b ? new[] { Linear(b.R), Linear(b.G), Linear(b.B), b.A / 255.0 } : Nd;
            case "MakeColor" or "MakeVector" or "MakeVector4":
                {
                    var v = Enumerable.Range(0, ps.Length).Select(D).ToArray();
                    return v.Any(x => x == null) ? Nd : v.Select(x => x!.Value).ToArray();
                }
            case "BreakColor" or "BreakVector":
                {
                    if (A(P(0)) is {} a)
                        for (var i = 1; i < ps.Length; i++) Exits(i, i - 1 < a.Length ? a[i - 1] : 1.0);
                    return null;
                }
            case "BooleanAND":
                return Yes(P(0)) && Yes(P(1));
            case "BooleanOR":
                return Yes(P(0)) || Yes(P(1));
            case "BooleanXOR":
                return Yes(P(0)) != Yes(P(1));
            case "Not_PreBool":
                return !Yes(P(0));
            case "SelectFloat" or "SelectInt" or "SelectColor" or "SelectVector" or "SelectObject":
                return Yes(P(2)) ? P(0) : P(1);
            case "FClamp" or "Clamp":
                return D(0) is {} y0 && D(1) is {} y1 && D(2) is {} y2 ? Math.Clamp(y0, Math.Min(y1, y2), Math.Max(y1, y2)) : Nd;
            case "MapRangeClamped" or "MapRangeUnclamped":
                {
                    if (D(0) is not {} v || D(1) is not {} a || D(2) is not {} b1 || D(3) is not {} c || D(4) is not {} d)
                        return Nd;
                    var k = b1 == a ? 0 : (v - a) / (b1 - a);
                    if (name == "MapRangeClamped") k = Math.Clamp(k, 0, 1);
                    return c + (d - c) * k;
                }
            case "Lerp" or "LinearColorLerp" or "VLerp":
                {
                    if (D(2) is not {} k) return Nd;
                    var (x, y) = (P(0), P(1));
                    if (name == "Lerp") return N(x) + (N(y) - N(x)) * k is {} z ? z : Nd;
                    return A(x) is {} a && A(y) is {} b2 ? a.Zip(b2, (m, o) => m + (o - m) * k).ToArray() : Nd;
                }
            case "Fraction":
                return Un(x => x - Math.Truncate(x));
            case "Exp":
                return Un(Math.Exp);
            case "Map_Add":
                {
                    var lookupKey = P(1);
                    var l = Pairs(P(0)).Where(p => !AreEqual(p.K, lookupKey)).ToList();
                    l.Add((lookupKey, P(2)));
                    Exits(0, new Thing("Map") { V = { ["pairs"] = l } });
                    return null;
                }
            case "Map_Clear":
                Exits(0, new Thing("Map") { V = { ["pairs"] = new List<(object? K, object? V)>() } });
                return null;
            case "Map_Keys" or "Map_Values":
                Exits(1, Pairs(P(0)).Select(p => name == "Map_Keys" ? p.K : p.V).ToList());
                return null;
            case "Map_Length":
                return (double)Pairs(P(0)).Count;
            case "Map_Contains" or "Map_Find":
                {
                    var lookupKey = P(1);
                    var i = Pairs(P(0)).FindIndex(p => AreEqual(p.K, lookupKey));
                    if (name == "Map_Find") Exits(2, i < 0 ? null : Pairs(P(0))[i].V);
                    return i >= 0;
                }
            case "ConvertArrayType":
                return P(0);
            case "MaxOfFloatArray" or "MinOfFloatArray":
                {
                    if (P(0) is not List<object?> { Count: > 0 } lm || lm.Any(x => N(x) == null)) return Nd;
                    var ns = lm.Select(x => N(x)!.Value).ToList();
                    var mx = name.StartsWith("Max") ? ns.Max() : ns.Min();
                    Exits(1, (double)ns.IndexOf(mx));
                    Exits(2, mx);
                    return null;
                }
            case "Array_RemoveItem":
                {
                    var l = P(0) as List<object?> ?? [];
                    var removes = P(1);
                    var stays = l.Where(x => !AreEqual(x, removes)).ToList();
                    Exits(0, stays);
                    return stays.Count != l.Count;
                }
            case "GetObjectName" or "GetDisplayName":
                return P(0) is Thing co && Name?.Invoke(co.Who, co.Type == "Mesh" ? -1 : co.Place) is {} nm ? nm : Nd;
            case "FindSubstring":
                {
                    if (P(0) is not string s1 || P(1) is not string s2) return Nd;
                    var how = Yes(P(2)) ? StringComparison.Ordinal : StringComparison.OrdinalIgnoreCase;
                    return (double)(Yes(P(3)) ? s1.LastIndexOf(s2, how) : s1.IndexOf(s2, how));
                }
            case "Contains" when ps.Length >= 2:
                return P(0) is string s3 && P(1) is string s4
                    ? s3.Contains(s4, Yes(P(2)) ? StringComparison.Ordinal : StringComparison.OrdinalIgnoreCase) : Nd;
            case "SetVisibility" or "SetHiddenInGame" when owner is { Type: "Mesh", Who: >= 10 }:
                {
                    var seesPlayer = Yes(P(0)) == (name == "SetVisibility");
                    visible[owner.Who] = seesPlayer;
                    if (seesPlayer && inAction) shown.Add(owner.Who);
                    else if (!seesPlayer)
                        shows.Remove(owner.Who);
                    if (seesPlayer) shows.Add(owner.Who);
                    return null;
                }
            case "Loge":
                return Un(x => x > 0 ? Math.Log(x) : 0);
            case "Sin":
                return Un(Math.Sin);
            case "Cos":
                return Un(Math.Cos);
            case "Abs" or "Abs_Int":
                return Un(Math.Abs);
            case "Sqrt":
                return Un(x => Math.Sqrt(Math.Max(0, x)));
            case "FFloor" or "Floor" or "FTrunc":
                return Un(Math.Floor);
            case "FCeil":
                return Un(Math.Ceiling);
            case "Round":
                return Un(Math.Round);
            case "Square":
                return Un(x => x * x);
            case "FMin" or "Min":
                return Two(Math.Min);
            case "FMax" or "Max":
                return Two(Math.Max);
            case "MultiplyMultiply_FloatFloat":
                return Two(Math.Pow);
        }
        object? Un(Func<double, double> f) => D(0) is {} x ? f(x) : Nd;
        int Pick(int n) => n <= 1 ? 0 : luck?.Invoke(n) ?? 0;
        object? Two(Func<double, double, double> f) {
            var (x, y) = (P(0), P(1));
            if (x is double[] || y is double[])
                return A(x) is {} a && A(y) is {} b ? Enumerable.Range(0,
                    Math.Max(x is double[] ? a.Length : 0, y is double[] ? b.Length : 0))
                    .Select(i => f(a.ElementAtOrDefault(i), b.ElementAtOrDefault(i))).ToArray() : Nd;
            return N(x) is {} m && N(y) is {} n ? f(m, n) : Nd;
        }
        object? Compares(Func<double, double, bool> f) => D(0) is {} x && D(1) is {} y ? f(x, y) : (object)false;
        var pre = name.Split('_')[0];
        if (name.Contains('_') || pre == "Percent")
            switch (pre) {
                case "Multiply":
                    return Two((a, b) => a * b);
                case "Add":
                    return Two((a, b) => a + b);
                case "Subtract":
                    return Two((a, b) => a - b);
                case "Divide":
                    return Two((a, b) => b == 0 ? 0 : a / b);
                case "Percent":
                    return Two((a, b) => b == 0 ? 0 : a % b);
                case "Less":
                    return Compares((a, b) => a < b);
                case "Greater":
                    return Compares((a, b) => a > b);
                case "LessEqual":
                    return Compares((a, b) => a <= b);
                case "GreaterEqual":
                    return Compares((a, b) => a >= b);
                case "EqualEqual":
                    return AreEqual(P(0), P(1));
                case "NotEqual":
                    return !AreEqual(P(0), P(1));
                case "Conv":
                    return P(0) is Byte4 or Thing ? Nd : P(0);
            }
        // Engine function we do not simulate: the outputs stay empty.
        if (name.StartsWith("Get") && name.Contains("Skin")) return skin;
        if (name.StartsWith("Get") && (name.Contains("Character") || name.Contains("Pawn") || name.Contains("Controller")
            || name.Contains("Player")))
            return person;
        return name.StartsWith("Get") || name.StartsWith("Spawn") || name.StartsWith("Play") ? new Thing("Other") { Name = name }
            : Nd;
    }

    void Number1(int nq, int nl, string name, string pair, object? v, bool general) {
        if (!now.TryGetValue((nq, nl), out var es)) now[(nq, nl)] = es = new();
        if (!moves.TryGetValue((nq, nl), out var mx)) moves[(nq, nl)] = mx = new();
        if (name.Contains("Scalar")) {
            if (v is Thing { Type: "ShotError" }) ByError.Add((nq, nl, pair));
            else if (N(v) is {} n) es.E[pair] = mx.E[pair] = (float)n;
            else Leave($"value from outside the logic: {pair}");
        } else {
            if (v is Byte4 b) v = new[] { Linear(b.R), Linear(b.G), Linear(b.B), b.A / 255.0 };
            if (A(v) is {} a) {
                es.C[pair] = mx.C[pair] = new((float)a[0], (float)a.ElementAtOrDefault(1), (float)a.ElementAtOrDefault(2),
                    a.Length > 3 ? (float)a[3] : 1);
                if (span == 0 && last > 1) span = last;
                if (span > 1 && !general) cuts.TryAdd((nq, nl), frame);
            } else Leave($"color from outside the logic: {pair}");
        }
    }

    // Puts a material on a mesh. One created loose becomes that slot's, and what was already written to it goes along.
    void Dress(int who, int place, object? m) {
        if (m is Thing { Type: "File" } a) Swap(who, place, a.Name);
        else if (m is Thing { Type: "Loose" } s) {
            var c = Swap(who, place, s.Name);
            /* the second time the skin dresses, what is in place is another loose one, without a slot of its own */
            var (cq, cl) = c.Type == "Mat" ? (c.Who, c.Place) : (who, place);
            if (!s.Where.Contains((cq, cl))) {
                // The same loose one in more than one slot: the new one takes everything the first already has.
                // Otherwise the Phaseguard body loses the variant color, which stays only on the magazine.
                if (s.Where.Count > 0 && now.TryGetValue(s.Where[0], out var already1)) {
                    foreach (var (k, v) in already1.E.ToArray())
                        Number1(cq, cl, "SetScalarParameterValue", k, (double)v, true);
                    foreach (var (k, v) in already1.C.ToArray())
                        Number1(cq, cl, "SetVectorParameterValue", k, new double[] { v.R, v.G, v.B, v.A }, true);
                }
                s.Where.Add((cq, cl));
            }
            if (cq >= 100 || who >= 10 || !inAction) placed[(who, place)] = s;
            foreach (var (f, n, v) in s.Pend) Number1(cq, cl, f, n, v, false);
            s.Pend.Clear();
        } else if (!inAction && who >= 10 && m is Thing { Type: "Mat" } mi) {
            if ((mi.Who, mi.Place) == (who, place)) return;
            if (!siblings.TryGetValue((mi.Who, mi.Place), out var li)) siblings[(mi.Who, mi.Place)] = li = [];
            if (!li.Contains((who, place))) li.Add((who, place));
            if (now.TryGetValue((mi.Who, mi.Place), out var already)) {
                foreach (var (k, v) in already.E) Number1(who, place, "SetScalarParameterValue", k, (double)v, false);
            }
        } else if (inAction && m is Thing { Type: "Mat" } mt) {
            if (who >= 10) placed[(who, place)] = mt;
            else if (mt.Who >= 100) {
                placed[(who, place)] = mt;
                Post(who, place, mt.Who - 100);
            } else {
                placed.Remove((who, place));
                Post(who, place, -1);
            }
        }
    }

    CUE4Parse.UE4.Objects.Engine.Curves.FRichCurveKey[] Keys(object? c) => c is Thing { Type: "File" } a
        && (a.Curve ??= a.Name.StartsWith("/") && game.TryLoadPackageObject(a.Name, out var cv) ? cv
        : null)?.Properties.FirstOrDefault(q => q.Name.Text == "FloatCurve")?.Tag?.GenericValue is {} v ? Lines.Keys(v) : [];

    Thing Piece(int who) {
        var k = Names.Piece + who;
        if (weapon.V.TryGetValue(k, out var p)) return (Thing)p!;
        var r = new Thing("Piece") { Who = who };
        weapon.V[k] = r;
        return r;
    }
}
