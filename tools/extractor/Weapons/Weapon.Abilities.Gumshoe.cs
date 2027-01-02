sealed partial class Weapon {
    static AbilitySet Gumshoe(char slot){
        const string root="/Game/Characters/Gumshoe/S0/";
        string F(string f)=>root+f+"/1P/";
        string M(string f,string n)=>F(f)+"Models/AB_Gumshoe_S0_"+n;
        string A(string f,string n)=>F(f)+"Anims/FP_Gumshoe_S0_"+n;
        AbilityClip Clip(string n,string f,string a,string? held=null,bool loop=false)=>new(n,A(f,a),held==null?null:F(f)+"Anims/AB_Gumshoe_S0_"+held,Repeats:loop);
        AbilityEffect Fx(string e,string folder,string n,string pt="Camera",bool world=false,float scale=1)=>new(e,root+"VFX/"+folder+"/"+n,pt,Scale:scale,World:world);
        if(slot=='C'){
            const string f="Ability_E";
            return new(M(f,"E_Skelmesh"),root+f+"/3P/Models/ABTP_Gumshoe_S0_E_Staticmesh",-3,[Clip("equip",f,"E_Equip"),Clip("equip.hold",f,"E_IdleBase","E_TripWire_Loop",true),Clip("cast",f,"E_Fire"),Clip("recall",f,"E_TripwireRecallStart")],
                [new("C.equip","equip",["Play_Gumshoe_AbilE_Equip"]),new("C.targetValid","",Ends:["C.targetInvalid"]),new("C.targetInvalid","",Ends:["C.targetValid"]),new("C.cast","cast",["Play_Gumshoe_AbilE_Cast"],Ends:["C.equip","C.targetValid","C.targetInvalid"]),new("C.connect","",From:From.Place),new("C.arm","",["Play_Gumshoe_AbilE_Arm"],From:From.Place),new("C.trigger","",["Play_Gumshoe_AbilE_Trapped_Beeps_Left"],From:From.Place),new("C.zap","",["Play_Gumshoe_AbilE_TrapExplosion"],From:From.Place,Ends:["C.trigger"]),new("C.rearm","",["Play_Gumshoe_RampUp_Reactivate"],From:From.Place),new("C.destroy","",["Play_Gumshoe_AbilE_Destroyed"],From:From.Place,Ends:["C.arm","C.trigger"]),new("C.recall","recall",Ends:["C.equip"]),new("C.cancel","",Ends:["C.equip","C.targetValid","C.targetInvalid"])],
                [new("C.targetValid",root+"Ability_4/ParticleSystems/Gumshoe_E_Cuffs_Blue","Held",Scale:.045f),new("C.targetInvalid",root+"Ability_4/ParticleSystems/Gumshoe_E_Cuffs","Held",Scale:.045f),Fx("C.connect","C","TripWire_Connect",world:true),Fx("C.arm","C","Tripwire_Idle",world:true),Fx("C.wire","C","TripWire_Beam_DParam",world:true),Fx("C.trigger","C","TripWire_Activated",world:true),Fx("C.destroy","C","TripwireDestroy",world:true)],[],"",[],"R_WeaponPointSocket");
        }
        if(slot=='Q'){
            const string f="Ability_4";string model=M(f,"4_Skelmesh");return new(model,model,-3,[Clip("cast",f,"4")],
                [new("Q.cast","cast",["Play_Gumshoe_AbilGrenade_Cast"]),new("Q.fly","",From:From.Thrown),new("Q.land","",["Play_gumshoe_abil4_land","Play_gumshoe_abil4_trap_cloak"],From:From.Place,Ends:["Q.fly"]),new("Q.open","",["Play_Gumshoe_Grenade_Cage_Activate_3P","Play_Gumshoe_Grenade_Loop"],From:From.Place),new("Q.close","",["Play_Gumshoe_Grenade_Cage_Deactivate_3P"],Stops:["Play_Gumshoe_Grenade_Loop"],From:From.Place,Ends:["Q.open"])],
                [Fx("Q.fly","Q","ProjectileTrail",world:true),Fx("Q.open","Q","TunableRadius_Trap_In",world:true),Fx("Q.open","Q","TunableRadius_Trap_Idle",world:true),Fx("Q.close","Q","TunableRadius_Trap_Out",world:true)],[],"",[],"R_WeaponPointSocket");
        }
        if(slot=='E'){
            const string f="Ability_Q";return new(M(f,"Q_InHand_Skelmesh"),M(f,"Q_Skelmesh"),-3,[Clip("equip",f,"Q_Equip","Q_PrivateEye_Equip"),Clip("equip.hold",f,"Q_PrivateEyes_IdleBase","Q_PrivateEye_Loop",true),Clip("cast",f,"Q_Fire"),Clip("possess",f,"Q_PrivateEye_HandsDown_Pose"),Clip("recall",f,"Q_PrivateEye_RecallCast"),new("world.idle",A(f,"Q_Loop"),root+f+"/3P/Anims/AB_Gumshoe_S0_Q_PrivateEye_CameraLook_Loop",Repeats:true)],
                [new("E.equip","equip",["Play_Gumshoe_AbilQ_Equip"]),new("E.cast","cast",["Play_Gumshoe_AbilQ_Cast"],Ends:["E.equip"]),new("E.land","",From:From.Place),new("E.possess","possess",["Play_Gumshoe_AbilQ_Possess"]),new("E.active","",["Play_Gumshoe_Abil_Camera_Loop_Active"],From:From.Place),new("E.leave","",["Play_Gumshoe_AbilQ_Unpossess"]),new("E.stop","",Stops:["Play_Gumshoe_Abil_Camera_Loop_Active"],From:From.Place,Ends:["E.active"]),new("E.dart","",["Play_Gumshoe_AbilQ_Dart_Fire"],From:From.Place),new("E.hit","",["Play_Hunter_AbilQ_Hit_3P"],From:From.Place),new("E.destroy","",["Play_Gumshoe_AbilQ_Destroyed"],Stops:["Play_Gumshoe_Abil_Camera_Loop_Active"],From:From.Place,Ends:["E.active"]),new("E.recall","recall"),new("E.cancel","",Ends:["E.equip"])],
                [Fx("E.land","E","Camera_Decal",world:true),Fx("E.active","Q","Amb_BlinkLight_Blue_VFX",world:true),Fx("E.dart","E","CYP_E_Fire_PS",world:true),Fx("E.dart","E","Gumshoe_E_DartBeam_PS",world:true),new("E.destroy",ParticleNamed("GadgetDestroy"),World:true)],[],"",[],"R_WeaponPointSocket");
        }
        if(slot=='X'){
            const string f="Ability_X";string model=M(f,"X_Skelmesh");return new(model,model,-3,[Clip("cast",f,"X_Activate","X_HatThrow_Activate")],
                [new("X.cast","cast",["Play_Gumshoe_AbilX_Cast"]),new("X.hat","",From:From.Thrown),new("X.land","",From:From.Place,Ends:["X.hat"]),new("X.reveal","",["Play_Gumshoe_AbilX_RevealEnemy_1P"]),new("X.target","",["Play_Gumshoe_AbilX_RevealEnemy_3P"],From:From.Place),new("X.end","",From:From.Place,Ends:["X.land"])],
                [Fx("X.land","X","X_SpiderBase_DParam",world:true),Fx("X.target","X","X_EnemyIcon",world:true),Fx("X.target","X","DiscoveredBeam",world:true)],[],"",[],"R_WeaponPointSocket");
        }
        throw new InvalidDataException("Unknown Gumshoe slot");
    }
}