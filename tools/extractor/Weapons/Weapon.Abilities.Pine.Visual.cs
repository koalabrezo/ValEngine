using System.Numerics;
using CUE4Parse.UE4.Assets.Exports.StaticMesh;
using CUE4Parse.UE4.Objects.Core.Math;
sealed partial class Weapon {
    const string PineRoot="/Game/Characters/Pine/S0/";
    // Original component transforms from the targeter/trap Blueprints, baked as one rigid model.
    void WritePineTargeter(BinaryWriter w)=>WritePineStaticAssembly(w,("E/Meshes/Pine_E_RadEater_Core_SM","E/Materials/Pine_E_Targeter_Core_MI",.3f,0),("E/Meshes/Pine_E_RadEater_Targeter_Armor_SM","E/Materials/Pine_E_Targeter_MAT",1.6f,0));
    void WritePineTrap(BinaryWriter w)=>WritePineStaticAssembly(w,("Q/Meshes/Pine_Q_3P_Cage_SM","Q/Materials/Pine_Q_Cage_Unstealthed_MI",.6f,0),("Q/Meshes/Pine_Q_Core_SM","Q/Materials/Pine_Q_Core_MAT",.5f,11));
    void WritePineStaticAssembly(BinaryWriter w,params (string mesh,string material,float scale,float z)[] specs){
        var models=specs.Select(s=>game.LoadPackage(PineRoot+"VFX/"+s.mesh).GetExports().OfType<UStaticMesh>().First()).ToArray();
        var lods=models.Select(m=>m.RenderData!.LODs!.First(l=>l.PositionVertexBuffer!=null&&l.IndexBuffer?.Buffer!=null)).ToArray();
        var verts=lods.Select(l=>l.PositionVertexBuffer!.Verts).ToArray();var ids=lods.Select(l=>l.IndexBuffer!.Buffer!).ToArray();
        w.Write(1);w.Write(1);Text(w,"Root");w.Write(-1);Write(w,new Pose(Quaternion.Identity,Vector3.Zero,Vector3.One));for(int i=0;i<16;i++)w.Write(i%5==0?1f:0f);
        w.Write(verts.Sum(v=>v.Length));w.Write(ids.Sum(v=>v.Length));w.Write(lods.Sum(l=>l.Sections.Length));
        for(int k=0;k<lods.Length;k++){var uv=lods[k].VertexBuffer!.UV;for(int i=0;i<verts[k].Length;i++){var p=verts[k][i];var n=(FVector)uv[i].Normal[2];w.Write((float)p.X*specs[k].scale);w.Write((float)p.Y*specs[k].scale);w.Write((float)p.Z*specs[k].scale+specs[k].z);w.Write((float)n.X);w.Write((float)n.Y);w.Write((float)n.Z);w.Write(uv[i].UV[0].U);w.Write(uv[i].UV[0].V);w.Write(0);w.Write(1f);w.Write(0f);w.Write(0f);w.Write(0f);}}
        for(int k=0;k<lods.Length;k++){var uv=lods[k].VertexBuffer!.UV;var tones=lods[k].ColorVertexBuffer?.Data??[];for(int i=0;i<verts[k].Length;i++)Extra(w,uv[i].Normal[0],uv[i].Normal[2],uv[i].UV,i<tones.Length?tones[i]:null);}
        int vo=0;for(int k=0;k<ids.Length;k++){foreach(var i in ids[k])w.Write((uint)i+(uint)vo);vo+=verts[k].Length;}
        int io=0;for(int k=0;k<lods.Length;k++){int mat=allReady.Count;Material(PineRoot+"VFX/"+specs[k].material,rigid:true);foreach(var section in lods[k].Sections){w.Write(mat);w.Write(io+(int)section.FirstIndex);w.Write((int)section.NumTriangles*3);}io+=ids[k].Length;}
        Log.Step("Pine native assembly",$"{specs.Length} components");
    }
    void WritePinePreviewMaterial(){Material(PineRoot+"VFX/C/Materials/Pine_C_TeleportBeacon_Targetting_MI",rigid:true);allReady[^1]=allReady[^1] with{Name="Pine.CrosscutPreview"};}
    void WritePineHandMaterials(){const string m=PineRoot+"Ability_X/3P/Materials/";Material(m+"Ult_Pine_1P_Reveal_MI");allReady[^1]=allReady[^1] with{Name="Pine.EvolutionHands"};Material(m+"Ult_Pine_Sym_1P_Reveal_MI");allReady[^1]=allReady[^1] with{Name="Pine.EvolutionSym"};}
}
