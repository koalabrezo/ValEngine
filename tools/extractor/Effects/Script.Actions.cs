using CUE4Parse.FileProvider;
using CUE4Parse.UE4.Assets.Exports;
using CUE4Parse.UE4.Assets.Objects;
using CUE4Parse.UE4.Kismet;
using CUE4Parse.UE4.Objects.Core.Math;
using CUE4Parse.UE4.Objects.UObject;

// Playing an action and what it leaves on the materials.
sealed partial class Script {
    // Plays a whole action and returns its laps on each material. When the action rolls (RGX colors), there is one lap for each
    // roll result.
    public (List<Recovery> Laps, int Times) Play(string fxc, float until, bool colors = true, string action = "",
        List<(float T, string Category)>? banners = null, bool layersOnly = false) {
        _ = Silent;
        var r = new List<Recovery>();
        var times = 1;
        playing = action;
        var queued = false;
        var change = new HashSet<string>();
        var stored = Stored();
        Dictionary<(int, int), State>? stayed = null;
        var heard = listeners.ToDictionary(p => p.Key, p => p.Value.ToList());
        Read(() => {
            Loaded.Clear();
            shown.Clear();
            shows.Clear();
            for (var turn = 0; turn < times; turn++) {
                foreach (var k in now.Keys.ToArray())
                    now[k] = queued && stayed!.TryGetValue(k, out var b0) ? b0.Copy() : basic.TryGetValue(k, out var b) ? b.Copy()
                        : new();
                var didSplit = now.ToDictionary(p => p.Key, p => p.Value.Copy());
                cuts.Clear();
                moves.Clear();
                rolls = 0;
                span = last = 0;
                var v = turn;
                luck = n => {
                    last = n;
                    return (v + 1 + rolls++) % n;
                };
                chance = action == Names.Equip ? () => {
                    rolls++;
                    return v == 0 ? .5 : ((v + Rolled / 2) % Rolled + .5) / Rolled;
                } : null;
                placed.Clear();
                inAction = true;
                var player = new Thing("Eu") { C = Open(fxc) };
                waits.Clear();
                durations.Clear();
                moments.Clear();
                clock = 0;
                frame = 0;
                if (turn == 0) Stances.Clear();
                var didStore = turn > 0 ? Stances.ToList() : null;
                foreach (var (tq, cl) in banners ?? []) waits.Add((tq, () => Note(cl, player)));
                var qs = layersOnly ? null : new List<Dictionary<(int, int), State>>();
                Dictionary<(int, int), State>? prevSnap = null;
                void Photo() {
                    if (qs != null) qs.Add(now.ToDictionary(p => p.Key, p => p.Value.Copy()));
                    else prevSnap = now.ToDictionary(p => p.Key, p => p.Value.Copy());
                }
                // Whoever was already listening to the weapon (the ORA permanent effect) reacts to the state change: 2 equipping,
                // 3 inspecting, 5 firing, 6 reloading.
                if (Silent)
                    foreach (var t in eternal) {
                        t.T!.Walks = true;
                        durations.Add(t);
                    }
                Change(action);
                Call(player, "StartEffect", [person, new Thing("Context"), 0.0, true]);
                var pieces = Components(player);
                Spawn();
                if (durations.Any(t => t.T!.Walks))
                    /* the game already shows the curve's first value on the frame the action starts; going gradually from the idle value to it gave a flash that does not exist (Mystbloom flowers) */
                    Walk(1e-3f);
                Photo();
                /* effects that act on every frame (the music on the Champions 2022 logo) or on a repeating clock also run, until they stay still for 3 s */
                var max = (int)(Math.Min(until, 15) / Step);
                var ticks = player.C != null && player.C.HasReceiveTick;
                var still = 0;
                while (frame < max && (waits.Count > 0 || moments.Any(h => !h.Loop && !h.Stopped)
                    || durations.Any(t => t.T!.Walks && !eternal.Contains(t))
                    || (Silent && (eternal.Count > 0 || tick) || ticks && player.V.GetValueOrDefault("ticks") is not false
                    || moments.Any(h => h.Loop && !h.Stopped)) && still < (ticks ? 3 : 1) / Step)) {
                    frame++;
                    Walk(Step);
                    if (Silent) Tick();
                    if (ticks && player.V.GetValueOrDefault("ticks") is not false) Call(player, "ReceiveTick", [(double)Step]);
                    if (qs != null) {
                        Photo();
                        still = qs[^1].All(p => qs[^2].TryGetValue(p.Key, out var a) && a.Equal(p.Value)) ? still + 1 : 0;
                    } else {
                        var same = now.All(p => prevSnap!.TryGetValue(p.Key, out var a) && a.Equal(p.Value));
                        if (same) still++;
                        else {
                            still = 0;
                            prevSnap = now.ToDictionary(p => p.Key, p => p.Value.Copy());
                        }
                    }
                }
                foreach (var t in eternal) {
                    t.T!.Walks = false;
                    durations.Remove(t);
                }
                var loop = durations.Any(t => t.T!.Walks && t.T.Loop);
                var beforeEnd = Stances.Count;
                Call(player, "StopEffect", [0.0]);
                foreach (var c in pieces) Call(c, "StopEffect", [0.0]);
                if (loop)
                    foreach (var t in durations) t.T!.Walks = false;
                waits.Clear();
                moments.Clear();
                var ss = layersOnly ? null : new List<Dictionary<(int, int), State>>();
                for (var i = 0; i < 120 && durations.Any(t => t.T!.Walks); i++) {
                    Walk(Step);
                    ss?.Add(now.ToDictionary(p => p.Key, p => p.Value.Copy()));
                }
                if (didStore != null) {
                    Stances.Clear();
                    Stances.AddRange(didStore);
                }
                if (layersOnly) continue;
                if (colors && turn == 0 && span > 1 && cuts.Count > 0) times = Math.Min(span, 6);
                if (action == Names.Equip && !colors && turn == 0 && rolls > 0)
                    times = Rolled;  // the BlastX paper: color and logo rolled when drawing, and gold 5% of the time
                // The skin stored another number when inspecting: the next inspection starts from it. Plays again until it
                // returns to the start, and the laps come out in line, without a roll.
                if (colors && action == Names.Inspect && (times == 1 || onPlayer.Count > 0) && !queued)
                    foreach (var k in Stored().Keys) stored.TryAdd(k, 0);
                if (colors && action == Names.Inspect && (times == 1 || onPlayer.Count > 0) && !queued
                    && Stored().Any(p => stored.TryGetValue(p.Key, out var g0) && g0 != p.Value)) {
                    queued = true;
                    times = 9;
                }
                if (queued) {
                    stayed = now.ToDictionary(p => p.Key, p => p.Value.Copy());
                    if (turn == 0)
                        foreach (var (k, x) in Stored())
                            if (stored.TryGetValue(k, out var g0) && g0 != x) change.Add(k);
                    var has = Stored();
                    var returned = change.Any(k => has[k] == stored[k]);
                    foreach (var k in now.Keys) {
                        var from = didSplit.GetValueOrDefault(k) ?? new();
                        foreach (var (n, x) in now[k].E)
                            if ((from.E.TryGetValue(n, out var x0) ? x0 : Number?.Invoke(k.Item1, k.Item2, n)) is {} y0
                                && y0 != x) {
                                var i = qs!.FindIndex(q => q.GetValueOrDefault(k) is {} e && e.E.TryGetValue(n, out var z)
                                    && z == x);
                                if (i > 0) cuts[k] = Math.Min(cuts.GetValueOrDefault(k, i), i);
                                Queued.Add((k.Item1, k.Item2, n));
                            }
                    }
                    if (returned) times = turn + 1;
                }
                foreach (var k in now.Keys) {
                    var empty = basic.GetValueOrDefault(k) ?? new();
                    var l = qs!.Select(q => q.GetValueOrDefault(k) ?? empty).ToList();
                    Trim(l);
                    var fi = now[k];
                    var s = ss!.Select(q => q.GetValueOrDefault(k) ?? empty).ToList();
                    while (s.Count > 0 && s[^1].Equal(fi)) s.RemoveAt(s.Count - 1);
                    if (l.All(x => x.Equal(empty)) && fi.Equal(empty) && s.Count == 0 && !moves.ContainsKey(k))
                        continue;
                    r.Add(new(k.Item1, k.Item2, turn, l, colors ? cuts.GetValueOrDefault(k, -1) : -1, fi.Copy(), s,
                        moves.GetValueOrDefault(k) ?? new()));
                }
            }
            if (queued) {
                if (times == 9 || Queued.Count == 0) {
                    r.RemoveAll(x => x.Turn > 0);
                    r = [.. r.Select(x => x with { Cuts = -1 })];
                    Queued.Clear();
                    times = 1;
                }
                foreach (var (k, x) in stored) skin.V[k] = x;
                onPlayer.Clear();
            }
            chance = null;
            static bool AreEqual2(Recovery a, Recovery b) => a.Frames.Count == b.Frames.Count && a.End.Equal(b.End)
                && a.Frames.Zip(b.Frames).All(z => z.First.Equal(z.Second));
            // What was rolled was something else, such as a sound: the materials do the same in every lap.
            if (colors && !queued && times > 1 && r.GroupBy(x => (x.Who, x.Place)).All(g => g.Count() == times
                && g.All(x => AreEqual2(x, g.First())))) {
                r = [.. r.Where(x => x.Turn == 0).Select(x => x with { Cuts = -1 })];
                times = 1;
            }
            if (times == Rolled) {
                foreach (var g in r.GroupBy(x => (x.Who, x.Place)).ToArray())
                    if (g.Count() < Rolled || g.All(x => AreEqual2(x, g.First())))
                        r.RemoveAll(x => x.Turn > 0 && (x.Who, x.Place) == g.Key);
                if (r.All(x => x.Turn == 0)) times = 1;
            }
        });
        inAction = false;
        placed.Clear();
        listeners.Clear();
        foreach (var (k, v) in heard) listeners[k] = v;
        return (r, queued && times > 1 ? -times : times);
    }

    public readonly HashSet<(int Who, int Place, string Name)> Queued = [];  // numbers each inspection leaves one step ahead
    // Effects the skin turns on when equipping (RGX counter): what they leave in the materials becomes the weapon's normal.
    // Global values: a number several materials and particles of the skin use at the same time. Here the owner is -1 and the slot
    // is the collection.
    public readonly List<string> Globals = [];
    public Func<int, int, string, float?>? Number;
    public Func<int, int, string, FLinearColor?>? Color;

    int Global(object? c) {
        if (c is not Thing { Type: "File", Name: {} n }) return -1;
        n = n[(n.LastIndexOf('/') + 1)..].Split('.')[0];
        var i = Globals.IndexOf(n);
        if (i < 0) {
            i = Globals.Count;
            Globals.Add(n);
        }
        return i;
    }

    // The values stay as the action left them: the next actions start from them, as in the game.
    public void Steady(Recovery v) { if (v.Who < 100) basic[(v.Who, v.Place)] = v.End.Copy(); }

    public IReadOnlyDictionary<(int, int), State> Equip(IEnumerable<string> fxcs) {
        Read(() => {
            luck = _ => 0;
            waits.Clear();
            durations.Clear();
            foreach (var f in fxcs.Concat(On).Distinct().ToArray()) {
                var player = new Thing("Eu") { C = Open(f) };
                living.Add(player);
                Call(player, "StartEffect", [person, ofPerson.Contains(f) ? person : new Thing("Context"), 0.0, true]);
                Spawn();
                Walk(.5f);
                Walk(2.5f);
            }
            Notify("Comp_FXC_Game_Event_InitEffect");
            for (var i = 0; i < 120; i++) Walk(Step);
            eternal.AddRange(durations.Where(t => t.T is { Walks: true, Loop: true } && !eternal.Contains(t)));
            if (LogicEnv != null) {
                foreach (var t in durations.Where(t => t.T!.Walks))
                    Console.WriteLine(
                        $"RUNNING line {t.Name} lasts {t.T!.Dur} pace {t.T.Pace} loop {t.T.Loop} de {((Thing)t.V["owner"]!).C?.Names.First()}");
                Console.WriteLine($"RUNNING {waits.Count} waits, {moments.Count(h => h.Loop)} despertadores");
                foreach (var v in living)
                    if (v.C != null && v.C.HasReceiveTick)
                        Console.WriteLine("RUNNING every frame " + v.C.Names.First());
            }
            foreach (var (k, v) in now)
                if (v.E.Count + v.C.Count > 0) basic[k] = v.Copy();
            Save();
            foreach (var (k, v) in basic) now[k] = v.Copy();
            waits.Clear();
            durations.Clear();
            moments.Clear();
            beginning = [.. living.Append(skin).Select(c => new Dictionary<string,
                object?>(c.V, StringComparer.OrdinalIgnoreCase))];
        });
        cleared = [.. visible.Where(v => !v.Value).Select(v => v.Key)];
        return basic;
    }

    // What the permanent effect repeats by itself in the materials and global values (the Champions 2024 laser, the Ayakashi
    // eyes): a whole cycle, frame by frame. It runs all the time, outside the actions.
    public readonly List<(int Who, int Place, List<State> Frames, State Moves)> Cycle = [];

    void Save() {
        const int N = 1500;
        var tick = living.Where(v => v.C != null && v.C.HasReceiveTick).ToArray();
        var f = new Dictionary<(int Q, int L, string N, int K), float[]>();
        for (var i = 0; i < N; i++) {
            Walk(Step);
            foreach (var c in tick) Call(c, "ReceiveTick", [(double)Step]);
            if (i == 60 && f.Values.All(v => v.Skip(1).Take(60).All(x => x == v[0])) && !durations.Any(t => t.T!.Walks)
                && waits.Count == 0 && !moments.Any(h => h.Loop))
                return;
            foreach (var ((q, l), e) in now)
                if (q < 100) {
                    void Um(string n, int k, float v) {
                        if (!f.TryGetValue((q, l, n, k), out var a)) {
                            f[(q, l, n, k)] = a = new float[N];
                            Array.Fill(a, v, 0, i);
                        }
                        a[i] = v;
                    }
                    foreach (var (n, v) in e.E) Um(n, -1, v);
                    foreach (var (n, v) in e.C) {
                        Um(n, 0, v.R);
                        Um(n, 1, v.G);
                        Um(n, 2, v.B);
                        Um(n, 3, v.A);
                    }
                }
        }
        // Keeps what still changes in the second half, except what only moves in a straight line (Run).
        var gap = f.Where(p => {
            var a = p.Value;
            var (mi, ma) = (a.Skip(N / 2).Min(), a.Skip(N / 2).Max());
            if (!(ma - mi > 1e-4f)) return false;
            var d = a[N / 2 + 1] - a[N / 2];
            for (var i = N / 2 + 1; i + 1 < N; i++)
                if (MathF.Abs(a[i + 1] - a[i] - d) > 1e-3f * (ma - mi)) return true;
            return false;
        }).ToArray();
        if (gap.Length == 0) return;
        var start = N / 3;
        var recovery = N - start;
        var spans = new float[gap.Length];
        for (var gi = 0; gi < gap.Length; gi++) {
            var a = gap[gi].Value;
            float mn = a[start], mx = a[start];
            for (var i = start + 1; i < N; i++) {
                if (a[i] < mn) mn = a[i];
                if (a[i] > mx) mx = a[i];
            }
            spans[gi] = mx - mn;
        }
        for (var k = 3; k <= (N - start) * 2 / 3; k++) {
            var ok = true;
            var limit = (N - start - k) / 40;
            for (var gi = 0; gi < gap.Length; gi++) {
                var a = gap[gi].Value;
                var tol = .04f * spans[gi];
                var bad = 0;
                for (var i = start; i + k < N; i++)
                    if (MathF.Abs(a[i] - a[i + k]) > tol && ++bad > limit) {
                        ok = false;
                        break;
                    }
                if (!ok) break;
            }
            if (ok) {
                recovery = k;
                break;
            }
        }
        foreach (var g in gap.GroupBy(p => (p.Key.Q, p.Key.L))) {
            var moves = new State();
            var qs = Enumerable.Range(0, recovery + 1).Select(i => {
                var e = basic.TryGetValue(g.Key, out var b) ? b.Copy() : new State();
                foreach (var n in g.GroupBy(p => p.Key.N)) {
                    var j = start + i % recovery;
                    if (n.First().Key.K < 0) e.E[n.Key] = n.First().Value[j];
                    else {
                        float C(int k) => f[(g.Key.Q, g.Key.L, n.Key, k)][j];
                        e.C[n.Key] = new FLinearColor(C(0), C(1), C(2), C(3));
                    }
                }
                return e;
            }).ToList();
            foreach (var n in g) {
                if (n.Key.K < 0) moves.E[n.Key.N] = 0;
                else moves.C[n.Key.N] = default;
            }
            Cycle.Add((g.Key.Q, g.Key.L, qs, moves));
        }
    }

    // Numbers the permanent effect pushes on every frame (the text running on the ORA screen): how much each one moves per
    // second, measured by calling its logic. Only those that move in a straight line.
    public Dictionary<(int, int), State> Run() {
        var r = new Dictionary<(int, int), State>();
        Read(() => {
            foreach (var player in living)
                if (player.C != null && player.C.HasReceiveTick) {
                    var photos = new List<Dictionary<(int, int), State>>();
                    for (var i = 0; i < 4; i++) {
                        Call(player, "ReceiveTick", [.05]);
                        photos.Add(now.ToDictionary(p => p.Key, p => p.Value.Copy()));
                    }
                    foreach (var (k, e) in photos[3])
                        foreach (var (n, v) in e.E)
                            if (photos[1].GetValueOrDefault(k)?.E.TryGetValue(n, out var a) == true
                                && photos[2].GetValueOrDefault(k)?.E.TryGetValue(n, out var b) == true && MathF.Abs(b - a) > 1e-7f
                                && MathF.Abs((v - b) - (b - a)) < 1e-4f + .01f * MathF.Abs(b - a)) {
                                if (!r.TryGetValue(k, out var z)) r[k] = z = new();
                                z.E[n] = (b - a) / .05f;
                            }
                }
        });
        return r;
    }
}
