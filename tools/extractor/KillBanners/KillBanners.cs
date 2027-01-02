using System.Collections.Concurrent;
using System.Globalization;
using CUE4Parse.FileProvider;
using CUE4Parse.UE4.Assets.Exports.Texture;
using CUE4Parse.UE4.Assets.Objects;
using Newtonsoft.Json;
using Newtonsoft.Json.Linq;

// Kill banner. Reads from the game the panel, the drawings and the animation of each collection and saves them ready to play: for
// each kill count (1 to 6), with and without headshot,
// a list of rectangles with position, color and dissolve over time. What each part does and when follows the logic of
// KillBanner_Base, KillBanner_Wheel, KillBanner_PieSlice,
// KillBanner_FX, AnimatedMaterialWidget and AnimatedSpriteWidget, in /Game/UI/InGame/KillBanner/CommonAssets.
static partial class KillBanners {
    const string Root = "/Game/UI/InGame/KillBanner/", Common = Root + "CommonAssets/";
    static string Brief(string? c) => c == null ? "-" : c[(c.LastIndexOf('/') + 1)..];
    static float N(JToken? t, float lacking = 0) => t == null || t.Type is not (JTokenType.Float or JTokenType.Integer) ? lacking
        : t.Value<float>();
    // the editor puts _number_identity at the end
    static JToken? Field(JToken? o, string beginning) => (o as JObject)?.Properties().FirstOrDefault(p => p.Name == beginning
        || p.Name.StartsWith(beginning + "_") && p.Name.Length > beginning.Length + 33
        && p.Name.Length < beginning.Length + 40)?.Value;

    // ---- game files, as structured text
    // Shared only during one run. Per-frame panel state stays in each Reader.
    sealed class TextureFile {
        public string? Banner, Asset;
        public (int, int) Size;
        public bool Written;
    }
    sealed class SharedArt {
        public readonly ConcurrentDictionary<string, TextureFile> Textures = new(StringComparer.OrdinalIgnoreCase);
        public readonly ConcurrentDictionary<string, Lazy<JArray>> CommonPanels = new();
    }

    sealed class Packages(DefaultFileProvider game, SharedArt? shared = null) {
        readonly Dictionary<string, JArray> loaded = [];
        public readonly DefaultFileProvider Game = game;
        public void Relieve() {
            if (loaded.Count > 1500) {
                loaded.Clear();
                segments.Clear();
            }
        }
        JArray ReadPackage(string p) => JArray.Parse(JsonConvert.SerializeObject(Game.LoadPackage(p).GetExports()));

        public JArray Read(string p) {
            if (loaded.TryGetValue(p, out var a)) return a;
            return loaded[p] = shared != null && p.StartsWith(Common, StringComparison.Ordinal)
                ? shared.CommonPanels.GetOrAdd(p, path => new(() => ReadPackage(path))).Value : ReadPackage(p);
        }
        public JObject? Find(JToken? r) {
            if ((r as JObject)?["ObjectPath"]?.Value<string>() is not {} c) return null;
            var i = c.LastIndexOf('.');
            return int.TryParse(c[(i + 1)..], out var n) && Read(c[..i]) is var a && n < a.Count ? (JObject)a[n] : null;
        }
        readonly Dictionary<JObject, Section> segments = new(ReferenceEqualityComparer.Instance);
        public Section Segment(string prop, JObject s) => segments.TryGetValue(s, out var t) ? t : segments[s] = new(prop, s);
        public static string? File(JToken? r) => (r as JObject)?["ObjectPath"]?.Value<string>() is {} c ? c[..c.LastIndexOf('.')]
            : null;
    }

    static (double From, double Until) Span(JToken? r) {
        double L(string n) => (int)N(r?["Value"]?[n]?["Type"], 2) == 2 ? n[0] == 'L' ? double.MinValue : double.MaxValue
            : N(r!["Value"]![n]!["Value"]?["Value"]);
        return (L("LowerBound"), L("UpperBound"));
    }

    static List<string> Data(DefaultFileProvider game) => [.. game.Files.Keys.Where(k => k.Contains("/UI/InGame/KillBanner/")
        && k.EndsWith(".uasset") && Brief(k).StartsWith("KillBannerData", StringComparison.OrdinalIgnoreCase)
        && !k.Contains("_Parent")).Select(k => "/Game" + k["ShooterGame/Content".Length..^7]).Order(StringComparer.Ordinal)];

    public static bool Again;  // reads the drawings and the sounds that are already there too

    // All the banners and the list of which one each skin color uses. banners <data> [part of the name]
    public static int Everything(DefaultFileProvider game, string cache, string? filter) {
        var folder = Path.Combine(cache, "banners");
        var tex = Path.Combine(folder, "tex");
        Directory.CreateDirectory(tex);
        Directory.CreateDirectory(Path.Combine(folder, "sound"));
        var every = Data(game).Where(d => filter == null || filter.Split(',')
            .Any(x => d.Contains(x, StringComparison.OrdinalIgnoreCase))).ToList();
        int good = 0, bad = 0;
        // Process variants on the same reader to reuse their panels and
        // sprites. Put large families first to keep the workers busy.
        static string Family(string path) {
            var name = Brief(path);
            var collection = name[(name.IndexOf('_') + 1)..].Split('_')[0];
            return collection.TrimEnd('0', '1', '2', '3', '4', '5', '6', '7', '8', '9');
        }
        var families = every.GroupBy(Family, StringComparer.OrdinalIgnoreCase)
            .Select(g => g.ToArray()).OrderByDescending(g => g.Length);
        var n = Math.Clamp(Environment.ProcessorCount / 2, 1, 5);
        game.ReadScriptData = true;
        var art = new SharedArt();
        Parallel.ForEach(Partitioner.Create(families, EnumerablePartitionerOptions.NoBuffering),
            new ParallelOptions { MaxDegreeOfParallelism = n }, family => {
            var l = new Reader(game, tex, art);
            foreach (var d in family) {
                try {
                    var rel = System.Diagnostics.Stopwatch.StartNew();
                    l.ConvertAsset(d, Path.Combine(folder, Brief(d) + ".banner"));
                    if (rel.Elapsed.TotalSeconds > 1)
                        Log.Step("Banner read", $"{Brief(d)} em {rel.Elapsed.TotalSeconds:0.0}s ({l.Report})");
                    Interlocked.Increment(ref good);
                } catch (Exception e) {
                    Interlocked.Increment(ref bad);
                    Console.WriteLine(
                        $"FAILED\t{Brief(d)}\t{e.GetType().Name}: {e.Message} {(Environment.GetEnvironmentVariable("EXTRACTOR_LOGIC") != null ? e.StackTrace : "")}");
                }
            }
        });
        Log.Step("Kill banners ready", $"{good} read, {bad} failures");
        foreach (var a in Notices) Log.Step("Notice", a);
        if (filter == null) {
            Skull(game, cache);
            List(game, cache);
        }
        return bad == 0 ? 0 : 1;
    }

    // The game keeps the uncensored version of the drawings (the skull of the common banner) in the "Mature" language folder,
    // under the same name. The existing ones sit next to the common one, with the ending ".adulto".
    public static int Skull(DefaultFileProvider game, string cache) {
        var tex = Path.Combine(cache, "banners", "tex");
        Directory.CreateDirectory(tex);
        var l = new Reader(game, tex);
        var n = 0;
        foreach (var k in game.Files.Keys.Where(k => k.Contains("/L10N/Mature/UI/InGame/KillBanner/",
            StringComparison.OrdinalIgnoreCase) && k.EndsWith(".uasset")).ToList()) {
            l.Texture("/Game" + k["ShooterGame/Content".Length..^7], ".mature");
            n++;
        }
        Log.Step("Uncensored kill banner drawings", $"{n}");
        return n > 0 ? 0 : 1;
    }

    // One line per skin color: chroma and the banner of each state. "abate": the state is the kill number (ORA); "estado": the
    // skin's roll (Popmonz); "so": one banner for everything.
    public static void List(DefaultFileProvider game, string cache) {
        var output = Path.Combine(cache, "banners", "list.txt");
        var lines = Directory.GetFiles(cache, "*.skins").SelectMany(File.ReadAllLines).Select(l => l.Split('\t'))
            .Where(l => l.Length == 3).AsParallel().AsOrdered().Select(l => {
            try {
                var skinPack = Stats.Inheritance(Stats.Standard(game, l[2]));
                var color = Stats.Inheritance(Stats.Standard(game, l[1]));
                var ops = Stats.Options(skinPack);
                if (ops.Length > 1 && ops.All(o => Stats.Part(o, "ActionAudioSet") != null)
                    && ops.All(o => Stats.Package(Stats.Part(o, "KillBannerData")) != null))
                    return $"{l[1]}\tabate\t{string.Join('\t', ops.Select(o => Brief(Stats.Package(Stats.Part(o, "KillBannerData")))))}";
                // Popmonz: the banner is that of the rolled creature, over the one the skin declares.
                if (Stats.Value(skinPack, "Skin Kill Banner Data") is UScriptArray list
                    && Weapon.Creatures(color[..1], skinPack) is {} whichOnes) {
                    var names = list.Properties.Select(p => Brief(Stats.Package(p.GenericValue))).ToArray();
                    return $"{l[1]}\testado\t{string.Join('\t', whichOnes.Select(i => names[i]))}";
                }
                var one = Stats.Package(Stats.Value(color, "KillBannerData"))
                    ?? Stats.Package(Stats.Value(skinPack, "KillBannerData"))
                    ?? (ops.Length > 0 ? Stats.Package(Stats.Part(ops[0], "KillBannerData")) : null);
                if (one != null) return $"{l[1]}\tso\t{Brief(one)}";
                return $"{l[1]}\tso\tKillBannerData_Base";
            } catch (Exception e) { return $"{l[1]}\tso\tKillBannerData_Base\tFAILED {e.Message}"; }
        }).ToList();
        File.WriteAllLines(output + ".parcial", lines);
        File.Move(output + ".parcial", output, true);
        Log.Step("Banner list ready",
            $"{lines.Count} cores, {lines.Count(l => l.Contains("KillBannerData_Base"))} with the common banner, {lines.Count(l => l.Contains("FAILED"))} failures");
    }
}
