using CUE4Parse.FileProvider;
using CUE4Parse.UE4.Assets.Exports;
using CUE4Parse.UE4.Assets.Objects;
using CUE4Parse.UE4.Kismet;
using CUE4Parse.UE4.Objects.Core.Math;
using CUE4Parse.UE4.Objects.UObject;

// Components, moments and timelines.
sealed partial class Script {
    readonly List<Thing> living = [];
    // effects turned on by the skin with whoever holds the weapon in place of the context (Champions 2021)
    readonly HashSet<string> ofPerson = [];

    // Parts of the effect that swap the weapon's material for a while (Comp_FXC_MaterialSwitcher): their logic runs along, with
    // the values the effect declares. The game turns them on after the effect starts, at their delay.
    List<Thing> Components(Thing player) {
        var r = new List<Thing>();
        var seen = new HashSet<string>();
        foreach (var (_, ex) in player.C?.Levels ?? [])
            foreach (var e in ex)
                if (e.ExportType.StartsWith("Comp_FXC_MaterialSwitcher_") && e.Name.EndsWith("_GEN_VARIABLE") && seen.Add(e.Name)
                    && Read(player, e.Name[..^"_GEN_VARIABLE".Length]) is Thing { Type: "Comp" } c) {
                    r.Add(c);
                    void TurnsOn() => Call(c, "StartEffect", [person, new Thing("Context"), 0.0, true]);
                    if (N(Read(c, "startTime")) is > 0 and {} a) waits.Add((clock + (float)a, TurnsOn));
                    else TurnsOn();
                }
        return r;
    }

    // Notify the montage sends mid animation: runs its logic, which looks for the effect attached to the weapon and calls it
    // (Phaseguard camouflage).
    void Note(string category, Thing player) {
        inScene = [.. living, player];
        Call(new Thing("Banner1") { C = Open(category) }, "Received_Notify", [new Thing("CharacterMesh"), null, null]);
    }

    // Notifies in the animation of a character of the skin, which change its materials (the Evori faces). Each one brings its own
    // values. Returns the frames of each slot, up to the last notify.
    public Dictionary<int, List<State>> Faces(List<(float T, string Category, UObject Notify)> notices, string[] slots) {
        const int who = 300;
        var r = new Dictionary<int, List<State>>();
        var before = now.ToDictionary(p => p.Key, p => p.Value);
        slotNames = [.. slots.Select(x => (object?)x)];
        Read(() => {
            for (int k = 0, last = (int)MathF.Ceiling(notices[^1].T / Step); k <= last; k++) {
                foreach (var n in notices.Where(n => (int)MathF.Ceiling(n.T / Step) == k)) {
                    var c = new Thing("Banner1") { C = Open(n.Category) };
                    foreach (var p in n.Notify.Properties)
                        if (p.Tag?.GenericValue is float or double)
                            c.V[p.Name.Text] = Convert.ToDouble(p.Tag.GenericValue);
                    Call(c, "Received_Notify", [new Thing("Mesh") { Who = who }, null, null]);
                }
                foreach (var ((q, l), _) in now.Where(p => p.Key.Item1 == who).ToArray())
                    if (!r.ContainsKey(l)) r[l] = [.. Enumerable.Range(0, k).Select(_ => new State())];
                foreach (var (l, f) in r) f.Add(now[(who, l)].Copy());
            }
        });
        slotNames = null;
        now.Clear();
        foreach (var (k, x) in before) now[k] = x;
        foreach (var k in moves.Keys.Where(k => k.Item1 == who).ToArray()) moves.Remove(k);
        return r;
    }

    List<object?>? slotNames;
    List<Thing> inScene = [];
    readonly HashSet<(Thing, string, double)> run = [];
    public Func<string, float[]>? Marks;
    public Func<string, float, float?>? Meter;

    // The game's timer: can be canceled, paused and queried while running.
    sealed class Moment {
        public required Thing Owner;
        public required string F;
        public float Dur, Went;
        public bool Loop, Stopped;
    }

    readonly List<Moment> moments = [];
    static Moment? OfMoment(object? v) => (v as Thing)?.V.GetValueOrDefault("moment") as Moment;
    // Continuous fire: some skins heat up on each shot and cool down later (lava, fire, meter). A single shot does not show this,
    // so the whole burst runs here, with the permanent effect awake.
    // Returns only the materials where the burst leaves a different value from what one shot leaves, or that the permanent effect
    // brings back after the shot (ofOne: where the single shot recording stopped): the rise, the descent and where it settles.
    // One frame every Each steps.
    public const int Each = 2;

    public List<(int Who, int Place, List<State> Rises, List<State> Descends, State End, State Moves)> Burst(string fxc,
        float fireRate, Dictionary<(int, int), State> ofOne, int shots = 30) {
        var r = new List<(int, int, List<State>, List<State>, State, State)>();
        if (fireRate <= 0) return r;
        var who = living.Append(skin).ToArray();
        var were = who.Select(c => new Dictionary<string, object?>(c.V, StringComparer.OrdinalIgnoreCase)).ToArray();
        var heard = listeners.ToDictionary(p => p.Key, p => p.Value.ToList());
        foreach (var (c, v) in who.Zip(beginning))
            foreach (var (k, x) in v) c.V[k] = x;
        Read(() => {
            void Clear() {
                waits.Clear();
                durations.Clear();
                moments.Clear();
                foreach (var k in now.Keys.ToArray()) now[k] = basic.TryGetValue(k, out var b) ? b.Copy() : new();
            }
            luck = _ => 0;
            Clear();
            foreach (var t in eternal) {
                t.T!.Walks = true;
                durations.Add(t);
            }
            moves.Clear();
            placed.Clear();
            inAction = true;
            clock = 0;
            frame = 0;
            Dictionary<(int, int), State> Photo() => now.ToDictionary(p => p.Key, p => p.Value.Copy());
            void Um() {
                Walk(Step);
                foreach (var c in living)
                    if (c.C != null && c.C.HasReceiveTick) Call(c, "ReceiveTick", [(double)Step]);
            }
            var rises = new List<Dictionary<(int, int), State>> { Photo() };
            var descends = new List<Dictionary<(int, int), State>>();
            var went = 0;
            var end = shots / fireRate;
            Dictionary<(int, int), State>? one = null;
            Notify("OnStartedShooting");
            for (var i = 1; clock < end - 1e-4f; i++) {
                if (went < shots && clock >= went / fireRate - 1e-4f) {
                    if (went++ == 1) one = Photo();
                    Notify("OnEquippableVFXStateChanged", 5.0);
                    Every("OnShot");
                    Call(new Thing("Eu") { C = Open(fxc) }, "StartEffect", [person, new Thing("Context"), 0.0, true]);
                }
                Um();
                if (i % Each == 0) rises.Add(Photo());
            }
            var full = Photo();
            descends.Add(full);
            Notify("OnStoppedShooting");
            var still = 0;
            for (var i = 1; i <= 15 / Step && still < 2.5f / Step; i++) {
                Um();
                if (i % Each != 0) continue;
                var f = Photo();
                still = f.All(p => descends[^1].TryGetValue(p.Key, out var a) && a.Equal(p.Value)) ? still + Each : 0;
                descends.Add(f);
            }
            foreach (var k in moves.Keys.ToArray()) {
                if (descends.Count > 1 && !(descends[^1].GetValueOrDefault(k) ?? new()).Equal(descends[^2].GetValueOrDefault(k)
                    ?? new()))
                    continue;  // never settles: it is a number that runs by itself (ORA letters), not heat
                var empty = basic.GetValueOrDefault(k) ?? new();
                if (one == null || (one.GetValueOrDefault(k) ?? empty).Equal(full.GetValueOrDefault(k) ?? empty)
                    && (!ofOne.TryGetValue(k, out var only) || only.Equal(now[k]))
                    && !(!(full.GetValueOrDefault(k) ?? empty).Equal(empty)
                    && rises.Skip(rises.Count / 2).All(q => (q.GetValueOrDefault(k) ?? empty).Equal(full.GetValueOrDefault(k)
                    ?? empty))))
                    continue;  /* what fills on the first shot and stays full (Overdrive meter) does not restart from zero on each shot */
                List<State> Only(List<Dictionary<(int, int), State>> l) {
                    var x = l.Select(q => q.GetValueOrDefault(k) ?? empty).ToList();
                    Trim(x);
                    return x;
                }
                r.Add((k.Item1, k.Item2, Only(rises), Only(descends), now[k].Copy(), moves[k]));
            }
            Clear();
        });
        inAction = false;
        placed.Clear();
        foreach (var (c, v) in who.Zip(were)) {
            c.V.Clear();
            foreach (var (k, x) in v) c.V[k] = x;
        }
        listeners.Clear();
        foreach (var (k, v) in heard) listeners[k] = v;
        return r;
    }

    static List<(object? K, object? V)> Pairs(object? m) => (m as Thing)?.V.GetValueOrDefault("pairs") as List<(object? K,
        object? V)> ?? [];
    // Extra pieces the action lights at the start and turns off at the end (title panel on the VCT Classics): outside it they
    // stay hidden.
    readonly HashSet<int> shown = [], shows = [];
    public IEnumerable<int> OnlyInAction => shown.Where(q => !shows.Contains(q));
    public Func<int, int, string?>? Name;  // Name: material (piece, slot) or, with slot -1, the piece's mesh
    readonly List<Thing> eternal = [];  // timelines the permanent effects leave running
    List<Dictionary<string, object?>> beginning = [];  // variables of the permanent effects and of the skin right after equipping
    float dtStep = Step;

    void Walk(float dt) {
        dtStep = dt;
        clock += dt;
        if (waits.Count > 0) {
            List<(float When, Action Does)>? ready = null;
            for (var i = 0; i < waits.Count; i++)
                if (waits[i].When <= clock + 1e-4f) (ready ??= []).Add(waits[i]);
            if (ready != null)
                foreach (var e in ready) {
                    waits.Remove(e);
                    e.Does();
                }
        }
        if (moments.Count > 0)
            foreach (var h in moments.ToArray()) {
                if (h.Stopped || !moments.Contains(h)) continue;
                h.Went += dt;
                if (h.Went < h.Dur - 1e-4f) continue;
                if (h.Loop) h.Went = 0;
                // while it runs, the game still counts it as active (the Evori asks that before going back to its usual face)
                Call(h.Owner, h.F, []);
                if (!h.Loop) moments.Remove(h);
            }
        if (durations.Count > 0) {
            var anyWalking = false;
            for (var i = 0; i < durations.Count; i++)
                if (durations[i].T is { Walks: true }) {
                    anyWalking = true;
                    break;
                }
            if (anyWalking)
                foreach (var t in durations.ToArray())
                    if (t.T is { Walks: true } l) {
                        var before = l.Pos;
                        l.Pos += (l.Recovery ? -dt : dt) * l.Pace;
                        var end = l.Recovery ? l.Pos <= 0 : l.Pos >= l.Dur;
                        if (l.Loop && l.Dur > 0 && end) {
                            l.Pos = l.Recovery ? l.Pos + l.Dur : l.Pos % l.Dur;
                            end = false;
                            before = -1;
                        }
                        l.Pos = Math.Clamp(l.Pos, 0, l.Dur);
                        if (end) l.Walks = false;
                        Update(t, before, l.First);
                        l.First = false;
                        if (end) Call((Thing)t.V["owner"]!, l.Name + "__FinishedFunc", []);
                    }
        }
    }

    void Update(Thing t, float before, bool first) {
        var l = t.T!;
        var d = (Thing)t.V["owner"]!;
        foreach (var (v, f) in l.Spans) {
            var x = f.F(l.Pos);
            d.V[v] = x.Length == 1 ? (double)x[0] : x.Select(q => (double)q).ToArray();
        }
        foreach (var (f, ts) in l.Notices)
            foreach (var a in ts)
                if (l.Recovery ? a < before && a >= l.Pos : (a > before || first && a >= before) && a <= l.Pos)
                    Call(d, f, []);
        Call(d, l.Name + "__UpdateFunc", []);
    }

    // A permanent effect that only acts when something happens (the Overdrive meter goes down by itself, the SplashX water) runs
    // along with the actions. What changes all the time on its own stays out: it is already in Cycle and in Run.
    bool? silent;
    bool tick;

    bool Silent {
        get { if (silent is {} c) return c; tick = living.Any(v => v.C != null && v.C.HasReceiveTick);
            silent = false; silent = Cycle.Count == 0 && (eternal.Count > 0 || tick) && Run().Count == 0; return silent.Value; }
    }

    void Tick() {
        foreach (var c in living)
            if (c.C != null && c.C.HasReceiveTick && c.V.GetValueOrDefault("ticks") is not false)
                Call(c, "ReceiveTick", [(double)Step]);
    }

    object? WasMissing(int q, int l, string n) {
        if (LogicEnv == "4")
            Console.WriteLine($"   MISSED {q}:{l} {n} {Number != null}");
        return Nd;
    }

    Thing? Timeline(Thing player, string name) {
        if (!player.C!.TimelineTemplates.TryGetValue(name, out var t)) return null;
        var l = new Time { Name = name, Dur = t.GetOrDefault("TimelineLength", 5f),
            Loop = t.GetOrDefault<bool>("bLoop") };
        var ult = 0f;
        foreach (var (field, dice, n) in new[] { ("FloatTracks", "CurveFloat", 1), ("VectorTracks", "CurveVector", 3),
            ("LinearColorTracks", "CurveLinearColor", 4), ("EventTracks", "CurveKeys", 0) })
            foreach (var f in t.GetOrDefault<FStructFallback[]>(field, [])) {
                var c = f.GetOrDefault<FPackageIndex>(dice)?.Load();
                if (c == null) continue;
                var k = c.Properties.Where(q => q.Name.Text is "FloatCurve" or "FloatCurves").OrderBy(q => q.ArrayIndex)
                    .Select(q => (q.ArrayIndex, K: Lines.Keys(q.Tag?.GenericValue))).ToArray();
                ult = Math.Max(ult, k.SelectMany(q => q.K).Select(q => q.Time).DefaultIfEmpty(0).Max());
                if (n == 0) {
                    l.Notices.Add((f.GetOrDefault<FName>("FunctionName").Text,
                        [.. k.SelectMany(q => q.K).Select(q => q.Time)]));
                    continue;
                }
                var cs = Enumerable.Range(0, n).Select(i => k.FirstOrDefault(q => q.ArrayIndex == i).K ?? []).ToArray();
                l.Names[f.GetOrDefault<FName>("TrackName").Text] = (f.GetOrDefault<FName>("PropertyName").Text,
                    cs.SelectMany(q => q).Select(q => q.Time).DefaultIfEmpty(0).Max());
                l.Spans.Add((f.GetOrDefault<FName>("PropertyName").Text,
                    new() { N = n, F = x => [.. cs.Select(q => Lines.Curve(q, x))] }));
            }
        if (t.GetOrDefault<FName>("LengthMode").Text.Contains("LastKeyFrame")) {
            l.Dur = ult;
            l.LastKey = true;
        }
        var r = new Thing("Time") { Name = name, T = l };
        r.V["owner"] = player;
        return r;
    }
}
