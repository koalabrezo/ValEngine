using System.Collections.Concurrent;
using System.Diagnostics.CodeAnalysis;
using System.Runtime.CompilerServices;
using CUE4Parse.FileProvider;
using CUE4Parse.UE4.Assets;
using CUE4Parse.UE4.Assets.Exports;
using CUE4Parse.UE4.IO;
using CUE4Parse.UE4.Shaders;
using CUE4Parse.UE4.Wwise;
using CUE4Parse.UE4.Wwise.Objects.HIRC;

// Per-provider caches that avoid repeatedly scanning the full 400k-file VFS, re-parsing all 14k Wwise sound banks,
// re-loading 294 MPC candidate assets, or re-deserializing Blueprints/materials/textures across grips and requests.
sealed class FastCache {
    static readonly ConditionalWeakTable<DefaultFileProvider, FastCache> ByProvider = new();
    public static FastCache For(DefaultFileProvider game) => ByProvider.GetValue(game, static g => new FastCache(g));

    readonly DefaultFileProvider game;
    FastCache(DefaultFileProvider game) => this.game = game;

    // --- File index caches (built lazily once per provider) ---
    readonly object indexGate = new();
    Dictionary<string, string>? eventPaths;
    Dictionary<string, string>? looseWems;
    Dictionary<string, string>? bnkByRelPath;
    string[]? primaryAssets;
    string[]? animAssets;
    Dictionary<string, string>? enumPaths;
    string? initBnkPath;

    public Dictionary<string, string> EventPaths {
        get {
            if (eventPaths != null) return eventPaths;
            lock (indexGate) {
                if (eventPaths != null) return eventPaths;
                var d = new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase);
                foreach (var k in game.Files.Keys)
                    if (k.EndsWith(".uasset", StringComparison.OrdinalIgnoreCase)
                        && k.Contains("/WwiseAudio/Events/", StringComparison.OrdinalIgnoreCase))
                        d.TryAdd(Path.GetFileNameWithoutExtension(k), k);
                return eventPaths = d;
            }
        }
    }

    public string? FindInitBnk() {
        if (initBnkPath != null) return initBnkPath;
        const string direct = "ShooterGame/Content/WwiseAudio/Init.bnk";
        if (game.Files.ContainsKey(direct)) return initBnkPath = direct;
        return initBnkPath = game.Files.Keys.FirstOrDefault(k => k.EndsWith("/WwiseAudio/Init.bnk", StringComparison.OrdinalIgnoreCase));
    }

    public string? FindBnk(string relPath) {
        var norm = relPath.Replace('\\', '/').TrimStart('/');
        var direct = "ShooterGame/Content/WwiseAudio/" + norm;
        if (game.Files.ContainsKey(direct)) return direct;
        if (bnkByRelPath == null) {
            lock (indexGate) {
                if (bnkByRelPath == null) {
                    var d = new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase);
                    foreach (var k in game.Files.Keys)
                        if (k.EndsWith(".bnk", StringComparison.OrdinalIgnoreCase)) {
                            var idx = k.IndexOf("/WwiseAudio/", StringComparison.OrdinalIgnoreCase);
                            if (idx >= 0) d.TryAdd(k[(idx + "/WwiseAudio/".Length)..], k);
                        }
                    bnkByRelPath = d;
                }
            }
        }
        return bnkByRelPath.TryGetValue(norm, out var found) ? found : null;
    }

    public string? FindWem(uint id) {
        var s = id.ToString();
        var en = "ShooterGame/Content/WwiseAudio/Media/en-US/" + s + ".wem";
        if (game.Files.ContainsKey(en)) return en;
        var plain = "ShooterGame/Content/WwiseAudio/Media/" + s + ".wem";
        if (game.Files.ContainsKey(plain)) return plain;
        if (looseWems == null) {
            lock (indexGate) {
                if (looseWems == null) {
                    var d = new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase);
                    foreach (var k in game.Files.Keys)
                        if (k.EndsWith(".wem", StringComparison.OrdinalIgnoreCase)
                            && k.Contains("/WwiseAudio/Media/", StringComparison.OrdinalIgnoreCase)) {
                            var name = Path.GetFileNameWithoutExtension(k);
                            if (!d.TryGetValue(name, out var prev)
                                || (k.Contains("/en-US/", StringComparison.OrdinalIgnoreCase)
                                    && !prev.Contains("/en-US/", StringComparison.OrdinalIgnoreCase)))
                                d[name] = k;
                        }
                    looseWems = d;
                }
            }
        }
        return looseWems.TryGetValue(s, out var found) ? found : null;
    }

    public string[] PrimaryAssets {
        get {
            if (primaryAssets != null) return primaryAssets;
            lock (indexGate) {
                return primaryAssets ??= [.. game.Files.Keys.Where(k =>
                    k.EndsWith("_PrimaryAsset.uasset", StringComparison.OrdinalIgnoreCase))];
            }
        }
    }

    public string[] AnimAssets {
        get {
            if (animAssets != null) return animAssets;
            lock (indexGate) {
                return animAssets ??= [.. game.Files.Keys.Where(k =>
                    k.EndsWith(".uasset", StringComparison.OrdinalIgnoreCase)
                    && k.Contains("/Anims/", StringComparison.OrdinalIgnoreCase)
                    && !k.Contains("/3P/", StringComparison.OrdinalIgnoreCase))
                    .Select(k => "/Game" + k["ShooterGame/Content".Length..^7])];
            }
        }
    }

    public string? FindEnumAsset(string enumName) {
        if (enumPaths == null) {
            lock (indexGate) {
                if (enumPaths == null) {
                    var d = new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase);
                    foreach (var k in game.Files.Keys)
                        if (k.EndsWith(".uasset", StringComparison.OrdinalIgnoreCase))
                            d.TryAdd(Path.GetFileNameWithoutExtension(k), k);
                    enumPaths = d;
                }
            }
        }
        return enumPaths.TryGetValue(enumName, out var found) ? found : null;
    }

    // --- Shared Shader Bytecode Archive index ---
    readonly object shaderGate = new();
    public Dictionary<string, (FIoStoreShaderCodeArchive A, int I)>? ShaderMap;
    public IoStoreReader[] ShaderReaders = [];

    public (Dictionary<string, (FIoStoreShaderCodeArchive A, int I)> Map, IoStoreReader[] Readers) GetShaderIndex() {
        if (ShaderMap != null) return (ShaderMap, ShaderReaders);
        lock (shaderGate) {
            if (ShaderMap != null) return (ShaderMap, ShaderReaders);
            var readers = game.MountedVfs.OfType<IoStoreReader>().ToArray();
            var archives = game.Files.Values
                .Where(f => f.Extension == "ushaderbytecode" && f.Path.Contains("SM5") && !f.Path.Contains("Global"))
                .AsParallel()
                .Select(f => {
                    using var r = f.CreateReader();
                    return new FShaderCodeArchive(r).SerializedShaders as FIoStoreShaderCodeArchive;
                })
                .OfType<FIoStoreShaderCodeArchive>()
                .ToArray();
            var total = archives.Sum(a => a.ShaderMapHashes.Length);
            var map = new Dictionary<string, (FIoStoreShaderCodeArchive A, int I)>(total);
            foreach (var a in archives)
                for (var i = 0; i < a.ShaderMapHashes.Length; i++)
                    map.TryAdd(a.ShaderMapHashes[i].ToString()!, (a, i));
            ShaderReaders = readers;
            ShaderMap = map;
            return (ShaderMap, ShaderReaders);
        }
    }

    // --- Shared Material Parameter Collection (MPC) cache ---
    public readonly Dictionary<string, (float[] Values, Paints.Collections Owner)> Mpcs = new(StringComparer.OrdinalIgnoreCase);
    public readonly HashSet<string> ScannedMpcPackages = new(StringComparer.OrdinalIgnoreCase);
    public bool ScannedMpcTier1, ScannedMpcTier2;

    // --- Shared Lazy Wwise Bank & Decoded Audio cache ---
    public readonly object WwiseGate = new();
    public Dictionary<uint, float>? InitParams;
    public readonly Dictionary<uint, object> InitObjects = [];
    public string? InitSummary;
    public readonly Dictionary<uint, List<Hierarchy>> WwiseHierarchies = [];
    public readonly HashSet<string> LoadedWwiseBanks = new(StringComparer.OrdinalIgnoreCase);
    public readonly HashSet<string> LoadedWwiseEvents = new(StringComparer.OrdinalIgnoreCase);
    public readonly Dictionary<uint, byte[]> WwiseBankMedia = [];
    public readonly ConcurrentDictionary<uint, Sounds.Variant> DecodedWems = new();
    public WwiseProvider? FallbackWwise;

    public void TrimWwiseIfLarge() {
        if (DecodedWems.Count > 384) DecodedWems.Clear();
        if (LoadedWwiseBanks.Count > 600) {
            WwiseHierarchies.Clear();
            LoadedWwiseBanks.Clear();
            LoadedWwiseEvents.Clear();
            WwiseBankMedia.Clear();
        }
    }

    // --- Shared Blueprint / Script immutable caches ---
    public readonly Dictionary<string, object> ScriptClasses = new(StringComparer.OrdinalIgnoreCase);
    public readonly Dictionary<string, Dictionary<string, double>?> ScriptEnums = new(StringComparer.OrdinalIgnoreCase);

    public void TrimScriptIfLarge() {
        if (ScriptClasses.Count > 256) ScriptClasses.Clear();
    }

    // --- Shared Arms skeletal mesh metadata (immutable across all skins) ---
    public object? CachedArms;

    // --- Scoped per-skin-conversion package/material/texture caches (freed after ConvertSkin) ---
    int scopeDepth;
    readonly Dictionary<(string Path, bool Script, bool Shaders), IPackage?> scopedPackages = [];
    readonly Dictionary<(string Path, bool Script, bool Shaders), UObject[]?> scopedExports = [];
    readonly Dictionary<(string Name, bool Shaders), UObject?> scopedMaterialObjects = [];
    readonly Dictionary<(string Path, int Largest, bool OfWeapon), Texture?> scopedTextures = [];

    public IDisposable BeginSkinScope() {
        scopeDepth++;
        return new ScopeGuard(this);
    }

    void EndSkinScope() {
        if (--scopeDepth > 0) return;
        scopeDepth = 0;
        scopedPackages.Clear();
        scopedExports.Clear();
        scopedMaterialObjects.Clear();
        scopedTextures.Clear();
        TrimWwiseIfLarge();
        TrimScriptIfLarge();
    }

    sealed class ScopeGuard(FastCache owner) : IDisposable {
        bool done;
        public void Dispose() {
            if (done) return;
            done = true;
            owner.EndSkinScope();
        }
    }

    public bool TryGetPackage(string path, [NotNullWhen(true)] out IPackage? package) {
        if (scopeDepth <= 0) return game.TryLoadPackage(path, out package);
        var key = (path, game.ReadScriptData, game.ReadShaderMaps);
        if (scopedPackages.TryGetValue(key, out package)) return package != null;
        if (!game.TryLoadPackage(path, out package)) package = null;
        scopedPackages[key] = package;
        return package != null;
    }

    public UObject[]? TryGetExports(string path) {
        if (scopeDepth <= 0) return game.TryLoadPackage(path, out var p) ? [.. p.GetExports()] : null;
        var key = (path, game.ReadScriptData, game.ReadShaderMaps);
        if (scopedExports.TryGetValue(key, out var ex)) return ex;
        if (!TryGetPackage(path, out var pkg)) return scopedExports[key] = null;
        return scopedExports[key] = [.. pkg.GetExports()];
    }

    public UObject[] GetExports(string path) => TryGetExports(path) ?? [.. game.LoadPackage(path).GetExports()];

    public bool TryGetMaterialObject(string name, [NotNullWhen(true)] out UObject? obj) {
        if (scopeDepth <= 0) return game.TryLoadPackageObject(name, out obj);
        var key = (name, game.ReadShaderMaps);
        if (scopedMaterialObjects.TryGetValue(key, out obj)) return obj != null;
        if (!game.TryLoadPackageObject(name, out obj)) obj = null;
        scopedMaterialObjects[key] = obj;
        return obj != null;
    }

    public bool TryGetTexture(string path, int largest, bool ofWeapon, out Texture? tex) {
        if (scopeDepth <= 0) {
            tex = null;
            return false;
        }
        return scopedTextures.TryGetValue((path, largest, ofWeapon), out tex);
    }

    public void PutTexture(string path, int largest, bool ofWeapon, Texture? tex) {
        if (scopeDepth > 0) scopedTextures[(path, largest, ofWeapon)] = tex;
    }
}
