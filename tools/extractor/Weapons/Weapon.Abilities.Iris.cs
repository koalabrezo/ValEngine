sealed partial class Weapon {
    static AbilitySet Iris(char slot){
        const string root="/Game/Characters/Iris/S0/";
        string F(string f)=>root+f+"/1P/";
        string A(string f,string n)=>F(f)+"Anims/FP_Iris_S0_"+n;
        string H(string f,string n)=>F(f)+"Anims/AB_Iris_S0_"+n;
        AbilityClip Clip(string n,string f,string a,string? h=null,bool loop=false)=>new(n,A(f,a),h==null?null:H(f,h),Repeats:loop);
        AbilityEffect Fx(string e,string path,string point="Camera",bool world=false)=>new(e,root+"VFX/"+path,point,World:world);
        if(slot=='C'){
            const string f="Ability_4";string model=F(f)+"Models/AB_Iris_S0_4_Grenade_Skelmesh";
            return new(model,model,-3,[Clip("equip",f,"4_Grenade_Equip_Concuss","4_Grenade_Equip_Concuss"),Clip("equip.hold",f,"4_Grenade_Idle_Concuss_Pose","4_Grenade_Idle_Concuss",true),
                Clip("equipHeal",f,"4_Grenade_Equip_Heal","4_Grenade_Equip_Heal"),Clip("equipHeal.hold",f,"4_Grenade_Idle_Heal_Pose","4_Grenade_Idle_Heal",true),
                Clip("toggle",f,"4_Grenade_Toggle_Concuss","4_Grenade_Toggle_Concuss"),Clip("toggle.hold",f,"4_Grenade_Idle_Concuss_Pose","4_Grenade_Idle_Concuss",true),
                Clip("toggleHeal",f,"4_Grenade_Toggle_Heal","4_Grenade_Toggle_Heal"),Clip("toggleHeal.hold",f,"4_Grenade_Idle_Heal_Pose","4_Grenade_Idle_Heal",true),Clip("cast",f,"4_Grenade_Cast","4_Grenade_Cast")],
                [new("C.equip","equip",["Play_Iris_AbilC_Equip"]),new("C.equipHeal","equipHeal",["Play_Iris_AbilC_Equip"]),new("C.toggle","toggle",["Play_Iris_AbilC_Switch_Concuss"],Ends:["C.equip","C.equipHeal","C.toggleHeal"]),new("C.toggleHeal","toggleHeal",["Play_Iris_AbilC_Switch_Heal"],Ends:["C.equip","C.equipHeal","C.toggle"]),
                 new("C.cast","cast",["Play_Iris_AbilC_Cast_Concuss"],Ends:["C.equip","C.equipHeal","C.toggle","C.toggleHeal"]),new("C.castHeal","cast",["Play_Iris_AbilC_Cast_Heal"],Ends:["C.equip","C.equipHeal","C.toggle","C.toggleHeal"]),
                 new("C.fly","",From:From.Thrown),new("C.flyHeal","",From:From.Thrown),new("C.land","",From:From.Place,Ends:["C.fly"]),new("C.landHeal","",From:From.Place,Ends:["C.flyHeal"]),
                 new("C.pulse","",From:From.Place),new("C.heal","",From:From.Place),new("C.destroy","",["Play_Iris_AbilC_Concuss_Destroyed"],From:From.Place,Ends:["C.land","C.fly","C.pulse"]),new("C.destroyHeal","",["Play_Iris_AbilC_Heal_Destroyed"],From:From.Place,Ends:["C.landHeal","C.flyHeal","C.heal"]),new("C.expire","",From:From.Place,Ends:["C.land","C.fly"]),new("C.expireHeal","",From:From.Place,Ends:["C.landHeal","C.flyHeal"]),new("C.cancel","",Ends:["C.equip","C.equipHeal","C.toggle","C.toggleHeal"])],
                [Fx("C.equip","C/Iris_C_1Pdevice_Concuss_PS","Held"),Fx("C.equipHeal","C/Iris_C_1Pdevice_Heal_PS","Held"),Fx("C.toggle","C/Iris_C_1P_screenSwitch_Concuss_PS","Held"),Fx("C.toggleHeal","C/Iris_C_1P_screenSwitch_HEAL_PS","Held"),Fx("C.cast","C/Iris_C_1PCast_Concuss_PS"),Fx("C.castHeal","C/Iris_C_1PCast_heal_PS"),Fx("C.fly","C/Iris_C_ConcussTrail_PS",world:true),Fx("C.flyHeal","C/Iris_C_HealTrail_PS",world:true),Fx("C.land","C/IRIS_C_Concuss_Windup_PS",world:true),Fx("C.landHeal","C/IRIS_C_Heal_Windup_PS",world:true),Fx("C.pulse","C/IRIS_C_Concuss_Shockwave_PS",world:true),Fx("C.heal","C/IRIS_C_Heal_Shockwave_PS",world:true),Fx("C.destroy","C/Iris_C_Destroy_PS",world:true),Fx("C.destroyHeal","C/Iris_C_Destroy_PS",world:true)],[],"",[],"R_WeaponPointSocket");
        }
        if(slot=='Q'){
            const string f="Ability_Q";return new("","",-6,[Clip("equip",f,"Q_DualBuff_Equip"),Clip("equip.hold",f,"Q_DualBuff_Idle_Pose",loop:true),Clip("ally",f,"Q_DualBuff_Team_Stim"),Clip("self",f,"Q_DualBuff_Self_Heal")],
                [new("Q.equip","equip",["Play_Iris_AbilQ_Empower_Equip_A"]),new("Q.ally","ally",["Play_Iris_AbilQ_Empower_Cast"],Ends:["Q.equip"]),new("Q.self","self",["Play_Iris_AbilQ_Empower_Self_Cast"],Ends:["Q.equip"]),new("Q.buff","",["Play_Iris_AbilQ_Empower_Buff_On"]),new("Q.allyBuff","",From:From.Thrown),new("Q.refresh","",["Play_Iris_AbilQ_Empower_Buff_Refresh_1P"]),new("Q.end","",["Play_Iris_AbilQ_Empower_End"],Ends:["Q.buff","Q.refresh"]),new("Q.cancel","",Ends:["Q.equip"])],
                [Fx("Q.equip","Q/Iris_Q_equip1P_PS"),Fx("Q.ally","Q/Iris_Q_1P_CastALLY_PS"),Fx("Q.self","Q/Iris_Q_1P_selfCastImpact_PS"),Fx("Q.buff","Q/Iris_Q_stim1P_HUD_PS"),Fx("Q.buff","Q/WIP/VFX_Iris_Q_StimHud_PS"),Fx("Q.allyBuff","Q/Iris_Q_buffIntro_3P_PS",world:true)],[],"",[],"R_WeaponPointSocket");
        }
        if(slot=='E'){
            const string f="Ability_E";return new("","",-6,[Clip("equip",f,"E_Smoke_Equip"),Clip("equip.hold",f,"E_Smoke_Idle_Pose",loop:true),Clip("mark",f,"E_Smoke_SmokePlacement_Left"),Clip("cast",f,"E_Smoke_Map_Dismiss")],
                [new("E.equip","equip",["Play_Iris_AbilE_Equip_A","Play_Iris_AbilE_Smoke_Map_BG"]),new("E.mark","mark",["Play_Iris_AbilE_Smoke_DeployButton"]),new("E.cast","cast",["Play_Iris_AbilE_Smoke_Cast"],Ends:["E.equip"]),new("E.target","",["Play_Iris_AbilE_Smoke_Telegraph"],From:From.Place),new("E.open","",["Play_Iris_AbilE_Smoke_Intro","Play_Iris_AbilE_Smoke_Loop"],From:From.Place,Ends:["E.target"]),new("E.close","",["Play_Iris_AbilE_Smoke_End"],From:From.Place,Ends:["E.open"]),new("E.cancel","",Ends:["E.equip"])],
                [Fx("E.equip","E/Iris_E_1P_Map_Opening_PS"),Fx("E.equip","E/Iris_E_1P_Equip_Idle_PS","Socket:R_WeaponPointSocket"),Fx("E.mark","E/Iris_E_1P_Selection_LHand_PS"),Fx("E.open","E/IRIS_E_introSmoke_PS",world:true),Fx("E.close","E/IRIS_E_OutroSmoke_PS",world:true)],[],"",[],"R_WeaponPointSocket");
        }
        if(slot=='X'){
            const string f="Ability_X";return new("","",-6,[Clip("equip",f,"X_Oasis_Equip"),Clip("equip.hold",f,"X_Oasis_Idle_Pose",loop:true),Clip("cast",f,"X_Oasis_Cast")],
                [new("X.equip","equip",["Play_Iris_AbilX_Equip_A"]),new("X.preview","",From:From.Thrown),new("X.previewEnd","",From:From.Place,Ends:["X.preview"]),new("X.cast","cast",["Play_Iris_AbilX_Cast"],Ends:["X.equip"]),new("X.warning","",["Play_Iris_AbilX_Windup"],From:From.Thrown),new("X.warningEnd","",From:From.Place,Ends:["X.warning"],Stops:["Play_Iris_AbilX_Windup"]),new("X.wave","",["Play_Iris_AbilX_Explode","Play_Iris_AbilX_Cast_Clap"],From:From.Thrown,Ends:["X.cast"]),new("X.waveEnd","",From:From.Place,Ends:["X.wave"]),new("X.cancel","",Ends:["X.equip"])],
                [Fx("X.equip","X/Iris_X_fingersIdle_PS"),Fx("X.equip","X/Iris_X_ultEquiP_Lhand_PS"),Fx("X.cast","X/Iris_X_ultCast_PS"),Fx("X.preview","X/IRIS_X_FloorTargeter_PS",world:true),Fx("X.warning","X/IRIS_X_FloorWarning_PS",world:true),Fx("X.warningEnd","X/IRIS_X_FloorWarning_Winddown_PS",world:true),Fx("X.wave","X/Iris_X_SoundwaveLarge_PS",world:true)],[],"",[],"R_WeaponPointSocket");
        }
        throw new InvalidDataException("Unknown Iris slot");
    }
}


