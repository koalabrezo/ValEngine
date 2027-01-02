sealed partial class Weapon {
    static AbilitySet Cable(char slot){
        const string root="/Game/Characters/Cable/S0/";
        string M(string f,string n)=>root+f+"/1P/Models/AB_Cable_S0_"+n+"_Skelmesh";
        AbilityClip Clip(string name,string f,string n,string? held=null,bool loop=false)=>new(name,root+f+"/1P/Anims/FP_Cable_S0_"+n,held==null?null:root+f+"/1P/Anims/AB_Cable_S0_"+held,Repeats:loop);
        AbilityEffect Fx(string ev,string path,bool world=false,string point="Camera")=>new(ev,root+"VFX/"+path,point,World:world);
        if(slot=='C'){
            const string f="Ability_4";string m=M(f,"4_Grenade");
            return new(m,m,-3,[Clip("equip",f,"4_NetToss_Equip","4_NetToss_Equip"),Clip("equip.hold",f,"4_NetToss_Idle","4_NetToss_Idle",true),Clip("throw",f,"4_NetToss_OverhandThrow"),Clip("under",f,"4_NetToss_UnderHandThrow")],
              [new("C.equip","equip",["Play_Cable_AbilC_Equip","Play_Cable_AbilC_Equipped_Idle"]),new("C.throw","throw",["Play_Cable_AbilC_OHThrow"],Stops:["Stop_Cable_AbilC_Equipped_Idle"],Ends:["C.equip"]),new("C.under","under",Stops:["Stop_Cable_AbilC_Equipped_Idle"],Ends:["C.equip"]),new("C.fly","",["Play_Cable_AbilC_Projectile_InAir_Rev_01"],From:From.Thrown),new("C.burst","",["Play_Cable_AbilC_WindUp_Update"],Stops:["Stop_Cable_AbilC_Projectile_InAir_Rev_01"],From:From.Place,Ends:["C.fly"]),new("C.snared","",["Play_Cable_AbilC_Snared"],From:From.Thrown),new("C.snaredEnd","",Stops:["Stop_Cable_AbilC_Snared"],From:From.Place,Ends:["C.snared"]),new("C.cancel","",Stops:["Stop_Cable_AbilC_Equipped_Idle"],Ends:["C.equip"])],
              [new("C.equip",root+"VFX/PS_C/1P/PS_Cable_C_Core_1P","Held",Scale:.045f),Fx("C.fly","PS_C/PS_Cable_C_GreandeTrail_3P",true),Fx("C.burst","PS_C/PS_Cable_C_Detonate",true),Fx("C.snared","PS_C/NetToss_Patch_Particles_Character_B",true)],[],"",[],"R_WeaponPointSocket");
        }
        if(slot=='Q'){
            const string f="Ability_Q";string m=M(f,"Q_SoundSensor");
            return new(m,m,-3,[Clip("equip",f,"Q_SoundSensor_Equip","Q_SoundSensor_Equip"),Clip("equip.hold",f,"Q_SoundSensor_Idle","Q_SoundSensor_Idle",true),Clip("throw",f,"Q_SoundSensor_Throw","Q_SoundSensor_Throw")],
              [new("Q.equip","equip"),new("Q.preview","",From:From.Thrown),new("Q.previewEnd","",From:From.Place,Ends:["Q.preview"]),new("Q.throw","throw",Ends:["Q.equip"]),new("Q.place","",From:From.Place),new("Q.warn","",["Play_Cable_AbilQ_SSC_DetectConfirrm"],From:From.Place),new("Q.burst","",["Play_Cable_AbilQ_ConcussExplode"],From:From.Place,Ends:["Q.warn","Q.place"]),new("Q.destroy","",From:From.Place,Ends:["Q.place","Q.warn"]),new("Q.cancel","",Ends:["Q.equip"])],
              [Fx("Q.equip","PS_Q/1P/PS_Cable_Q_Equip_1p_Idle",point:"Held"),Fx("Q.preview","PS_Q/1P/PS_Cable_Q_BoxPreview_1P",true),Fx("Q.place","PS_Q/PS_Cable_Q_sensorPlaced_3P",true),Fx("Q.warn","PS_Q/PS_Cable_Q_soundSensor_Active",true),Fx("Q.burst","PS_Q/PS_Cable_Q_floorAction",true),Fx("Q.destroy","PS_Q/PS_Cable_Q_sensorDestroyed_3P",true)],[],"",[],"R_WeaponPointSocket");
        }
        if(slot=='E'){
            const string f="Ability_E";string m=M(f,"E_CableJam");
            string node=root+"VFX/_Meshes/E/Cable_E_Core_Node_PointTwist_SM|"+root+"VFX/_Materials/MI_E/Cable_E_NodeEnd_MI";
            return new(m,node,-3,[Clip("equip",f,"E_CableJam_Equip","E_CableJam_Equip"),Clip("equip.hold",f,"E_CableJam_Idle","E_CableJam_Idle",true),Clip("throw",f,"E_CableJam_Throw","E_CableJam_Throw"),
                new("world.rootLand",root+f+"/1P/Anims/FP_Cable_S0_E_CableJam_Idle",root+f+"/3P/Anims/In_World/ABTP_Cable_S0_E_CableJam_In_World_Land"),
                new("world.rootIdle",root+f+"/1P/Anims/FP_Cable_S0_E_CableJam_Idle",root+f+"/3P/Anims/In_World/ABTP_Cable_S0_E_CableJam_In_World_Idle",Repeats:true)],
              [new("E.equip","equip"),new("E.throw","throw",["Play_Cable_AbilE_OHThrow"],Ends:["E.equip"]),new("E.fly","",From:From.Thrown),new("E.spawn","",["Play_Cable_AbilE_Spawn"],From:From.Place,Ends:["E.fly"]),new("E.fortify","",From:From.Place,Ends:["E.spawn"]),new("E.destroy","",From:From.Place,Ends:["E.spawn","E.fortify"]),new("E.cancel","",Ends:["E.equip"])],
              [new("E.equip",root+"VFX/PS_E/PS_Cable_E_Equip_1p_BodyIdle_AlwaysON","Held",Scale:.045f),Fx("E.fly","PS_E/PS_Cable_E_SounSensorTrail_3P",true),Fx("E.destroy","PS_E/PS_Cable_E_Core_Destroyed",true)],[],"",[],"R_WeaponPointSocket");
        }
        if(slot=='X'){
            const string f="Ability_X";string m=M(f,"X_Bracelet");string cocoon=root+f+"/3P/Models/ABTP_Cable_S0_X_Cocoon_Skelmesh";
            return new(m,cocoon,-5,[Clip("equip",f,"X_Ultimate_Equip","X_Ultimate_Equip"),Clip("equip.hold",f,"X_Ultimate_Idle","X_Ultimate_Idle",true),Clip("fire",f,"X_Ultimate_Fire","X_Ultimate_Fire"),new("world.capture",root+f+"/1P/Anims/FP_Cable_S0_X_Ultimate_Idle",root+f+"/3P/Anims/Cocoon/ABTP_Cable_S0_X_Cocoon_GetTrapped"),new("world.struggle",root+f+"/1P/Anims/FP_Cable_S0_X_Ultimate_Idle",root+f+"/3P/Anims/Cocoon/ABTP_Cable_S0_X_Cocoon_Cocoon_Struggle",Repeats:true)],
              [new("X.equip","equip"),new("X.fire","fire",["Play_Cable_AbilX_Fire"],Ends:["X.equip"]),new("X.fly","",["Play_Cable_AbilX_FlyingAudio"],From:From.Thrown),new("X.bounce","",["Play_Cable_AbilX_Bounce"],From:From.Place),new("X.hit","",["Play_Cable_AbilX_CageHitConfirm"],Stops:["Stop_Cable_AbilX_FlyingAudio"],From:From.Place,Ends:["X.fly"]),new("X.capture","",["Play_Cable_AbilX_CapturedPlayerLoop"],From:From.Place),new("X.kill","",["Play_Char_Cable_AbilX_FishHook_Break_3P"],Stops:["Stop_Cable_AbilX_CapturedPlayerLoop"],From:From.Place,Ends:["X.capture"]),new("X.miss","",Stops:["Stop_Cable_AbilX_FlyingAudio"],From:From.Place,Ends:["X.fly"]),new("X.break","",Stops:["Stop_Cable_AbilX_FlyingAudio","Stop_Cable_AbilX_CapturedPlayerLoop"],From:From.Place,Ends:["X.fly","X.capture"]),new("X.cancel","",Ends:["X.equip"])],
              [new("X.equip",root+"VFX/PS_X/PS_Cable_X_1p_RingIdle","Held",Scale:.045f),Fx("X.fire","PS_X/PS_Cable_X_CastShot"),Fx("X.hit","PS_X/PS_Cable_X_HitImpact",true),Fx("X.capture","PS_X/PS_Cable_X_Cocoon_Capture",true),Fx("X.kill","PS_X/PS_Cable_X_Cocoon_Kill",true),Fx("X.break","PS_X/PS_Cable_X_CocoonBreak",true)],[],"",[],"R_WeaponPointSocket");
        }
        throw new InvalidDataException("Unknown Cable slot");
    }
}