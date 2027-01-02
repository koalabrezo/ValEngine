sealed partial class Weapon {
    void WriteNeonQuadMaterials(char slot,int first){
        const string v="/Game/Characters/Sprinter/S0/VFX/Textures/";
        int T(string n)=>mats.Tex(game.LoadPackageObject<CUE4Parse.UE4.Assets.Exports.Texture.UTexture2D>(v+n));
        // Local original custom beam shader textures. Dynamic WPO is replaced by exact simulation endpoints.
        string name=slot=='C'?"Neon.FastLane":slot=='Q'?"Neon.RelayBeam":"Neon.OverdriveBeam";
        int color=T(slot=='C'?"Sprinter_C_DoloreanFB":slot=='Q'?"BoltHeadGlow":"Sprinter_Lightning_Beam_Flip01_T"),glow=slot=='C'?mats.Tex(game.LoadPackageObject<CUE4Parse.UE4.Assets.Exports.Texture.UTexture2D>("/Game/VFX/Textures/NoiseDissolve/Wraith_4Xtile_Grayscale")):T(slot=='X'?"Sprinter_Lightning_Beam_Flip01Glow_T":"boltGlow"),lut=T(slot=='X'?"Sprinter_Lightning_BoltMesh_Flip01_T":"LUTSprinter");
        int clouds=slot=='C'?T("Thunderstorm_TextureFlat"):slot=='X'?T("Sprinter_Q_Boltv2FBGlowTexture"):-1;
        for(int i=first;i<allReady.Count;i++){allReady[i]=new Material(name,slot=='X'?Mode.Transparent:Mode.Opaque,color,glow,lut,1,1,1){Color2=clouds};paints[i]=null;}
    }
    void WriteNeonRelayDecal(){
        const string v="/Game/Characters/Sprinter/S0/VFX/Textures/";
        int T(string name)=>mats.Tex(game.LoadPackageObject<CUE4Parse.UE4.Assets.Exports.Texture.UTexture2D>(v+name));
        allReady.Add(new Material("Neon.RelayGroundDecal",Mode.Opaque,T("Sprinter_Q_GroundCracks"),T("Sprinter_Q_GroundCracksAlpha"),T("Sprinter_Q_GroundCracksClosing"),1,1,1){Color2=T("Sprinter_Q_GroundCracksStepAppear")});paints.Add(null);
        allReady.Add(new Material("Neon.RelayGroundEmission",Mode.Opaque,T("LUTSprinter"),T("Sprinter_Q_GroundCracksEmissive"),-1,1,1,1));paints.Add(null);
    }
    void WriteNeonHandMaterial(){
        const string root="/Game/Characters/Sprinter/S0/1P/Materials/";
        int T(string n)=>mats.Tex(game.LoadPackageObject<CUE4Parse.UE4.Assets.Exports.Texture.UTexture2D>(root+n));
        for(int i=0;i<6;i++){
            float[] power=[0,0,1,1,10,1],fresnel=[1,.91f,.79f,.7f,.5f,.7f];
            Material(root+"FP_Sprinter_S0_VFX_MI",swap:new Swap(null,new(){["Ultimate"]=power[i],["UltimateFresnel"]=fresnel[i]},new(),new()));
            allReady[^1]=allReady[^1] with {Name=i==5?"Neon.OverdriveHands":$"Neon.OverdriveHands{i}"};
        }
        allReady.Add(new Material("Neon.OverdriveHandsFallback",Mode.Opaque,T("FP_Sprinter_S0_DF"),T("FP_Sprinter_Ult_Masks_Body01_T"),T("FP_Sprinter_Ult_Colors_Body01_T"),1,1,1));paints.Add(null);
    }
}

