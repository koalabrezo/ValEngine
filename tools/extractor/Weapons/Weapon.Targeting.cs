// Targeting-view geometry used by the game's Omen, Astra and other map-targeted powers.
sealed partial class Weapon {
    public void Targeting(string map,string output) {
        var prefix="/Game/Characters/Global/MapMarkup/TargetingMeshes/";
        var names=new Dictionary<string,string>(StringComparer.OrdinalIgnoreCase){
            ["Ascent"]="Ascent_NavMesh_Targeting",["Bonsai"]="Bonsai_NavMesh_Targeting",["Canyon"]="Canyon_Navmesh_Targeting_DU",
            ["Duality"]="Duality_NavMesh_TargetingDU",["Foxtrot"]="Foxtrot_NavMesh_Targeting_DU_2025",["Infinity"]="Infinity_NavMesh_TargetingDU_2025",
            ["Juliett"]="Juliett_NavMesh_Targeting",["Pitt"]="Pitt_NavMesh_Targeting_DU_2025",["Plummet"]="Plummet_NavMesh_Targeting",
            ["Port"]="Port_NavMesh_TargetingDU",["Rook"]="Rook_NavMesh_Targeting_DU2026",["Triad"]="Triad_NavMesh_Targeting_V2",
            ["Jam"]="/Game/Maps/Jam/Jam_NavMesh_TargetingDU_2025"};
        if(!names.TryGetValue(map,out var mesh))throw new InvalidDataException("no original targeting mesh for "+map);
        var path=mesh.StartsWith("/Game/")?mesh:prefix+mesh;
        mats.Largest=2048;mats.TargetingView=true;
        using var body=new MemoryStream();using(var w=new BinaryWriter(body,System.Text.Encoding.UTF8,true)){
            WriteMagazine(w,path,[],50);
            var sm=game.LoadPackage(path).GetExports().OfType<CUE4Parse.UE4.Assets.Exports.StaticMesh.UStaticMesh>().First();
            var lod=sm.RenderData!.LODs!.First(l=>l.PositionVertexBuffer!=null&&l.IndexBuffer?.Buffer!=null);
            var vs=lod.PositionVertexBuffer!.Verts;var ix=lod.IndexBuffer!.Buffer!;
            var floor=new List<System.Numerics.Vector3[]>();
            for(int k=0;k+2<ix.Length;k+=3){
                System.Numerics.Vector3 V(int j){var v=vs[ix[j]];return new((float)v.X,(float)v.Y,(float)v.Z);}
                var a=V(k);var b=V(k+1);var c=V(k+2);var n=System.Numerics.Vector3.Cross(b-a,c-a);
                if(Math.Abs(n.Z)>n.Length()*.65f)floor.Add([a,b,c]);
            }
            w.Write(floor.Count);foreach(var tri in floor)foreach(var v in tri){w.Write(v.X);w.Write(v.Y);w.Write(v.Z);}
        }
        var tmp=output+".partial";using(var o=new BinaryWriter(File.Create(tmp))){o.Write("TRT2"u8);Map.WriteMaterials(o,mats.Textures,allReady);Paints.Write(o,paints.Select(_=>(Paint?)null).ToList());o.Write(body.ToArray());}
        File.Move(tmp,output,true);
        foreach(var (k,n) in mats.Notices.Concat(original.Notices))Log.Step("Notice",$"{k}: {n}");
        Log.Step("Original targeting map ready",map+" "+new FileInfo(output).Length+" bytes");
    }
}
