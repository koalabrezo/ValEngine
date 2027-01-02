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

// Magazine, casings and bullets.
sealed partial class Weapon {
    // Magazine: rigid mesh attached to a bone of the weapon.
    void WriteMagazine(BinaryWriter w, string? path, string[] swap, int from = 2, string? outside = null,
        int only = -1) // from: 2 magazine, 0 border, 10 onwards extra pieces
        {
        w.Write(path == null ? 0 : 1);
        if (path == null) return;
        var sm = game.LoadPackage(path).GetExports().OfType<UStaticMesh>().First();
        var lod = sm.RenderData!.LODs!.First(l => l.PositionVertexBuffer != null && l.IndexBuffer?.Buffer != null);
        var v = lod.PositionVertexBuffer!.Verts;
        var uv = lod.VertexBuffer!.UV;
        var idx = lod.IndexBuffer!.Buffer!;
        w.Write(1);
        Text(w, "Root");
        w.Write(-1);
        Write(w, new Pose(Quaternion.Identity, Vector3.Zero, Vector3.One));
        for (var i = 0; i < 16; i++) w.Write(i % 5 == 0 ? 1f : 0f);
        string Paints(int k) => k < swap.Length && swap[k] != "" ? swap[k]
            : sm.StaticMaterials![k].MaterialInterface?.ResolvedObject?.GetPathName() ?? "";
        var parts = lod.Sections.Where(q => only < 0 || q.MaterialIndex == only).Where(q => outside == null
            || !Paints(q.MaterialIndex).Contains(outside)).ToArray();
        w.Write(v.Length);
        w.Write(idx.Length);
        w.Write(parts.Length);
        for (var i = 0; i < v.Length; i++) {
            var n = (FVector)uv[i].Normal[2];
            foreach (var f in new[] { v[i].X, v[i].Y, v[i].Z, n.X, n.Y, n.Z }) w.Write((float)f);
            w.Write(uv[i].UV[0].U);
            w.Write(uv[i].UV[0].V);
            w.Write(0);
            w.Write(1f);
            w.Write(0f);
            w.Write(0f);
            w.Write(0f);
        }
        var tones = lod.ColorVertexBuffer?.Data ?? [];
        for (var i = 0; i < v.Length; i++)
            Extra(w, uv[i].Normal[0], uv[i].Normal[2], uv[i].UV, i < tones.Length ? tones[i] : null);
        for (var i = 0; i < idx.Length; i++) w.Write((uint)idx[i]);
        foreach (var s in parts) {
            if (from > 0) owners.Add((from, s.MaterialIndex, allReady.Count));
            w.Write(allReady.Count);
            Material(Paints(s.MaterialIndex), swap: recolored, rigid: from >= 10);
            w.Write(s.FirstIndex);
            w.Write(s.NumTriangles * 3);
        }
        Log.Step(from >= 10 ? "Extra skin part" : from == 2 ? "Magazine read" : "Scope border read",
            $"{sm.Name}: {v.Length} vertices");
    }

    // What stays attached to the weapon and falls from it: second magazine, visible bullets, casings. The skin replaces model and
    // paint.
    static readonly string[] gameBullets = ["9mm", "38auto", "45acp", "44sw", "57mm", "556", "762", "30_06", "416", "50bmg",
        "12g3i", "12g2_75i"];

    void WriteAmmo(BinaryWriter w, List<UObject> skinPack, List<UObject> color, string? magazine) {
        List<UObject> everything = [.. color, .. skinPack];
        string? Mesh(object? v) => Stats.Package(v) is {} m && game.TryLoadPackage(m, out _) ? m : null;
        string PathOf(object? v) => v switch { FPackageIndex p => p.ResolvedObject?.GetPathName() ?? "",
            FSoftObjectPath s => s.AssetPathName.Text, _ => "" };
        var seg = Stats.Component(category, "SecondaryMagazine_1P");
        var defaultHold = Mesh(Stats.Value(seg, "StaticMesh"));
        var vanishes = Stats.Value(seg, "bVisible") is false;
        var load = Mesh(Stats.Value(everything, "SpeedLoader"));
        w.Write(defaultHold == null ? 0 : vanishes ? 2 : 1);
        WriteMagazine(w, defaultHold == null ? null : vanishes ? load ?? defaultHold : magazine ?? defaultHold, vanishes
            || defaultHold == null ? [] : [.. magazineTint], 0);
        var b = Stats.Component(category, "BulletComponent");
        var which = Stats.Value(b, "BulletEnum") switch { FName n => n.Text, {} v => v.ToString() ?? "", _ => "" };
        var type = 0;
        foreach (var (n, v) in game.LoadPackage("/Game/Equippables/Guns/_Core/Ejectables/BulletEnum").GetExports()
            .OfType<CUE4Parse.UE4.Objects.UObject.UEnum>().First().Names)
            if (n.Text == which) type = (int)v;
        var count = (int)Stats.Num(b, "numBullets", 1);
        var list = Stats.Value(b, "BulletMeshList") is UScriptArray la ? la.Properties.Select(p => Stats.Package(p.GenericValue))
            .ToArray() : [];
        var mesh = Mesh(Stats.Value(everything, "BulletMeshOverride")) ?? Mesh(Stats.Value(b, "MeshOverride"))
            ?? list.ElementAtOrDefault(type);
        var tint = PathOf(Stats.Value(everything, "BulletMaterialOverride"));
        if (tint == "") tint = PathOf(Stats.Value(b, "Material Override"));
        if (which.EndsWith("Enumerator13")) mesh = null;
        Text(w, (Stats.Value(everything, "Bullet Socket") ?? Stats.Value(b, "SocketName")) is FName only
            && only.Text != "None" ? only.Text : "Bullet");
        w.Write(count);
        w.Write(Stats.Value(everything, "Bullet Mesh Visibility") is false ? 0 : 1);
        w.Write(Stats.Value(b, "HideBulletsOnFire?") is true ? 1 : 0);
        WriteMagazine(w, mesh, tint == "" ? [] : [tint], 5);
        Log.Step("Weapon bullets", $"{count} x {(mesh == null ? "none" : Brief(mesh))} (list {list.Length}, type {type})");
        var ej = Stats.Value(Stats.Component(category, "EjectableComponent"), "Ejectables") is UScriptArray reads
            ? reads.Properties.Select(p => (p.GenericValue as FScriptStruct)?.StructType).OfType<FStructFallback>().ToArray()
            : [];
        foreach (var name in new[] { "ShellCasing", "MagazineEject" }) {
            var f = ej.FirstOrDefault(x => x.GetOrDefault<FName>("EjectableName").Text == name);
            var where = f == null ? null : Stats.Package(f.GetOrDefault<FPackageIndex>("EjectableClass"));
            w.Write(where == null ? 0 : 1);
            if (where == null) continue;
            var c = Stats.Inheritance(Stats.Standard(game, where));
            Text(w, f!.GetOrDefault<FName>("AttachPoint").Text);
            var dir = Stats.Value(c, "RandomVelocityConeDirection") is FScriptStruct { StructType: FVector v } ? v
                : new FVector(1, 0, 0);
            foreach (var x in new[] { Stats.Num(c, "RandomMinEjectSpeed", 350), Stats.Num(c, "RandomMaxEjectSpeed", 600),
                (float)dir.X, (float)dir.Y, (float)dir.Z, Stats.Num(c, "RandomVelocityConeAngleHorizontal", 30),
                Stats.Num(c, "RandomVelocityConeAngleVertical", 10), Stats.Value(c, "bUseSocketVelocityIn1P") is true ? 1f : 0f,
                Stats.Num(c, "InitialLifeSpan", 0), Stats.Num(c, "RotationSpeed", 0) })
                w.Write(x);
            var m = name == "MagazineEject" ? null : Mesh(Stats.Value(everything, "Shell Casing 1P"))
                ?? Mesh(Stats.Value(Stats.Component(c, "Mesh1P"), "StaticMesh"))
                ?? Mesh(Stats.Value(Stats.Component(c, "Mesh3P"), "StaticMesh"));
            var mt = PathOf(Stats.Value(everything, "Shell Casing Material 1P"));
            if (mt == "") mt = PathOf(Stats.Value(everything, "BulletMaterialOverride"));
            if (mt == "")
                mt = Stats.Value(Stats.Component(c, "Mesh1P"), "OverrideMaterials") is UScriptArray om && om.Properties.Count > 0
                    ? PathOf(om.Properties[0].GenericValue) : "";
            WriteMagazine(w, m, mt == "" ? [] : [mt], 0);
        }
        // On which shots the casing ejects at once; on the others the animation notify decides.
        int OnShot(params string[] parts) {
            foreach (var p in parts)
                if (Stats.Component(category, p) is { Count: > 0 } c)
                    return (Stats.Value(c, "ShellCasingEjectableBehavior")?.ToString() ?? "").EndsWith("EjectOnShoot") ? 1 : 0;
            return 0;
        }
        w.Write(OnShot("FiringState"));
        w.Write(OnShot("ZoomedFiringState", "FiringState"));
        w.Write(OnShot("SecondaryModeFiringState", "FiringStateBurst", "BurstFiringState", "FiringStateAirBurst", "FiringState"));
    }

    string[] magazineTint = [];
}
