using CUE4Parse.UE4.Wwise;
using CUE4Parse.UE4.Wwise.Objects.HIRC;
using CUE4Parse.UE4.Wwise.Objects.HIRC.Containers;

// The sounds of the menus: short, and made of layers. Each recording has its own volume, pitch and filters, added to the ones of the
// containers above it, and a continuous sequence plays all of them, not one.
sealed partial class Sounds {
    // Cutoff of the filters of Wwise for each tenth of their value, in Hz. The program does not show it: close to it by ear, and the
    // high-pass at 20 is known to be about 80 Hz.
    static readonly float[] HighPass = [0, 40, 80, 160, 400, 800, 1500, 3000, 5000, 7500, 10000],
        LowPass = [20000, 16000, 12000, 8000, 5000, 3000, 1600, 900, 500, 250, 120];
    static float Cutoff(float[] table, float value) {
        var x = Math.Clamp(value, 0, 100) / 10;
        var k = Math.Min((int)x, 9);
        return table[k] + (table[k + 1] - table[k]) * (x - k);
    }

    // varies: every recording a random container may choose, not only the first one
    public List<Voice> Layers(string evt, bool varies = false) {
        EnsureEventLoaded(evt);
        var r = new List<Voice>();
        // returns how long it lasts, in seconds
        float Walk(uint id, float at, float db) {
            switch (Node(id).Select(h => (object?)h.Data).FirstOrDefault()) {
                case HierarchyEvent e:
                    foreach (var a in e.EventActionIds) Walk(a, at, db);
                    break;
                case HierarchyEventAction a when a.EventActionType.ToString().StartsWith("Play"):
                    float V(int k) => a.PropBundle.Props.Where(p => p.Id == k).Select(p => p.Value.f32).FirstOrDefault();
                    return Walk(a.ReferencedId, at + ActionDelay(a), db + V(0) + V(6));
                case HierarchyLayerContainer c:
                    return c.ChildIds.Select(x => Walk(x, at, db)).DefaultIfEmpty().Max();
                case HierarchyRandomSequenceContainer c when c.PlaylistFlags.ToString().Contains("IsContinuous"): {
                    var (starts, ends) = (at, at);
                    foreach (var x in c.ChildIds) {
                        ends = Math.Max(ends, starts + Walk(x, starts, db));
                        starts = c.TransitionMode.ToString() == "TriggerRate" ? starts + (c.TransitionTime ?? 0) / 1000 : ends;
                    }
                    return ends - at;
                }
                case HierarchyRandomSequenceContainer c when c.ChildIds.Length > 0: {
                    var first = r.Count;
                    var lasts = Walk(c.ChildIds[0], at, db);
                    if (varies && r.Count == first + 1)
                        foreach (var x in c.ChildIds.Skip(1)) {
                            Walk(x, at, db);
                            foreach (var v in r.Skip(first + 1)) r[first].Variants.AddRange(v.Variants);
                            r.RemoveRange(first + 1, r.Count - first - 1);
                        }
                    return lasts;
                }
                case HierarchySoundSfxVoice s when Decode(s.Source.SourceId) is {} dec: {
                    var b = s.BaseParams;
                    var chain = Chain(b).ToList();
                    float Sum(int k) => chain.Sum(q => Prop(q, k));
                    float Varies(int k, bool most) => chain.Sum(q => q.PropBundle.PropRanges.Where(p => p.Id == k)
                        .Select(p => most ? p.Max.f32 : p.Min.f32).FirstOrDefault());
                    var (channels, rate) = (dec.Channels, dec.Rate);
                    var hp = Sum(4);
                    var lp = Sum(3);
                    var pcm = hp > 0 || lp > 0 ? (short[])dec.Pcm.Clone() : dec.Pcm;
                    var cents = Sum(2);
                    var ratio = MathF.Pow(2, cents / 1200);
                    // the pitch comes first and the filter after it: here, the other way around
                    if (hp > 0) Filter(pcm, channels, Cutoff(HighPass, hp) / ratio / rate, true);
                    if (lp > 0) Filter(pcm, channels, Cutoff(LowPass, lp) / ratio / rate, false);
                    var volume = Itself(b) + Inherited(b.DirectParentId, b.OverrideBusId) + db;
                    r.Add(new(volume, at + Sum(59), cents + Varies(2, false), cents + Varies(2, true), [new(pcm, channels, rate)], []));
                    Log.Step("Layer read", $"{evt}: {volume:0.0} dB, {cents:0} cents, high-pass {hp:0}, low-pass {lp:0}, at {at * 1000:0} ms");
                    return pcm.Length / (float)Math.Max(1, channels * rate) / ratio;
                }
            }
            return 0;
        }
        Walk(WwiseFnv.GetHash(evt), 0, 0);
        return r;
    }

    // Two poles, 12 dB per octave. cutoff: part of the sample rate.
    static void Filter(short[] pcm, int channels, float cutoff, bool high) {
        var w = 2 * MathF.PI * Math.Clamp(cutoff, 1e-4f, .49f);
        var (cos, alpha) = (MathF.Cos(w), MathF.Sin(w) / MathF.Sqrt(2));
        var a0 = 1 + alpha;
        var b0 = (high ? 1 + cos : 1 - cos) / 2 / a0;
        var b1 = (high ? -(1 + cos) : 1 - cos) / a0;
        var (a1, a2) = (-2 * cos / a0, (1 - alpha) / a0);
        for (var c = 0; c < channels; c++) {
            float x1 = 0, x2 = 0, y1 = 0, y2 = 0;
            for (var i = c; i < pcm.Length; i += channels) {
                float x = pcm[i], y = b0 * x + b1 * x1 + b0 * x2 - a1 * y1 - a2 * y2;
                (x2, x1, y2, y1) = (x1, x, y1, y);
                pcm[i] = (short)Math.Clamp(y, short.MinValue, short.MaxValue);
            }
        }
    }
}
