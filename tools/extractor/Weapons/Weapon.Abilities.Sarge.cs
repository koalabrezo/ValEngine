using System.Numerics;
sealed partial class Weapon {
    // These authored decal textures are projected onto the real map's depth buffer, instead of drawing the
    // source decal-volume cube as if it were a solid mesh. The native renderer supplies the actual patch cells.
    void WritePatchSurface(string agent){
        const string b="/Game/Characters/Sarge/S0/VFX/Textures/",s="/Game/Characters/Thorne/S0/VFX/Textures/";
        int T(string path)=>mats.Tex(game.LoadPackageObject<CUE4Parse.UE4.Assets.Exports.Texture.UTexture2D>(path));
        Material m=agent=="Sarge"?new Material("Sarge.PatchSurface",Mode.Opaque,T(b+"sarge_fire"),T(b+"FlowMap_2_TEX2"),T(b+"Sarge_Molotov_Mask"),1,.098039f,.007843f):
            new Material("Thorne.PatchSurface",Mode.Opaque,T(s+"Floor_Diffuse"),T(s+"Floor_CracksNew"),T(s+"Ground_Pack"),.080875f,1.5f,.831639f);
        allReady.Add(m);paints.Add(null);
    }
    void WriteSargeOrbitalMaterial(){
        int T(string path)=>mats.Tex(game.LoadPackageObject<CUE4Parse.UE4.Assets.Exports.Texture.UTexture2D>(path));
        allReady.Add(new Material("Sarge.OrbitalVolume",Mode.Opaque,
          T("/Game/Characters/Sarge/S0/VFX/Textures/Sarge_X_Laser_Dissolve"),
          T("/Game/VFX/Textures/UVdist/FlowMap_1_TEX"),
          T("/Game/VFX/Textures/AlphaGradient/bomb_rap_mask"),1f,.32f,.045f){
          Color2=T("/Game/VFX/Textures/AlphaGradient/Sarge_X_GradientMask")});
        paints.Add(null);
    }
    static AbilitySet Sarge(char slot){
        const string root="/Game/Characters/Sarge/S0/";
        string Folder(string folder)=>root+folder+"/1P/";
        string Model(string folder,string name)=>Folder(folder)+"Models/AB_Sarge_S0_"+name;
        AbilityClip Clip(string name,string folder,string fp,string? ab=null,bool loop=false)=>new(name,Folder(folder)+"Anims/FP_Sarge_S0_"+fp,ab==null?null:Folder(folder)+"Anims/AB_Sarge_S0_"+ab,Repeats:loop);
        AbilityEffect Fx(string action,string name,string point="Camera",bool world=false,float scale=1)=>new(action,ParticleNamed(name),point,Scale:scale,World:world);
        if(slot=='C'){
            const string f="Ability_SpeedStim";
            string model=Model(f,"E_Skelmesh");
            return new(model,model,-3,[Clip("cast",f,"E_Throw","E_StimPack_Idle"),Clip("world.idle",f,"E_Idle","E_StimPack_Idle",true)],
                [new("C.cast","cast",["Play_Sarge_StimBeacon_Cast"]),new("C.fly","",["Play_Sarge_StimBeacon_Projectile_Travel_Loop_Start"],From:From.Thrown),
                 new("C.land","",["Play_Sarge_StimBeacon_Projectile_Land"],Stops:["Play_Sarge_StimBeacon_Projectile_Travel_Loop_Start"],From:From.Place,Ends:["C.fly"]),
                 new("C.open","",["Play_Sarge_StimBeacon_Deploy","Play_Sarge_StimBeacon_Loop"],From:From.Place),
                 new("C.close","",["Play_Sarge_StimBeacon_Collapse"],Stops:["Play_Sarge_StimBeacon_Loop"],From:From.Place,Ends:["C.open"]),
                 new("C.buff","",["Play_Sarge_StimBeacon_Buff_On","Play_Sarge_StimBeacon_Buff_Speed"]),new("C.unbuff","",Ends:["C.buff"])],
                [Fx("C.open","Sarge_4__StimPack_Buff",world:true)],[],"",[],"R_WeaponPointSocket");
        }
        if(slot=='Q'){
            const string f="Ability_Molotov";
            return new(Model(f,"Q_Skelmesh"),Model(f,"Q_Shell_Skelmesh"),-3,
                [Clip("equip",f,"Q_Equip","Q_Equip"),Clip("equip.hold",f,"Q_Idle",loop:true),Clip("fire",f,"Q_Fire","Q_Fire")],
                [new("Q.equip","equip"),new("Q.fire","fire",["Play_Sarge_Molotov_Fire"],Ends:["Q.equip"]),new("Q.fly","",From:From.Thrown),
                 new("Q.bounce","",["Play_Sarge_AbilQ_Projectile_Bounce"],From:From.Place),
                 new("Q.impact","",["Play_Sarge_AbilQ_Explode"],From:From.Place,Ends:["Q.fly"]),
                 new("Q.open","",["Play_Sarge_AbilQ_Fire_Loop"],From:From.Place),new("Q.cell","",From:From.Place),
                 new("Q.cellEnd","",From:From.Place,Ends:["Q.cell"]),new("Q.close","",["Play_Sarge_AbilQ_Loop_End"],Stops:["Play_Sarge_AbilQ_Fire_Loop"],From:From.Place,Ends:["Q.open"]),
                 new("Q.cancel","",Ends:["Q.equip"])],
                [Fx("Q.fire","Sarge_Q_Molotov_Launch","HeldBone:MuzzlePoint"),Fx("Q.fly","Sarge_Q_Molotov_Trail",world:true),
                 Fx("Q.impact","Sarge_Q_Molotov_Explosion",world:true),Fx("Q.cell","Sarge_Q_Molotov_FlamesParticles",world:true),Fx("Q.cell","Sarge_Q_Molotov_Decal",world:true)],[],"",[],"R_WeaponPointSocket");
        }
        if(slot=='E'){
            const string f="Ability_MapTargetSmoke";
            return new("","",0,
                [Clip("equip",f,"4_Smoke_Equip"),Clip("equip.hold",f,"4_Smoke_Idle",loop:true),Clip("mark",f,"4_SmokeScreen_SmokePlace"),Clip("fire",f,"4_Smoke_Fire")],
                [new("E.equip","equip"),new("E.mark","mark",["Play_Sarge_Smoke_SelectLocation"]),new("E.unmark","mark",["Play_Sarge_Smoke_SelectLocation"]),
                 new("E.fire","fire",["Play_Sarge_Smoke_DeployButton","Play_Sarge_Smoke_Cast"],Ends:["E.equip"]),
                 new("E.incoming","",["Play_Sarge_Smoke_Incoming_Proto"],From:From.Place),
                 new("E.open","",["Play_Sarge_Abil4_Smoke_Form","Play_Sarge_Abil4_Smoke_Loop"],From:From.Place,Ends:["E.incoming"]),
                 new("E.close","",["Play_Sarge_Abil4_Smoke_End"],Stops:["Play_Sarge_Abil4_Smoke_Loop"],From:From.Place,Ends:["E.open"]),
                 new("E.cancel","",Ends:["E.equip"])],
                [Fx("E.equip","Sarge_SmokeBomb_Gauntlet_FXmesh","Bone:Gauntlet"),Fx("E.incoming","Sarge_E_SmokeBomb_Incoming",world:true),
                 Fx("E.open","Sarge_E_SmokeBomb_FOE",world:true,scale:1.09f),Fx("E.close","Sarge_E_SmokeBomb_Outro",world:true)],[],"",[]);
        }
        if(slot=='X'){
            const string f="Ability_OrbitalStrike";
            return new("","",0,
                [Clip("equip",f,"X_StarCannon_Equip"),Clip("equip.hold",f,"X_StarCannon_Idle",loop:true),Clip("fire",f,"X_StarCannon_Fire")],
                [new("X.equip","equip",["Play_Sarge_OrbitalStrike_Equip_Loop"]),new("X.fire","fire",["Play_Sarge_OrbitalStrike_Cast"],Stops:["Play_Sarge_OrbitalStrike_Equip_Loop"],Ends:["X.equip"]),
                 new("X.warn","",["Play_sarge_temp_Orbital_Laser_Target_Warning"],From:From.Place),new("X.open","",["Play_sarge_temp_Orbital_Laser_Fire"],From:From.Place,Ends:["X.warn"]),
                 new("X.close","",Stops:["Play_sarge_temp_Orbital_Laser_Fire"],From:From.Place,Ends:["X.open"]),new("X.cancel","",Stops:["Play_Sarge_OrbitalStrike_Equip_Loop"],Ends:["X.equip"])],
                [Fx("X.equip","Sarge_Laser_Gauntlet_FXmesh","Bone:Gauntlet"),
                 new AbilityEffect("X.warn",root+"VFX/Ability_X/Sarge_X_Laser_Decal_Ring",World:true),Fx("X.warn","Sarge_X_Laser_Incoming_TeamColor",world:true),
                 Fx("X.open","Sarge_X_Laser_TeamColor_Temp",world:true),Fx("X.close","Sarge_X_Laser_Outro_TeamColor_Temp",world:true)],[],"",[]);
        }
        throw new InvalidDataException("Unknown Sarge slot");
    }
}

