using System.Runtime.CompilerServices;
using CUE4Parse.FileProvider;
using CUE4Parse.FileProvider.Objects;
using CUE4Parse.UE4.Assets;
using CUE4Parse.UE4.Versions;

// Asset graphs repeatedly reference the same packages. Keep a sliding window
// of those packages. CUE4Parse decodes exports lazily,
// so don't share them between threads or between different decoding modes.
sealed class ImportFiles(string folder) : DefaultFileProvider(folder, SearchOption.TopDirectoryOnly,
    new VersionContainer(EGame.GAME_Valorant), StringComparer.OrdinalIgnoreCase) {
    readonly record struct Key(GameFile File, bool Script, bool Shaders);
    sealed class Window {
        public readonly Dictionary<Key, IPackage> Packages = [];
        public readonly Queue<Key> Order = [];
        public long Bytes;
    }
    readonly ThreadLocal<Window> windows = new(() => new());
    public void ReleaseWindow() {
        if (windows.IsValueCreated) windows.Value = new Window();
    }

    public override IPackage LoadPackage(GameFile file) {
        const long limit = 24L * 1024 * 1024;
        if (file.Size > limit / 4) return base.LoadPackage(file);
        var window = windows.Value!;
        var key = new Key(file, ReadScriptData, ReadShaderMaps);
        if (window.Packages.TryGetValue(key, out var known)) return known;
        var package = base.LoadPackage(file);
        if (window.Packages.TryAdd(key, package)) {
            window.Order.Enqueue(key);
            window.Bytes += file.Size;
            while (window.Order.Count > 1024 || window.Bytes > limit) {
                var old = window.Order.Dequeue();
                window.Packages.Remove(old);
                window.Bytes -= old.File.Size;
            }
        }
        return package;
    }
}

// Avoid walking every mounted filename inside each material, grip and script
// lookup. Each index is built only in processes that actually need it.
static class AssetNames {
    static readonly ConditionalWeakTable<DefaultFileProvider, Lazy<Dictionary<string, string>>> names = new();
    static readonly ConditionalWeakTable<DefaultFileProvider, Lazy<string[]>> equipment = new();

    static Dictionary<string, string> ByName(DefaultFileProvider game) {
        var result = new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase);
        foreach (var key in game.Files.Keys)
            if (key.EndsWith(".uasset", StringComparison.OrdinalIgnoreCase))
                result.TryAdd(Path.GetFileNameWithoutExtension(key), key);
        return result;
    }

    public static string? Find(DefaultFileProvider game, string name) {
        if (name.Contains('/')) {
            var suffix = "/" + name + ".uasset";
            return game.Files.Keys.FirstOrDefault(k => k.EndsWith(suffix, StringComparison.OrdinalIgnoreCase));
        }
        return names.GetValue(game, static p => new(() => ByName(p))).Value.GetValueOrDefault(name);
    }

    public static string[] Equipment(DefaultFileProvider game) => equipment.GetValue(game, static p => new(() =>
        [.. p.Files.Keys.Where(k => k.EndsWith(".uasset", StringComparison.OrdinalIgnoreCase)
            && (k.Contains("/Guns/", StringComparison.OrdinalIgnoreCase)
                || k.Contains("/Equippables/Melee/", StringComparison.OrdinalIgnoreCase)))])).Value;
}
