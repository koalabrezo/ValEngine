using System.Numerics;
using System.Text;
using CUE4Parse.FileProvider;
using CUE4Parse.UE4.Assets.Exports;
using CUE4Parse.UE4.Assets.Objects;
using CUE4Parse.UE4.Assets.Objects.Properties;
using CUE4Parse.UE4.Objects.UObject;

// Gun buddies: catalog of every buddy in the installed game and conversion of one to the .hands look format
// (materials, paints, model, what moves by itself), so the engine reads it with readHands. Local data only.
// list.txt: name, file, primary asset, kind (normal, rank or riot). The rank and Riot ones come first in use,
// but the catalog is whole: choosing any of them works the same.
sealed partial class Weapon {
    public sealed record BuddyInfo(string Name, string File, string Primary, string Kind);

    static readonly string[] RankNames = ["Iron", "Bronze", "Silver", "Gold", "Platinum", "Diamond", "Ascendant",
        "Immortal", "Radiant"];

    static string BuddyKind(string name, string primary) {
        var all = name + " " + primary;
        if (all.Contains("Riot", StringComparison.OrdinalIgnoreCase)
            || all.Contains("FistBump", StringComparison.OrdinalIgnoreCase)
            || all.Contains("Fist Bump", StringComparison.OrdinalIgnoreCase)) return "riot";
        var ranked = all.Contains("Ranked", StringComparison.OrdinalIgnoreCase)
            || all.Contains("Rank", StringComparison.OrdinalIgnoreCase)
            || all.Contains("ActRank", StringComparison.OrdinalIgnoreCase);
        if (ranked && RankNames.Any(r => all.Contains(r, StringComparison.OrdinalIgnoreCase))) return "rank";
        // the episode reward buddies are named after the rank alone in some acts
        if (RankNames.Any(r => name.StartsWith(r + " ", StringComparison.OrdinalIgnoreCase)
            && name.Contains("Buddy", StringComparison.OrdinalIgnoreCase)
            && (name.Contains("Episode", StringComparison.OrdinalIgnoreCase)
                || name.Contains("Act", StringComparison.OrdinalIgnoreCase)))) return "rank";
        return "normal";
    }

    public static List<BuddyInfo> Buddies(DefaultFileProvider game) {
        var primaries = game.Files.Keys
            .Where(k => k.Contains("/Equippables/Buddies/", StringComparison.OrdinalIgnoreCase)
                && k.EndsWith("_PrimaryAsset.uasset", StringComparison.OrdinalIgnoreCase)
                && !k.Contains("/VFX/", StringComparison.OrdinalIgnoreCase))
            .ToArray();
        // one entry per folder: the buddy itself over its levels, else the highest level
        var chosen = primaries.GroupBy(k => k[..k.LastIndexOf('/')], StringComparer.OrdinalIgnoreCase)
            .Select(g => g.OrderBy(k => System.Text.RegularExpressions.Regex.IsMatch(k, @"_Lv\d+_PrimaryAsset")
                    ? 1 : 0)
                .ThenByDescending(k => System.Text.RegularExpressions.Regex.Match(k, @"_Lv(\d+)_") is { Success: true } m
                    ? int.Parse(m.Groups[1].Value) : 0)
                .First())
            .ToArray();
        var r = new List<BuddyInfo>();
        foreach (var k in chosen) {
            var primary = "/Game" + k["ShooterGame/Content".Length..^".uasset".Length];
            string? name = null;
            try {
                var chain = Stats.Inheritance(Stats.Standard(game, primary));
                if (Stats.Package(Stats.Value(chain, "UIData")) is {} ui)
                    name = Stats.Value(Stats.Inheritance(Stats.Standard(game, ui)), "DisplayName")?.ToString();
                name ??= Stats.Value(chain, "DisplayName")?.ToString();
            } catch (Exception) { /* the folder name below stands in */ }
            var folder = k.Split('/')[^2];
            name = string.IsNullOrWhiteSpace(name) ? folder : name.Trim();
            var file = string.Concat(folder.Select(c => char.IsLetterOrDigit(c) || c is '-' or '_' ? c : '_'));
            r.Add(new(name, file, primary, BuddyKind(name, primary)));
        }
        // rank and Riot first, then the rest by name: what was asked for is at the top of the list
        return [.. r.OrderBy(b => b.Kind == "rank" ? 0 : b.Kind == "riot" ? 1 : 2)
            .ThenBy(b => b.Name, StringComparer.OrdinalIgnoreCase)];
    }

    // Catalog, and conversion of those whose name or kind matches the filter (all of them without one).
    public static int ConvertBuddies(DefaultFileProvider game, string data, string? filter) {
        var folder = Directory.CreateDirectory(Path.Combine(data, "charms")).FullName;
        var all = Buddies(game);
        var wanted = all.Where(b => filter == null || b.Kind == filter
            || b.Name.Contains(filter, StringComparison.OrdinalIgnoreCase)
            || b.File.Contains(filter, StringComparison.OrdinalIgnoreCase)).ToArray();
        var failed = 0;
        Parallel.ForEach(wanted, new ParallelOptions { MaxDegreeOfParallelism = 3 }, b => {
            try {
                new Weapon(game).ConvertBuddy(b.Primary, Path.Combine(folder, b.File + ".buddy"));
                Versions.Done(Path.Combine(folder, b.File + ".buddy"));
            } catch (Exception e) {
                Interlocked.Increment(ref failed);
                Log.Step("Notice", $"buddy {b.Name} not read: {e.Message}");
            }
        });
        var list = Path.Combine(folder, "list.txt");
        File.WriteAllLines(list + ".parcial", all.Select(b => $"{b.Name}\t{b.File}\t{b.Primary}\t{b.Kind}"),
            new UTF8Encoding(false));
        File.Move(list + ".parcial", list, true);
        Log.Step("Buddies ready", $"{all.Count} in the list ({all.Count(b => b.Kind == "rank")} rank, "
            + $"{all.Count(b => b.Kind == "riot")} Riot), {wanted.Length - failed} read now");
        return failed > 0 ? 1 : 0;
    }

    // The mesh of the buddy: a component of its blueprint, a field of its asset, or a model of its folder.
    (string? Mesh, bool Skeletal, string[] Materials, string Graph) BuddyMesh(List<UObject> chain, string primary) {
        string[] Overrides(List<UObject> c) => Stats.Value(c, "OverrideMaterials") is UScriptArray l
            ? l.Properties.Select(p => (p.GenericValue as FPackageIndex)?.ResolvedObject?.GetPathName() ?? "").ToArray()
            : Stats.Packages(Stats.Value(c, "MaterialOverrides")).ToArray();
        foreach (var o in chain)
            foreach (var e in o.Owner?.GetExports() ?? []) {
                if (!e.ExportType.Contains("MeshComponent")) continue;
                var c = Stats.Inheritance(e);
                var skeletal = Stats.Package(Stats.Value(c, "SkeletalMesh") ?? Stats.Value(c, "SkinnedAsset"));
                var rigid = Stats.Package(Stats.Value(c, "StaticMesh"));
                if (skeletal != null || rigid != null)
                    return (skeletal ?? rigid, skeletal != null, Overrides(c),
                        Stats.Package(Stats.Value(c, "AnimClass")) ?? "");
            }
        foreach (var field in new[] { "1P Mesh", "Mesh 1P", "Buddy Mesh", "Charm Mesh", "SkeletalMesh", "SkinnedAsset",
                     "StaticMesh", "Mesh" })
            if (Stats.Package(Stats.Value(chain, field)) is {} mesh)
                return (mesh, !field.Contains("Static"), Overrides(chain),
                    Stats.Package(Stats.Value(chain, "AnimClass")) ?? "");
        // any package referenced anywhere in the asset (nested groups, arrays, maps) that holds a mesh:
        // some buddies (EP4 Immortal) keep the model behind a field none of the names above match
        var refs = new List<string>();
        void Scan(object? v, int depth) {
            if (v == null || depth > 6) return;
            if (Stats.Package(v) is {} p) { refs.Add(p); return; }
            switch (v) {
                case UScriptArray a: foreach (var x in a.Properties) Scan(x.GenericValue, depth + 1); break;
                case UScriptSet s: foreach (var x in s.Properties) Scan(x.GenericValue, depth + 1); break;
                case UScriptMap m: foreach (var (k, x) in m.Properties) { Scan(k.GenericValue, depth + 1); Scan(x?.GenericValue, depth + 1); } break;
                case FScriptStruct st when st.StructType is IPropertyHolder h:
                    foreach (var x in h.Properties) Scan(x.Tag?.GenericValue, depth + 1); break;
                case string s when s.Contains("/Game/", StringComparison.OrdinalIgnoreCase):
                    refs.Add(s.Split('.')[0]); break;
            }
        }
        foreach (var o in chain) {
            foreach (var e in o.Owner?.GetExports() ?? [])
                foreach (var prop in e.Properties) Scan(prop.Tag?.GenericValue, 0);
            foreach (var prop in o.Properties) Scan(prop.Tag?.GenericValue, 0);
        }
        // Follow the reference graph: newer rank buddies (EP3 on, V25A6, V26) keep the model in a shared
        // blueprint outside their folder, so checking only the referenced package itself finds no mesh.
        // Walk referenced packages a few levels, inspecting mesh components and their fields as we go.
        var seen = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
        var queue = new Queue<(string, int)>(refs.Distinct(StringComparer.OrdinalIgnoreCase)
            .OrderByDescending(k => k.Contains("/1P/", StringComparison.OrdinalIgnoreCase))
            .ThenByDescending(k => k.Contains("Buddy", StringComparison.OrdinalIgnoreCase)
                || k.Contains("Charm", StringComparison.OrdinalIgnoreCase))
            .Select(k => (k, 0)));
        while (queue.Count > 0 && seen.Count < 400) {
            var (k, depth) = queue.Dequeue();
            if (!seen.Add(k) || !game.TryLoadPackage(k, out var pack)) continue;
            var exports = pack.GetExports();
            if (exports.Any(e => e.ExportType == "SkeletalMesh")) return (k, true, Overrides(chain), "");
            if (exports.Any(e => e.ExportType == "StaticMesh")) return (k, false, Overrides(chain), "");
            foreach (var e in exports.Where(e => e.ExportType.Contains("MeshComponent"))) {
                var c = Stats.Inheritance(e);
                var skeletal = Stats.Package(Stats.Value(c, "SkeletalMesh") ?? Stats.Value(c, "SkinnedAsset"));
                var rigid = Stats.Package(Stats.Value(c, "StaticMesh"));
                if (skeletal != null || rigid != null)
                    return (skeletal ?? rigid, skeletal != null,
                        Overrides(c) is { Length: > 0 } o ? o : Overrides(chain),
                        Stats.Package(Stats.Value(c, "AnimClass")) ?? "");
            }
            if (depth >= 3) continue;
            var more = new List<string>();
            void Scan2(object? v, int d) {
                if (v == null || d > 6) return;
                if (Stats.Package(v) is {} p) { more.Add(p); return; }
                switch (v) {
                    case UScriptArray a: foreach (var x in a.Properties) Scan2(x.GenericValue, d + 1); break;
                    case UScriptSet s: foreach (var x in s.Properties) Scan2(x.GenericValue, d + 1); break;
                    case UScriptMap m: foreach (var (kk, x) in m.Properties) { Scan2(kk.GenericValue, d + 1); Scan2(x?.GenericValue, d + 1); } break;
                    case FScriptStruct st when st.StructType is IPropertyHolder h:
                        foreach (var x in h.Properties) Scan2(x.Tag?.GenericValue, d + 1); break;
                    case string s when s.Contains("/Game/", StringComparison.OrdinalIgnoreCase):
                        more.Add(s.Split('.')[0]); break;
                }
            }
            foreach (var e in exports) foreach (var prop in e.Properties) Scan2(prop.Tag?.GenericValue, 0);
            foreach (var m in more.Distinct(StringComparer.OrdinalIgnoreCase)
                         .OrderByDescending(m => m.Contains("Buddy", StringComparison.OrdinalIgnoreCase)
                             || m.Contains("Charm", StringComparison.OrdinalIgnoreCase)
                             || m.Contains("/1P/", StringComparison.OrdinalIgnoreCase)))
                if (!seen.Contains(m)) queue.Enqueue((m, depth + 1));
        }
        Log.Step("Notice", $"buddy without model: {primary} ({seen.Count} packages searched)");
        // a model of its own folder, first person first
        var folder = primary[..(primary.LastIndexOf('/') + 1)];
        var parent = folder[..folder.TrimEnd('/').LastIndexOf('/')];
        var token = folder.TrimEnd('/').Split('/')[^1];
        var near = game.Files.Keys.Where(k => ("/Game" + k["ShooterGame/Content".Length..])
                .StartsWith(parent, StringComparison.OrdinalIgnoreCase) && k.EndsWith(".uasset"))
            .Select(k => "/Game" + k["ShooterGame/Content".Length..^".uasset".Length])
            .OrderByDescending(k => k.Contains(token, StringComparison.OrdinalIgnoreCase))
            .ThenByDescending(k => k.Contains("/1P/", StringComparison.OrdinalIgnoreCase))
            .ThenByDescending(k => k.EndsWith("_Skelmesh", StringComparison.OrdinalIgnoreCase))
            .ToArray();
        foreach (var k in near) {
            if (!game.TryLoadPackage(k, out var pack)) continue;
            if (pack.GetExports().Any(e => e.ExportType == "SkeletalMesh")) return (k, true, [], "");
            if (pack.GetExports().Any(e => e.ExportType == "StaticMesh")) return (k, false, [], "");
        }
        return (null, false, [], "");
    }

    public void ConvertBuddy(string primary, string output) {
        var chain = Stats.Inheritance(Stats.Standard(game, primary));
        var (mesh, skeletal, materials, graph) = BuddyMesh(chain, primary);
        if (mesh == null) throw new InvalidDataException("no model found for " + primary);
        using var body = new MemoryStream();
        using var w = new BinaryWriter(body);
        if (skeletal) {
            var m = Open(mesh);
            Write(w, m, materials, Used(m));
            if (graph != "") {
                // what hangs and swings by itself, read from its animation program as with the agents
                var agent = new Agent("", "", mesh, graph, materials, "", "", "", primary, "", "");
                WriteOwnMoves(w, agent, m);
            } else WriteStill(w);
        } else {
            using var rigid = new MemoryStream();
            using var rw = new BinaryWriter(rigid);
            WriteMagazine(rw, mesh, materials, 10);
            rw.Flush();
            var bytes = rigid.ToArray();
            w.Write(bytes, 4, bytes.Length - 4);  // without the "there is one" count: the model itself
            WriteStill(w);
        }
        Directory.CreateDirectory(Path.GetDirectoryName(Path.GetFullPath(output))!);
        var tmp = output + ".parcial";
        using (var f = new BinaryWriter(File.Create(tmp))) {
            f.Write("TRH4"u8);
            Map.WriteMaterials(f, mats.Textures, allReady);
            Paints.Write(f, paints);
            f.Write(body.ToArray());
        }
        File.Move(tmp, output, true);
        Log.Step("Buddy ready", $"{Brief(primary)}: {new FileInfo(output).Length / 1024.0:0} KB");
    }

    // Nothing moves by itself: the engine swings the whole buddy from the weapon socket.
    void WriteStill(BinaryWriter w) {
        w.Write(0);  // still
        w.Write(0);  // idle
        w.Write(0);  // loose
        w.Write(0);  // driven
        w.Write(0);
        new Effects(game).Write(w, Text, OfParticle, WriteMesh);
        w.Write(0);
        w.Write(0);
    }
}
