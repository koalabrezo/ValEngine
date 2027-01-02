using System.Buffers.Binary;
using System.Collections.Concurrent;
using System.Runtime.CompilerServices;
using CUE4Parse.FileProvider;
using CUE4Parse.FileProvider.Objects;
using CUE4Parse.UE4.Assets.Exports.Wwise;
using CUE4Parse.UE4.Assets.Objects;
using CUE4Parse.UE4.Wwise;
using CUE4Parse.UE4.Wwise.Enums;
using CUE4Parse.UE4.Wwise.Objects;
using CUE4Parse.UE4.Wwise.Objects.HIRC;

// One index per mounted installation. Sound banks contain a directory of variable-length
// objects (HIRC) and one of embedded recordings (DIDX). Index only their IDs. CUE4Parse
// still reads the actual objects, including their volume curves, filters and random sets.
sealed class AudioBanks {
    static readonly ConditionalWeakTable<DefaultFileProvider, Lazy<AudioBanks>> indexes = new();
    public static AudioBanks For(DefaultFileProvider game) =>
        indexes.GetValue(game, static g => new(() => new AudioBanks(g))).Value;

    readonly DefaultFileProvider game;
    readonly Dictionary<string, string> events = new(StringComparer.OrdinalIgnoreCase);
    readonly Dictionary<string, string> loose = [];
    readonly Dictionary<uint, GameFile> objects = [], media = [];
    readonly ConcurrentDictionary<GameFile, Lazy<Bank>> loaded = new();
    readonly Queue<GameFile> opened = [];
    readonly Dictionary<uint, Sounds.Variant> decoded = [];
    readonly Queue<uint> order = [];
    int samples;
    readonly Lazy<WwiseProvider> full;
    readonly bool indexed;
    readonly string? init;
    public readonly Lazy<(Dictionary<uint, float> Parameters, Dictionary<uint, object> Buses)> Initial;

    sealed class Bank {
        public readonly Dictionary<uint, Hierarchy> Nodes = [];
        public readonly Dictionary<string, FDeferredByteData> Audio;
        public Bank(GameFile file) {
            using var ar = new FWwiseArchive(file.NameWithoutExtension, file.Read());
            var reader = new WwiseReader(ar, new WwiseGameFileSource(file));
            foreach (var h in reader.Hierarchies ?? []) Nodes.TryAdd(h.Data.Id, h);
            Audio = reader.WwiseEncodedMedias;
        }
    }

    // Limit detailed banks during a long Collection session or a bulk import.
    // Several events can use the same large bank, so keep it through a run of
    // neighboring requests. Never block an unrelated lookup during parsing.
    Bank Open(GameFile file) {
        if (!loaded.TryGetValue(file, out var entry)) lock (opened) {
            if (!loaded.TryGetValue(file, out entry)) {
                loaded[file] = entry = new(() => new Bank(file));
                opened.Enqueue(file);
                if (opened.Count > 1024) loaded.TryRemove(opened.Dequeue(), out _);
            }
        }
        return entry.Value;
    }

    AudioBanks(DefaultFileProvider game) {
        this.game = game;
        full = new(() => new WwiseProvider(game, @"C:\Riot Games\VALORANT\live\ShooterGame\Content\WwiseAudio"));
        Initial = new(ReadInitial);
        var banks = new List<GameFile>();
        var supported = true;
        foreach (var f in game.Files.Values) {
            var k = f.Path;
            if (k.EndsWith(".bnk", StringComparison.OrdinalIgnoreCase)) {
                banks.Add(f);
                if (k.EndsWith("/WwiseAudio/Init.bnk", StringComparison.Ordinal)) init ??= k;
            } else if (k.EndsWith(".pck", StringComparison.OrdinalIgnoreCase) ||
                k.EndsWith("ReferenceAssetLibrary.uasset", StringComparison.OrdinalIgnoreCase)) supported = false;
            if (k.Contains("/WwiseAudio/Events/") && k.EndsWith(".uasset", StringComparison.Ordinal))
                events.TryAdd(Path.GetFileNameWithoutExtension(k), k);
            if (k.Contains("/WwiseAudio/Media/") && k.EndsWith(".wem", StringComparison.Ordinal)) {
                var name = Path.GetFileNameWithoutExtension(k);
                if (!loose.TryAdd(name, k) && k.Contains("/en-US/") && !loose[name].Contains("/en-US/")) loose[name] = k;
            }
        }
        // File order decides duplicate IDs, including localized banks. Keep the exact same
        // order as WwiseProvider. A new layout falls back to its complete resolver.
        indexed = supported && init != null && banks.TrueForAll(Index);
        if (!indexed) {
            objects.Clear();
            media.Clear();
        }
    }

    static int Int(ReadOnlySpan<byte> b) => BinaryPrimitives.ReadInt32LittleEndian(b);

    bool Index(GameFile f) {
        if (!f.TryRead(out var bytes) || bytes == null) return false;
        ReadOnlySpan<byte> rest = bytes;
        if (rest.Length < 12 || (EChunkID)Int(rest) != EChunkID.BankHeader) return false;
        while (!rest.IsEmpty) {
            if (rest.Length < 8) return false;
            var type = (EChunkID)Int(rest);
            var size = Int(rest[4..]);
            if ((uint)size > rest.Length - 8) return false;
            var chunk = rest.Slice(8, size);
            rest = rest[(8 + size)..];
            if (type == EChunkID.BankHierarchy) {
                if (chunk.Length < 4) return false;
                int count = Int(chunk);
                chunk = chunk[4..];
                if (count < 0 || count > chunk.Length / 9) return false;
                for (var i = 0; i < count; ++i) {
                    if (chunk.Length < 9) return false;
                    var length = Int(chunk[1..]); // type byte, length, object ID, body
                    if (length < 4 || length > chunk.Length - 5) return false;
                    objects.TryAdd((uint)Int(chunk[5..]), f);
                    chunk = chunk[(length + 5)..];
                }
            } else if (type == EChunkID.BankDataIndex) {
                if (size % 12 != 0) return false;
                for (var i = 0; i < size; i += 12)
                    if ((uint)Int(chunk[i..]) is > 0 and var id) media.TryAdd(id, f);
            } else if (type is EChunkID.AKPK or EChunkID.RIFF) return false;
        }
        return true;
    }

    (Dictionary<uint, float>, Dictionary<uint, object>) ReadInitial() {
        var parameters = new Dictionary<uint, float>();
        var buses = new Dictionary<uint, object>();
        using var ar = new FWwiseArchive("Init", game.SaveAsset(init ?? game.Files.Keys.First(k => k.EndsWith("/WwiseAudio/Init.bnk"))));
        var reader = new WwiseReader(ar, new WwiseArchiveSource());
        foreach (var r in reader.GlobalSettings?.RTPCRampingParams ?? []) parameters[r.RtpcId] = r.Value;
        foreach (var h in reader.Hierarchies ?? []) buses[h.Data.Id] = h.Data;
        Log.Step("Init bank read", $"{parameters.Count} parameters, {buses.Count} objects");
        return (parameters, buses);
    }

    public bool HasEvent(string name) => events.ContainsKey(name);

    // Most callers walk the hierarchy and fetch only the sounds they play. Only the
    // marker and study commands need the provider's full ordered list of recordings.
    public List<WwiseExtractedSound> Event(string name, bool recordings) {
        if (!events.TryGetValue(name, out var path)) {
            Log.Step("Notice", $"event {name} does not exist");
            return [];
        }
        if (indexed && !recordings && objects.ContainsKey(WwiseFnv.GetHash(name))) return [];
        var e = game.LoadPackage(path).GetExports().OfType<UAkAudioEvent>().First();
        lock (full) return full.Value.ExtractAudioEventSounds(e);
    }

    public IEnumerable<Hierarchy> Node(uint id) {
        if (indexed && objects.TryGetValue(id, out var f) && Open(f).Nodes.TryGetValue(id, out var node)) {
            yield return node;
            yield break;
        }
        if (indexed && !full.IsValueCreated) yield break;
        Hierarchy found;
        lock (full) if (!full.Value.TryGetHierarchy(id, out found)) yield break;
        yield return found;
    }

    public byte[]? Audio(uint id) {
        var key = id.ToString();
        if (loose.TryGetValue(key, out var path)) return game.SaveAsset(path);
        if (indexed && media.TryGetValue(id, out var f) && Open(f).Audio.TryGetValue(key, out var data)) return data.GetData();
        lock (full) if (full.Value.EncodedMedia(key) is {} bytes) return bytes;
        Log.Step("Notice", $"audio {id} not found");
        return null;
    }

    // Raw PCM only. Filters, pitch, distance curves and choices are event-specific.
    // A bounded cache keeps nearby surface variants and skins from decoding the
    // same recording again. Decoding itself can proceed on several threads.
    public Sounds.Variant? Decode(uint id, bool keep) {
        if (keep) lock (decoded) if (decoded.TryGetValue(id, out var hit)) return hit;
        if (Audio(id) is not { Length: > 44 } data) return null;
        var (pcm, channels, rate) = WwiseVorbis.Read(data);
        var result = new Sounds.Variant(pcm, channels, rate);
        const int capacity = 16 << 20;  // 32 MiB of 16-bit samples
        if (keep && pcm.Length <= capacity) lock (decoded) {
            if (decoded.TryAdd(id, result)) {
                order.Enqueue(id);
                samples += pcm.Length;
                while (samples > capacity) {
                    var oldest = order.Dequeue();
                    samples -= decoded[oldest].Pcm.Length;
                    decoded.Remove(oldest);
                }
            }
        }
        return result;
    }
}
