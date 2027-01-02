using System.Numerics;
using System.Runtime.InteropServices;
using System.Text;
using CUE4Parse.FileProvider;
using CUE4Parse.UE4.Assets;
using CUE4Parse.UE4.Assets.Exports;
using CUE4Parse.UE4.Assets.Exports.Animation;
using CUE4Parse.UE4.Assets.Exports.Animation.ACL;
using CUE4Parse.UE4.Assets.Exports.SkeletalMesh;
using CUE4Parse.UE4.Assets.Exports.StaticMesh;
using CUE4Parse.UE4.Assets.Objects;
using CUE4Parse.UE4.Objects.UObject;
using CUE4Parse.UE4.Objects.Core.Math;
using CUE4Parse.UE4.Objects.Meshes;

// Colors and glows that the effects put on the materials, and when.
sealed partial class Weapon {
    void Material(string name, ulong type = Paints.WithBones, Swap? swap = null, bool rigid = false) {
        paths.Add(name);
        allReady.Add(mats.Read(name));
        Paint? p = null;
        try { p = original.Read(name, type, swap, rigid); } catch (Exception e) {
            Log.Step("Notice", $"original paint not read, ours stays: {Brief(name)}: {e.Message}");
        }
        paints.Add(p);
    }

    // Materials of the weapon (1) and of the magazine (2) by the slot they occupy in the model; that is how effects refer to
    // them.
    int who;
    readonly List<(int Who, int Place, int Mat)> owners = [];
    // A material that changes during an action, with its math already computed at each time step. Turn: which roll result (RGX
    // colors). Cut: frame where the new color enters. End: how it is left afterwards.
    // Where: 0 = numbers of the material; 1 onwards = set of global values it uses
    sealed record Glow(string Action, int Mat, int Turn, int Times, int Cuts, List<float[]> Frames, float[] End, int Where = 0,
        List<float[]>? Output = null, bool[]? Moves = null, int Each = 1) {
        public bool[]? Whole;  // numbers that jump from one value to the next, without passing through the middle
    }

    // Digits (the Overdrive speedometer) only take whole values. The screen's math turns a value in between into scrambled numbers.
    static bool[]? OnlyWhole(Func<Dictionary<string, float>, Dictionary<string, FLinearColor>, float[]> f, State m,
        IEnumerable<State> frames) {
        var l = frames.ToArray();
        bool Digit(string k) {
            var v = l.Where(e => e.E.ContainsKey(k)).Select(e => e.E[k]).Distinct().ToArray();
            // the same for the quarters that pick a drawing in a sheet of four (the Evori eyes and mouth)
            return v.Length > 2 && v.All(x => x == MathF.Round(x))
                || v.All(x => x * 4 == MathF.Round(x * 4)) && v.Any(x => x != MathF.Round(x));
        }
        var digits = m.E.Keys.Where(Digit).ToArray();
        if (digits.Length == 0) return null;
        State only = m.Copy(), rest = m.Copy();
        foreach (var k in m.E.Keys) (digits.Contains(k) ? rest : only).E.Remove(k);
        only.C.Clear();
        bool[] of = Moved(f, only, l), others = Moved(f, rest, l);
        if (Environment.GetEnvironmentVariable("EXTRACTOR_VALUES") != null)
            // study: which numbers the digits and the other parameters move
            Console.WriteLine($"   WHOLE {string.Join(" ", digits)}: {string.Join(" ", of.Select((x, i) => x || others[i]
                ? $"{i}:{(x ? "d" : "")}{(others[i] ? "o" : "")}" : "").Where(x => x != ""))}");
        return [.. of.Zip(others, (a, b) => a && !b)];
    }

    // Which numbers the action writes: those that move when the parameters it touched change value. The others stay as the
    // previous action left them, as in the game.
    static bool[] Moved(Func<Dictionary<string, float>, Dictionary<string, FLinearColor>, float[]> f, State m,
        IEnumerable<State>? frames = null) {
        var a = f(m.E, m.C);
        var r = new bool[a.Length];
        foreach (var (times, sum) in new[] { (1f, .37f), (.31f, .11f), (-1.7f, 2.3f) }) {
            var e = m.Copy();
            foreach (var k in e.E.Keys.ToArray()) e.E[k] = e.E[k] * times + sum;
            foreach (var k in e.C.Keys.ToArray()) {
                var c = e.C[k];
                e.C[k] = new(c.R * times + sum, c.G * times + sum * 1.1f, c.B * times + sum * 1.2f, c.A * times + sum * 1.3f);
            }
            var b = f(e.E, e.C);
            for (var i = 0; i < r.Length; i++) r[i] |= !a[i].Equals(b[i]);
        }
        // what only changes past a certain value, such as the tens of a counter, shows up with the values the action really uses
        foreach (var q in frames ?? []) {
            var e = m.Copy();
            foreach (var k in e.E.Keys.ToArray())
                if (q.E.TryGetValue(k, out var x)) e.E[k] = x;
            foreach (var k in e.C.Keys.ToArray())
                if (q.C.TryGetValue(k, out var x)) e.C[k] = x;
            var b = f(e.E, e.C);
            for (var i = 0; i < r.Length; i++) r[i] |= !a[i].Equals(b[i]);
        }
        return r;
    }

    readonly List<Glow> glows = [];
    const float Step = Script.Step;

    // Fallback: loose timelines, for the effect whose logic did not run.
    void LooseSet(string action, List<Change> l) {
        foreach (var g in l.GroupBy(m => (m.Who, m.Material)))
            foreach (var a in owners.Where(d => d.Who == g.Key.Who && d.Place == g.Key.Material)) {
                if (paints[a.Mat]?.Rebuild is not {} f) continue;
                var q = Math.Clamp((int)MathF.Ceiling(g.Max(m => m.Duration) / Step) + 1, 1, 600);
                glows.Add(new(action, a.Mat, 0, 1, -1, [.. Enumerable.Range(0, q).Select(k => {
                    var e = new State();
                    foreach (var m in g) {
                        var v = m.Value(k * Step);
                        if (m.Color)
                            e.C[m.Parameter] = new(v[0], v.ElementAtOrDefault(1), v.ElementAtOrDefault(2),
                                v.Length > 3 ? v[3] : 1);
                        else e.E[m.Parameter] = v[0];
                    }
                    return f(e.E, e.C);
                })], paints[a.Mat]!.Stats));
            }
    }

    // Where the logic reads the current value of a material number before anyone touches it. Must be connected before equipping:
    // the permanent effect already reads it (SplashX meter).
    List<string> extraNames = [];  // mesh of each extra piece

    void Bind(Script ro, List<(int Who, int Place, int Mat)> owners) {
        Paint? From(int q, int l) => owners.Where(d => d.Who == q && d.Place == l).Select(d => paints[d.Mat])
            .FirstOrDefault(p => p != null);
        float[]? G(int l) => original.Owners.LastOrDefault(x => x.Value.Name == ro.Globals[l]).Key;
        ro.Places = (q, l) => owners.Any(d => d.Who == q && d.Place == l);
        ro.Name = (q, l) => q < 10 ? owners.Where(d => d.Who == q && d.Place == l).Select(d => Brief(paths[d.Mat]))
            .FirstOrDefault() : l < 0 ? extraNames.ElementAtOrDefault(q - 10) : owners.Where(d => d.Who == q && d.Place == l)
            .Select(d => Brief(paths[d.Mat])).FirstOrDefault();
        ro.Number = (q, l, n) => q == -1 ? G(l) is {} g ? original.Owners[g].Number(g, n) : null : From(q, l)?.Number?.Invoke(n);
        ro.Color = (q, l, n) => q == -1 ? G(l) is {} g ? original.Owners[g].Color(g, n) : null : From(q, l)?.Color?.Invoke(n);
    }

    // Numbers of the materials that the animations of the weapon itself move: a montage curve with the name of the parameter, which
    // the game hands to the material by itself (which side of the Champions 2026 fan is lit, the Rose claws). Before ReadGlows: the
    // value at rest, the one the equip ends with, becomes the material's own.
    void MoveByCurves(IEnumerable<(string Name, string Montage)> montages, List<(int Who, int Place, int Mat)> owners) {
        var all = new List<(string Action, string Number, CUE4Parse.UE4.Objects.Engine.Curves.FRichCurveKey[] Keys)>();
        foreach (var (name, file) in montages)
            if (game.LoadPackage(file).GetExports().FirstOrDefault(e => e.ExportType == "AnimMontage") is {} m)
                foreach (var c in m.GetOrDefault<FStructFallback>("RawCurveData")?.GetOrDefault<FStructFallback[]>("FloatCurves", [])
                    ?? [])
                    if (c.GetOrDefault<FName>("CurveName").Text is var n && n.StartsWith("MaterialCurve")
                        && c.GetOrDefault<FStructFallback>("FloatCurve")
                        ?.GetOrDefault<CUE4Parse.UE4.Objects.Engine.Curves.FRichCurveKey[]>("Keys", []) is { Length: > 0 } k)
                        all.Add((name, n, k));
        static float At(CUE4Parse.UE4.Objects.Engine.Curves.FRichCurveKey[] k, float t) {
            var i = Array.FindLastIndex(k, x => x.Time <= t);
            if (i < 0) return k[0].Value;
            if (i + 1 >= k.Length) return k[^1].Value;
            return k[i].Value + (k[i + 1].Value - k[i].Value) * (t - k[i].Time) / (k[i + 1].Time - k[i].Time);
        }
        if (all.Count == 0) return;
        var rest = all.OrderBy(x => x.Action == Names.Equip ? 0 : 1).GroupBy(x => x.Number)
            .ToDictionary(g => g.Key, g => g.First().Keys[^1].Value);
        foreach (var mat in owners.Select(o => o.Mat).Distinct()) {
            if (paints[mat] is not { Rebuild: {} old } p) continue;
            var its = rest.Where(x => p.Number?.Invoke(x.Key) != null).ToDictionary();
            if (its.Count == 0) continue;
            float[] F(Dictionary<string, float> e, Dictionary<string, FLinearColor> c) {
                var with = new Dictionary<string, float>(its);
                foreach (var (k, v) in e) with[k] = v;
                return old(with, c);
            }
            paints[mat] = p with { Rebuild = F, Stats = F([], []) };
            foreach (var g in all.Where(x => its.ContainsKey(x.Number)).GroupBy(x => x.Action)) {
                var frames = Enumerable.Range(0, (int)MathF.Ceiling(g.Max(x => x.Keys[^1].Time) / Step) + 2).Select(q => {
                    var e = new State();
                    foreach (var x in g) e.E[x.Number] = At(x.Keys, q * Step);
                    return e;
                }).ToArray();
                glows.Add(new(g.Key, mat, 0, 1, -1, [.. frames.Select(e => F(e.E, e.C))], F([], []), 0, null, Moved(F, frames[0], frames)));
            }
            Log.Step("Material moved by the animation", $"{Brief(paths[mat])}: {string.Join(" ", its.Select(x => $"{x.Key} rests at {x.Value}"))}");
        }
    }

    void ReadGlows(Script ro, Dictionary<string, string> effects, IEnumerable<string> always,
        List<(int Who, int Place, int Mat)> owners, bool only =
        false, int state = 0) // only: one of the skin's other states; the global values were already read
        {
        Paint? From(int q, int l) => owners.Where(d => d.Who == q && d.Place == l).Select(d => paints[d.Mat])
            .FirstOrDefault(p => p != null);
        var globals = original.Owners.GroupBy(x => x.Value.Name).ToDictionary(g => g.Key, g => g.Last().Key);
        ro.Number = (q, l, n) => q == -1 ? globals.TryGetValue(ro.Globals[l], out var g) ? original.Owners[g].Number(g, n) : null
            : From(q, l)?.Number?.Invoke(n);
        ro.Color = (q, l, n) => q == -1 ? globals.TryGetValue(ro.Globals[l], out var g) ? original.Owners[g].Color(g, n) : null
            : From(q, l)?.Color?.Invoke(n);
        // Permanently replaces a set of global values in all the materials that use it.
        void Fix(string name, State e) {
            if (!globals.TryGetValue(name, out var g)) return;
            var holder = original.Owners[g];
            var isNew = holder.Rebuild(g, e.E, e.C);
            original.Owners[isNew] = holder;
            globals[name] = isNew;
            for (var m = 0; m < paints.Count; m++)
                if (paints[m] is {} p && p.Globals.Contains(g))
                    paints[m] = p with { Globals = [.. p.Globals.Select(x => ReferenceEquals(x, g) ? isNew : x)] };
        }
        var count = new HashSet<int>();
        foreach (var ((q, l), e) in ro.Equip(always))
            if (q == -1) {
                if (!only) Fix(ro.Globals[l], e);
            } else
                foreach (var d in owners.Where(d => d.Who == q && d.Place == l))
                    if (paints[d.Mat] is { Rebuild: {} f } p) {
                        paints[d.Mat] = p with { Stats = f(e.E, e.C) };
                        if (e.E.ContainsKey("KillCounter_Units")) {
                            count.Add(d.Mat);
                            glows.Add(new(Names.KillCount, d.Mat, 0, 1, -1, [.. Enumerable.Range(0, 100).Select(k => {
                                var c = e.Copy();
                                c.E["KillCounter_Units"] = k;
                                return f(c.E, c.C);
                            })], f(e.E, e.C)));
                        }
                    }
        // Permanent effect cycles: they play all the time, and the actions only write over what they touch themselves.
        foreach (var (q, l, qs, moves) in ro.Cycle) {
            if (q == -1) {
                if (!only && globals.TryGetValue(ro.Globals[l], out var g))
                    for (var m = 0; m < paints.Count; m++)
                        if (paints[m]?.Globals.IndexOf(g) is >= 0 and var k) {
                            glows.Add(new(Names.Loop, m, 0, 1, -1, [.. qs.Select(e => original.Owners[g].Rebuild(g, e.E, e.C))],
                                original.Owners[g].Rebuild(g, new(), new()), k + 1, null,
                                Moved((a, b) => original.Owners[g].Rebuild(g, a, b), moves)));
                        }
            } else
                foreach (var d in owners.Where(d => d.Who == q && d.Place == l))
                    if (paints[d.Mat] is { Rebuild: {} f } p)
                        glows.Add(new(Names.Loop, d.Mat, 0, 1, -1, [.. qs.Select(e => f(e.E, e.C))], p.Stats, 0, null,
                            Moved(f, moves)));
            if (!only)
                Log.Step("Permanent effect loop",
                    $"{(q == -1 ? ro.Globals[l] : $"{q}:{l}")} {(qs.Count - 1) * Step:0.0}s: {string.Join(", ", moves.E.Keys.Concat(moves.C.Keys))}");
        }
        var ofOne = new Dictionary<(int, int), State>();  // where each material stops after a single shot
        // The color rolled on inspection stays on the weapon. The other actions only touch the intensity, but the material joins
        // color and intensity into a single number: each one is recorded in all colors.
        var raw = new List<(Glow B, Recovery V, Func<Dictionary<string, float>, Dictionary<string, FLinearColor>, float[]> F)>();
        var ofInspect = new List<Recovery>();
        // The number the inspection leaves one step ahead (the Bolt color) only changes in it. The other actions write again what
        // is already on the weapon: if recorded, the factory color would return.
        var rebuild = new List<(Glow B, Func<bool[]?> Moves)>();
        State NoQueue(Recovery v) {
            var e = v.Moves.Copy();
            foreach (var k in ro.Queued)
                if (k.Who == v.Who && k.Place == v.Place) e.E.Remove(k.Name);
            return e;
        }
        var lines = new Lines(game);
        foreach (var (name, fxc) in Actions().OrderBy(a => a.Name == Names.Equip ? 0 : 1))
            if (effects.GetValueOrDefault(Brief(fxc)) is {} swap) {
                var before = glows.Count;
                ro.Meter = Meter(name);
                try {
                    // only the inspection rolls a color
                    var (vs, n) = ro.Play(swap, name == Names.Inspect ? 15 : name.StartsWith(Names.Shoot) ? 3 : 7,
                        name == Names.Inspect, name, notifiesOf.GetValueOrDefault(name));
                    if (ro.PlayerColor != null)
                        // the level 1 effect locks the sight to the factory color; at the top level it changes with the weapon
                        // (as reported by a player)
                        vs = [.. vs.Where(v => !(v.Who == 3 && v.Moves.E.ContainsKey("StaticLUT")))];
                    if (!only || ro.PerKill) Placed(ro, name, vs, owners, ro.PerKill ? state : -1);
                    // What the equip effect leaves on the weapon is its normal from then on: the other actions start from it, as
                    // in the game. Without this each reload and each inspection started from the factory weapon, and the lights
                    // went off and on.
                    if (name == Names.Equip)
                        foreach (var v in vs.Where(v => v.Turn == 0 && v.Who is >= 0 and < 100)) {
                            ro.Steady(v);
                            foreach (var d in owners.Where(d => d.Who == v.Who && d.Place == v.Place))
                                if (paints[d.Mat] is { Rebuild: {} f0 } p0)
                                    paints[d.Mat] = p0 with { Stats = f0(v.End.E, v.End.C) };
                        }
                    if (Environment.GetEnvironmentVariable("EXTRACTOR_LOGIC") != null)
                        foreach (var v in vs)
                            // study
                            Console.WriteLine(
                                $"   RETURN {name} who {v.Who} place {v.Place}{(v.Who == -1 && v.Place >= 0 && v.Place < ro.Globals.Count ? " " + ro.Globals[v.Place] : "")} turn {v.Turn} frames {v.Frames.Count} moves {string.Join(" ", v.Moves.E.Keys.Concat(v.Moves.C.Keys))} end {string.Join(" ", v.End.E.Select(x => $"{x.Key}={x.Value:0.##}"))} {string.Join(" ", v.End.C.Select(x => $"{x.Key}={x.Value}"))}");
                    if (Environment.GetEnvironmentVariable("EXTRACTOR_VALUES") is {} wanted)
                        // study: a parameter frame by frame
                        foreach (var v in vs.Where(v => v.Moves.E.ContainsKey(wanted)))
                            Console.WriteLine($"   VALUES {name} who {v.Who} place {v.Place} {string.Join(" ",
                                v.Frames.Select(f => f.E.TryGetValue(wanted, out var y) ? $"{y:0.##}" : "-"))}");
                    if (Environment.GetEnvironmentVariable("EXTRACTOR_JUMPS") != null && !only) {
                        // study: where a number jumps from one frame to another
                        var du = ro.Duration(swap);
                        foreach (var v in vs.Where(v => v.Turn == 0))
                            foreach (var k in v.Moves.E.Keys) {
                                float X(State e) => e.E.TryGetValue(k, out var x) ? x : ro.Number(v.Who, v.Place, k) ?? float.NaN;
                                var y = v.Frames.Select(X).ToArray();
                                Console.WriteLine(
                                    $"JUMP\t{Brief(swap)}\t{name}\t{(du.Once ? "umavez" : "para")} life {du.Life:0.##} tail {du.Tail:0.##}\t{v.Who}:{v.Place} {k}{(ro.Loaded.Contains(k) ? " READ" : "")}\tparado {y[0]:0.##} begins {y.ElementAtOrDefault(1):0.##} span {y.Min():0.##}..{y.Max():0.##} latest {y[^1]:0.##} em {(y.Length - 1) * Step:0.00}s output {v.Output.Count} end {X(v.End):0.##}");
                            }
                    }
                    if (!only)
                        foreach (var d in owners.Where(d => d.Who >= 10 && ro.OnlyInAction.Contains(d.Who))) {
                            if (!remap.Contains(("", -1, 0, 0, d.Mat, -1))) {
                                remap.Insert(0, ("", -1, 0, 0, d.Mat, -1));
                                Log.Step("Part shown only during an action", $"{name}: {Brief(paths[d.Mat])}");
                            }
                            remap.Add((name, -1, 0, 0, d.Mat, d.Mat));
                        }
                    if (name == Names.Shoot)
                        foreach (var v in vs) ofOne.TryAdd((v.Who, v.Place), v.End);
                    if (!only)
                        foreach (var v in vs.Where(v => v.Who == -1 && v.Place >= 0 && (v.Turn == 0 || n < 0))) {
                            var beforeIt = glows.Count;
                            if (name == Names.Equip) {
                                ro.Steady(v);
                                Fix(ro.Globals[v.Place], v.End);
                            }
                            if (globals.TryGetValue(ro.Globals[v.Place], out var g))
                                for (var m = 0; m < paints.Count; m++)
                                    if (paints[m]?.Globals.IndexOf(g) is >= 0 and var k)
                                        glows.Add(new(name, m, v.Turn, n < 0 ? n : 1, n < 0 ? v.Cuts : -1,
                                            [.. v.Frames.Select(e => original.Owners[g].Rebuild(g, e.E, e.C))],
                                            original.Owners[g].Rebuild(g, v.End.E, v.End.C), k + 1,
                                            [.. v.Output.Select(e => original.Owners[g].Rebuild(g, e.E, e.C))],
                                            Moved((a, b) => original.Owners[g].Rebuild(g, a, b), v.Moves)));
                            if (name != Names.Inspect && globals.TryGetValue(ro.Globals[v.Place], out var g1))
                                foreach (var b in glows.Skip(beforeIt))
                                    rebuild.Add((b, () => Moved((a, c) => original.Owners[g1].Rebuild(g1, a, c), NoQueue(v))));
                        }
                    // Skin that changes variant (ORA): inspecting moves to the next. The lap starts with the exit of the old
                    // variant; from there on, the new one makes its entrance, the same as on equip.
                    if (ro.PerKill && name == Names.Inspect && vs.Any(v => v.Moves.E.ContainsKey("MG_ReverseTransition"))) {
                        foreach (var v in vs.Where(v => v.Moves.E.ContainsKey("MG_ReverseTransition")))
                            foreach (var d in owners.Where(d => d.Who == v.Who && d.Place == v.Place))
                                if (paints[d.Mat]?.Rebuild is {} f
                                    && glows.FirstOrDefault(b => b.Action == Names.Equip && b.Mat == d.Mat
                                    && b.Where == 0) is {} enters) {
                                    // each weapon has its own time to undo the old variant: the value returns to 0 when it ends
                                    var undone = v.Frames.Select(e => e.E.GetValueOrDefault("MG_ReverseTransition")).ToArray();
                                    var cut = Enumerable.Range(1, undone.Length - 1).FirstOrDefault(i => undone[i] == 0
                                        && undone[i - 1] > .5f, 20);
                                    // the first frame of the entrance is from before the logic writes anything
                                    glows.Add(new(Names.VariantSwap, d.Mat, 0, 1, cut, [.. v.Frames.Take(cut).Select(e => f(e.E, e.C)),
                                        .. enters.Frames.Skip(1)], enters.End, 0, null, Moved(f, v.Moves)));
                                }
                        vs = [.. vs.Where(v => !v.Moves.E.ContainsKey("MG_ReverseTransition"))];
                    }
                    if (ro.States > 1)
                        // the screen color already comes in each variant's copy
                        vs = [.. vs.Where(v => !(v.Moves.E.Keys.All(k => k == "Color State") && v.Moves.C.Count == 0))];
                    foreach (var v in vs)
                        foreach (var d in owners.Where(d => d.Who == v.Who && d.Place == v.Place))
                            if (paints[d.Mat]?.Rebuild is {} f) {
                                if (v.Who >= 100) paints[d.Mat] = paints[d.Mat]! with { Stats = f(v.End.E, v.End.C) };
                                glows.Add(new(name, d.Mat, v.Turn, name == Names.Equip
                                    && vs.Count(x => x.Who == v.Who && x.Place == v.Place) < 2 ? 1 : n, v.Cuts,
                                    [.. v.Frames.Select(e => f(e.E, e.C))], f(v.End.E, v.End.C), 0,
                                    [.. v.Output.Select(e => f(e.E, e.C))], Moved(f, v.Moves, v.Frames)) {
                                    Whole = OnlyWhole(f, v.Moves, v.Frames) });
                                if (name != Names.Inspect) raw.Add((glows[^1], v, f));
                            }
                    if (n > 1 && name == Names.Inspect) ofInspect.AddRange(vs);
                } catch (Exception e) {
                    Log.Step("Notice",
                        $"logic of {name} did not run: {(Environment.GetEnvironmentVariable("EXTRACTOR_LOGIC") != null ? e.ToString() : e.Message)}");
                }
                if (glows.Count == before && !only)
                    try { LooseSet(name, lines.Read(swap)); } catch (Exception e) {
                        Log.Step("Notice", $"glows of {name} not read: {e.Message}");
                    }
            }
        if (ro.Queued.Count > 0)
            foreach (var (b, m) in rebuild)
                if (glows.IndexOf(b) is >= 0 and var ib) glows[ib] = b with { Moves = m() };
        // A knife has no shots: what heats up is what each hit does to it (it breaks the Cryostasis ice, which grows back). The hits
        // come as close together as the recording's step, so all its photos fall at the same distance from the last one.
        var ofHit = primary == Knife ? effects.GetValueOrDefault("FXC_Impact_Melee") : null;
        if (!only && (ofHit ?? Actions().Where(a => a.Name == Names.Shoot).Select(a => effects.GetValueOrDefault(Brief(a.Fxc)))
            .FirstOrDefault(x => x != null)) is {} shot)
            try {
                if (ofHit == null && !stats.Everything.ContainsKey(Names.StatFireRate)) stats.Read(null);
                foreach (var v in ofHit != null ? ro.Burst(shot, 1 / (Step * Script.Each), ofOne, 6)
                    : ro.Burst(shot, stats.Everything[Names.StatFireRate][0], ofOne)) {
                    var names =
                        $"{string.Join(" ", v.Moves.E.Keys.Concat(v.Moves.C.Keys))}, rises at {v.Rises.Count * Step * Script.Each:0.0}s and descends in {v.Descends.Count * Step * Script.Each:0.0}s";
                    if (v.Who == -1) {
                        if (globals.TryGetValue(ro.Globals[v.Place], out var g))
                            for (var m = 0; m < paints.Count; m++)
                                if (paints[m]?.Globals.IndexOf(g) is >= 0 and var k) {
                                    float[] F(Dictionary<string, float> a, Dictionary<string, FLinearColor> b) =>
                                        original.Owners[g].Rebuild(g, a, b);
                                    glows.Add(new(Names.Burst, m, 0, 1, -1, [.. v.Rises.Select(e => F(e.E, e.C))],
                                        F(v.End.E, v.End.C), k + 1, [.. v.Descends.Select(e => F(e.E, e.C))], Moved(F, v.Moves, v.Rises),
                                        Script.Each));
                                }
                    } else
                        foreach (var d in owners.Where(d => d.Who == v.Who && d.Place == v.Place))
                            if (paints[d.Mat]?.Rebuild is {} f) {
                                glows.Add(new(Names.Burst, d.Mat, 0, 1, -1, [.. v.Rises.Select(e => f(e.E, e.C))],
                                    f(v.End.E, v.End.C), 0, [.. v.Descends.Select(e => f(e.E, e.C))], Moved(f, v.Moves, v.Rises),
                                    Script.Each) { Whole = OnlyWhole(f, v.Moves, v.Rises) });
                                raw.Add((glows[^1], new(v.Who, v.Place, 0, v.Rises, -1, v.End, v.Descends, v.Moves), f));
                            }
                    Log.Step("Heats up while firing", (v.Who == -1 ? ro.Globals[v.Place] : $"mesh {v.Who} place {v.Place}") + ": "
                        + names);
                }
            } catch (Exception e) { Log.Step("Notice", $"burst logic did not run: {e.Message}"); }
        if (!only && ro.PlayerColor is {} cj && paints.FindIndex(p => p != null) is >= 0 and var pj
            && glows.Any(b => b.Times < -1)) {
            // applies to all of their weapons
            glows.Add(new(Names.PlayerPrefix + cj, pj, 0, 1, -1, [paints[pj]!.Stats], paints[pj]!.Stats));
            Log.Step("Variant stored on the player", cj);
        }
        // Number equal to the shot error: the engine reads here what it changes from 0 to 1.
        if (!only)
            foreach (var (q, l, name) in ro.ByError) {
                void Add(int mat, int where, Func<Dictionary<string, float>, Dictionary<string, FLinearColor>, float[]> f) {
                    var (a, b) = (f(new() { [name] = 0 }, new()), f(new() { [name] = 1 }, new()));
                    if (a.SequenceEqual(b)) return;
                    glows.Add(new(Names.ShotError, mat, 0, 1, -1, [a, b], f(new(), new()), where, null,
                        [.. a.Zip(b, (x, y) => x != y)]));
                    Log.Step("Follows the shot error", $"{name} material {Brief(paths[mat])}");
                }
                if (q == -1) {
                    if (!globals.TryGetValue(ro.Globals[l], out var g)) continue;
                    for (var m = 0; m < paints.Count; m++)
                        if (paints[m]?.Globals.IndexOf(g) is >= 0 and var k)
                            Add(m, k + 1, (a, b) => original.Owners[g].Rebuild(g, a, b));
                } else
                    foreach (var d in owners.Where(d => d.Who == q && d.Place == l))
                        if (paints[d.Mat]?.Rebuild is {} f) Add(d.Mat, 0, f);
            }
        // Water in the SplashX tanks: on each frame the game writes the roll and pitch of the hanging bone Dynamic_Anchor. The
        // engine swings the bone and reads here what each angle (-90 to 90) changes in the material.
        if (!only)
            foreach (var d in owners.Where(d => d.Who == 2 || d.Who is >= 10 and < 100).DistinctBy(d => d.Mat))
                if (paints[d.Mat] is { Rebuild: {} fa, Number: {} na } pa && na("WaterDynamic_X") != null)
                    foreach (var (name, pair) in new[] { ("pendex", "WaterDynamic_X"), (Names.PendulumY, "WaterDynamic_Y") }) {
                        float[] G(float v) => fa(new() { [pair] = v }, new());
                        var (a, b) = (G(-90), G(90));
                        if (!a.SequenceEqual(b)) {
                            glows.Add(new(name, d.Mat, 0, 1, -1, [a, b], pa.Stats, 0, null, [.. a.Zip(b, (x, y) => x != y)]));
                            Log.Step("Moving water", $"{pair} material {d.Mat}");
                        }
                    }
        foreach (var (b, v, f) in raw) {
            var vs = ofInspect.Where(x => x.Who == v.Who && x.Place == v.Place).OrderBy(x => x.Turn).ToArray();
            if (vs.Length < 2) continue;
            var i = glows.IndexOf(b);
            if (i < 0) continue;
            var cs = vs.SelectMany(x => x.End.C.Keys).Distinct().Where(k => !v.Moves.C.ContainsKey(k)
                && vs.Any(x => !x.End.C.TryGetValue(k, out var c) || !c.Equals(vs[0].End.C.GetValueOrDefault(k)))).ToArray();
            var ns = vs.SelectMany(x => x.End.E.Keys).Distinct().Where(k => !v.Moves.E.ContainsKey(k)
                && vs.Any(x => !x.End.E.TryGetValue(k, out var c) || c != vs[0].End.E.GetValueOrDefault(k))).ToArray();
            if (cs.Length + ns.Length == 0) continue;
            float[] With(State e, Recovery x) {
                var m = e.Copy();
                foreach (var k in cs)
                    if (x.End.C.TryGetValue(k, out var c)) m.C[k] = c;
                foreach (var k in ns)
                    if (x.End.E.TryGetValue(k, out var c)) m.E[k] = c;
                return f(m.E, m.C);
            }
            glows[i] = b with { Turn = -1, Times = vs.Length };
            glows.InsertRange(i + 1, vs.Select(x => b with { Turn = x.Turn, Times = vs.Length,
                Frames = [.. v.Frames.Select(e => With(e, x))], End = With(v.End, x),
                Output = [.. v.Output.Select(e => With(e, x))] }));
        }
        // Also on the materials the actions put there: drawing ORA leaves another screen on for good, and its text runs too.
        foreach (var ((q, l), e) in ro.Run())
            foreach (var d in owners.Where(d => (d.Who == q || d.Who is >= 100 and < 200 && ro.Layers[d.Who - 100].Who == q)
                && d.Place == l).DistinctBy(d => d.Mat))
                if (paints[d.Mat] is { Rebuild: {} f } p) {
                    var a = f(new(), new());
                    var m = e.Copy();
                    float V(string n) => p.Number?.Invoke(n) ?? 0;
                    foreach (var n in m.E.Keys.ToArray()) m.E[n] += V(n);
                    var b = f(m.E, m.C);
                    if (!a.SequenceEqual(b)) {
                        glows.Add(new(Names.Running, d.Mat, 0, 1, -1, [[.. b.Zip(a, (x, y) => x - y)]], p.Stats));
                        Log.Step("Running number",
                            $"{allReady[d.Mat].Name}: {string.Join(" ", e.E.Select(x => $"{x.Key} {x.Value:0.###}/s"))}");
                    }
                }
        if (!only && ro.PerKill)
            foreach (var v in ro.OneKill())
                if (globals.TryGetValue(ro.Globals[v.Place], out var g))
                    for (var m = 0; m < paints.Count; m++)
                        if (paints[m]?.Globals.IndexOf(g) is >= 0 and var k)
                            glows.Add(new(Names.KillPulse, m, 0, 1, -1,
                                [.. v.Frames.Select(e => original.Owners[g].Rebuild(g, e.E, e.C))],
                                original.Owners[g].Rebuild(g, v.End.E, v.End.C), k + 1, null,
                                Moved((a, b) => original.Owners[g].Rebuild(g, a, b), v.Moves)));
        // Skin without variants: what the kill does for an instant, such as the Deathwish heart and the Champions flash.
        // When leading in kills (MVP) the flash can be another, or none (Champions 2021): "+l", recorded only when it differs.
        // "crown": the instant of taking the lead.
        if (!only && !ro.PerKill)
            try {
                void Per(string action, List<Recovery> vs, HashSet<(int, int, int)>? already = null) {
                    foreach (var v in vs) {
                        if (v.Who == -1) {
                            if (globals.TryGetValue(ro.Globals[v.Place], out var g))
                                for (var m = 0; m < paints.Count; m++)
                                    if (paints[m]?.Globals.IndexOf(g) is >= 0 and var k)
                                        glows.Add(new(action, m, 0, 1, -1,
                                            [.. v.Frames.Select(e => original.Owners[g].Rebuild(g, e.E, e.C))],
                                            original.Owners[g].Rebuild(g, v.End.E, v.End.C), k + 1, null,
                                            Moved((a, b) => original.Owners[g].Rebuild(g, a, b), v.Moves)));
                        } else
                            foreach (var d in owners.Where(d => d.Who == v.Who && d.Place == v.Place))
                                if (paints[d.Mat]?.Rebuild is {} f)
                                    glows.Add(new(action, d.Mat, 0, 1, -1, [.. v.Frames.Select(e => f(e.E, e.C))],
                                        f(v.End.E, v.End.C), 0, null, Moved(f, v.Moves)));
                        Log.Step("Kill flash",
                            $"{action} {(v.Who == -1 ? ro.Globals[v.Place] : $"{v.Who}:{v.Place}")} {v.Frames.Count * Step:0.0}s: {string.Join(" ", v.Moves.E.Keys.Concat(v.Moves.C.Keys))}");
                    }
                }
                var from0 = glows.Count;
                Per(Names.KillPulse, ro.OneKill(true));
                var commons = glows.Skip(from0).ToList();
                // The same kill in another situation: only what differs is kept, and what does not happen there becomes a still frame.
                void Situation(string action, List<Recovery> vs) {
                    var from1 = glows.Count;
                    Per(action, vs);
                    var lids = glows.Skip(from1).ToList();
                    glows.RemoveRange(from1, lids.Count);
                    glows.AddRange(lids.Where(l => !commons.Any(c => c.Mat == l.Mat && c.Where == l.Where
                        && c.Frames.Count == l.Frames.Count
                        && c.Frames.Zip(l.Frames).All(z => z.First.SequenceEqual(z.Second)))));
                    glows.AddRange(commons.Where(c => !lids.Any(l => l.Mat == c.Mat && l.Where == c.Where))
                        .Select(c => c with { Action = action, Frames = [c.Frames[0]] }));
                }
                if (ro.HearsLeader) Situation(Names.KillPulseLeading, ro.OneKill(true, true));
                // With the sight open some weapons do nothing (the glass of the Champions 2026).
                if (commons.Count > 0 && ro.HearsSight) {
                    Situation(Names.KillPulseAiming, ro.OneKill(true, false, false, true));
                    if (ro.HearsLeader) Situation(Names.KillPulseBoth, ro.OneKill(true, true, false, true));
                }
                if (ro.HearsLeader) {
                    Per(Names.Crown, ro.OneKill(true, false, true));
                }
            } catch (Exception e) { Log.Step("Notice", $"kill flash not read: {e.Message}"); }
        // Each kill: goes at the start of the list, so the current action applies on top.
        // One list per situation: common, leading (+l), aiming (+m) and both (+lm). Only the one that differs from its fallback
        // stays: +lm falls back to +l, and the others to the common one.
        if (!only && !ro.PerKill && ro.Kill(40) is { Count: > 0 } ms) {
            var newOnes = new List<Glow>();
            string[] entry = ["", "+l", "+m", "+lm"];
            void Tally(int mat, int where, Func<Dictionary<string, float>, Dictionary<string, FLinearColor>, float[]> f,
                (int, int) k) {
                var normal = f(ro.Basic(k).E, ro.Basic(k).C);
                var qs = Enumerable.Range(0, 4).Select(s => ms.Select(m => m[s].GetValueOrDefault(k) is {} e ? f(e.E, e.C)
                    : normal).ToList()).ToArray();
                bool Equal(List<float[]> a, List<float[]> b) => a.Zip(b).All(z => z.First.SequenceEqual(z.Second));
                for (var s = 0; s < 4; s++) {
                    if (s == 0 ? qs[0].All(x => x.SequenceEqual(normal)) : Equal(qs[s], qs[s == 3 ? 1 : 0])) continue;
                    var l = qs[s].ToList();
                    while (l.Count > (s == 0 ? 2 : 1) && l[^1].SequenceEqual(l[^2])) l.RemoveAt(l.Count - 1);
                    newOnes.Add(new(Names.KillSoft + entry[s], mat, 0, 1, -1, l, normal, where));
                }
            }
            foreach (var (q, l) in ms.SelectMany(m => m.SelectMany(f => f.Keys)).Distinct().ToArray())
                try {
                    if (q == -1) {
                        if (globals.TryGetValue(ro.Globals[l], out var g))
                            for (var m = 0; m < paints.Count; m++)
                                if (paints[m]?.Globals.IndexOf(g) is >= 0 and var k)
                                    Tally(m, k + 1, (a, b) => original.Owners[g].Rebuild(g, a, b), (q, l));
                    } else
                        foreach (var d in owners.Where(d => d.Who == q && d.Place == l))
                            if (!count.Contains(d.Mat) && paints[d.Mat]?.Rebuild is {} f) Tally(d.Mat, 0, f, (q, l));
                } catch (Exception e) { Log.Step("Notice", $"kill logic did not run: {e.Message}"); }
            foreach (var (whichOnes, when) in new[] { (ro.OnlyWithKill, Names.KilledSound), (ro.OnlyLeading, "mvp") })
                foreach (var d in owners.Where(d => d.Who >= 10 && d.Who < 100 && whichOnes.Contains(d.Who))
                    .DistinctBy(d => d.Mat)) {
                    if (!remap.Contains(("", -1, 0, 0, d.Mat, -1))) remap.Insert(0, ("", -1, 0, 0, d.Mat, -1));
                    remap.Add((when, -1, 0, 0, d.Mat, d.Mat));
                    Log.Step("Part shown only with " + when, Brief(paths[d.Mat]));
                }
            glows.InsertRange(0, newOnes);
            if (newOnes.Count > 0)
                Log.Step("Change with kills",
                    $"{newOnes.Count}: {string.Join(", ", newOnes.Select(b => $"{allReady[b.Mat].Name}{b.Action["abatesuave".Length..]} until {b.Frames.Count - 1}").Distinct())}");
        }
        foreach (var (k, v) in ro.Outside) Log.Step("Notice", $"effect logic, {k}: {v}");
    }

    // Glows of the actions with this many kills in the round, stored as "action@kills". The number that changes nothing in an action
    // is left out: the engine uses the recording of the largest one that does not go past the current count.
    void ReadGlowsWithKills(Script ro, Dictionary<string, string> effects, List<(int Who, int Place, int Mat)> owners,
        HashSet<string> which, int kills) {
        foreach (var (name, fxc) in Actions().OrderBy(a => a.Name == Names.Equip ? 0 : 1)) {
            if (effects.GetValueOrDefault(Brief(fxc)) is not {} file || name != Names.Equip && !which.Contains(name)) continue;
            ro.Meter = Meter(name);
            var vs = ro.Play(file, name == Names.Inspect ? 15 : name.StartsWith(Names.Shoot) ? 3 : 7, false, name,
                notifiesOf.GetValueOrDefault(name)).Laps.Where(v => v.Turn == 0 && v.Who is >= 0 and < 100).ToList();
            if (name == Names.Equip)
                foreach (var v in vs) ro.Steady(v);
            if (!which.Contains(name)) continue;
            var action = $"{name}@{kills}";
            var isNew = new List<Glow>();
            foreach (var v in vs)
                foreach (var d in owners.Where(d => d.Who == v.Who && d.Place == v.Place))
                    if (paints[d.Mat]?.Rebuild is {} f)
                        isNew.Add(new(action, d.Mat, 0, 1, -1, [.. v.Frames.Select(e => f(e.E, e.C))], f(v.End.E, v.End.C), 0,
                            [.. v.Output.Select(e => f(e.E, e.C))], Moved(f, v.Moves, v.Frames)) {
                            Whole = OnlyWhole(f, v.Moves, v.Frames) });
            var before = Enumerable.Range(0, kills).Reverse().Select(k => glows.Where(g => g.Action == (k == 0 ? name
                : $"{name}@{k}")).ToList()).FirstOrDefault(l => l.Count > 0) ?? [];
            if (before.Count == isNew.Count && isNew.All(a => before.Any(b => b.Mat == a.Mat && b.Where == a.Where
                && b.End.SequenceEqual(a.End) && b.Frames.Count == a.Frames.Count
                && b.Frames.Zip(a.Frames).All(z => z.First.SequenceEqual(z.Second))))) continue;
            glows.AddRange(isNew);
            Log.Step("Action with kills", $"{action}: {isNew.Count} materials");
        }
    }

    // When each action material enters and leaves. During the shot, which has no marked end, it leaves when the logic finishes.
    readonly Dictionary<string, List<(float T, string Category)>> notifiesOf = [];

    // Weapon materials that come from the roll. The action's own swap there is the roll itself, which the engine already makes and
    // keeps afterwards: recorded too, every inspection showed the same material and only its end showed the rolled one.
    readonly HashSet<int> rolledPlaces = [];

    // In each state of ORA the action material is another copy: with a single one, drawing the weapon showed the first variant.
    void Placed(Script ro, string name, List<Recovery> vs, List<(int Who, int Place, int Mat)> dressed, int state) {
        var ps = ro.Stances;
        var end = vs.Select(v => v.Frames.Count * Step).DefaultIfEmpty(0).Max();
        for (var i = 0; i < ps.Count; i++) {
            var x = ps[i];
            if (x.Layer < 0 || x.Who == 1 && rolledPlaces.Contains(x.Place)) continue;
            var exits = ps.FindIndex(i + 1, y => y.Who == x.Who && y.Place == x.Place);
            var until = exits >= 0 ? ps[exits].When : name.StartsWith(Names.Shoot) ? Math.Max(end, x.When + Step) : 0;
            foreach (var d in this.owners.Where(d => d.Who == x.Who && d.Place == x.Place).ToArray())
                foreach (var c in dressed.Where(c => c.Who == 100 + x.Layer && c.Place == x.Place))
                    if (name == Names.Equip && exits < 0) {
                        // What equipping puts and nothing takes off is how the weapon looks from then on (Jellybeam silencer).
                        remap.Add(("", state, 0, 0, d.Mat, c.Mat));
                        if (x.When > 0) remap.Add((name, state, 0, x.When, d.Mat, d.Mat));
                    } else remap.Add((name, state, x.When, until, d.Mat, c.Mat));
        }
        if (ps.Count > 0)
            Log.Step("Material change during an action",
                $"{name}: {string.Join(", ", ps.Select(x => $"{x.When:0.00}s {x.Who}:{x.Place}{(x.Layer < 0 ? " come back" : "")}"))}");
    }

    // Materials of the skin's characters and the notifies of their animation that change them.
    readonly List<(string Action, string Montage, string[] Slots, (int Place, int Mat)[] Mats)> faces = [];

    void ReadFaces(Script ro) {
        foreach (var (action, montage, slots, mats) in faces)
            try {
                if (!game.TryLoadPackage(montage, out var pac) || Montage(pac) is not {} mo) continue;
                var l = new List<(float T, string Category, UObject Notify)>();
                foreach (var n in mo.GetOrDefault<FStructFallback[]>("Notifies", []))
                    if (n.GetOrDefault<FPackageIndex>("Notify")?.Load() is {} a && a.Class?.Package?.Name is {} pk
                        && !pk.StartsWith("/Script/") && ro.Has(pk, "Received_Notify"))
                        l.Add((n.GetOrDefault<float>("LinkValue"), pk, a));
                if (l.Count == 0) continue;
                var read = 0;
                foreach (var (place, frames) in ro.Faces([.. l.OrderBy(x => x.T)], slots))
                    foreach (var (_, mat) in mats.Where(m => m.Place == place))
                        if (paints[mat]?.Rebuild is {} f) {
                            var m = new State();
                            foreach (var e in frames)
                                foreach (var (k, v) in e.E) m.E[k] = v;
                            glows.Add(new(action, mat, 0, 1, -1, [.. frames.Select(e => f(e.E, e.C))],
                                f(frames[^1].E, frames[^1].C), 0, null, Moved(f, m, frames)) { Whole = OnlyWhole(f, m, frames) });
                            read++;
                        }
                Log.Step("Character materials changed by its animation", $"{action}: {l.Count} notifies, {read} materials");
            } catch (Exception e) { Log.Step("Notice", $"animation notifies of {Brief(montage)} not read: {e.Message}"); }
    }

    // Notifies of the arms montage that have their own logic, with the instant of each one in the action.
    readonly Dictionary<string, List<(float T, string Event)>> soundsOf = [];
    List<(float T, string Event)> SoundsOf(string name) => soundsOf.TryGetValue(name, out var l) ? l : soundsOf[name] = [];

    // Glow that follows the music (Ayakashi, Champions 2022 and 2024): in the game a meter reads the frequency band of the
    // playing sound; here the same math is done on the audio, with the game's own curve (dB to 0 to 1).
    Func<string, float, float?> Meter(string name) {
        var fx = new Dictionary<string, float[]?>();
        var curve = game.TryLoadPackage("/Game/Audio/Core/DBLinearConversionCurve", out var pk)
            ? Lines.Keys(pk.GetExports().First().Properties.FirstOrDefault(p => p.Name.Text == "FloatCurve")?.Tag?.GenericValue)
            : null;
        return (f, t) => {
            if (!fx.TryGetValue(f, out var v)) {
                var p = f.Split('_');
                try {
                    fx[f] = v = curve == null || p.Length < 3 || !soundsOf.TryGetValue(name, out var l)
                        || l.Count == 0 ? null : (soundsMeter ??= new Sounds(game)).Span(l, float.Parse(p[1]), float.Parse(p[2]),
                        16);
                } catch (Exception e) {
                    Log.Step("Notice", $"music meter: {e.Message}");
                    fx[f] = v = null;
                }
            }
            return v == null ? null : Lines.Curve(curve!, Math.Clamp(v[Math.Clamp((int)(t * 60), 0, v.Length - 1)], -48, 0));
        };
    }

    Sounds? soundsMeter;
    readonly Dictionary<string, float[]> marks = [];

    void ReadNotifies(string name, string montage, float pace) {
        if (!game.TryLoadPackage(montage, out var pac) || Montage(pac) is not {} mo) return;
        var l = new List<(float T, string Category)>();
        foreach (var n in mo.GetOrDefault<FStructFallback[]>("Notifies", []))
            if (n.GetOrDefault<FPackageIndex>("Notify")?.Load() is {} a && a.ExportType == "Commando_Cloaking_Toggle_C"
                && a.Class?.Package?.Name is {} pk)
                l.Add((n.GetOrDefault<float>("LinkValue"), pk));
        if (l.Count == 0) return;
        if (name == Names.Inspect) {
            var newOnes = new List<(float, string)>();
            var ini = 0f;
            foreach (var (from, until) in PathOf(montage, true).L) {
                foreach (var (t, c) in l)
                    if (t >= from && t < until) newOnes.Add((ini + t - from, c));
                ini += until - from;
            }
            l = newOnes;
        }
        foreach (var n in mo.GetOrDefault<FStructFallback[]>("Notifies", []))
            if (n.GetOrDefault<FPackageIndex>("Notify")?.Load() is {} a && a.TryGetValue<FPackageIndex>(out var ev, "Event")
                && ev.Name is { Length: > 0 } sound)
                SoundsOf(name).Add((n.GetOrDefault<float>("LinkValue") / pace, sound));
        notifiesOf[name] = [.. l.Select(x => (x.T / pace, x.Category)).OrderBy(x => x.Item1)];
    }

    // Materials the skin's logic puts in place of the model's: always (state -1), in one of the states it declares, or during
    // part of an action (until 0: to its end).
    readonly List<(string Action, int State, float From, float Until, int Mat, int Per)> remap = [];

    // Copies of the weapon's materials dressed as the logic left them in each state.
    List<(int Who, int Place, int Mat)> Dressed(Script ro, int state, bool everything) {
        var r = new List<(int Who, int Place, int Mat)>();
        var done = new Dictionary<int, int>();
        foreach (var d in owners) {
            if (d.Who >= 10) {
                if (!everything) r.Add(d);
                else if (ro.PerKill && d.Who is >= 100 and < 200) {
                    r.Add((d.Who, d.Place, allReady.Count));
                    Material(paths[d.Mat]);
                }
                continue;
            }
            var file = ro.Swaps.GetValueOrDefault((d.Who, d.Place));
            if (file == null && !everything) {
                r.Add(d);
                continue;
            }
            if (!done.TryGetValue(d.Mat, out var n)) {
                n = allReady.Count;
                Material(file ?? paths[d.Mat]);
                done[d.Mat] = n;
                remap.Add(("", state, 0, 0, d.Mat, n));
                if (file != null)
                    Log.Step("Material changed by script", $"state {state}: {paths[d.Mat]} by {Brief(file)}");
            }
            r.Add((d.Who, d.Place, n));
        }
        return r;
    }

    readonly List<string> paths = [];

    void WriteRemap(BinaryWriter w) {
        w.Write(remap.Count);
        foreach (var t in remap) {
            Text(w, t.Action);
            w.Write(t.State);
            w.Write(t.From);
            w.Write(t.Until);
            w.Write(t.Mat);
            w.Write(t.Per);
        }
    }

    // The gun of an ability has no skin, and it is its own effects that change its materials: the Tour De Force comes out of nothing.
    void ReadOwnGlows() {
        var its = Actions().Where(a => a.Name == Names.Equip).ToDictionary(a => Brief(a.Fxc), a => a.Fxc);
        // what it has for a skin is a component of its class
        if (category.SelectMany(o => o.Owner!.GetExports()).FirstOrDefault(e => e.Name.EndsWith("_Skin_GEN_VARIABLE"))?.Class?.GetPathName()
            .Split('.')[0] is not {} own) return;
        try {
            var looks = new Script(game, own, null, 0);
            Bind(looks, owners);
            foreach (var (_, fxc) in its) looks.Play(fxc, 7, false, Names.Equip);
            foreach (var (c, i) in looks.Layers.Select((c, i) => (c, i)))
                if (owners.Any(d => d.Who == c.Who && d.Place == c.Place)) {
                    owners.Add((100 + i, c.Place, allReady.Count));
                    Material(c.FilePath);
                    Log.Step("Action material", $"mesh {c.Who} place {c.Place}: {Brief(c.FilePath)}");
                }
            var ro = new Script(game, own, null, 0);
            ro.Layers.AddRange(looks.Layers);
            Bind(ro, owners);
            ReadGlows(ro, its, [], owners);
        } catch (Exception e) { Log.Step("Notice", $"materials of its effects not read: {e.Message}"); }
    }

    void WriteGlows(BinaryWriter w) {
        float[] Normal(Glow b) => b.Where == 0 ? paints[b.Mat]!.Stats : paints[b.Mat]!.Globals[b.Where - 1];
        // A situation (leading, aiming) that goes back to the normal look is kept: it is what puts out the one it falls back to.
        var l = glows.Where(b => b.Action.Contains('+') || b.Frames.Any(q => !q.SequenceEqual(Normal(b))) || !b.End.SequenceEqual(Normal(b))
            || b.Output?.Any(q => !q.SequenceEqual(Normal(b))) == true || b.Moves?.Any(x => x) == true).ToList();
        w.Write(l.Count);
        foreach (var b in l) {
            Text(w, b.Action);
            w.Write(b.Mat);
            w.Write(b.Where);
            w.Write(b.Turn);
            w.Write(b.Times);
            w.Write(b.Cuts);
            w.Write(Step * b.Each);
            w.Write(b.Frames.Count);
            w.Write(b.End.Length);
            foreach (var q in b.Frames)
                foreach (var x in q) w.Write(x);
            foreach (var x in b.End) w.Write(x);
            w.Write(b.Output?.Count ?? 0);
            foreach (var q in b.Output ?? [])
                foreach (var x in q) w.Write(x);
            for (var i = 0; i < b.End.Length; i++) w.Write((byte)(b.Moves == null ? 0 : b.Moves[i] ? b.Whole?[i] == true ? 2 : 1 : 0));
        }
        Log.Step("Glows read",
            $"{l.Count}: {string.Join(", ", l.GroupBy(b => b.Action).Select(g => $"{g.Key} {g.Select(b => b.Mat).Distinct().Count()} materials{(g.Max(b => b.Times) is > 1 and var n ? $" em {n} cores" : "")}"))}");
    }

    // Pieces the skin attaches to the weapon besides its model (RGX counter and projection, outlines): mesh, where it goes and in
    // which position.
}
