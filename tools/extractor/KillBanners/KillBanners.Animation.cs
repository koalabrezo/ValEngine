using System.Globalization;
using CUE4Parse.FileProvider;
using CUE4Parse.UE4.Assets.Exports.Texture;
using CUE4Parse.UE4.Assets.Objects;
using Newtonsoft.Json;
using Newtonsoft.Json.Linq;

// Curves, sounds and timing.
static partial class KillBanners {
    // ---- panel animations: curves of each property
    sealed class Line // a curve, already as numbers
        {
        readonly float[] t = [], v = [], arrives = [], exits = [];
        readonly int[] mode = [];
        readonly bool has;
        readonly float standard;

        public Line(JToken? c) {
            has = c?["bHasDefaultValue"]?.Value<bool>() == true;
            standard = N(c?["DefaultValue"]);
            if (c?["Times"] is not JArray ts || ts.Count == 0) return;
            var vs = (JArray)c["Values"]!;
            t = [.. ts.Select(x => N(x["Value"]))];
            v = [.. vs.Select(x => N(x["Value"]))];
            arrives = [.. vs.Select(x => N(x["Tangent"]?["ArriveTangent"]))];
            exits = [.. vs.Select(x => N(x["Tangent"]?["LeaveTangent"]))];
            mode = [.. vs.Select(x => (int)N(x["InterpMode"]))];
        }

        public float At(double k, float lacking) {
            var n = t.Length;
            if (n == 0) return has ? standard : lacking;
            if (k <= t[0]) return v[0];
            if (k >= t[n - 1]) return v[n - 1];
            var i = 0;
            while (t[i + 1] <= k) i++;
            float d = t[i + 1] - t[i], u = (float)((k - t[i]) / d), a = v[i], b = v[i + 1];
            if (mode[i] == 0) return a + (b - a) * u;
            if (mode[i] == 1) return a;
            float p1 = a + exits[i] * d / 3, p2 = b - arrives[i + 1] * d / 3, w = 1 - u;
            return w * w * w * a + 3 * w * w * u * p1 + 3 * w * u * u * p2 + u * u * u * b;
        }
    }

    sealed class Section {
        public JObject S;
        public string Prop;
        public double From, Until;
        public Line[] C;

        public Section(string prop, JObject s) {
            S = s;
            Prop = prop;
            (From, Until) = Span(s["SectionRange"]);
            C = [.. (prop switch { "RenderOpacity" => new[] { "FloatCurve" },
                "ColorAndOpacity" => ["RedCurve", "GreenCurve", "BlueCurve", "AlphaCurve"],
                "RenderTransform" => ["Translation", "Translation[1]", "Rotation", "Scale", "Scale[1]", "Shear", "Shear[1]"],
                _ => [] }).Select(n => new Line(s[n]))];
        }
    }

    sealed class Sounding {
        public Part Owner = null!;
        public List<(Part Q, Section S)> Tracks = [];
        public double From, Lasts, Ini, Pace;
        public bool Recovery;
    }

    const double Tick = 60000;
    static readonly SortedSet<string> Notices = [];
    static void Notice(string m) { lock (Notices) Notices.Add(m); }

    static Sounding Prepare(Packages pk, Part owner, string name, double ini, double pace, bool recovery, double part) {
        var o = owner.Anims[name];
        var p = o["Properties"]!;
        var (from, until) = Span(p["PlaybackRange"]);
        var t = new Sounding { Owner = owner, From = from, Lasts = (until - from) / Tick, Ini = ini - Math.Max(0, part) / pace,
            Pace = pace, Recovery = recovery };
        // What each track moves is in the animation's owner list. The name written inside the scene may be old.
        foreach (var b in p["ObjectBindings"] ?? new JArray())
            foreach (var (_, n) in owner.Owners[name].Where(x => x.Id == Id((string?)b["ObjectGuid"])))
                if (!owner.Names.TryGetValue(n, out var target)) Notice($"{name}: without the part {n}");
                else
                    foreach (var tr in b["Tracks"]!) {
                        var q = pk.Find(tr)!["Properties"]!;
                        var prop = q["PropertyBinding"]?["PropertyPath"] is JObject cam ? (string?)cam["Name"] ?? ""
                            : (string?)q["PropertyBinding"]?["PropertyPath"] ?? "";
                        foreach (var s in q["Sections"] ?? new JArray())
                            t.Tracks.Add((target, pk.Segment(prop, (JObject)pk.Find(s)!["Properties"]!)));
                    }
        return t;
    }

    static bool Advance(Sounding t, double now) // true when it ended; the last value stays
        {
        var x = Math.Clamp((now - t.Ini) * t.Pace, 0, t.Lasts);
        var k = t.From + (t.Recovery ? t.Lasts - x : x) * Tick;
        foreach (var (q, s) in t.Tracks) {
            if (k < s.From || k > s.Until) continue;
            var c = s.C;
            switch (s.Prop) {
                case "RenderOpacity":
                    q.Op = c[0].At(k, q.Op);
                    break;
                case "ColorAndOpacity":
                    q.Color = [c[0].At(k, q.Color[0]), c[1].At(k, q.Color[1]), c[2].At(k, q.Color[2]), c[3].At(k, q.Color[3])];
                    break;
                case "RenderTransform":
                    q.Moved = true;
                    q.Tx = c[0].At(k, q.Tx);
                    q.Ty = c[1].At(k, q.Ty);
                    q.Spin = c[2].At(k, q.Spin);
                    q.Ex = c[3].At(k, q.Ex);
                    q.Ey = c[4].At(k, q.Ey);
                    q.Cx = c[5].At(k, q.Cx);
                    q.Cy = c[6].At(k, q.Cy);
                    break;
                default:
                    Notice("animated property not supported: " + s.Prop);
                    break;
            }
        }
        return (now - t.Ini) * t.Pace >= t.Lasts;
    }

    // Which animation each extra panel plays on entry and exit: follows the event's code to the end.
    static List<(string Name, double From, bool Recovery, double Pace)> Requests(DefaultFileProvider game, string category,
        string evt) {
        {
            var fs = game.LoadPackage(category).GetExports().OfType<CUE4Parse.UE4.Objects.UObject.UStruct>()
                .Where(f => f.ScriptBytecode is { Length: > 0 }).ToDictionary(f => f.Name, f => f.ScriptBytecode!);
            var r = new List<(string, double, bool, double)>();
            if (!fs.TryGetValue(evt, out var ev)) return r;
            static double K(object? e) => e switch { CUE4Parse.UE4.Kismet.EX_FloatConst f => f.Value,
                CUE4Parse.UE4.Kismet.EX_DoubleConst d => d.Value, CUE4Parse.UE4.Kismet.EX_IntConst i => i.Value,
                CUE4Parse.UE4.Kismet.EX_ByteConst b => b.Value, _ => 0 };
            var ini = ev.OfType<CUE4Parse.UE4.Kismet.EX_FinalFunction>().Select(f => (int?)K(f.Parameters.FirstOrDefault()))
                .FirstOrDefault();
            var u = fs.First(f => f.Key.StartsWith("ExecuteUbergraph")).Value;
            if (ini == null) return r;
            for (int i = Array.FindIndex(u, e => e.StatementIndex == ini), n = 0; i >= 0 && i < u.Length && n++ < 200; i++) {
                if (u[i] is CUE4Parse.UE4.Kismet.EX_Jump j and not CUE4Parse.UE4.Kismet.EX_JumpIfNot) {
                    i = Array.FindIndex(u, e => e.StatementIndex == (int)j.CodeOffset) - 1;
                    continue;
                }
                if (u[i] is CUE4Parse.UE4.Kismet.EX_Return) break;
                object? e0 = u[i];
                if (e0 is CUE4Parse.UE4.Kismet.EX_LetBase lb) e0 = lb.Assignment;
                else if (e0 is CUE4Parse.UE4.Kismet.EX_Let reads)
                    e0 = reads.Assignment;
                if (e0 is CUE4Parse.UE4.Kismet.EX_FinalFunction { StackNode.Name: "PlayAnimation" } f
                    && f.Parameters is { Length: >= 5 } q && q[0] is CUE4Parse.UE4.Kismet.EX_VariableBase v)
                    r.Add((v.Variable.New?.Path.LastOrDefault().Text ?? "", K(q[1]), (int)K(q[3]) == 1, K(q[4])));
            }
            return r;
        }
    }
}
