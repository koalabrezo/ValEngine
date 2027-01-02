using System.Numerics;
using CUE4Parse.UE4.Assets.Exports.SkeletalMesh;
using CUE4Parse.UE4.Objects.Core.Math;
using CUE4Parse.UE4.Objects.Meshes;

sealed partial class Weapon {
    // Original three meshes in FXC_Deadeye_4_Trap_LineTargeting and GameObject_Deadeye_E_Trap.
    // Base/rotator scale 3; eye is a child of the rotator and its local offset is 8.732 uu.
    // Bake the static assembled components into one rigid TRJ4 world model, preserving the arms/card model.
    void WriteDeadeyeTrapAssembly(BinaryWriter w) {
        const string root="/Game/Characters/Deadeye/S0/Ability_4/1P/Models/AB_Deadeye_S0_4_";
        const string skin="/Game/Characters/Deadeye/S0/Ability_4/1P/Materials/AB_Deadeye_S0_Trap_MI";
        var models=new[]{Open(root+"Trap_Skelmesh"),Open(root+"Trap_Rotator_Skelmesh"),Open(root+"Trap_Eye_Skelmesh")};
        var lods=models.Select(m=>m.Mesh.LODModels!.First(l=>!l.SkipLod)).ToArray();
        var vs=lods.Select(l=>l.VertexBufferGPUSkin.VertsFloat.Length>0 ? (FSkelMeshVertexBase[])l.VertexBufferGPUSkin.VertsFloat : l.VertexBufferGPUSkin.VertsHalf).ToArray();
        var ids=lods.Select(l=>l.Indices!.Buffer!).ToArray();
        w.Write(1);Text(w,"Root");w.Write(-1);Write(w,new Pose(Quaternion.Identity,Vector3.Zero,Vector3.One));
        for(int i=0;i<16;i++)w.Write(i%5==0?1f:0f);
        w.Write(vs.Sum(a=>a.Length));w.Write(ids.Sum(a=>a.Length));w.Write(lods.Sum(l=>l.Sections.Length));
        for(int part=0;part<vs.Length;part++)foreach(var v in vs[part]){
            var n=(FVector)v.Normal[2];w.Write((float)v.Pos.X*3f);w.Write((float)v.Pos.Y*3f);w.Write((float)v.Pos.Z*3f+(part==2?26.196f:0f));
            w.Write((float)n.X);w.Write((float)n.Y);w.Write((float)n.Z);w.Write(v.UVs[0].U);w.Write(v.UVs[0].V);
            w.Write(0);w.Write(1f);w.Write(0f);w.Write(0f);w.Write(0f);
        }
        for(int part=0;part<vs.Length;part++){
            var tones=lods[part].ColorVertexBuffer?.Data??[];
            for(int i=0;i<vs[part].Length;i++){var v=vs[part][i];Extra(w,v.Normal[0],v.Normal[2],v.UVs,i<tones.Length?tones[i]:null);}
        }
        int vbase=0;for(int part=0;part<ids.Length;part++){foreach(var i in ids[part])w.Write((uint)i+(uint)vbase);vbase+=vs[part].Length;}
        int ibase=0;for(int part=0;part<lods.Length;part++){
            int material=allReady.Count;Material(skin);allReady[^1]=allReady[^1] with {Name=part==0?"Deadeye.CTrapBase":"Deadeye.CTrapTop"};
            foreach(var section in lods[part].Sections){w.Write(material);w.Write(ibase+(int)section.BaseIndex);w.Write((int)section.NumTriangles*3);}
            ibase+=ids[part].Length;
        }
        Log.Step("Deadeye original Trademark assembly",$"{vs.Sum(a=>a.Length)} vertices; 3 original mesh components");
    }
    void WriteDeadeyeHolograms(char slot){
        const string root="/Game/Characters/Deadeye/S0/VFX/Material/";
        if(slot=='C'){
            Material(root+"DE_TrapBase_HoloPlacement_MI");allReady[^1]=allReady[^1] with {Name="Deadeye.CPreviewBase"};
            Material(root+"DE_Trap_HoloPlacement_MI");allReady[^1]=allReady[^1] with {Name="Deadeye.CPreviewTop"};
            const string normal="/Game/Characters/Deadeye/S0/Ability_4/1P/Materials/AB_Deadeye_S0_Trap_NM";
            int tex=mats.Tex(game.LoadPackageObject<CUE4Parse.UE4.Assets.Exports.Texture.UTexture2D>(normal));
            allReady.Add(new Material("Deadeye.CPreviewFallback",Mode.Transparent,-1,tex,-1,0,.150527f,.815f));paints.Add(null);
        }
    }
}

