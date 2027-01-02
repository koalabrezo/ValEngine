using CUE4Parse.UE4.Assets.Exports;
using CUE4Parse.UE4.Assets.Objects;
using System.Numerics;
using CUE4Parse.UE4.Assets.Exports.Component;
using CUE4Parse.UE4.Assets.Exports.Component.StaticMesh;
using CUE4Parse.UE4.Assets.Exports.StaticMesh;
using CUE4Parse.UE4.Objects.PhysicsEngine;
using CUE4Parse.UE4.Objects.UObject;
using CUE4Parse.UE4.Objects.Core.Math;
using CUE4Parse.UE4.Objects.Engine;

sealed partial class Map {
    public void ConvertIsoArena(string output) {
        PropertyUtil.SearchPropertyInTemplate = true;
        game.ReadShaderMaps = true;
        const string root = "/Game/Characters/Sequoia/S0/Ability_X/";
        // Do not translate by arbitrary guessed scale; preserve blueprint world transforms.
        var placement = Matrix4x4.CreateTranslation(60000,-60000,10000);
        var art = game.LoadPackage(root+"Actor_Sequoia_X_StandardArena_Art").GetExports();
        foreach(var c in art.OfType<UStaticMeshComponent>()) {
            var sm = c.GetOrDefault<FPackageIndex?>("StaticMesh")?.Load<UStaticMesh>();
            if(sm == null) continue;
            var transform=InWorld(c)*placement;
            if(c.Name.StartsWith("Collision_")) {
                if(sm.BodySetup?.Load<UBodySetup>() is {} body) {
                    var vertices=Shape(sm,body);
                    var player = BlocksPlayer(c,body);
                    var bullet = !IgnoresBullet(c,body);
                    if(player || bullet) {
                        var target = !bullet ? playerOnly : player ? collision : bulletOnly;
                        var surf = !bullet ? playerSurface : player ? collisionSurface : bulletSurface;
                        target.AddRange(Placed(vertices,transform));
                        surf.AddRange(Enumerable.Repeat(Anchored(c,body) ?? MaterialSurface(MaterialOf(c,sm,0)), vertices.Length/3));
                    }
                    Log.Step("Arena collision", $"{c.Name} {sm.Name}: {vertices.Length/3} triangles player={player} bullet={bullet}");
                }
                if(c.Name != "Collision_Dome_GEN_VARIABLE") continue;
                // The dome is an intro/outro effect, not persistent arena art.
                continue;
            }
            if(!c.GetOrDefault("bVisible",true) || c.GetOrDefault("bHiddenInGame",false)) continue;
            var i=LoadMesh(sm);if(i<0)continue;
            var swaps=c.GetOrDefault<FPackageIndex[]>("OverrideMaterials",[]);
            var mats=meshes[i].Materials.Select((s,k)=>Material(k<swaps.Length&&!swaps[k].IsNull?swaps[k].ResolvedObject!.GetPathName():s)).ToArray();
            var surfaces=mats.Select((_,k)=>MaterialSurface(MaterialOf(c,sm,k))).ToArray();
            pieces.Add(new Piece(i,transform,mats,meshes[i].Colors,null,Vector4.Zero,new Vector4[4],null,surfaces));
            Log.Step("Arena mesh", $"{c.Name} {sm.Name} {transform.Translation}");
        }
        // Owner and victim root transforms are capsule-centre coordinates, not feet:
        // exact feet height is validated against exported collision by the native test.
        var actor=game.LoadPackage(root+"Actor_Sequoia_X_StandardArena").GetExports();
        foreach(var c in actor.OfType<USceneComponent>().Where(c=>c.Name.StartsWith("OwnerSpawnLocation")||c.Name.StartsWith("VictimSpawnLocation"))) {
            var m=InWorld(c)*placement;
            var p=m.Translation;
            p.Z-=98;
            spawnPoints.Add((p,MathF.Atan2(m.M12,m.M11),c.Name.StartsWith("Owner")?"IsoOwner":"IsoVictim"));
            Log.Step("Arena spawn",$"{c.Name}: {p}");
        }
        if(pieces.Count<10||spawnPoints.Count!=2)throw new InvalidDataException("Arena actor export incomplete");
        var reader=new Materials(game);
        // Unsupported procedural graphs: use the *literal* cooked instance colors,
        // and native texture maps where a direct equivalent exists. This is an
        // explicit compatibility material, not a claim to reproduce Unreal's graph.
        int Tex(string n) => reader.Tex(game.LoadPackageObject<CUE4Parse.UE4.Assets.Exports.Texture.UTexture2D>(
            "/Game/Characters/Sequoia/S0/VFX/X/Textures/"+n+"."+n));
        var allReady=materials.ConvertAll(name=>{
            var mat=reader.Read(name);
            if(name.Contains("SEQ_X_FloorPattern_MI.")) {
                var t=Tex("SEQ_X_Floor");
                return new Material(name,Mode.Opaque,t,-1,-1,.3f,.420522f,1f){Options=33554432,Color2=Tex("SEQ_X_Noise_1_TFX"),R2=.151679f,G2=.102f,B2=.6f,OnR=.465625f,OnG=.581214f,OnB=1f,Glow=1.0f};
            }
            if(name.Contains("SEQ_X_Ground_MI."))
                return new Material(name,Mode.Opaque,Tex("SEQ_X_Flowmap2_TFX"),Tex("SEQ_X_OilNoise_TFX"),Tex("SEQ_X_SharpNoise_TFX"),.154687f,.210545f,.825f){Options=67108864,Color2=Tex("SEQ_X_Flowmap1_TFX"),R2=.146469f,G2=.0425f,B2=.3f,OnR=1.270639f,OnG=.4f,OnB=8f,Glow=.03f};
            if(name.Contains("SEQ_X_Sky_MI."))
                return new Material(name,Mode.Sky,Tex("SEQ_X_Mountains_TFX"),Tex("SEQ_X_OilNoise_TFX"),Tex("SEQ_X_Oil_TFX"),.046207f,.023967f,.4f){Options=33554432,Color2=Tex("SEQ_X_Flowmap1_TFX"),R2=.05885f,G2=0,B2=.404167f,OnR=.078125f,OnG=.078125f,OnB=.078125f};
            if(name.Contains("SEQ_X_Water_MI."))
                return new Material(name,Mode.Transparent,-1,Tex("SEQ_X_Water_01_NM"),-1,.048172f,.068478f,.539479f){Options=134217728,Power=.5f,R2=.2316f,G2=.198f,B2=.45f,X=[.5f,10,1,1,1,1,.6f,.17f,1,.1f,.75f,1,1,.1f,.75f,0,1,1,1,0]};
            if(name.Contains("SEQ_X_FogCard_MI."))
                return new Material(name,Mode.Transparent,-1,-1,-1,.128657f,.095893f,.546875f){Options=536870912,Power=1f};
            if(name.Contains("SEQ_X_RockFormation_01_MI."))return mat with {Mode=Mode.Cutout,Color=Tex("SEQ_X_RockFormation_01_TFX"),R=1f,G=1f,B=1f,Options=268435456};
            if(name.Contains("SEQ_X_RockFormation_03_MI.")||name.Contains("SEQ_X_RockFormation_04_MI.")) {
                bool fourth=name.Contains("_04_MI.");
                return new Material(name,Mode.Cutout,Tex("SEQ_X_RockFormation_03_TFX"),-1,-1,fourth?.00577f:.005624f,fourth?.00547f:.006224f,.01f){Options=268435456,R2=.219528f,G2=.171442f,B2=1f,Glow=1f,OnR=1f};
            }
            return mat;
        });
        Save(output,reader.Textures,allReady,pieces.ConvertAll(p=>-1),pieces.ConvertAll(p=>-1));
        Log.Step("Arena exported",$"{pieces.Count} pieces, {meshes.Count} meshes, {materials.Count} materials, {collision.Count/3} collision triangles, {playerOnly.Count/3} player-only triangles, {bulletOnly.Count/3} bullet-only triangles");
        foreach(var (n,c) in reader.Notices) Log.Step("Material conversion",$"{n}: {c}");
    }
}
