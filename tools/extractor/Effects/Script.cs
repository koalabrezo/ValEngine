using CUE4Parse.FileProvider;
using CUE4Parse.UE4.Assets.Exports;
using CUE4Parse.UE4.Assets.Objects;
using CUE4Parse.UE4.Kismet;
using CUE4Parse.UE4.Objects.Core.Math;
using CUE4Parse.UE4.Objects.UObject;

// Numbers of a material at an instant: what the game's logic asked to change.
sealed class State {
    public readonly Dictionary<string, float> E = new(StringComparer.OrdinalIgnoreCase);
    public readonly Dictionary<string, FLinearColor> C = new(StringComparer.OrdinalIgnoreCase);

    public State Copy() {
        var r = new State();
        foreach (var (k, v) in E) r.E[k] = v;
        foreach (var (k, v) in C) r.C[k] = v;
        return r;
    }

    public bool Equal(State o) => E.Count == o.E.Count && C.Count == o.C.Count
        && E.All(p => o.E.TryGetValue(p.Key, out var v) && MathF.Abs(v - p.Value) < 1e-3f)
        && C.All(p => o.C.TryGetValue(p.Key, out var v) && MathF.Abs(v.R - p.Value.R) + MathF.Abs(v.G - p.Value.G)
        + MathF.Abs(v.B - p.Value.B) < 1e-3f);
}

// One lap of the action on a material. Who: 1 weapon, 2 magazine, 3 sight, 4 silencer, 10 onwards extra skin pieces. Cut: frame
// where the new color enters (before it the existing one applies), or -1.
// Exit: frames after the action ends, until settling at End. Moves: everything the action wrote, even without changing the value
sealed record Recovery(int Who, int Place, int Turn, List<State> Frames, int Cuts, State End, List<State> Output, State Moves);

// Runs the logic of the game's effects (the instructions of the blueprint itself) with a dummy weapon in hand and records what it
// changes in each material, frame by frame.
// It only knows materials, timelines, waits, rolls and math; the rest (sound, network, particles) passes without effect.
sealed partial class Script {
    public const float Step = 1 / 40f;
    static readonly string? LogicEnv = Environment.GetEnvironmentVariable("EXTRACTOR_LOGIC");
    readonly DefaultFileProvider game;
    public readonly SortedDictionary<string, int> Outside = [];
    // Numbers the shot sets to the share of the cone that is open (the Spectrum colors run with time from there on).
    public readonly HashSet<(int Who, int Place, string Name)> ByError = [];
    void Leave(string m) => Outside[m] = Outside.GetValueOrDefault(m) + 1;

    sealed class Thing(string type) {
        public string Type = type;
        public int Who = -1, Place = -1;
        public List<(int, int)> Where = [];
        public List<(string F, string N, object? V)> Pend = [];
        public UObject? Curve;
        public string Name = "";
        public Dictionary<string, object?> V = new(StringComparer.OrdinalIgnoreCase);
        public Category? C;
        public Time? T;
        public override string ToString() => $"{Type}:{Name}:{Who}:{Place}";
    }

    sealed class Time {
        public string Name = "";
        public float Dur, Pos, Pace = 1;
        public bool Loop, Walks, Recovery, First, LastKey;
        public Dictionary<string, (string Var, float End)> Names = new(StringComparer.OrdinalIgnoreCase);
        public List<(string Var, FStructData D)> Spans = [];
        public List<(string Func, float[] T)> Notices = [];
    }

    sealed class FStructData {
        public int N;
        public Func<float, float[]> F = _ => [0];
    }

    sealed record Byte4(byte R, byte G, byte B, byte A);

    sealed class Function {
        public required UStruct S;
        public required Dictionary<int, int> Where;
        public required string Package;
        public required string[] EntNames;
        public required bool[] EntOut;
        public required bool HasOut;
        public required string? RetName;
        public required bool IsUbergraph;
    }

    // Game class with its inheritance: from newest to oldest.
    // Game names are case insensitive: the line "Holographic Sweep" calls the function "holographic Sweep__UpdateFunc".
    static readonly IEqualityComparer<(string, string)> NoBox = EqualityComparer<(string,
        string)>.Create((a, b) => a.Item1.Equals(b.Item1, StringComparison.OrdinalIgnoreCase)
        && a.Item2.Equals(b.Item2, StringComparison.OrdinalIgnoreCase),
        x => HashCode.Combine(StringComparer.OrdinalIgnoreCase.GetHashCode(x.Item1),
        StringComparer.OrdinalIgnoreCase.GetHashCode(x.Item2)));

    sealed class Category {
        public List<(string Package, UObject[] Ex)> Levels = [];
        public Dictionary<(string, string), Function> F = new(NoBox);
        public Dictionary<string, Function> FlatF = new(StringComparer.OrdinalIgnoreCase);
        public HashSet<string> Names = new(StringComparer.OrdinalIgnoreCase);
        public List<UObject> Defaults = [];
        public Dictionary<string, UObject> TimelineTemplates = new(StringComparer.OrdinalIgnoreCase);
        public Dictionary<string, UObject> GenVariables = new(StringComparer.OrdinalIgnoreCase);
        public Dictionary<string, string> VariableTypes = new(StringComparer.OrdinalIgnoreCase);
        public HashSet<string> ParticleVars = new(StringComparer.OrdinalIgnoreCase);
        public Dictionary<string, object?>? DefaultProps;
        public bool HasReceiveTick;

        public void BuildIndexes() {
            foreach (var (_, ex) in Levels) {
                foreach (var e in ex) {
                    if (e.ExportType == "TimelineTemplate" && e.Name.EndsWith("_Template", StringComparison.OrdinalIgnoreCase))
                        TimelineTemplates.TryAdd(e.Name[..^"_Template".Length], e);
                    if (e.Name.EndsWith("_GEN_VARIABLE", StringComparison.OrdinalIgnoreCase))
                        GenVariables.TryAdd(e.Name[..^"_GEN_VARIABLE".Length], e);
                    if (e is CUE4Parse.UE4.Objects.Engine.UBlueprintGeneratedClass bpgc && bpgc.ChildProperties != null)
                        foreach (var prop in bpgc.ChildProperties) {
                            var pn = prop.Name.Text;
                            VariableTypes.TryAdd(pn, prop.GetType().Name.TrimStart('F'));
                            if (prop is FObjectProperty op && op.PropertyClass.Name.EndsWith("ParticleSystemComponent"))
                                ParticleVars.Add(pn);
                        }
                }
            }
            ParticleVars.ExceptWith(GenVariables.Keys);
            HasReceiveTick = FlatF.ContainsKey("ReceiveTick");
        }

        public bool TryGetDefaultProp(string name, out object? rawVal) {
            if (DefaultProps == null) {
                var d = new Dictionary<string, object?>(StringComparer.OrdinalIgnoreCase);
                foreach (var o in Defaults)
                    foreach (var p in o.Properties)
                        d.TryAdd(p.Name.Text, p.Tag?.GenericValue);
                DefaultProps = d;
            }
            return DefaultProps.TryGetValue(name, out rawVal);
        }
    }

    readonly Thing weapon = new("Weapon"), skin = new("Skin"), person = new("Person"), bullets = new("Bullets");
    readonly Thing champion = new("Other") { Name = "Champion" };
    int deaths;
    public int Kills { init => deaths = value; }  // kills in the round while the actions play
    public readonly HashSet<string> ByKills = [];  // actions whose logic looks at the kills of the round
    string playing = "";
    // person: whoever holds the weapon. There is a single one, because the logic compares who killed with who holds it
    bool leader, latest, asksMatch;  // asksMatch: the effect finds the match when it starts, and with it who leads
    static readonly Thing Match = new("Match") { Name = "Match" };
    readonly Dictionary<(int, int), State> now = [];
    readonly Dictionary<(int, int), State> moves = [];
    readonly Dictionary<(int, int), int> cuts = [];
    int frame;
    readonly Dictionary<string, List<(Thing From, string F)>> listeners = new(StringComparer.OrdinalIgnoreCase);
    readonly Dictionary<(int, int), string> paint = [];
    public IReadOnlyDictionary<(int, int), string> Swaps => paint;
    // material the logic puts in place of the one that came in the model
    public void Dress(int place, string file) => paint[(1, place)] = paint[(2, place)] = file;
    readonly List<(float When, Action Does)> waits = [];
    readonly List<Thing> durations = [];
    float clock;
    int spent, rolls, span, last;
    Func<int, int>? luck;
    Func<double>? chance;
    public const int Rolled = 20;
    readonly int extras;
    public readonly int State;
    public readonly List<string> On = [];
    readonly Dictionary<(int, int), State> basic = [];

    public Script(DefaultFileProvider game, string skinPackage, string? chroma, int extras, int state = 0) {
        this.game = game;
        this.extras = extras;
        State = state;
        luck = n => state * 5 % n;
        Read(() => {
            skin.C = Open(skinPackage);
            Call(skin, "ReceiveBeginPlay", []);
            if (chroma != null) Call(new Thing("Piece") { C = Open(chroma) }, "ReceiveBeginPlay", []);
            foreach (var (d, f) in listeners.GetValueOrDefault("OnItemEquipped") ?? []) Call(d, f, []);
            if (Read(skin, "State Options") is List<object?> op && state < op.Count && op[state] is Thing { Type: "Data" } o)
                Call(skin, "Set Selected State", [Member(o, "State"), false]);
            Walk(1);
        });
    }

    // States the skin declares (the ORA screens change on each kill of the round).
    public int States => Read(skin, "State Options") is List<object?> { Count: > 0 } l && l.All(x => x is Thing { Type: "Data" })
        ? l.Count : 1;
    // the skin chooses the state by the round's kill count (ORA). Without that, the states are something else (the Champions 2026
    // sides) and do not change while playing
    public bool PerKill => skin.C != null && Find(skin.C, "Finisher State Switch") != null;
    static object? Member(Thing d, string n) => d.V.TryGetValue(n, out var v) ? v
        : d.V.FirstOrDefault(p => p.Key.Split('_')[0].Equals(n.Split('_')[0], StringComparison.OrdinalIgnoreCase)).Value;

    // The effect's particles have just spawned: whoever was waiting for that (the Bolt color swap) starts now.
    void Spawn() {
        foreach (var k in listeners.Keys.Where(k => k.Split('@')[0] is "OnAllVFXSpawned" or "Particles Spawned").ToArray())
            Notify(k);
    }

    // Numbers the skin keeps from one action to another (the Bolt color index).
    public int Variant;  // alternate color of the skin: 0 the factory one
    public string? PlayerColor { get; private set; }
    readonly Dictionary<string, Thing> onPlayer = [];  // what stays with the player and applies to all of their weapons: the Dolmir color
    Dictionary<string, double> Stored() => skin.V.Where(p => p.Value is double && p.Key[0] != '#').ToDictionary(p => p.Key,
        p => (double)p.Value!);

    // Material rolled again each time the weapon is drawn (the phrases of the ORA sign): one set per roll result. Empty if
    // drawing replaces nothing.
    public List<Dictionary<(int, int), string>> Phrases() {
        var r = new List<Dictionary<(int, int), string>>();
        if (skin.C == null || !listeners.ContainsKey("OnItemEquipped")) return r;
        Read(() => {
            var (had, values, rolled) = (new Dictionary<(int, int), string>(paint), new Dictionary<string, object?>(skin.V),
                luck);
            var n = 1;
            for (var k = 0; k < n; k++) {
                var count = 0;
                luck = m => {
                    count = m;
                    return k % m;
                };
                skin.V["Last Random Var"] = -1.0;
                Notify("OnItemEquipped");
                if (k == 0) n = Math.Min(count, 32);
                r.Add(new(paint));
            }
            paint.Clear();
            foreach (var (k, x) in had) paint[k] = x;
            skin.V.Clear();
            foreach (var (k, x) in values) skin.V[k] = x;
            luck = rolled;
        });
        var change = r.SelectMany(q => q.Keys).Distinct().Where(k => r.Select(q => q.GetValueOrDefault(k)).Distinct().Count() > 1)
            .ToHashSet();
        return change.Count == 0 ? [] : [.. r.Select(q => q.Where(p => change.Contains(p.Key)).ToDictionary(p => p.Key,
            p => p.Value))];
    }

    void Notify(string evt, params object?[] a) {
        foreach (var (d, f) in (listeners.GetValueOrDefault(evt) ?? []).ToArray()) Call(d, f, a);
    }

    void Read(Action a) {
        var before = game.ReadScriptData;
        game.ReadScriptData = true;
        try { a(); } finally { game.ReadScriptData = before; }
    }

    public bool Has(string package, string f) {
        var r = false;
        Read(() => r = Find(Open(package), f) != null);
        return r;
    }

    Category Open(string package) {
        var cache = FastCache.For(game);
        if (cache.ScriptClasses.TryGetValue(package, out var existing)) return (Category)existing;
        var c = new Category();
        cache.ScriptClasses[package] = c;
        var seen = new HashSet<string>();
        for (var p = package; p != null && seen.Add(p);) {
            var ex = cache.TryGetExports(p);
            if (ex == null) break;
            c.Levels.Add((p, ex));
            c.Names.Add(p[(p.LastIndexOf('/') + 1)..] + "_C");
            if (ex.FirstOrDefault(e => e.Name.StartsWith("Default__")) is {} d) c.Defaults.Add(d);
            foreach (var s in ex.OfType<UStruct>())
                if (s.ScriptBytecode is { Length: > 0 } b) {
                    var o = new Dictionary<int, int>(b.Length);
                    for (var i = 0; i < b.Length; i++) o.TryAdd(b[i].StatementIndex, i);
                    var entNames = new List<string>();
                    var entOut = new List<bool>();
                    string? retName = null;
                    var hasOut = false;
                    foreach (var prop in s.ChildProperties ?? []) {
                        if (prop is not FProperty fp || !fp.PropertyFlags.HasFlag(EPropertyFlags.Parm)) continue;
                        if (retName == null && fp.PropertyFlags.HasFlag(EPropertyFlags.ReturnParm)) {
                            retName = fp.Name.Text;
                            continue;
                        }
                        entNames.Add(fp.Name.Text);
                        var isOut = fp.PropertyFlags.HasFlag(EPropertyFlags.OutParm);
                        entOut.Add(isOut);
                        hasOut |= isOut;
                    }
                    var fn = new Function {
                        S = s, Where = o, Package = p,
                        EntNames = [.. entNames], EntOut = [.. entOut], HasOut = hasOut,
                        RetName = retName, IsUbergraph = s.Name.StartsWith("ExecuteUbergraph")
                    };
                    c.F.TryAdd((p, s.Name), fn);
                    c.FlatF.TryAdd(s.Name, fn);
                }
            p = ex.OfType<CUE4Parse.UE4.Objects.Engine.UBlueprintGeneratedClass>()
                .FirstOrDefault()?.SuperStruct?.ResolvedObject?.Package?.Name is {} parent && parent.StartsWith("/Game") ? parent
                : null;
        }
        c.BuildIndexes();
        return c;
    }

    static Function? Find(Category c, string name, string? from = null) =>
        from != null ? c.F.GetValueOrDefault((from, name)) : c.FlatF.GetValueOrDefault(name);

    // Material an action puts for a while on an extra piece: becomes a layer of its own (owner 100 onwards), drawn over the piece
    // and hidden outside the action.
    public readonly List<(int Who, int Place, string FilePath)> Layers = [];
    readonly Dictionary<(int, int), Thing> placed = [];
    bool inAction;

    Thing Layer(int who, int place, string file) {
        var i = Layers.IndexOf((who, place, file));
        if (i < 0) {
            i = Layers.Count;
            Layers.Add((who, place, file));
        }
        return placed[(who, place)] = Mat(100 + i, place);
    }

    Thing Swap(int who, int place, string file) {
        if (!inAction) {
            paint[(who, place)] = file;
            return Placed(who, place);
        }
        if (who >= 10)
            return paint.GetValueOrDefault((who, place)) != file ? Layer(who, place, file) : Placed(who, place);
        static string Only(string n) => n[(n.LastIndexOf('/') + 1)..].Split('.')[0];
        if (Only(paint.GetValueOrDefault((who, place)) ?? Name?.Invoke(who, place) ?? "").Equals(Only(file),
            StringComparison.OrdinalIgnoreCase)) {
            placed.Remove((who, place));
            Post(who, place, -1);
            return Mat(who, place);
        }
        if (Places?.Invoke(who, place) == false) return Mat(who, place);
        var c = Layer(who, place, file);
        Post(who, place, c.Who - 100);
        return c;
    }

    // When each layer enters and leaves the weapon (1), the magazine (2), the sight (3), the silencer (4) and the bullet (5)
    // during the action. Layer -1: the usual material returns.
    public readonly List<(float When, int Who, int Place, int Layer)> Stances = [];

    void Post(int who, int place, int layer) {
        var i = Stances.FindLastIndex(x => x.Who == who && x.Place == place);
        if (i < 0 ? layer < 0 : Stances[i].Layer == layer) return;
        if (i >= 0 && Stances[i].When >= clock) Stances.RemoveAt(i);
        Stances.Add((clock, who, place, layer));
    }

    public Func<int, int, bool>? Places;  // does the model have this material slot?
    Thing Placed(int who, int place) => placed.TryGetValue((who, place), out var m) ? m : Mat(who, place);

    // How long the effect lives. Once (bForceOneShotEffect): does not stop when the weapon goes back to idle; runs to the end of
    // its life. The others receive StopEffect when the weapon's state ends.
    public (bool Once, float Life, float Tail) Duration(string fxc) {
        var l = Stats.Inheritance(Stats.Standard(game, fxc));
        return (Stats.Num(l, "bForceOneShotEffect", 0) > 0, Stats.Num(l, "InitialLifeSpan", 0),
            Stats.Num(l, "EffectTailTime", 0));
    }

    public readonly HashSet<string> Loaded = [];  // numbers the action reads before touching them: its start depends on how the weapon was
}
