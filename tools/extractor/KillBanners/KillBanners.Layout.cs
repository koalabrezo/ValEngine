using System.Globalization;
using CUE4Parse.FileProvider;
using CUE4Parse.UE4.Assets.Exports.Texture;
using CUE4Parse.UE4.Assets.Objects;
using Newtonsoft.Json;
using Newtonsoft.Json.Linq;

// The parts of the banner on screen: position, size and drawing.
static partial class KillBanners {
    // ---- parts of the panel
    sealed class Part {
        public string Name = "", Type = "";
        public JObject P = [];
        public List<(Part F, Socket S)> Children = [];
        public float Op = 1, Tx, Ty, Ex = 1, Ey = 1, Cx, Cy, Spin, Px = .5f, Py = .5f;
        public float[] Color = [1, 1, 1, 1];
        public string Vis = "Visible";
        public string? Tex;
        public float L, A;
        public bool Outside => Vis == "Collapsed";
        public bool Vanishes => Vis is "Collapsed" or "Hidden";
        public float? LFixed, AFixed;
        public bool Measured;
        public bool Moved = true;
        public M LocalMatrix;
        public List<(Part Child, float X, float Y, float L, float A)>? Layout;
        public Context? Retained;
        public Part? Sprite;
        public (float L, float A) Measure;
        public Animated? Fx;
        public Frames? Roll;
        public Dictionary<string, JObject> Anims = [];
        public Dictionary<string, List<(string Id, string Part)>> Owners = [];
        public Dictionary<string, Part> Names = [];
        public Part this[string n] => Names[n];
    }

    sealed class Socket(JObject s) // how the part sits inside the one above
        {
        public readonly float E = N(s["Padding"]?["Left"]), C = N(s["Padding"]?["Top"]), D = N(s["Padding"]?["Right"]),
            B = N(s["Padding"]?["Bottom"]), Weight = N(s["Size"]?["Value"], 1);
        public readonly bool Fills = Vis(s["Size"]?["SizeRule"], "Automatic") == "Fill",
            Auto = s["bAutoSize"]?.Value<bool>() == true;
        static int Side(JToken? t) => t == null ? -1 : Vis(t, "") switch { "HAlign_Fill" or "VAlign_Fill" => 3,
            "HAlign_Center" or "VAlign_Center" => 1, "HAlign_Right" or "VAlign_Bottom" => 2, _ => 0 };
        // 0 at the start, 1 in the middle, 2 at the end, 3 fills everything, -1 the box's usual
        public readonly int H = Side(s["HorizontalAlignment"]), V = Side(s["VerticalAlignment"]);
        static float L(JObject s, string a, string b, float f = 0) => N(s["LayoutData"]?[a]?[b], f);
        static float G(JObject s, string a, string b) => N(s["LayoutData"]?["Anchors"]?[a]?[b]);
        public readonly float X = L(s, "Offsets", "Left"), Y = L(s, "Offsets", "Top"), Lg = L(s, "Offsets", "Right", 100),
            Al = L(s, "Offsets", "Bottom", 30), Ax = L(s, "Alignment", "X"), Ay = L(s, "Alignment", "Y"),
            X0 = G(s, "Minimum", "X"), Y0 = G(s, "Minimum", "Y"), X1 = G(s, "Maximum", "X"), Y1 = G(s, "Maximum", "Y");
    }

    // AnimatedMaterialWidget
    sealed class Animated {
        public string Dissolve = "", Cover = "";
        public float Enters, Exits, Ini = 1e9f, Amount;
        public bool Forward = true;
    }

    // AnimatedSpriteWidget
    sealed class Frames {
        public Dictionary<string, string> States = [];
        public string? Plays;
        public float Ini = 1e9f;
    }

    sealed record Roll(float Fps, List<(string Tex, float[] Uv)> F);

    static string Id(string? g) => (g ?? "").Replace("-", "").ToUpperInvariant();
    static string Vis(JToken? v, string lacking) => v?.Value<string>() is {} s ? s[(s.LastIndexOf(':') + 1)..] : lacking;

    static Part Assemble(Packages pk, string category) {
        var a = pk.Read(category);
        var names = new Dictionary<string, Part>();
        var tree = a.OfType<JObject>().First(x => (string?)x["Type"] == "WidgetTree" && x["Properties"]?["RootWidget"] != null);
        Part Um(JObject o) {
            var p = new Part { Name = (string)o["Name"]!, Type = (string)o["Type"]!, P = o["Properties"] as JObject ?? [] };
            names[p.Name] = p;
            Apply(p);
            if (p.Type.EndsWith("_C"))
                // another panel inside this one
                {
                    var from = (string)o["Class"]!;
                    from = from[(from.IndexOf('\'') + 1)..];
                    from = from[..from.IndexOf('.')];
                    var f = Assemble(pk, from);
                    p.Children.Add((f, new([])));
                    p.Names = f.Names;
                    p.Anims = f.Anims;
                    p.Owners = f.Owners;
                    var standard = pk.Read(from).OfType<JObject>()
                        .First(x => ((string)x["Name"]!).StartsWith("Default__"))["Properties"] as JObject ?? [];
                    JToken? V(string n) => p.P[n] ?? standard[n];
                    if (p.Type == "AnimatedMaterialWidget_C") {
                        p.Fx = new() { Dissolve = Packages.File(V("DissolveTexture")) ?? "",
                            Cover = Packages.File(V("OverrideTexture")) ?? "", Enters = N(V("FadeInDuration")),
                            Exits = N(V("FadeOutDuration")) };
                        foreach (var l in p.P["NamedSlotBindings"] ?? new JArray())
                            p.Names[(string)l["Name"]!].Children.Add((Um(pk.Find(l["Content"])!), new([])));
                    }
                    if (p.Type == "AnimatedSpriteWidget_C") {
                        p.Roll = new();
                        foreach (var e in V("AnimationStates") ?? new JArray())
                            if (Packages.File(e["Value"]) is {} fb) p.Roll.States[(string)e["Key"]!] = fb;
                        var im = p.Names["FrameImage"];
                        im.Tex = null;
                        im.Sprite = p;
                        if (V("ColorTint") is {} c) im.Color = Color(c);
                        if (V("SizeOverride") is {} t && (N(t["X"]) != 0 || N(t["Y"]) != 0)) {
                            var s = p.Names["AlternateSizer"];
                            s.LFixed = N(t["X"]);
                            s.AFixed = N(t["Y"]);
                        }
                    }
                }
            foreach (var s in p.P["Slots"] ?? new JArray())
                if (pk.Find(s) is {} sl && pk.Find(sl["Properties"]?["Content"]) is {} f)
                    p.Children.Add((Um(f), new((JObject)sl["Properties"]!)));
            return p;
        }
        var r = Um(pk.Find(tree["Properties"]!["RootWidget"])!);
        r.Names = names;
        foreach (var x in a.OfType<JObject>().Where(x => (string?)x["Type"] == "WidgetAnimation")) {
            var n = (string)x["Name"]!;
            if (n.EndsWith("_INST")) n = n[..^5];
            r.Anims[n] = pk.Find(x["Properties"]?["MovieScene"])!;
            r.Owners[n] = [.. (x["Properties"]?["AnimationBindings"] ?? new JArray())
                .Select(b => (Id((string?)b["AnimationGuid"]), (string?)b["WidgetName"] ?? ""))];
        }
        return r;
    }

    static float[] Color(JToken c) => [N(c["R"]), N(c["G"]), N(c["B"]), N(c["A"])];

    static void Apply(Part p) {
        var q = p.P;
        p.Op = N(q["RenderOpacity"], 1);
        p.Vis = Vis(q["Visibility"], "Visible");
        if (q["ColorAndOpacity"] is {} c) p.Color = Color(c);
        if (q["RenderTransform"] is {} t) {
            p.Tx = N(t["Translation"]?["X"]);
            p.Ty = N(t["Translation"]?["Y"]);
            p.Ex = N(t["Scale"]?["X"], 1);
            p.Ey = N(t["Scale"]?["Y"], 1);
            p.Cx = N(t["Shear"]?["X"]);
            p.Cy = N(t["Shear"]?["Y"]);
            p.Spin = N(t["Angle"]);
        }
        if (q["RenderTransformPivot"] is {} v) {
            p.Px = N(v["X"], .5f);
            p.Py = N(v["Y"], .5f);
        }
        if (p.Type == "Image") {
            var b = q["Brush"];
            p.L = N(b?["ImageSize"]?["X"], 32);
            p.A = N(b?["ImageSize"]?["Y"], 32);
            p.Tex = Packages.File(b?["ResourceObject"]);
            if (b?["TintColor"]?["SpecifiedColor"] is {} k) {
                var x = Color(k);
                p.Color = [.. p.Color.Zip(x, (m, n) => m * n)];
            }
        }
        if (p.Type == "Spacer") {
            p.L = N(q["Size"]?["X"], 1);
            p.A = N(q["Size"]?["Y"], 1);
        }
        if (p.Type == "SizeBox") {
            if (q["WidthOverride"] is {} l) p.LFixed = N(l);
            if (q["HeightOverride"] is {} a) p.AFixed = N(a);
        }
    }

    // ---- size and place of each part, as Slate does
    // The panel tree, visibility and the layout slots are fixed once Play has
    // attached its extras and pins. Tracks move the rendered part inside its
    // slot, change its opacity or change its tint, never its desired size.
    static (float L, float A) Wanted(Part p) {
        if (!p.Measured) {
            p.Measure = TakeMeasure(p);
            p.Measured = true;
        }
        return p.Measure;
    }

    static (float L, float A) TakeMeasure(Part p) {
        if (p.Outside) return (0, 0);
        switch (p.Type) {
            case "Image":
            case "Spacer":
                return (p.L, p.A);
            case "CanvasPanel":
                {
                    float l = 0, a = 0;
                    foreach (var (f, s) in p.Children)
                        if (!f.Outside) {
                            var t = Screen(f, s);
                            l = Math.Max(l, t.L + (s.X0 == s.X1 && s.X0 is 0 or 1 ? Math.Abs(s.X) : 0));
                            a = Math.Max(a, t.A + (s.Y0 == s.Y1 && s.Y0 is 0 or 1 ? Math.Abs(s.Y) : 0));
                        }
                    return (l, a);
                }
            case "HorizontalBox":
            case "VerticalBox":
                {
                    float l = 0, a = 0;
                    foreach (var (f, s) in p.Children)
                        if (!f.Outside) {
                            var q = Wanted(f);
                            var g = s;
                            q = (q.L + g.E + g.D, q.A + g.C + g.B);
                            if (p.Type[0] == 'H') {
                                l += q.L;
                                a = Math.Max(a, q.A);
                            } else {
                                l = Math.Max(l, q.L);
                                a += q.A;
                            }
                        }
                    return (l, a);
                }
            default:
                {
                    float l = 0, a = 0;
                    foreach (var (f, s) in p.Children)
                        if (!f.Outside) {
                            var q = Wanted(f);
                            var g = s;
                            l = Math.Max(l, q.L + g.E + g.D);
                            a = Math.Max(a, q.A + g.C + g.B);
                        }
                    return (p.LFixed ?? l, p.AFixed ?? a);
                }
        }
    }

    static (float L, float A) Screen(Part f, Socket s) => s.Auto ? Wanted(f) : (s.Lg, s.Al);

    // Two-dimensional matrix: x' = a x + c y + e; y' = b x + d y + f.
    readonly record struct M(float a, float b, float c, float d, float e, float f) {
        public static readonly M I = new(1, 0, 0, 1, 0, 0);
        // first q, then this
        public M Times(M q) => new(a * q.a + c * q.b, b * q.a + d * q.b, a * q.c + c * q.d, b * q.c + d * q.d,
            a * q.e + c * q.f + e, b * q.e + d * q.f + f);
        public M Inverse() {
            var k = 1 / (a * d - b * c);
            return new(d * k, -b * k, -c * k, a * k, (c * f - d * e) * k, (b * e - a * f) * k);
        }
        public bool Turns => Math.Abs(a * d - b * c) < 1e-7f;
    }

    static M Local(Part p, float x, float y, float l, float a) {
        const float G = MathF.PI / 180;
        var (s, c) = MathF.SinCos(p.Spin * G);
        float hx = MathF.Tan(p.Cx * G), hy = MathF.Tan(p.Cy * G);
        var m = new M(c, s, -s, c, 0, 0).Times(new M(1, hy, hx, 1, 0, 0)).Times(new M(p.Ex, 0, 0, p.Ey, 0, 0));
        float px = p.Px * l, py = p.Py * a;
        return new M(1, 0, 0, 1, x + px + p.Tx, y + py + p.Ty).Times(m).Times(new M(1, 0, 0, 1, -px, -py));
    }

    // ---- the output: one rectangle per image, with what changes over time
    sealed class Sheet {
        public string Tex = "", Dissolve = "", Cover = "";
        public Roll? Roll;
        public float RollStart;
        public int Since;
        public List<float[]> V = [];
        public List<(float, float[])> Keys = [];
    }

    sealed class Context {
        public float Op = 1;
        public M Inv;
        public Animated Fx = null!;
    }

    static void Draw(Part p, M m, float l, float a, float op, Context? c, Action<Part, M, float, float, float, Context?> exits) {
        if (p.Vanishes) return;
        op *= Math.Clamp(p.Op, 0, 1);
        if (p.Type == "Image") {
            exits(p, m, l, a, op, c);
            return;
        }
        if (p.Fx != null) c = p.Retained ??= new() { Fx = p.Fx };
        if (p.Type == "RetainerBox" && c != null) {
            c = p.Retained ??= new() { Fx = c.Fx };
            c.Op = op;
            c.Inv = m.Turns ? M.I : new M(1f / Math.Max(l, 1e-3f), 0, 0, 1f / Math.Max(a, 1e-3f), 0, 0).Times(m.Inverse());
            op = 1;
        }
        if (p.Layout == null) Arrange(p, l, a);
        foreach (var (child, x, y, width, height) in p.Layout!) {
            if (child.Moved) {
                child.LocalMatrix = Local(child, x, y, width, height);
                child.Moved = false;
            }
            Draw(child, m.Times(child.LocalMatrix), width, height, op, c, exits);
        }
    }

    static void Arrange(Part p, float l, float a) {
        p.Layout = new(p.Children.Count);
        var box = p.Type is "HorizontalBox" or "VerticalBox";
        var lying = p.Type == "HorizontalBox";
        float runs = 0, leftover = 0, weights = 0;
        if (box) {
            leftover = lying ? l : a;
            foreach (var (f, s) in p.Children)
                if (!f.Outside) {
                    var t = Wanted(f);
                    var g = s;
                    leftover -= lying ? g.E + g.D : g.C + g.B;
                    if (s.Fills) weights += s.Weight;
                    else leftover -= lying ? t.L : t.A;
                }
        }
        foreach (var (f, s) in p.Children) {
            if (f.Outside) continue;
            var q = Wanted(f);
            var g = s;
            if (p.Type == "CanvasPanel") {
                var t = Screen(f, s);
                p.Layout.Add((f, s.X0 * l + s.X - s.Ax * t.L, s.Y0 * a + s.Y - s.Ay * t.A, t.L, t.A));
                continue;
            }
            float x = g.E, y = g.C, dl = l - g.E - g.D, da = a - g.C - g.B;
            var fills = p.Type is not "Overlay" and not "ScaleBox";
            if (box) {
                var takes = s.Fills ? Math.Max(0, leftover) * s.Weight / weights : lying ? q.L : q.A;
                if (lying) {
                    x = runs + g.E;
                    dl = takes;
                    runs += takes + g.E + g.D;
                } else {
                    y = runs + g.C;
                    da = takes;
                    runs += takes + g.C + g.B;
                }
            }
            int h = s.H < 0 ? fills ? 3 : 0 : s.H, v = s.V < 0 ? fills ? 3 : 0 : s.V;
            var fl = h == 3 ? dl : Math.Min(q.L, dl);
            var fa = v == 3 ? da : Math.Min(q.A, da);
            if (h is 1 or 2) x += (dl - fl) * h / 2;
            if (v is 1 or 2) y += (da - fa) * v / 2;
            p.Layout.Add((f, x, y, fl, fa));
        }
    }
}
