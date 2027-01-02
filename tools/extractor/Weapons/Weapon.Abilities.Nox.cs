using CUE4Parse.UE4.Objects.Core.Math;
sealed partial class Weapon {
    static AbilitySet Nox(char slot){
        const string root="/Game/Characters/Nox/S0/";
        string A(string f,string n)=>root+f+"/1P/Anims/FP_Nox_S0_"+n;
        string M(string f,string n)=>root+f+"/1P/Models/AB_Nox_S0_"+n+"_Skelmesh";
        AbilityClip Clip(string n,string f,string a,bool loop=false)=>new(n,A(f,a),Repeats:loop);
        AbilityEffect Fx(string action,string particle,string point="Camera",bool world=false,float scale=1,double[]? offset=null,double[]? rotation=null)=>
            new(action,ParticleNamed(particle),point,Scale:scale,World:world,Offset:offset,Rotation:Q(rotation));
        double[]? Q(double[]? r){if(r==null||r.Length==4)return r;var q=new FRotator(r[0],r[1],r[2]).Quaternion();return [q.X,q.Y,q.Z,q.W];}
        if(slot=='C'){
            const string f="Ability_4";string nest=root+f+"/3P/Models/SM_NOX_C_Inactive";
            return new("",nest,-7,
                [Clip("equip",f,"4_BarbedWires_Equip"),Clip("equip.hold",f,"4_BarbedWires_IdlePose",true),Clip("cast",f,"4_BarbedWires_Cast")],
                [new("C.equip","equip",["Play_Nox_AbilC_Wire_Equip"]),new("C.cast","cast",["Play_Nox_AbilC_Wire_Cast"],Ends:["C.equip"]),new("C.fly","",From:From.Thrown),
                 new("C.land","",["Play_Nox_AbilC_Wire_Land"],From:From.Place,Ends:["C.fly"]),new("C.arm","",["Play_Nox_AbilC_Wire_Enabled"],From:From.Place),
                 new("C.activate","",["Play_Nox_AbilC_Wire_Triggered"],From:From.Place,Ends:["C.arm","C.land"]),new("C.open","",["Play_Nox_AbilC_Wire_Deploy"],From:From.Place),new("C.decay","",["Play_Nox_AbilC_Wire_Decay"],From:From.Place),new("C.patch","",From:From.Place),new("C.patchEnd","",From:From.Place,Ends:["C.patch"]),
                 new("C.close","",From:From.Place,Ends:["C.open","C.activate","C.decay"]),new("C.hit","",["Play_Nox_AbilC_Wire_Hit"],From:From.Place),
                 new("C.destroy","",["Play_Nox_AbilC_Wire_Destroy","Play_Nox_AbilC_Wire_Destroyed_Alert"],From:From.Place,Ends:["C.arm","C.fly","C.open","C.land","C.activate"]),new("C.cancel","",Ends:["C.equip"])],
                [Fx("C.equip","NOX_C_1P_Equip_PS"),Fx("C.equip","NOX_C_1P_Idle_PS","Bone:L_Palm_VFX"),Fx("C.cast","NOX_C_1P_Cast_PS","Bone:L_Palm_VFX"),
                 Fx("C.fly","NOX_C_1P_Projectile_PS",world:true),Fx("C.land","NOX_C_Placed_PS",world:true),Fx("C.open","NOX_C_Activate_PS",world:true),Fx("C.patch","NOX_C_3P_BarbedWire_PS",world:true),Fx("C.patch","NOX_C_3P_PatchTechDecal_Ally",world:true),Fx("C.destroy","NOX_C_3P_TrapDestroy_PS",world:true)],[],"",[]);
        }
        if(slot=='Q'){
            const string f="Ability_Q";string proxy=M(f,"Q_FlowerProxy"),wall=root+f+"/3P/Nox_S0_Q_FullWall";
            return new(proxy,wall,-5,
                [Clip("equip",f,"Q_Equip"),Clip("equip.hold",f,"Q_IdlePose",true),Clip("cast",f,"Q_Cast")],
                [new("Q.equip","equip",["Play_Nox_AbilQ_Equip"]),new("Q.cast","cast",["Play_Nox_AbilQ_Cast"],Ends:["Q.equip"]),
                 new("Q.target","",From:From.Thrown),new("Q.untarget","",From:From.Thrown,Ends:["Q.target"]),new("Q.place","",["Play_Nox_AbilQ_Wall_Trap_Land"],From:From.Place),
                 new("Q.arm","",["Play_Nox_AbilQ_Wall_Enabled"],From:From.Place),new("Q.warning","",From:From.Place),new("Q.trigger","",["Play_Nox_AbilQ_Wall_Ramp_Up"],From:From.Place,Ends:["Q.arm"]),
                 new("Q.spawn","",["Play_Nox_AbilQ_Wall_Rise"],From:From.Place),new("Q.decay","",["Play_Nox_AbilQ_Wall_Decay"],From:From.Place),new("Q.close","",From:From.Place,Ends:["Q.trigger","Q.spawn","Q.place","Q.decay"]),new("Q.cancel","",Ends:["Q.equip"])],
                [Fx("Q.equip","NOX_Q_1P_Equip_PS","Bone:R_WeaponPoint"),Fx("Q.cast","NOX_Q_1P_Cast_PS",rotation:[0,-90,0]),Fx("Q.target","NOX_Q_Pointer_PS",world:true),Fx("Q.place","NOX_Q_CastImpact_PS",world:true)],[],"",[],"R_WeaponPointSocket");
        }
        if(slot=='E'){
            const string f="Ability_E";string rose=M(f,"E_Flower"),worldRose=root+f+"/3P/Nox_S0_E_Flower_3P_SM";
            return new(rose,worldRose,-3,
                [Clip("equip",f,"E_Equip"),Clip("equip.hold",f,"E_IdlePose",true),Clip("cast",f,"E_Cast"),Clip("recall",f,"E_Recall_Finish")],
                [new("E.equip","equip",["Play_Nox_AbilE_Equip"]),new("E.cast","cast",["Play_Nox_AbilE_Cast"],Ends:["E.equip"]),
                 new("E.target","",From:From.Thrown),new("E.untarget","",From:From.Thrown,Ends:["E.target"]),new("E.out","",From:From.Thrown),new("E.outEnd","",From:From.Thrown,Ends:["E.out"]),
                 new("E.place","",["Play_Nox_AbilE_Flash_Land"],From:From.Place),new("E.placeThrough","",["Play_Nox_AbilE_Flash_Land"],From:From.Place),
                 new("E.arm","",["Play_Nox_AbilE_Flash_Enable","Play_Nox_AbilE_Flash_Stealth_Started"],From:From.Place),
                 new("E.warn","",["Play_Nox_AbilE_Flash_Windup_Loop","Play_Nox_AbilE_Flash_Fire"],From:From.Place),
                 new("E.flash","",["Play_Nox_AbilE_FlashExplode"],Stops:["Play_Nox_AbilE_Flash_Windup_Loop"],From:From.Place,Ends:["E.warn"]),
                 new("E.recall","",["Play_Nox_Flash_Recall"],From:From.Place,Ends:["E.place","E.placeThrough","E.arm","E.warn"]),
                 new("E.recallHand","recall",["Play_Nox_Flash_Recalled"]),
                 new("E.destroy","",["Play_Nox_AbilE_Flash_Destroyed","Play_Nox_AbilE_Flash_Destroyed_Alert"],Stops:["Play_Nox_AbilE_Flash_Windup_Loop"],From:From.Place,Ends:["E.place","E.placeThrough","E.arm","E.warn"]),
                 new("E.destroyWind","",["Play_Nox_AbilE_Flash_Destroyed_Pre_Flash","Play_Nox_AbilE_Flash_Destroyed_Alert"],Stops:["Play_Nox_AbilE_Flash_Windup_Loop"],From:From.Place,Ends:["E.place","E.placeThrough","E.arm","E.warn"]),new("E.cancel","",Ends:["E.equip"])],
                [Fx("E.equip","NOX_E_1P_Equip_PS","Bone:R_WeaponPoint",offset:[0,2,-12],rotation:[30,75,0]),
                 Fx("E.equip","NOX_E_1P_Equip_PS1",rotation:[0,-90,0]),Fx("E.cast","NOX_E_1P_Cast_PS",offset:[200,-35,-20]),
                 Fx("E.target","Nox_E_In_Indicator_PS",world:true,scale:20),Fx("E.out","Nox_E_Out_Indicator_PS",world:true),
                 Fx("E.arm","NOX_E_3P_Placed_PS",world:true),Fx("E.placeThrough","Nox_E_3P_ThroughWalls_PS",world:true),Fx("E.warn","Nox_E_3P_Impact_PS",world:true),
                 Fx("E.flash","NOX_E_Flash_Activate_PS",world:true),Fx("E.recallHand","NOX_E_1P_RecallOrb_PS","Bone:L_Hand"),Fx("E.recallHand","NOX_E_1P_Recall_PS"),
                 Fx("E.destroy","NOX_E_3P_TrapDestroy_PS",world:true),Fx("E.destroyWind","NOX_E_3P_TrapDestroy_PS",world:true)],[],"",[],"R_WeaponPointSocket");
        }
        if(slot=='X'){
            const string f="Ability_X";
            return new("","",-6,
                [Clip("equip",f,"X_Disarm_Equip"),Clip("equip.hold",f,"X_Disarm_IdlePose",true),Clip("cast",f,"X_Disarm_Cast")],
                [new("X.equip","equip",["Play_Nox_AbilX_Equip"]),new("X.cast","cast",["Play_Nox_AbilX_Cast"],Ends:["X.equip"]),
                 new("X.warn","",["Play_Nox_AbilX_Disarm_InsideZone_Windup"],From:From.Place),
                 new("X.jam","",["Play_Nox_AbilX_Detonate"],Stops:["Play_Nox_AbilX_Disarm_InsideZone_Windup"],From:From.Place,Ends:["X.warn"]),new("X.cancel","",Ends:["X.equip"])],
                [Fx("X.equip","NOX_X_1P_Equip_PS",rotation:[0,-90,0]),Fx("X.equip","NOX_X_1P_Equippable_PS","Bone:R_WeaponMaster",rotation:[0,0,-90]),Fx("X.cast","NOX_X_1P_Cast_PS","Bone:R_WeaponMaster",rotation:[0,0,-90])],[],"",[]);
        }
        throw new InvalidDataException("Unknown Nox slot");
    }
}


