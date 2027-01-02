sealed partial class Weapon {
    static AbilitySet Breach(char slot){
        const string root="/Game/Characters/Breach/S0/";
        AbilityClip Clip(string name,string f,string anim,bool loop=false)=>new(name,root+f+"/1P/Anims/FP_Breach_S0_"+anim,root+f+"/1P/Anims/FP_Breach_S0_"+anim+"_Cosmetic",Repeats:loop);
        AbilityEffect Fx(string e,string f,string n,string point="Camera",bool world=false,double[]? off=null,float scale=1)=>new(e,root+"VFX/"+f+"/"+n,point,Scale:scale,World:world,Offset:off);
        if(slot=='C'){
            const string f="Ability_4";return new("","",-6,[Clip("equip",f,"4_FusionBlast_Equip"),Clip("equip.hold",f,"4_FusionBlast_Pose",true),Clip("cast",f,"4_FusionBlast_Fire")],
                [new("C.equip","equip",["Play_Breach_Fusion_Equip"]),new("C.cast","cast",["Play_Breach_Fusion_Cast"],Ends:["C.equip"]),new("C.fly","",From:From.Thrown),new("C.warn","",From:From.Place,Ends:["C.fly"]),new("C.burst","",["Play_Breach_Fusion_ExploFull","Play_Breach_Fusion_Explode_Tail"],From:From.Place),new("C.close","",From:From.Place,Ends:["C.warn"]),new("C.previewIn","",From:From.Thrown),new("C.previewOut","",From:From.Thrown),new("C.previewEnd","",From:From.Place,Ends:["C.previewIn","C.previewOut"]),new("C.cancel","",Ends:["C.equip","C.previewIn","C.previewOut"])],
                [Fx("C.previewIn","C","Breach_C_In_Indicator",world:true),Fx("C.previewOut","C","Breach_C_Out_Indicator",world:true),Fx("C.fly","C","Fusion_Projectile",world:true),Fx("C.warn","C","FusionBomb_Intro",world:true),Fx("C.burst","C","FusionBomb_Explosion",world:true)],[],"",[]);
        }
        if(slot=='Q'){
            const string f="Ability_Q";return new("","",-6,[Clip("equip",f,"Q_FlashBang_Equip"),Clip("equip.hold",f,"Q_FlashBang_Pose",true),Clip("cast",f,"Q_FlashBang_Fire")],
                [new("Q.equip","equip",["Play_Breach_Flash_Equip"]),new("Q.cast","cast",["Play_Breach_Flash_Cast"],Ends:["Q.equip"]),new("Q.fly","",From:From.Thrown),new("Q.warn","",From:From.Place,Ends:["Q.fly"]),new("Q.burst","",["Play_Breach_Flash_Explode"],From:From.Place,Ends:["Q.warn"]),new("Q.previewIn","",From:From.Thrown),new("Q.previewOut","",From:From.Thrown),new("Q.previewEnd","",From:From.Place,Ends:["Q.previewIn","Q.previewOut"]),new("Q.cancel","",Ends:["Q.equip","Q.previewIn","Q.previewOut"])],
                [Fx("Q.previewIn","Q","Breach_Q_In_Indicator",world:true),Fx("Q.previewOut","Q","Breach_Q_Out_Indicator",world:true),Fx("Q.equip","Q","Breach_Q_1P_Activate"),Fx("Q.cast","OLD","Flash_Cast","Bone:R_WeaponMaster"),Fx("Q.fly","Q","Flash_Projectile",world:true),Fx("Q.warn","Q","Flash_Telegraph",world:true),Fx("Q.burst","Q","Flash_Action",world:true)],[],"",[]);
        }
        if(slot=='E'){
            const string f="Ability_E";return new("","",-6,[Clip("equip",f,"E_LineFissure_Equip"),Clip("equip.hold",f,"E_LineFissure_Pose",true),Clip("charge",f,"E_LineFissure_ChargeIdle",true),Clip("cast",f,"E_LineFissure_Fire")],
                [new("E.equip","equip",["Play_Breach_Fissure_Equip"]),new("E.charge","charge",["Play_Breach_Fissure_Mech_Charge"]),new("E.cast","cast",["Play_Breach_Fissure_Cast"],Stops:["Play_Breach_Fissure_Mech_Charge"],Ends:["E.equip","E.charge"]),new("E.preview","",From:From.Thrown),new("E.previewEnd","",From:From.Place,Ends:["E.preview"]),new("E.warn","",From:From.Place),new("E.wave","",["Play_Breach_Fissure_Explode"],From:From.Place,Ends:["E.warn"]),new("E.waveWall","",From:From.Place),new("E.cancel","",Stops:["Play_Breach_Fissure_Mech_Charge"],Ends:["E.equip","E.charge","E.preview"])],
                [Fx("E.preview","E","Breach_E_Telegraph",world:true),Fx("E.equip","E","Breach_E_1P_Equip","Bone:R_Elbow_Ndl"),Fx("E.cast","E","Fissure_Cast","Bone:R_WeaponMaster"),Fx("E.warn","E/Rework","Fissure_Floor_Telegraph",world:true),Fx("E.wave","E/Rework","Fissure_Floor_Action1",world:true),Fx("E.waveWall","E/Rework","Fissure_Wall_Action",world:true)],[],"",[]);
        }
        if(slot=='X'){
            const string f="Ability_X";return new("","",-6,[Clip("equip",f,"X_EarthShatter_Equip"),Clip("equip.hold",f,"X_EarthShatter_Pose",true),Clip("cast",f,"X_EarthShatter_Fire")],
                [new("X.equip","equip",["Play_Breach_Ult_Equip","Play_Breach_Ult_Equip_Energy"]),new("X.cast","cast",["Play_Breach_Ult_Cast"],Stops:["Play_Breach_Ult_Equip_Energy"],Ends:["X.equip"]),new("X.warn","",From:From.Place),new("X.wave","",["Play_Breach_Ult_Explo_Bomb"],From:From.Place,Ends:["X.warn"]),new("X.cancel","",Stops:["Play_Breach_Ult_Equip_Energy"],Ends:["X.equip"])],
                [Fx("X.equip","X","Breach_X_1P_Equip","Bone:root"),Fx("X.cast","X","Breach_X_1P_Cast","Bone:root"),Fx("X.warn","X","Breach_Ult_Telegraph",world:true),Fx("X.wave","X","Breach_Ult_Jet",world:true),Fx("X.wave","X","Breach_Ult_AOE_Wall",world:true)],[],"",[]);
        }
        throw new InvalidDataException("Unknown Breach slot");
    }
}
