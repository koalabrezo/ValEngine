using System.Numerics;
sealed partial class Weapon {
    void WriteVampireHandMaterials(){
        const string root="/Game/Characters/Vampire/S0/";
        int Tex(string path)=>mats.Tex(game.LoadPackageObject<CUE4Parse.UE4.Assets.Exports.Texture.UTexture2D>(path));
        int diffuse=Tex(root+"1P/Materials/FP_Vampire_S0_DF");
        int phase=Tex(root+"VFX/Texture/Vampire_Invisible_AlphaMask"),tattoo=Tex(root+"VFX/Texture/Vampire_Tatoo_VFX_B"),vein=Tex(root+"VFX/Texture/Vampire_Vein");
        allReady.Add(new Material("Vampire.PhaseHands",Mode.Opaque,diffuse,phase,tattoo,1f,.098039f,.3f){Color2=vein,Options=32});paints.Add(null);
        int finger=Tex(root+"VFX/Texture/Vampire_Finger_B"),xtattoo=Tex(root+"VFX/Texture/Vampire_Tatoo_VFX_C_MB"),noise=Tex("/Game/VFX/Textures/NoiseDissolve/Wraith_4Xtile_Grayscale");
        allReady.Add(new Material("Vampire.EmpressHands",Mode.Opaque,diffuse,finger,xtattoo,1f,.1f,2f){Color2=noise,Options=32});paints.Add(null);
    }
    static AbilitySet Vampire(char slot){
        const string root="/Game/Characters/Vampire/S0/";
        AbilityClip Clip(string name,string folder,string anim,bool loop=false)=>new(name,root+folder+"/1P/Anims/FP_Vampire_S0_"+anim,Repeats:loop);
        AbilityEffect Fx(string action,string name,string point="Camera",bool world=false,float scale=1)=>new(action,ParticleNamed(name),point,World:world,Scale:scale);
        if(slot=='C')return new("","",0,
            [Clip("equip","Ability_4","4_Equip"),Clip("equip.hold","Ability_4","4_Idle_Pose",true),Clip("cast","Ability_4","4_Cast")],
            [new("C.equip","equip",["Play_Vampire_Nearsight_Equip"]),new("C.target","",From:From.Thrown),new("C.untarget","",From:From.Thrown,Ends:["C.target"]),new("C.cast","cast",["Play_Vampire_Nearsight_Cast"],Ends:["C.equip"]),new("C.fly","",["Play_Vampire_Nearsight_Projectile"],From:From.Thrown),new("C.open","",["Play_Vampire_Nearsight_EyeForm_Enhanced"],From:From.Place,Ends:["C.fly"]),new("C.destroy","",["Play_Vampire_Nearsight_Destroyed_v2"],From:From.Place,Ends:["C.fly","C.open"]),new("C.cancel","",Ends:["C.equip"])],
            [Fx("C.equip","Vampire_C_Orb","Socket:L_WeaponPointSocket",scale:.4f),Fx("C.equip","Vampire_C_1P_birth","Bone:root"),Fx("C.target","Vampire_C_TargetIcon",world:true),Fx("C.target","Vampire_C_TargetIcon_Decal",world:true),Fx("C.cast","Vampire_C_Cast"),Fx("C.fly","Vampire_C_Orb_Projectile",world:true),Fx("C.open","Vampire_C_Orb_Birth",world:true),Fx("C.destroy","Vampire_C_Orb_Death",world:true)],[],"",[]);
        if(slot=='Q')return new("","",0,[Clip("cast","Ability_Q","Q_Activate")],
            [new("Q.orb","",From:From.Place),new("Q.cast","cast",["Play_ResetCarry_AbilQ_Cast"]),new("Q.consume","",From:From.Place,Ends:["Q.orb"]),new("Q.channel","",["Play_ResetCarry_AbilQ_ChannelLoop"]),new("Q.auto","",["Play_ResetCarry_AbilQ_ChannelLoop"]),new("Q.end","",["Play_ResetCarry_AbilQ_End"],Stops:["Play_ResetCarry_AbilQ_ChannelLoop"],Ends:["Q.channel","Q.auto"]),new("Q.expire","",From:From.Place,Ends:["Q.orb"])],
            [new("Q.orb",root+"VFX/Ability_Passive/Vampire_Corpse_Orb","Camera",World:true),Fx("Q.consume","Vampire_Q_OrbActivate",world:true),Fx("Q.channel","Vampire_Q_EnergySpring","Bone:L_Hand"),Fx("Q.channel","Vampire_Q_Hud"),Fx("Q.tether","Vampire_Q_Beam"),Fx("Q.expire","Vampire_Q_Corpse_Orb_Death",world:true)],[],"",[]);
        if(slot=='E')return new("","",0,[Clip("cast","Ability_E","E_Escape_Activate"),Clip("cast.hold","Ability_E","E_Escape_Invisible",true),Clip("end","Ability_E","E_Escape_End")],
            [new("E.cast","cast",["Play_ResetCarry_AbilE_Cast","Play_ResetCarry_AbilE_Active"]),new("E.ult","cast",["Play_ResetCarry_AbilE_Cast","Play_ResetCarry_AbilE_Active"]),new("E.end","end",["Play_ResetCarry_AbilE_Deactivate"],Stops:["Play_ResetCarry_AbilE_Active"],Ends:["E.cast","E.ult"])],
            [Fx("E.cast","Vampire_E_1P_birth","Bone:L_Hand"),Fx("E.cast","Vampire_E_Active_screen"),Fx("E.cast","Vampire_E_Hud"),Fx("E.cast","Vampire_E_WsipOnArm","Bone:L_Hand"),Fx("E.cast","Vampire_E_WsipOnArm","Bone:R_Hand"),Fx("E.ult","Vampire_E+X_Active_screen"),Fx("E.ult","Vampire_E+X_Hud"),Fx("E.ult","Vampire_E_1P_birth","Bone:L_Hand")],[],"",[]);
        if(slot=='X')return new("","",0,[Clip("cast","Ability_X","X_Steroid_Cast")],
            [new("X.cast","cast",["Play_Vampire_AbilX_Cast"]),new("X.active",""),new("X.orb","",["Play_ResetCarry_AssistOrb_1P"]),new("X.end","",["Play_Vampire_AbilX_Fade"],Ends:["X.cast","X.active"])],
            [Fx("X.cast","Vampire_X_Intro"),Fx("X.cast","Vampire_X_Intro_B"),Fx("X.cast","Vampire_X_Active_Sparks","Bone:L_Hand")],[],"",[]);
        throw new InvalidDataException("Unknown Vampire slot");
    }
}


