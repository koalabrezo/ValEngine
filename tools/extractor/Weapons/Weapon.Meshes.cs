using System.Numerics;
using System.Runtime.InteropServices;
using System.Text;
using CUE4Parse.FileProvider;
using CUE4Parse.UE4.Assets;
using CUE4Parse.UE4.Assets.Exports;
using CUE4Parse.UE4.Assets.Exports.Animation;
using CUE4Parse.UE4.Assets.Exports.Animation.ACL;
using CUE4Parse.UE4.Assets.Exports.SkeletalMesh;
using CUE4Parse.UE4.Assets.Exports.StaticMesh;
using CUE4Parse.UE4.Assets.Objects;
using CUE4Parse.UE4.Objects.UObject;
using CUE4Parse.UE4.Objects.Core.Math;
using CUE4Parse.UE4.Objects.Meshes;

// Writing of the models, points and materials.
sealed partial class Weapon {
    // only: the bones to keep, in order; without it, all.
    void Write(BinaryWriter w, Model m, string[]? swap, int[]? only = null) {
        void V3(Vector3 v) {
            w.Write(v.X);
            w.Write(v.Y);
            w.Write(v.Z);
        }
        var lod = m.Mesh.LODModels!.First(l => !l.SkipLod);
        var vb = lod.VertexBufferGPUSkin;
        FSkelMeshVertexBase[] v = vb.VertsFloat.Length > 0 ? vb.VertsFloat : vb.VertsHalf;
        var idx = lod.Indices!.Buffer!;
        only ??= [.. Enumerable.Range(0, m.Bones.Length)];
        w.Write(only.Length);
        foreach (var i in only) {
            Text(w, m.Bones[i]);
            w.Write(m.Parents[i] < 0 ? -1 : Array.IndexOf(only, m.Parents[i]));
            Write(w, (m.Rest ?? m.Base)[i]);
            Matrix4x4.Invert(Global(m, m.Base, i), out var inv);
            for (var l = 0; l < 4; l++)
                for (var c = 0; c < 4; c++) w.Write(inv[l, c]);
        }
        var place = new int[m.Bones.Length];
        for (var i = 0; i < only.Length; i++) place[only[i]] = i;
        var section = new int[v.Length];
        for (var s = 0; s < lod.Sections.Length; s++)
            for (var k = 0; k < lod.Sections[s].NumVertices; k++) section[lod.Sections[s].BaseVertexIndex + k] = s;
        w.Write(v.Length);
        w.Write(idx.Length);
        w.Write(lod.Sections.Length);
        for (var i = 0; i < v.Length; i++) {
            var q = v[i];
            var n = (FVector)q.Normal[2];
            V3(new((float)q.Pos.X, (float)q.Pos.Y, (float)q.Pos.Z));
            V3(new((float)n.X, (float)n.Y, (float)n.Z));
            w.Write(q.UVs[0].U);
            w.Write(q.UVs[0].V);
            var map = lod.Sections[section[i]].BoneMap;
            var weights = Enumerable.Range(0, q.Infs!.BoneIndex.Length)
                .Select(k => (O: q.Infs.BoneIndex[k], W: (float)q.Infs.BoneWeight[k])).OrderByDescending(k => k.W).Take(4)
                .ToArray();
            var sum = Math.Max(1e-6f, weights.Sum(k => k.W));
            foreach (var k in weights) w.Write((byte)(k.W > 0 ? place[map[k.O]] : 0));
            foreach (var k in weights) w.Write(k.W / sum);
        }
        var tones = lod.ColorVertexBuffer?.Data ?? [];
        for (var i = 0; i < v.Length; i++)
            Extra(w, v[i].Normal[0], v[i].Normal[2], v[i].UVs, i < tones.Length ? tones[i] : null);
        foreach (var i in idx) w.Write((uint)i);
        var order = m.Mesh.GetOrDefault<FStructFallback[]>("LODInfo",
            []).ElementAtOrDefault(Array.IndexOf(m.Mesh.LODModels!, lod))?.GetOrDefault<int[]>("LODMaterialMap", []) ?? [];
        for (var k = 0; k < lod.Sections.Length; k++) {
            var s = lod.Sections[k];
            if (k < order.Length && order[k] >= 0) s.MaterialIndex = (short)order[k];
            var name = m.Mesh.SkeletalMaterials[s.MaterialIndex].MaterialInterface?.ResolvedObject?.GetPathName() ?? "";
            if (swap != null && s.MaterialIndex < swap.Length && swap[s.MaterialIndex] != "")
                name = swap[s.MaterialIndex];
            if (who > 0) owners.Add((who, s.MaterialIndex, allReady.Count));
            if (who == 1) ofWeapon[name] = allReady.Count;
            // the second weapon with the main one's material shares it, and with it the glows of the actions
            var shared = shares && ofWeapon.TryGetValue(name, out var its) ? its : -1;
            w.Write(shared < 0 ? allReady.Count : shared);
            if (shared < 0) Material(name, swap: recolored);
            w.Write(s.BaseIndex);
            w.Write(s.NumTriangles * 3);
            Log.Step("Weapon material",
                $"{m.Name}: {name} (color {allReady[^1].Color}, normal {allReady[^1].Normal}, mra {allReady[^1].Mra})");
        }
        Log.Step("Model read", $"{m.Name}: {v.Length} vertices, {idx.Length / 3} triangles, {m.Bones.Length} bones");
        if (Environment.GetEnvironmentVariable("EXTRACTOR_LOGIC") == "3")
            Console.WriteLine("   bones of model " + string.Join(" ", m.Bones));
    }

    readonly Dictionary<string, int> ofWeapon = [];
    Swap? recolored;  // the parameters that change in what is written next
    bool shares;

    void WriteCharacter(BinaryWriter w, (string Action, Model M, Pose P, string[] Tint, string Montage) g) {
        Text(w, Names.CharacterPrefix + g.Action);
        Write(w, g.P);
        w.Write(1);
        var from = owners.Count;
        who = 300;
        Write(w, g.M, g.Tint);
        who = 0;
        faces.Add((g.Action, g.Montage, [.. g.M.Mesh.SkeletalMaterials.Select(m => m.MaterialSlotName?.Text ?? "")],
            [.. owners.Skip(from).Select(d => (d.Place, d.Mat))]));
        owners.RemoveRange(from, owners.Count - from);
        var (q, ad, dur, _) = Assemble(g.Montage, g.M, false);
        if (ad) q = [g.M.Base];
        w.Write(dur);
        w.Write(q.Length);
        foreach (var f in q)
            foreach (var o in f) Write(w, o);
        Log.Step("Skin character", $"{g.Action}: {g.M.Name}, {g.P}, {q.Length} frames at {dur:0.00}s");
    }

    // Particle material: the same one is added only once for each way of drawing.
    readonly Dictionary<(string, ulong, string), int> ofParticles = [];

    int OfParticle(string name, ulong type, Swap? swap) {
        var k = (name, type, swap?.LookupKey ?? "");
        if (!ofParticles.TryGetValue(k, out var i)) {
            ofParticles[k] = i = allReady.Count;
            Material(name, type, swap);
        }
        return i;
    }

    void WriteMesh(BinaryWriter w, UStaticMesh sm, Func<int, string, int> part) {
        var lod = sm.RenderData?.LODs?.FirstOrDefault(l => l.PositionVertexBuffer != null && l.IndexBuffer?.Buffer != null);
        if (lod == null) {
            w.Write(0);
            w.Write(0);
            w.Write(0);
            return;
        }
        var v = lod.PositionVertexBuffer!.Verts;
        var uv = lod.VertexBuffer!.UV;
        var idx = lod.IndexBuffer!.Buffer!;
        var tones = lod.ColorVertexBuffer?.Data ?? [];
        w.Write(v.Length);
        w.Write(idx.Length);
        w.Write(lod.Sections.Length);
        for (var i = 0; i < v.Length; i++) {
            w.Write((float)v[i].X);
            w.Write((float)v[i].Y);
            w.Write((float)v[i].Z);
            Extra(w, uv[i].Normal[0], uv[i].Normal[2], uv[i].UV, i < tones.Length ? tones[i] : null);
        }
        for (var i = 0; i < idx.Length; i++) w.Write((uint)idx[i]);
        foreach (var s in lod.Sections) {
            w.Write(part(0, sm.StaticMaterials!.ElementAtOrDefault(
                s.MaterialIndex)?.MaterialInterface?.ResolvedObject?.GetPathName() ?? ""));
            w.Write(s.FirstIndex);
            w.Write(s.NumTriangles * 3);
        }
    }

    readonly HashSet<string> noBone = new(StringComparer.OrdinalIgnoreCase);

    // Named sockets, used by the effects: bone they live on and position relative to it.
    void WritePoints(BinaryWriter w, params (string Pre, Model M)[] ms) {
        var l = new Dictionary<string, (string Bone, Pose P)>(StringComparer.OrdinalIgnoreCase);
        foreach (var (pre, m) in ms)
            // the arms' sockets live on the skeleton shared by the agents, not on this agent's
            foreach (var owner in new UObject?[] { m.Mesh, m.Mesh.Skeleton?.Load(), pre == Names.BodyPrefix
                && game.TryLoadPackage("/Game/Characters/_Core/1P/Models/FP_Core_Skeleton", out var core)
                ? core.GetExports().OfType<USkeleton>().FirstOrDefault() : null })
                foreach (var s in owner?.GetOrDefault<FPackageIndex[]>("Sockets", []).Select(x => x?.Load()).OfType<UObject>()
                    ?? []) {
                    var q = s.GetOrDefault<FRotator>("RelativeRotation").Quaternion();
                    var p = s.GetOrDefault<FVector>("RelativeLocation");
                    var e = s.GetOrDefault("RelativeScale", FVector.OneVector);
                    l.TryAdd(pre + s.GetOrDefault<FName>("SocketName").Text,
                        (s.GetOrDefault<FName>("BoneName").Text, new Pose(new((float)q.X, (float)q.Y, (float)q.Z, (float)q.W),
                        new((float)p.X, (float)p.Y, (float)p.Z), new((float)e.X, (float)e.Y, (float)e.Z))));
                }
        if (Environment.GetEnvironmentVariable("EXTRACTOR_LOGIC") == "3")
            foreach (var (n, (o, p)) in l) Console.WriteLine($"   point {n} em {o} {p}");
        foreach (var (n, (o, p)) in l)
            if (!n.Contains('>') && ms.Any(x => x.Pre == "")
                && !ms.Where(x => x.Pre == "").Any(x => Array.IndexOf(x.M.Bones, o) >= 0))
                noBone.Add(n);
        w.Write(l.Count);
        foreach (var (n, (o, p)) in l) {
            Text(w, n);
            Text(w, o);
            Write(w, p);
        }
    }

    // Second part of the vertices, used by the game's paints: tangent, signed normal, four texture coordinates and color.
    static void Extra(BinaryWriter w, Vector4 t, Vector4 n, ReadOnlySpan<FMeshUVFloat> uv, FColor? color) {
        w.Write(t.X);
        w.Write(t.Y);
        w.Write(t.Z);
        w.Write(n.X);
        w.Write(n.Y);
        w.Write(n.Z);
        w.Write(n.W < 0 ? -1f : 1f);
        for (var k = 0; k < 4; k++) {
            var q = uv[Math.Min(k, uv.Length - 1)];  // as in Unreal, the last one stands in for those the model lacks
            w.Write(q.U);
            w.Write(q.V);
        }
        if (color is {} c) {
            w.Write(c.B);
            w.Write(c.G);
            w.Write(c.R);
            w.Write(c.A);
        } else w.Write(uint.MaxValue);
    }
}
