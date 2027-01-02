using System.Buffers;
using System.Buffers.Binary;
using NVorbis;
using NVorbis.Contracts;

// Decodes Wwise Vorbis (codec 0xFFFF): rebuilds the three Vorbis headers, which Wwise shortens, and hands the packets to NVorbis.
// The packed_codebooks_aoTuV_603.bin table comes from the ww2ogg project (BSD license, in third_party/ww2ogg).
static class WwiseVorbis {
    sealed class Bits(byte[] b, int ini, int end) {
        int p = ini * 8;
        public uint Read(int n) {
            if ((uint)n > 32 || !Remaining(n)) throw new InvalidDataException("truncated audio packet");
            int at = p >> 3, shift = p & 7;
            p += n;
            ulong v = 0;
            if (end - at >= 8) v = BinaryPrimitives.ReadUInt64LittleEndian(b.AsSpan(at));
            else for (int k = 0; k < (shift + n + 7) / 8; k++) v |= (ulong)b[at + k] << (8 * k);
            return (uint)((v >> shift) & ((1UL << n) - 1));
        }
        public bool Remaining(int n) => p + n <= end * 8;
    }

    sealed class Output {
        readonly List<byte> b = [];
        int n;
        ulong pending;

        public void Per(uint v, int bits) {
            pending |= (v & ((1UL << bits) - 1)) << n;
            n += bits;
            while (n >= 8) {
                b.Add((byte)pending);
                pending >>= 8;
                n -= 8;
            }
        }

        public uint Copy(Bits e, int loaded, int written = 0) {
            var v = e.Read(loaded);
            Per(v, written == 0 ? loaded : written);
            return v;
        }

        public void Vorbis(byte type) {
            Per(type, 8);
            foreach (var c in "vorbis"u8) Per(c, 8);
        }

        public byte[] End => n == 0 ? [.. b] : [.. b, (byte)pending];
    }

    static int ILog(uint v) {
        var r = 0;
        for (; v != 0; v >>= 1) r++;
        return r;
    }

    static readonly byte[] books = File.ReadAllBytes(Path.Combine(AppContext.BaseDirectory, "packed_codebooks_aoTuV_603.bin"));

    static void Book(Output o, uint id) {
        int tab = BitConverter.ToInt32(books, books.Length - 4), total = (books.Length - tab) / 4 - 1;
        if (id >= total) throw new InvalidDataException("unknown codebook");
        var e = new Bits(books, BitConverter.ToInt32(books, tab + (int)id * 4),
            BitConverter.ToInt32(books, tab + (int)id * 4 + 4));
        o.Per(0x564342, 24);
        var dim = o.Copy(e, 4, 16);
        var n = o.Copy(e, 14, 24);
        if (o.Copy(e, 1) != 0) {
            o.Copy(e, 5);
            for (uint a = 0; a < n;) a += o.Copy(e, ILog(n - a));
        } else {
            var tam = (int)e.Read(3);
            if (tam is 0 or > 5) throw new InvalidDataException("invalid codebook");
            var sparse = o.Copy(e, 1) != 0;
            for (uint i = 0; i < n; i++)
                if (!sparse || o.Copy(e, 1) != 0) o.Copy(e, tam, 5);
        }
        if (o.Copy(e, 1, 4) == 0) return;
        o.Copy(e, 32);
        o.Copy(e, 32);
        var bits = (int)o.Copy(e, 4) + 1;
        o.Copy(e, 1);
        uint q = 1;
        while (Pot(q + 1, dim) <= n) q++;
        for (uint i = 0; i < q; i++) o.Copy(e, bits);
    }

    static ulong Pot(uint b, uint e) {
        ulong r = 1;
        for (uint i = 0; i < e && r <= uint.MaxValue; i++) r *= b;
        return r;
    }

    static (byte[] Package, bool[] Lengthy, int ModeBits) Prepare(Bits e, int channels) {
        var o = new Output();
        o.Vorbis(5);
        var nl = o.Copy(e, 8) + 1;
        for (uint i = 0; i < nl; i++) Book(o, e.Read(10));
        o.Per(0, 6);
        o.Per(0, 16);
        var surfaces = o.Copy(e, 6) + 1;
        for (uint f = 0; f < surfaces; f++) {
            o.Per(1, 16);
            var part = o.Copy(e, 5);
            var cl = new uint[part];
            for (uint i = 0; i < part; i++) cl[i] = o.Copy(e, 4);
            var dims = new uint[part == 0 ? 0 : cl.Max() + 1];
            for (var i = 0; i < dims.Length; i++) {
                dims[i] = o.Copy(e, 3) + 1;
                var sub = o.Copy(e, 2);
                if (sub != 0) o.Copy(e, 8);
                for (var k = 0; k < 1 << (int)sub; k++) o.Copy(e, 8);
            }
            o.Copy(e, 2);
            var rb = (int)o.Copy(e, 4);
            foreach (var c in cl)
                for (uint k = 0; k < dims[c]; k++) o.Copy(e, rb);
        }
        var res = o.Copy(e, 6) + 1;
        for (uint r = 0; r < res; r++) {
            o.Copy(e, 2, 16);
            o.Copy(e, 24);
            o.Copy(e, 24);
            o.Copy(e, 24);
            var nc = o.Copy(e, 6) + 1;
            o.Copy(e, 8);
            var cascade = new uint[nc];
            for (uint i = 0; i < nc; i++) {
                var down = o.Copy(e, 3);
                cascade[i] = (o.Copy(e, 1) != 0 ? o.Copy(e, 5) : 0) * 8 + down;
            }
            foreach (var c in cascade)
                for (var k = 0; k < 8; k++)
                    if ((c >> k & 1) != 0) o.Copy(e, 8);
        }
        var maps = o.Copy(e, 6) + 1;
        for (uint m = 0; m < maps; m++) {
            o.Per(0, 16);
            var sub = o.Copy(e, 1) != 0 ? o.Copy(e, 4) + 1 : 1;
            if (o.Copy(e, 1) != 0) {
                var n = o.Copy(e, 8) + 1;
                var lb = ILog((uint)channels - 1);
                for (uint i = 0; i < n; i++) {
                    o.Copy(e, lb);
                    o.Copy(e, lb);
                }
            }
            if (o.Copy(e, 2) != 0) throw new InvalidDataException("mapeamento invalido");
            if (sub > 1)
                for (var i = 0; i < channels; i++) o.Copy(e, 4);
            for (uint i = 0; i < sub; i++) {
                o.Copy(e, 8);
                o.Copy(e, 8);
                o.Copy(e, 8);
            }
        }
        var nm = o.Copy(e, 6) + 1;
        var lengthy = new bool[nm];
        for (uint i = 0; i < nm; i++) {
            lengthy[i] = o.Copy(e, 1) != 0;
            o.Per(0, 32);
            o.Copy(e, 8);
        }
        o.Per(1, 1);
        return (o.End, lengthy, ILog(nm - 1));
    }

    sealed class Package(byte[] b) : DataPacket {
        int p;
        protected override int TotalBits => b.Length * 8;
        protected override int ReadNextByte() => p < b.Length ? b[p++] : -1;
        public override void Reset() {
            p = 0;
            base.Reset();
        }
    }

    sealed class Queue(List<byte[]> l) : NVorbis.Contracts.IPacketProvider {
        int i;
        public int StreamSerial => 0;
        public bool CanSeek => false;
        public long GetGranuleCount() => 0;
        public long SeekTo(long g, int r, GetPacketGranuleCount f) => throw new NotSupportedException();
        public IPacket GetNextPacket() => i < l.Count ? new Package(l[i++]) { IsEndOfStream = i == l.Count } : null!;
        public IPacket PeekNextPacket() => i < l.Count ? new Package(l[i]) : null!;
    }

    public static (short[] Pcm, int Channels, int Rate) Read(byte[] w) {
        int fmt = -1, data = -1, tam = 0;
        for (var p = 12; p + 8 <= w.Length;) {
            var n = BitConverter.ToInt32(w, p + 4);
            if (n < 0) break;
            var id = BitConverter.ToUInt32(w, p);
            if (id == 0x20746D66) {
                if (n != 0x42) throw new InvalidDataException("unknown audio header");
                fmt = p + 8;
            }
            if (id == 0x61746164) {
                data = p + 8;
                tam = Math.Min(n, w.Length - data);
            }
            p += 8 + n + (n & 1);
        }
        if (fmt < 0 || data < 0 || BitConverter.ToUInt16(w, fmt) != 0xFFFF)
            throw new InvalidDataException("audio is not Wwise Vorbis");
        int channels = w[fmt + 2], rate = BitConverter.ToInt32(w, fmt + 4), v = fmt + 0x18, samples = BitConverter.ToInt32(w, v),
            prep = data + BitConverter.ToInt32(w, v + 0x10), audio = data + BitConverter.ToInt32(w, v + 0x14), end = data + tam;
        var ident = new Output();
        ident.Vorbis(1);
        ident.Per(0, 32);
        ident.Per((uint)channels, 8);
        ident.Per((uint)rate, 32);
        ident.Per(0, 32);
        ident.Per(0, 32);
        ident.Per(0, 32);
        ident.Per(w[v + 0x28], 4);
        ident.Per(w[v + 0x29], 4);
        ident.Per(1, 1);
        var with = new Output();
        with.Vorbis(3);
        with.Per(0, 32);
        with.Per(0, 32);
        with.Per(1, 1);
        var (headBone, lengthy, bm) = Prepare(new Bits(w, prep + 2, prep + 2 + BitConverter.ToUInt16(w, prep)), channels);
        var list = new List<byte[]> { ident.End, with.End, headBone };
        var pos = new List<(int I, int F)>();
        for (var p = audio; p + 2 <= end;) {
            var n = BitConverter.ToUInt16(w, p);
            if (p + 2 + n > end) break;
            if (n > 0) pos.Add((p + 2, p + 2 + n));
            p += 2 + n;
        }
        // Wwise removes from each packet the type bit and the sizes of the neighboring windows; here they return.
        int Mode(int i) => (int)new Bits(w, pos[i].I, pos[i].F).Read(bm);
        bool Lengthy(int i) => i >= 0 && i < pos.Count && lengthy[Mode(i)];
        for (var i = 0; i < pos.Count; i++) {
            var (first, endOfPacket) = pos[i];
            var mode = Mode(i);
            var extra = lengthy[mode] ? 3 : 1;
            var dataOut = new byte[endOfPacket - first + 1];
            // The original mode is followed by zero or two window flags. Shift the
            // unchanged payload in whole bytes, then put the short header in place.
            var carry = 0;
            for (int src = first, dst = 0; src < endOfPacket; src++, dst++) {
                var shifted = w[src] << extra;
                dataOut[dst] = (byte)(shifted | carry);
                carry = shifted >> 8;
            }
            dataOut[^1] = (byte)carry;
            var header = mode << 1;
            if (extra == 3) {
                if (Lengthy(i - 1)) header |= 1 << (bm + 1);
                if (Lengthy(i + 1)) header |= 1 << (bm + 2);
            }
            var prefix = BinaryPrimitives.ReadUInt16LittleEndian(dataOut);
            BinaryPrimitives.WriteUInt16LittleEndian(dataOut, (ushort)((prefix & (-1 << (bm + extra))) | header));
            list.Add(dataOut);
        }
        using var d = new StreamDecoder(new Queue(list)) { ClipSamples = true };
        // Convert in blocks to avoid keeping a full extra float copy of long
        // clips (several map ambiences can be decoding at the same time).
        var pcm = new short[checked(samples * channels)];
        var block = Math.Min(pcm.Length, channels * 4096);
        var f = ArrayPool<float>.Shared.Rent(block);
        var loaded = 0;
        try {
            while (loaded < pcm.Length) {
                var n = d.Read(f, 0, Math.Min(block, pcm.Length - loaded));
                if (n <= 0) break;
                for (var i = 0; i < n; i++) pcm[loaded + i] = (short)Math.Clamp(f[i] * 32767, -32768, 32767);
                loaded += n;
            }
        } finally { ArrayPool<float>.Shared.Return(f); }
        if (loaded != pcm.Length) Array.Resize(ref pcm, loaded);
        return (pcm, channels, rate);
    }
}
