using CUE4Parse.UE4.Objects.Core.Math;
sealed partial class Weapon {
    static AbilitySet Cashew(char slot){
        const string root="/Game/Characters/Cashew/S0/";
        string A(string f,string n)=>root+f+"/1P/Anims/FP_Cashew_S0_"+n;
        string H(string f,string n)=>root+f+"/1P/Anims/AB_Cashew_S0_"+n;
        string W(string f,string n)=>root+f+"/3P/Anims/ABTP_Cashew_S0_"+n;
        string M(string f,string n)=>root+f+"/1P/Models/AB_Cashew_S0_"+n+"_Skelmesh";
        string WorldModel(string f,string n)=>root+f+"/3P/Models/ABTP_Cashew_S0_"+n+"_Skelmesh";
        AbilityClip Clip(string n,string f,string a,string? h=null,bool loop=false)=>new(n,A(f,a),h==null?null:H(f,h),Repeats:loop);
        AbilityClip Overlay(string n,string f,string a,string b,bool loop=false)=>new(n,A(f,a),A(f,b),Repeats:loop);
        AbilityClip World(string n,string f,string a,string h,bool loop=false)=>new(n,A(f,a),W(f,h),Repeats:loop);
        double[] Rot(float p,float y,float r){var q=new FRotator(p,y,r).Quaternion();return [q.X,q.Y,q.Z,q.W];}
        AbilityEffect Fx(string e,string f,string n,string point="Camera",bool world=false,float scale=1,double[]? offset=null,double[]? rotation=null)=>new(e,root+f+"/VFX/"+n,point,Scale:scale,World:world,Offset:offset,Rotation:rotation);
        // FXC component references from local original JSON; sound names directly verified against local Wwise assets.
        if(slot=='C'){
            const string f="Ability_4";
            return new(M(f,"4_DroneEquip"),WorldModel(f,"4_Drone"),-5,
                [Clip("equip",f,"4_Equip","4_DroneEquip_Equip"),Clip("equip.hold",f,"4_IdlePose","4_DroneEquip_Idle",true),
                 Clip("cast",f,"4_Cast"),Clip("outro",f,"4_DroneEquip_CastOutro"),
                 World("world.run",f,"4_IdlePose","4_Drone_Run_N",true),World("world.idle",f,"4_IdlePose","4_Drone_Idle",true),
                 World("world.jump",f,"4_IdlePose","4_Drone_Jump"),World("world.detonate",f,"4_IdlePose","4_Drone_Detonate")],
                [new("C.equip","equip",["Play_Cashew_AbilC_Drone_Equip"]),new("C.deploy","cast",["Play_Cashew_AbilC_Drone_Cast"],Ends:["C.equip"]),
                 new("C.possess","",["Play_Cashew_AbilC_Drone_Mvt_Loop"],From:From.Thrown),new("C.jump","",["Play_Cashew_AbilC_FS_Jump"],From:From.Thrown),
                 new("C.land","",["Play_Cashew_AbilC_FS_Land"],From:From.Thrown),
                 new("C.windup","",["Play_Cashew_AbilC_Drone_Windup_Start","Play_Cashew_AbilC_Drone_Windup"],From:From.Thrown),
                 new("C.pulse","",["Play_Cashew_AbilC_Drone_Scan_Pulse","Play_Cashew_AbilC_Drone_Scan_Pulse_Loop"],Stops:["Play_Cashew_AbilC_Drone_Mvt_Loop","Play_Cashew_AbilC_Drone_Windup"],From:From.Place,Ends:["C.possess","C.windup"]),
                 new("C.scanEnd","",Stops:["Play_Cashew_AbilC_Drone_Scan_Pulse_Loop"],From:From.Place),
                 new("C.destroy","",["Play_Cashew_AbilC_Drone_Destroyed"],Stops:["Play_Cashew_AbilC_Drone_Mvt_Loop","Play_Cashew_AbilC_Drone_Windup","Play_Cashew_AbilC_Drone_Scan_Pulse_Loop"],From:From.Place,Ends:["C.possess","C.windup"]),
                 new("C.outro","outro"),new("C.cancel","",Ends:["C.equip"])],
                [Fx("C.equip",f,"Cashew_4_Equip_DroneSteam_PS","Bone:L_Clavicle",offset:[0,0,60],rotation:Rot(0,-180,-180)),
                 Fx("C.equip",f,"Cashew_4_Equip_Eject_PS","Bone:L_Elbow",offset:[18,2,-5],rotation:Rot(-13.075103f,-95.39549f,298.40402f)),
                 Fx("C.equip",f,"Cashew_4_Equip_Ready_PS","Held",offset:[0,-6,0]),
                 Fx("C.possess",f,"Cashew_4_DroneBeingControlled_PS",world:true),
                 Fx("C.windup",f,"Cashew_4_DronePulseWindUp_PS",world:true),Fx("C.pulse",f,"Cashew_4_DronePulseExplode_PS",world:true),Fx("C.destroy",f,"Cashew_4_DroneDestroyed_PS",world:true)],[],"",[],"R_WeaponPointSocket");
        }
        if(slot=='Q'){
            const string f="Ability_Q";string model=WorldModel(f,"Q_Semtex");
            return new("",model,-8,[Overlay("equip",f,"Q_Equip","Q_Equip_Cosmetic"),Overlay("equip.hold",f,"Q_IdlePose","Q_IdlePose_Cosmetic",true),Overlay("cast",f,"Q_Cast","Q_Cast_Cosmetic")],
                [new("Q.equip","equip",["Play_Cashew_AbilQ_Semtex_Equip"]),new("Q.cast","cast",["Play_Cashew_AbilQ_Semtex_Cast"],Ends:["Q.equip"]),
                 new("Q.fly","",["Play_Cashew_AbilQ_Semtex_Travel_Loop_Base"],From:From.Thrown),
                 new("Q.bounce","",["Play_Cashew_AbilQ_Semtex_Bounce"],From:From.Place),
                 new("Q.stick","",["Play_Cashew_AbilQ_Semtex_Stick","Play_Cashew_AbilQ_Semtex_WindUp_Loop"],Stops:["Play_Cashew_AbilQ_Semtex_Travel_Loop_Base"],From:From.Place,Ends:["Q.fly"]),
                 new("Q.burst","",["Play_Cashew_AbilQ_Semtex_Explo_Player"],Stops:["Play_Cashew_AbilQ_Semtex_WindUp_Loop"],From:From.Place,Ends:["Q.stick"]),
                 new("Q.fizzle","",["Play_Cashew_AbilQ_Semtex_TimedOut"],Stops:["Play_Cashew_AbilQ_Semtex_Travel_Loop_Base","Play_Cashew_AbilQ_Semtex_WindUp_Loop"],From:From.Place,Ends:["Q.fly"]),new("Q.cancel","",Ends:["Q.equip"])],
                [new("Q.equip",root+"VFX/Q/Cashew_Q_Hud_PS","Camera",Scale:.45f,Offset:[16.8,0,0]),
                 Fx("Q.equip",f,"Cashew_Q_SemtexGauntletCover_Aim_PS","Bone:Gauntlet_Cover",rotation:Rot(0,0,-90)),
                 Fx("Q.cast",f,"Cashew_Q_SemtexCast_1p_PS","Bone:L_Hand",offset:[-2.252221,-7.710826,.28356],rotation:Rot(-4.774896f,5.360436f,9.129815f)),
                 Fx("Q.fly",f,"Cashew_Q_ProjectileTrail_PS",world:true),
                 Fx("Q.bounce",f,"Cashew_Q_ProjectileBounce_PS",world:true),Fx("Q.stick",f,"Cashew_Q_ProjectileStick_PS",world:true),Fx("Q.stick",f,"Cashew_Q_ProjectileExplosionWindUp_PS",world:true),
                 Fx("Q.burst",f,"Cashew_Q_ProjectileExplosion_PS",world:true),Fx("Q.fizzle",f,"Cashew_Q_Fizzle_PS",world:true)],[],"",[]);
        }
        if(slot=='E'){
            // The original ability WeaponMesh1P has no rocket assigned; RocketSingle belongs to the guided virtual pawn.
            const string f="Ability_E";string model=M(f,"E_RocketSingle");
            return new("",model,-8,[Overlay("equip",f,"E_Equip","E_Equip_Cosmetic"),Overlay("equip.hold",f,"E_IdlePose","E_Idle_Cosmetic",true),Overlay("cast",f,"E_Fire","E_Fire_L_Lateral_Cosmetic")],
                [new("E.equip","equip",["Play_Cashew_AbilE_Rocket_Equip","Play_Cashew_AbilE_Rocket_Equip_Idle_Loop"]),
                 new("E.mark","",["Play_Cashew_AbilE_Rocket_Select_Location"]),new("E.unmark",""),
                 new("E.fire","cast",["Play_Cashew_AbilE_Rocket_Cast"],Stops:["Play_Cashew_AbilE_Rocket_Equip_Idle_Loop"],Ends:["E.equip"]),
                 new("E.fly","",["Play_Cashew_AbilE_Rocket_Loop"],From:From.Thrown),
                 new("E.land","",["Play_Cashew_AbilE_Rocket_Land","Play_Cashew_AbilE_Rocket_Windup"],Stops:["Play_Cashew_AbilE_Rocket_Loop"],From:From.Place,Ends:["E.fly"]),
                 new("E.land2","",["Play_Cashew_AbilE_Rocket_Land_B","Play_Cashew_AbilE_Rocket_Windup"],Stops:["Play_Cashew_AbilE_Rocket_Loop"],From:From.Place,Ends:["E.fly"]),
                 new("E.burst","",["Play_Cashew_AbilE_Rocket_Explo_A"],From:From.Place),
                 new("E.close","",Stops:["Play_Cashew_AbilE_Rocket_Windup"],From:From.Place,Ends:["E.land","E.land2"]),new("E.cancel","",Stops:["Play_Cashew_AbilE_Rocket_Equip_Idle_Loop"],Ends:["E.equip"])],
                [new("E.equip",root+"VFX/E/Cashew_E_gauntletGlass_PS","Bone:Gauntlet_Cover",Rotation:Rot(0,0,-90)),
                 Fx("E.fly",f,"VFX_Cashew_C_GuidedMissile_Trail",world:true),Fx("E.land",f,"VFX_Cashew_MissleHit",world:true),Fx("E.land2",f,"VFX_Cashew_MissleHit",world:true),
                 Fx("E.land",f,"VFX_Cashew_C_PreExplosionDecal",world:true),Fx("E.land2",f,"VFX_Cashew_C_PreExplosionDecal",world:true),
                 Fx("E.burst",f,"VFX_Cashew_C_Explosion",world:true),Fx("E.burst",f,"VFX_Cashew_C_ExplosionDecal",world:true),Fx("E.close",f,"VFX_Cashew_C_PreExplosionDecal_Destroyed_PS",world:true)],[],"",[]);
        }
        if(slot=='X'){
            const string f="Ability_X";string model=M(f,"X_Lighter");
            return new(model,model,-2,
                [Clip("equip",f,"X_Equip","X_Lighter_LighterEquip"),Clip("equip.hold",f,"X_IdlePose","X_Lighter_LighterIdle",true),Clip("cast",f,"X_Cast","X_Lighter_LighterCast")],
                [new("X.equip","equip",["Play_Cashew_AbilX_AirStrike_Equip"]),new("X.mark","",["Play_Cashew_AbilX_AirStrike_SelectLoc"]),new("X.unmark","",["Play_Cashew_AbilX_AirStrike_CancelLoc"]),
                 new("X.fire","cast",["Play_Cashew_AbilX_AirStrike_ConfirmLoc","Play_Cashew_AbilX_AirStrike_Incoming"],Stops:["Play_Cashew_AbilX_AirStrike_Equip"],Ends:["X.equip"]),
                 new("X.warn","",From:From.Place),new("X.explode","",["Play_Cashew_AbilX_AirStrike_Explosion"],From:From.Place),new("X.close","",From:From.Place,Ends:["X.warn"]),new("X.cancel","",Stops:["Play_Cashew_AbilX_AirStrike_Equip"],Ends:["X.equip"])],
                [Fx("X.warn",f,"VFX_Cashew_X_PreExplosion_Decal",world:true),Fx("X.warn",f,"VFX_Cashew_X_PreExplosion_Target",world:true),Fx("X.explode",f,"VFX_Cashew_X_Explosion1",world:true)],[],"",[],"R_WeaponPointSocket");
        }
        throw new InvalidDataException("Unknown Cashew slot");
    }
}


