using CUE4Parse.FileProvider;
using CUE4Parse.UE4.Assets.Exports;
using CUE4Parse.UE4.Assets.Objects;
using CUE4Parse.UE4.Kismet;
using CUE4Parse.UE4.Objects.Core.Math;
using CUE4Parse.UE4.Objects.UObject;

// Interpreter of the compiled logic (Kismet).
sealed partial class Script {
    sealed class Frame {
        public required Thing Eu;
        public required Function F;
        public Dictionary<string, object?> L = new(StringComparer.OrdinalIgnoreCase);
        public readonly Stack<int> Flow = new();
        public object? Recovery;
    }

    static readonly object Nd = "?nd?";  // value that comes from something we do not simulate
    int background;
    // A script runs synchronously. Nested calls get separate slots. Delayed
    // calls capture their receiver and arguments, never a frame.
    readonly Frame?[] frames = new Frame?[60];

    static (FProperty[], FProperty?) Signature(UStruct s) {
        var ps = (s.ChildProperties ?? []).OfType<FProperty>().Where(p => p.PropertyFlags.HasFlag(EPropertyFlags.Parm)).ToArray();
        var ret = ps.FirstOrDefault(p => p.PropertyFlags.HasFlag(EPropertyFlags.ReturnParm));
        return (ps.Where(p => p != ret).ToArray(), ret);
    }

    object? Call(Thing player, string name, object?[] args, string? from = null, Action<int, object?>? returns = null) {
        if (player.C == null || Find(player.C, name, from) is not {} f) return Nd;
        if (++background > frames.Length) {
            background--;
            return Nd;
        }
        if (background == 1) spent = 0;
        try {
            var q = frames[background - 1] ??= new Frame { Eu = player, F = f };
            q.Eu = player;
            q.F = f;
            q.L.Clear();
            q.Flow.Clear();
            q.Recovery = null;
            var (ent, ret) = f.Signature ??= Signature(f.S);
            for (var i = 0; i < ent.Length && i < args.Length; i++) q.L[ent[i].Name.Text] = args[i];
            if (name.StartsWith("ExecuteUbergraph") && args.Length > 0) q.L["EntryPoint"] = args[0];
            Run(q);
            if (returns != null)
                for (var i = 0; i < ent.Length && i < args.Length; i++)
                    if (ent[i].PropertyFlags.HasFlag(EPropertyFlags.OutParm))
                        returns(i, q.L.GetValueOrDefault(ent[i].Name.Text));
            return ret != null ? q.L.GetValueOrDefault(ret.Name.Text, q.Recovery) : q.Recovery;
        } finally { background--; }
    }

    void Run(Frame q) {
        var b = q.F.S.ScriptBytecode;
        var stack = q.Flow;
        var i = 0;
        bool Goes(uint to) {
            if (q.F.Where.TryGetValue((int)to, out var k)) {
                i = k;
                return true;
            }
            i = b.Length;
            return false;
        }
        void Exits() {
            if (stack.Count > 0) Goes((uint)stack.Pop());
            else i = b.Length;
        }
        while (i < b.Length) {
            if (++spent > 400000) {
                Leave($"logic too long: {q.F.S.Name}" + (Environment.GetEnvironmentVariable("EXTRACTOR_LOGIC") != null
                    ? " " + string.Join(" ", q.Eu.V.Concat(q.L).Where(x => x.Value is List<object?> or double
                    && (x.Value is List<object?> || x.Key.StartsWith("Temp")))
                    .Select(x => $"{x.Key}={(x.Value is List<object?> l ? "list " + l.Count : x.Value)}")) : ""));
                return;
            }
            var e = b[i++];
            switch (e) {
                case EX_Return r:
                    return;
                case EX_JumpIfNot j:
                    if (!Yes(V(j.BooleanExpression, q))) Goes(j.CodeOffset);
                    break;
                case EX_Jump j:
                    Goes(j.CodeOffset);
                    break;
                case EX_ComputedJump c:
                    if (N(V(c.CodeOffsetExpression, q)) is {} n) Goes((uint)n);
                    else return;
                    break;
                case EX_PushExecutionFlow p:
                    stack.Push((int)p.PushingAddress);
                    break;
                case EX_PopExecutionFlow:
                    Exits();
                    break;
                case EX_PopExecutionFlowIfNot p:
                    if (!Yes(V(p.BooleanExpression, q))) Exits();
                    break;
                case EX_EndOfScript:
                    return;
                default:
                    V(e, q);
                    break;
            }
        }
    }

    static bool Yes(object? v) => v switch { null => false, bool b => b, double d => d != 0, _ => true };
    static double? N(object? v) => v switch { null => 0, double d => d, bool b => b ? 1 : 0, double[] a when a.Length > 0 => a[0],
        _ => null };
    static double[]? A(object? v) => v switch { null => [0, 0, 0, 1], double[] a => a, double d => [d, d, d, d],
        Thing { Type: "Data" } c when N(c.V.GetValueOrDefault("R")) is {} r && N(c.V.GetValueOrDefault("G")) is {} g
        && N(c.V.GetValueOrDefault("B")) is {} b => [r, g, b, N(c.V.GetValueOrDefault("A")) ?? 1], _ => null };

    object? V(KismetExpression? e, Frame q) {
        switch (e) {
            case null or EX_NoObject or EX_NoInterface or EX_Nothing:
                return null;
            case EX_True:
                return true;
            case EX_False:
                return false;
            case EX_IntZero:
                return 0.0;
            case EX_IntOne:
                return 1.0;
            case EX_IntConst c:
                return (double)c.Value;
            case EX_ByteConst c:
                return (double)c.Value;
            case EX_IntConstByte c:
                return (double)c.Value;
            case EX_FloatConst c:
                return (double)c.Value;
            case EX_DoubleConst c:
                return c.Value;
            case EX_Int64Const c:
                return (double)c.Value;
            case EX_SkipOffsetConst c:
                return (double)c.Value;
            case EX_NameConst c:
                return c.Value.Text;
            case EX_StringConst c:
                return c.Value;
            case EX_UnicodeStringConst c:
                return c.Value;
            case EX_Self:
                return q.Eu;
            case EX_VectorConst c:
                return new double[] { c.Value.X, c.Value.Y, c.Value.Z };
            case EX_RotationConst c:
                // pitch, yaw, roll. Without it, everything the logic spawns lost its rotation (the ORA reticle lay flat)
                return new double[] { c.Value.Pitch, c.Value.Yaw, c.Value.Roll };
            case EX_Vector3fConst c:
                return new double[] { c.Value.X, c.Value.Y, c.Value.Z };
            case EX_ObjectConst c:
                return c.Value.IsNull ? null : new Thing("File") { Name = c.Value.ResolvedObject?.GetPathName() ?? c.Value.Name };
            case EX_LocalVariable or EX_LocalOutVariable:
                {
                    var n = Field(((EX_VariableBase)e).Variable);
                    return q.L.TryGetValue(n, out var v) ? v : q.F.S.Name.StartsWith("ExecuteUbergraph")
                        ? q.Eu.V.GetValueOrDefault("#" + n) : null;
                }
            case EX_VariableBase c:
                return Read(q.Eu, Field(c.Variable));
            case EX_InterfaceContext c:
                return V(c.InterfaceValue, q);
            case EX_StructConst c:
                return Structure(c, q);
            case EX_ArrayConst c:
                return c.Elements.Select(x => V(x, q)).ToList();
            case EX_MetaCast c:
                return V(c.Target, q);
            case EX_CastBase c:
                {
                    var o = V(c.Target, q);
                    if (o is not Thing x) return null;
                    var to = c.ClassPtr?.Name ?? "";
                    if (traceCalls)
                        Console.WriteLine($"   turns {q.F.S.Name}: {x.Type}:{x.Name} em {to}");
                    if (x.Type is "Other" or "Context" && (to is "Gun_C" or "Gun" || to.Contains("Equippable")))
                        return weapon;
                    return ReferenceEquals(x, Match) || Suits(x, to) ? x : null;
                }
            case EX_Cast c:
                {
                    var o = V(c.Target, q);
                    return c.ConversionType.ToString().Contains("ToBool") ? o is Thing || ReferenceEquals(o, Nd) || Yes(o) : o;
                }
            case EX_SoftObjectConst c:
                return V(c.Value, q);
            case EX_CallMulticastDelegate c:
                {
                    var n = BannerName(c.Delegate, q);
                    Notify(n, [.. c.Parameters.Select(x => V(x, q))]);
                    return null;
                }
            case EX_RemoveMulticastDelegate a:
                {
                    if (V(a.DelegateToAdd, q) is Thing { Type: "Notice" } x && x.V["owner"] is Thing d)
                        listeners.GetValueOrDefault(BannerName(a.Delegate, q))?.RemoveAll(l => ReferenceEquals(l.From, d)
                            && l.F == x.Name);
                    return null;
                }
            case EX_StructMemberContext c:
                {
                    var o = V(c.StructExpression, q);
                    var n = Field(c.Property);
                    if (o is Thing { Type: "Data" } dd) return Member(dd, n);
                    if (o is Byte4 b) o = new double[] { b.R, b.G, b.B, b.A };
                    if (o is double[] a) {
                        var i = n is "R" or "X" ? 0 : n is "G" or "Y" ? 1 : n is "B" or "Z" ? 2 : 3;
                        return i < a.Length ? a[i] : 1.0;
                    }
                    return Nd;
                }
            case EX_SwitchValue c:
                {
                    var o = V(c.IndexTerm, q);
                    foreach (var k in c.Cases)
                        if (AreEqual(o, V(k.CaseIndexValueTerm, q))) return V(k.CaseTerm, q);
                    return V(c.DefaultTerm, q);
                }
            case EX_ArrayGetByRef c:
                return V(c.ArrayVariable, q) is List<object?> la && N(V(c.ArrayIndex, q)) is {} p && p >= 0
                    && p < la.Count ? la[(int)p] : null;
            case EX_Context c:
                {
                    var o = V(c.ObjectExpression, q);
                    if (c.ContextExpression is EX_VariableBase v)
                        return o is Thing x ? Read(x, Field(v.Variable))
                            : IsLeader(Field(v.Variable)) ? leader ? champion : null  // the match, which we do not simulate, says who leads
                            : o == null ? null : Nd;
                    return Functions(c.ContextExpression, o, q);
                }
            case EX_VirtualFunction or EX_FinalFunction:
                return Functions(e, q.Eu, q);
            case EX_Let l1:
                Per(l1.Variable, V(l1.Assignment, q), q);
                return null;
            case EX_LetBase l2:
                Per(l2.Variable, V(l2.Assignment, q), q);
                return null;
            case EX_LetValueOnPersistentFrame l3:
                q.Eu.V["#" + Field(l3.DestinationProperty)] = V(l3.AssignmentExpression, q);
                return null;
            case EX_SetArray s:
                Per(s.AssigningProperty, s.Elements.Select(x => V(x, q)).ToList(), q);
                return null;
            case EX_BindDelegate b:
                Per(b.Delegate, new Thing("Notice") { Name = b.FunctionName.Text, V = { ["owner"] = V(b.ObjectTerm, q) } }, q);
                return null;
            case EX_AddMulticastDelegate a:
                {
                    if (V(a.DelegateToAdd, q) is Thing { Type: "Notice" } x && x.V["owner"] is Thing d) {
                        var n = BannerName(a.Delegate, q);
                        if (!listeners.TryGetValue(n, out var l)) listeners[n] = l = [];
                        l.Add((d, x.Name));
                    }
                    return null;
                }
        }
        return Nd;
    }

    // Notices of the material swap parts only apply to whoever listens to that part; that is why its name goes along.
    string BannerName(KismetExpression? e, Frame q) {
        var (n, from) = e is EX_Context c ? (c.ContextExpression is EX_VariableBase v ? Field(v.Variable) : "",
            V(c.ObjectExpression, q) as Thing) : (e is EX_VariableBase w ? Field(w.Variable) : "", q.Eu);
        return from?.Type == "Comp" ? n + "@" + from.Name : n;
    }

    bool Suits(Thing x, string category) => x.C != null && x.Type == "Skin" ? category.Contains("Interface")
        || category.Contains("Weapon_Skin") || category.Contains("ActorComponent") || x.C.Names.Contains(category)
        : x.Type switch { "Mat" or "Loose" => category.Contains("Material"), "Psc" => category.Contains("Particle")
        || category.Contains("Component"), "File" when category == "ParticleSystem" => true, "Mesh" => category.Contains("Mesh")
        || category.Contains("Component"), "Weapon" => !category.Contains("Character") && !category.Contains("Controller"),
        "Piece" => !category.Contains("Mesh"), "Person" => !category.Contains("Equippable") && !category.Contains("Gun"),
        "File" => category.Contains("Material") && !category.Contains("Dynamic"), _ => true };

    object? Structure(EX_StructConst c, Frame q) {
        var v = c.Properties.Select(x => V(x, q)).ToArray();
        var n = c.Struct?.Name ?? "";
        if (n.Contains("LatentActionInfo")) return v;
        if (n == "Color" && v.All(x => N(x) != null) && v.Length >= 4)
            return new Byte4((byte)N(v[2])!, (byte)N(v[1])!, (byte)N(v[0])!, (byte)N(v[3])!);
        return v.Length > 0 && v.All(x => x is double or bool) ? v.Select(x => N(x)!.Value).ToArray() : Nd;
    }

    static bool AreEqual(object? a, object? b) => a is string x && b is string y ? x.Equals(y, StringComparison.OrdinalIgnoreCase)
        : a is Thing or null && b is Thing or null ? ReferenceEquals(a, b)
        // the owner of an effect is whoever holds the weapon (Champions 2026 compares it with the kill leader)
        || a is Thing { Type: "Person" } && b is Thing { Type: "Other", Name: "GetOwner" }
        || b is Thing { Type: "Person" } && a is Thing { Type: "Other", Name: "GetOwner" } || a is Thing { Type: "Mesh" } ma
        && b is Thing { Type: "Mesh" } mb && ma.Who == mb.Who || a is Thing { Type: "File" } p && b is Thing { Type: "File" } r
        && p.Name == r.Name : N(a) is {} m && N(b) is {} n && Math.Abs(m - n) < 1e-6;

    void Per(KismetExpression? where, object? v, Frame q) {
        switch (where) {
            case EX_LocalVariable or EX_LocalOutVariable:
                {
                    var n = Field(((EX_VariableBase)where).Variable);
                    if (q.F.S.Name.StartsWith("ExecuteUbergraph")) q.Eu.V["#" + n] = v;
                    else q.L[n] = v;
                    break;
                }
            case EX_VariableBase c:
                q.Eu.V[Field(c.Variable)] = v;
                break;
            case EX_StructMemberContext c:
                {
                    var isNew = new Thing("Data");
                    if (V(c.StructExpression, q) is Thing { Type: "Data" } was)
                        foreach (var (k, x) in was.V) isNew.V[k] = x;
                    isNew.V[Field(c.Property)] = v;
                    Per(c.StructExpression, isNew, q);
                    break;
                }
            case EX_Context { ContextExpression: EX_VariableBase f } c:
                if (V(c.ObjectExpression, q) is Thing o) o.V[Field(f.Variable)] = v;
                break;
        }
    }
}
