sealed partial class Weapon {
    void WritePandemicPatch(){
        const string v="/Game/Characters/Pandemic/S0/VFX/Textures/";
        int T(string path)=>mats.Tex(game.LoadPackageObject<CUE4Parse.UE4.Assets.Exports.Texture.UTexture2D>(path));
        allReady.Add(new Material("Pandemic.PatchSurface",Mode.Opaque,T(v+"PandemicTearAway_TFX"),T("/Game/VFX/Textures/NoiseDissolve/Wraith_Dissolve"),T(v+"acid_splat_mask"),0,.325f,.090375f));paints.Add(null);
    }
    static AbilitySet Pandemic(char slot){
        const string root="/Game/Characters/Pandemic/S0/";
        string F(string folder)=>root+folder+"/1P/";
        string M(string folder,string name)=>F(folder)+"Models/AB_Pandemic_S0_"+name;
        AbilityClip Clip(string name,string folder,string fp,string? prop=null,bool loop=false)=>new(name,F(folder)+"Anims/FP_Pandemic_S0_"+fp,prop==null?null:F(folder)+"Anims/AB_Pandemic_S0_"+prop,Repeats:loop);
        AbilityEffect Fx(string action,string folder,string effect,string point="Camera",bool world=false,float scale=1)=>new(action,root+"VFX/"+folder+"/"+effect,point,Scale:scale,World:world);
        if(slot=='C'){
            const string f="Ability_Q";
            return new(M(f,"Q_Skelmesh"),"",-3,
                [Clip("equip",f,"Q_Equip_New","Q_Equip_New"),Clip("equip.hold",f,"Q_Equip_Idle","Q_Equip_Idle",true),Clip("fire",f,"Q_Fire")],
                [new("C.equip","equip",["Play_Pandemic_AbilQ_Equip"]),new("C.fire","fire",["Play_Pandemic_AbilQ_FireGun"],Ends:["C.equip"]),new("C.fly","",From:From.Thrown),
                 new("C.impact","",["Play_Pandemic_Abil_PoisonLauncher_Explode"],From:From.Place,Ends:["C.fly"]),new("C.cell","",From:From.Place),new("C.cellEnd","",From:From.Place,Ends:["C.cell"]),new("C.cancel","",Ends:["C.equip"])],
                [Fx("C.fire","OLD","Pandemic_Q_Fire","Held"),Fx("C.fly","Ability_C","Viper_C_Prj",world:true),Fx("C.impact","OLD","Pandemic_Q_AcidImpact",world:true),Fx("C.cell","Ability_C","Pandemic_Q_PoisonGas_Friend",world:true)],[],"",[],"R_WeaponPointSocket");
        }
        if(slot=='Q'){
            const string f="Ability_4";string model=M(f,"4_Grenade2_Skelmesh");
            return new(model,model,-3,
                [Clip("equip",f,"4_Grenade_Equip","4_Grenade2_Equip"),Clip("equip.hold",f,"4_Grenade_Idle3",loop:true),new("fire","?FP_Core_Grenade_OverhandThrow"),new("underhand","?FP_Core_Grenade_UnderhandThrow")],
                [new("Q.equip","equip",["Play_Pandemic_Abil4_Equip"]),new("Q.fire","fire",["Play_Pandemic_AbilGrenade_Cast"],Ends:["Q.equip"]),new("Q.underhand","underhand",["Play_Pandemic_AbilGrenade_Cast"],Ends:["Q.equip"]),
                 new("Q.fly","",From:From.Thrown),new("Q.land","",["Play_Pandemic_AbilGrenade_Hit"],From:From.Place,Ends:["Q.fly"]),new("Q.open","",["Play_pandemic_base_4_activate_2D_01"],From:From.Place),
                 new("Q.close","",["Play_pandemic_base_4_deactivate_2D_01"],From:From.Place,Ends:["Q.open"]),new("Q.pickup","",From:From.Place,Ends:["Q.open","Q.land"]),new("Q.cancel","",Ends:["Q.equip"])],
                [Fx("Q.equip","Ability_Q","Pandemic_4_1P_Equip","Held"),Fx("Q.fly","Ability_Q","Pandemic_4_Projectile",world:true),Fx("Q.land","Ability_Q","Pandemic_4_GasSource",world:true),Fx("Q.open","Ability_Q","Pandemic_4_SmokeDome",world:true),Fx("Q.open","Ability_Q","Pandemic_4_Activate",world:true),Fx("Q.close","Ability_Q","Pandemic_4_SmokeDome_Outro",world:true)],[],"",[],"R_WeaponPointSocket");
        }
        if(slot=='E'){
            const string f="Ability_E";
            return new("","gaswall:"+root+"VFX/Materials/0_Pandemic_E_Wall_Masked",0,[Clip("equip",f,"E_Wall_Equip2"),Clip("equip.hold",f,"E_Wall_Idle2",loop:true),Clip("fire",f,"E_Fire")],
                [new("E.equip","equip",["Play_Pandemic_AbilE_Equip"]),new("E.fire","fire",["Play_Pandemic_AbilE_Fire"],Ends:["E.equip"]),
                 new("E.fly","",["Play_Pandemic_Abil_WallForm_Projectile"],From:From.Thrown),new("E.flyEnd","",Stops:["Play_Pandemic_Abil_WallForm_Projectile"],From:From.Place,Ends:["E.fly"]),new("E.activate","",["Play_pandemic_base_4_activate_2D_01"]),new("E.deactivate","",["Play_pandemic_base_4_deactivate_2D_01"]),new("E.preview","",From:From.Thrown),new("E.previewEnd","",From:From.Place,Ends:["E.preview"]),new("E.land","",["Play_Pandemic_AbilE_ValveSpawn"],From:From.Place,Ends:["E.fly"]),
                 new("E.open","",["Play_pandemic_base_e_valveactivate_01"],From:From.Place),new("E.close","",From:From.Place,Ends:["E.open"]),new("E.cancel","",Ends:["E.equip"])],
                [Fx("E.equip","Ability_E","Pandemic_E_1P_Equip","Camera"),Fx("E.preview","Ability_E","Viper_E_Indicator_VFX",world:true),Fx("E.fly","Ability_E","Pandemic_E_Projectile",world:true),Fx("E.land","Ability_E","Viper_BlinkLight_Solid_Friend_VFX",world:true),Fx("E.open","Ability_E","Pandemic_E_Loop_NEW",world:true),Fx("E.open","Ability_E","Pandemic_E_GasSource_NoLoop",world:true),Fx("E.close","Ability_E","Pandemic_E_Outro",world:true)],[],"",[]);
        }
        if(slot=='X'){
            const string f="Ability_X";
            return new(M(f,"X_RightHand_Skelmesh"),"",-2,[Clip("equip",f,"X_Equip","X_RightHand_Equip"),Clip("equip.hold",f,"X_Idle_Pose",loop:true),Clip("fire",f,"X_Activate_AOE")],
                [new("X.equip","equip"),new("X.preview","",From:From.Thrown),new("X.previewEnd","",From:From.Place,Ends:["X.preview"]),new("X.fire","fire",["Play_Pandemic_AbilX_CastGas"],Ends:["X.equip"]),new("X.edge","",From:From.Place),new("X.outro","",From:From.Place,Ends:["X.edge"]),new("X.close","",["Play_pandemic_base_4_deactivate_2D_01"],Ends:["X.equip"]),new("X.cancel","",Ends:["X.equip"])],
                [Fx("X.equip","Ability_X","Pandemic_X_1P_Equip"),Fx("X.preview","Ability_X","Pandemic_X_Indicator_VFX",world:true),Fx("X.fire","Ability_X","Pandemic_X_1P_AOEActivate"),Fx("X.edge","Ability_X","Pandemic_X_EdgeLoop",world:true),Fx("X.outro","Ability_X","Pandemic_X_Edge_Outro",world:true)],[],"",[],"R_WeaponPointSocket");
        }
        throw new InvalidDataException("Unknown Pandemic slot");
    }
}