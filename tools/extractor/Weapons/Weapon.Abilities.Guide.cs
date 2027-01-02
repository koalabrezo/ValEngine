sealed partial class Weapon {
    static AbilitySet Guide(char slot){
        const string root="/Game/Characters/Guide/S0/";
        string F(string f)=>root+f+"/1P/";
        string A(string f,string n)=>F(f)+"Anims/FP_Guide_S0_"+n;
        string H(string f,string n)=>F(f)+"Anims/AB_Guide_S0_"+n;
        string W(string f,string n)=>root+f+"/3P/Anims/ABTP_Guide_S0_"+n;
        string M(string f,string n,bool world=false)=>root+f+(world?"/3P/":"/1P/")+"Models/AB_Guide_S0_"+n+"_Skelmesh";
        AbilityClip C(string n,string f,string a,string? h=null,bool loop=false)=>new(n,A(f,a),h==null?null:H(f,h),Repeats:loop);
        AbilityClip WC(string n,string f,string a,string h,bool loop=false)=>new(n,A(f,a),W(f,h),Repeats:loop);
        AbilityEffect Fx(string e,string path,string point="Camera",bool world=false)=>new(e,root+"VFX/"+path,point,World:world);
        if(slot=='C'){
            const string f="Ability_4";AbilityClip Heal(string n,string a,bool loop=false)=>new(n,A(f,a),A(f,a+"_Cosmetic"),Repeats:loop);
            return new("","",-6,[Heal("equip","4_Heal_Equip"),Heal("equip.hold","4_Heal_IdlePose",true),Heal("cast","4_Heal_Cast_Activate"),Heal("cast.hold","4_Heal_Cast_ActivatePose",true),Heal("stop","4_Heal_Cast_Deactivate")],
                [new("C.equip","equip",["Play_Guide_C_Heal_Equip","Play_Guide_C_Heal_Equip_Idle_Loop"]),new("C.cast","cast",["Play_Guide_C_Heal_CastStart","Play_Guide_C_Heal_Cast_Loop"],Stops:["Play_Guide_C_Heal_Equip_Idle_Loop"],Ends:["C.equip"]),new("C.heal","",["Play_Guide_Heal_Players_Base"],From:From.Place),new("C.stop","stop",["Play_Guide_C_Heal_CastStop"],Stops:["Play_Guide_C_Heal_Cast_Loop"],Ends:["C.cast"]),new("C.ready","equip.hold"),new("C.cancel","",Stops:["Play_Guide_C_Heal_Cast_Loop","Play_Guide_C_Heal_Equip_Idle_Loop"],Ends:["C.equip","C.cast"])],
                [Fx("C.equip","C/C_Heal_Ready_Ally","Bone:R_WeaponMaster"),Fx("C.cast","C/C_HealFocus_1p","Bone:R_WeaponMaster"),Fx("C.heal","C/C_HealFocus_Ally_3p",world:true)],[],"",[]);
        }
        if(slot=='Q'){
            const string f="Ability_Q";return new(M(f,"Q_WolfTotem"),M(f,"Q_Wolf",true),-5,
                [C("equip",f,"Q_Wolf_Equip","Q_Wolf_Equip"),C("equip.hold",f,"Q_Wolf_IdlePose","Q_Wolf_IdlePose",true),C("cast",f,"Q_Wolf_Cast","Q_Wolf_Cast"),C("outro",f,"Q_Wolf_Outro"),WC("world.idle",f,"Q_Wolf_IdlePose","Q_Wolf_Idle",true),WC("world.run",f,"Q_Wolf_IdlePose","Q_Wolf_Run_N",true),WC("world.attack",f,"Q_Wolf_IdlePose","Q_Wolf_Attack_Loop",true)],
                [new("Q.equip","equip",["Play_Guide_AbilE_Equip"]),new("Q.cast","cast",["Play_Guide_AbilE_Cast"],Ends:["Q.equip"]),new("Q.spawn","",["Play_Guide_AbilE_Spawn","Play_Guide_AbilE_Idle"],From:From.Thrown),new("Q.leap","",["Play_Guide_AbilE_LeapAttack_Start"],From:From.Thrown),new("Q.bite","",["Play_Guide_AbilE_Bite","Play_Guide_AbilE_LeapAttack_Impact"],Stops:["Play_Guide_AbilE_Idle"],From:From.Place,Ends:["Q.spawn"]),new("Q.destroy","",["Play_Guide_AbilE_Destroyed"],Stops:["Play_Guide_AbilE_Idle"],From:From.Place,Ends:["Q.spawn"]),new("Q.expire","",["Play_Guide_AbilE_ScoutExpire"],Stops:["Play_Guide_AbilE_Idle"],From:From.Place,Ends:["Q.spawn"]),new("Q.outro","outro"),new("Q.cancel","",Ends:["Q.equip"])],
                [Fx("Q.equip","Q/Q_Ready_1p","Held"),Fx("Q.cast","Q/Q_Cast_1p"),Fx("Q.spawn","Q/Q_Summon_Wolf",world:true),Fx("Q.spawn","Q/Q_Wolf_Tail",world:true),Fx("Q.bite","Q/Q_Explode",world:true),Fx("Q.destroy","Q/Q_Death",world:true),Fx("Q.expire","Q/Q_Death",world:true)],[],"",[],"L_WeaponPointSocket");
        }
        if(slot=='E'){
            const string f="Ability_E";return new(M(f,"E_HawkTotem"),M(f,"E_Hawk",true),-5,
                [C("equip",f,"E_Hawk_Equip","E_Hawk_Equip"),C("equip.hold",f,"E_Hawk_EquipPose","E_Hawk_EquipIdle",true),C("cast",f,"E_Hawk_Cast"),C("cast.hold",f,"E_Hawk_CastPose",loop:true),C("outro",f,"E_Hawk_CastOutro"),C("flash",f,"E_Hawk_FlashActivate_FromWeapon"),WC("world.run",f,"E_Hawk_EquipPose","E_Hawk_Run",true)],
                [new("E.equip","equip",["Play_Guide_HawkFlash_Equip","Play_Guide_HawkFlash_Equip_Idle_Loop"]),new("E.cast","cast",Stops:["Play_Guide_HawkFlash_Equip_Idle_Loop"],Ends:["E.equip"]),new("E.fly","",["Play_Guide_HawkFlash_Fly","Play_Guide_HawkFlash_ChargeUp_Loop_3P"],From:From.Thrown),new("E.release","outro"),new("E.activate","flash"),new("E.flash","",["Play_Guide_HawkFlash_FlashTriggered"],Stops:["Play_Guide_HawkFlash_Fly","Play_Guide_HawkFlash_ChargeUp_Loop_3P"],From:From.Place,Ends:["E.fly"]),new("E.cancel","",Stops:["Play_Guide_HawkFlash_Equip_Idle_Loop"],Ends:["E.equip"])],
                [Fx("E.equip","E/trinket_Ready_E","Held"),Fx("E.cast","E/E_3p_Cast"),Fx("E.fly","E/E_Hawk_Tail",world:true),Fx("E.fly","E/E_Hawk_Eyebrow",world:true),Fx("E.flash","E/E_Flash_Ally",world:true)],[],"",[],"R_WeaponPointSocket");
        }
        if(slot=='X'){
            const string f="Ability_X";return new(M(f,"X_FlowerTotem"),M(f,"X_Flower",true),-5,
                [C("equip",f,"X_Ult_Equip","X_Ult_Equip"),C("equip.hold",f,"X_Ult_IdlePose","X_Ult_Idle",true),C("cast",f,"X_Ult_Cast","X_Ult_Cast"),WC("world.run",f,"X_Ult_IdlePose","X_Flower_Run_Loop_A",true),WC("world.attack",f,"X_Ult_IdlePose","X_Flower_Attack")],
                [new("X.equip","equip",["Play_Guide_X_Pack_Equip","Play_Guide_X_Pack_Equip_Idle_Loop"]),new("X.cast","cast",["Play_Guide_X_Pack_Cast"],Stops:["Play_Guide_X_Pack_Equip_Idle_Loop"],Ends:["X.equip"]),new("X.spawn","",["Play_Guide_X_Pack_Spawn","Play_Guide_X_Pack_Movement"],From:From.Thrown),new("X.hit","",["Play_Guide_X_Pack_Attack_Impact"],Stops:["Play_Guide_X_Pack_Movement"],From:From.Place,Ends:["X.spawn"]),new("X.destroy","",["Play_Guide_AbilX_Death_3P"],Stops:["Play_Guide_X_Pack_Movement"],From:From.Place,Ends:["X.spawn"]),new("X.cancel","",Stops:["Play_Guide_X_Pack_Equip_Idle_Loop"],Ends:["X.equip"])],
                [Fx("X.equip","X/X_Ready_Ally_1p","Held"),Fx("X.cast","X/X_Cast_1p"),Fx("X.spawn","X/X_Jelly_Trails",world:true),Fx("X.hit","X/X_Explode",world:true),Fx("X.destroy","X/X_Death",world:true)],[],"",[],"R_WeaponPointSocket");
        }
        throw new InvalidDataException("Unknown Guide slot");
    }
}