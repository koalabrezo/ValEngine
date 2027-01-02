using CUE4Parse.FileProvider;
using CUE4Parse.UE4.Assets.Exports;
using CUE4Parse.UE4.Assets.Exports.Texture;
using CUE4Parse.UE4.Assets.Objects;

// The picture of a map in the minimap of the game, and where it goes: <map>.minimap.
// "TRP1"; four numbers: u = y * the first + the third, v = x * the second + the fourth, from 0 to 1 and in cm; then the texture, as in a map.
static class MapPicture {
    public static void Save(DefaultFileProvider game, string code, string output) {
        var fields = Interface(game, code);
        float Number(string name) {
            foreach (var (n, v) in fields)
                if (Plain(n).Contains(name, StringComparison.OrdinalIgnoreCase) && v is float or double)
                    return Convert.ToSingle(v, System.Globalization.CultureInfo.InvariantCulture);
            throw new InvalidDataException($"{code} has no {name}; it has {string.Join(", ", fields.Select(f => f.Name))}");
        }
        float[] place = [Number("XMultiplier"), Number("YMultiplier"), Number("XScalarToAdd"), Number("YScalarToAdd")];
        var mats = new Materials(game) { OfWeapon = true };
        var file = Pictures(game, code, fields).FirstOrDefault(f => game.TryLoadPackageObject<UTexture2D>(f, out var t) && mats.Tex(t) >= 0)
            ?? throw new InvalidDataException($"{code} has no picture that can be read");
        var x = mats.Textures[0];
        Log.Step("Minimap", $"{file} {x.W}x{x.H}, format {(int)x.Format}, {string.Join(" ", place)}");
        using (var w = new BinaryWriter(File.Create(output + ".partial"))) {
            w.Write("TRP1"u8);
            foreach (var n in place) w.Write(n);
            Map.WriteMaterials(w, [x], []);
        }
        File.Move(output + ".partial", output, true);
    }

    // Every field of what the interface knows of the map, the ones inside groups too.
    static List<(string Name, object? Value)> Interface(DefaultFileProvider game, string code) {
        var folder = $"/Game/Maps/{code}/{code}_";
        var file = folder + "UIData";
        if (!Exists(game, file))
            file = Fields(game, folder + "PrimaryAsset").Where(f => Plain(f.Name).Contains("UIData", StringComparison.OrdinalIgnoreCase))
                .Select(f => Stats.Package(f.Value)).FirstOrDefault(f => f != null) ?? throw new InvalidDataException($"{code} has no interface data");
        return Fields(game, file);
    }

    static List<(string Name, object? Value)> Fields(DefaultFileProvider game, string package) {
        var all = game.LoadPackage(package).GetExports().ToList();
        // what a class says by default, or the objects themselves when it is not a class
        var main = all.FirstOrDefault(e => e.Name.StartsWith("Default__"));
        return [.. (main != null ? Stats.Inheritance(main) : all).SelectMany(o => Inside(o))];
    }

    static IEnumerable<(string Name, object? Value)> Inside(IPropertyHolder h) {
        foreach (var p in h.Properties) {
            var v = p.Tag?.GenericValue;
            yield return (p.Name.Text, v);
            if ((v as FScriptStruct)?.StructType is IPropertyHolder group)
                foreach (var f in Inside(group)) yield return f;
        }
    }

    // The best first: what the interface calls the minimap, with the whole map uncovered before the rest; then the same folder by its name.
    static IEnumerable<string> Pictures(DefaultFileProvider game, string code, List<(string Name, object? Value)> fields) {
        static bool Says(string text, string what) => text.Contains(what, StringComparison.OrdinalIgnoreCase);
        var named = fields.Select(f => (f.Name, File: Stats.Package(f.Value))).Where(f => f.File != null)
            .Where(f => Says(f.Name, "Minimap") || Says(f.File!, "/Minimap/")).Select(f => f.File!);
        const string Folder = "ShooterGame/Content/UI/InGame/Minimap/Maps/";
        var found = game.Files.Keys.Where(k => k.EndsWith(".uasset", StringComparison.OrdinalIgnoreCase)
                && (Says(k, $"{Folder}{code}/") || Says(k, $"{Folder}{Hud.NameOf(code)}/")) && Says(k, "Revealed"))
            .Order(StringComparer.Ordinal).Select(k => "/Game/" + k["ShooterGame/Content/".Length..^".uasset".Length]);
        return named.OrderBy(f => Says(f, "Revealed") ? 0 : 1).Concat(found).Distinct();
    }

    static string Plain(string name) => name.Replace(" ", "").Replace("_", "");
    static bool Exists(DefaultFileProvider game, string file) => game.Files.ContainsKey("ShooterGame/Content" + file["/Game".Length..] + ".uasset");
}
