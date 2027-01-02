sealed partial class Weapon {
    static AbilitySet Stealth(char slot){
        const string root="/Game/Characters/Stealth/S0/";
        string A(string f,string n)=>root+f+"/1P/Anims/FP_Stealth_S0_"+n;
        string H(string n)=>root+"Ability_X/1P/Anims/AB_Stealth_S0_"+n;
        AbilityClip Clip(string n,string f,string a,bool loop=false)=>new(n,A(f,a),Repeats:loop);
        AbilityEffect Fx(string e,string p,string point="Camera",bool world=false,double[]? off=null)=>new(e,root+"VFX/"+p,point,World:world,Offset:off);
        if(slot=='C'){
            const string f="Ability_4";string model=root+f+"/3P/Models/TP_Stealth_S0_Decoy_Skelmesh";
            return new("",model,-5,[Clip("equip",f,"4_FalseStep_Equip"),Clip("equip.hold",f,"4_FalseStep_Idle_base",true),Clip("cast",f,"4_FalseStep_Cast"),Clip("drop",f,"4_FalseStep_Cast_Drop"),
                new("world.run",A(f,"4_FalseStep_Idle_base"),root+f+"/3P/Anims/Run/TP_Stealth_S0_4_Ultimate_Run_N_Alt_LB",Repeats:true),new("world.idle",A(f,"4_FalseStep_Idle_base"),root+f+"/3P/Anims/TP_Stealth_S0_4_Idle_Pose_LB",Repeats:true),new("world.run.upper",A(f,"4_FalseStep_Idle_base"),root+f+"/3P/Anims/Run/TP_Stealth_S0_4_RunN_UB",Repeats:true),new("world.idle.upper",A(f,"4_FalseStep_Idle_base"),root+f+"/3P/Anims/TP_Stealth_S0_4_Idle_Pose_UB",Repeats:true)],
                [new("C.equip","equip",["Play_Stealth_Abil4_Equip"]),new("C.cast","cast",["Play_Stealth_Abil4_Cast"],Ends:["C.equip"]),new("C.drop","drop",["Play_Stealth_Abil4_Puddle_Drop"],Ends:["C.equip"]),
                 new("C.puddle","",From:From.Place),new("C.activate","",["Play_Stealth_Abil4_Puddle_Activate"],From:From.Place,Ends:["C.puddle"]),new("C.spawn","",From:From.Thrown),new("C.step","",["Play_Stealth_Abil4_DecoyFootstep"],From:From.Place),
                 new("C.hit","",["Play_Stealth_Abil4_Decoy_ExploBreak","Play_Stealth_Abil4_Decoy_Windup_Start"],From:From.Thrown,Ends:["C.spawn"]),
                 new("C.flash","",["Play_Stealth_Abil4_Decoy_ExploFlash"],From:From.Place,Ends:["C.hit"]),new("C.expire","",["Play_Stealth_Abil4_DecoyTimeout"],From:From.Place,Ends:["C.spawn","C.hit"]),new("C.cancel","",Ends:["C.equip"])],
                [Fx("C.equip","ps_C_spikesHand","Bone:R_WeaponPoint",off:[5.853165,-3.1230032,1.1344703]),Fx("C.equip","ps_C_equip_01"),Fx("C.puddle","Stealth_C_Decoy_Puddle_Ally01",world:true),Fx("C.spawn","Stealth_C_Decoy_Formation_Torso_Ally01",world:true),Fx("C.hit","Stealth_C_Decoy_Shatter_ChargeUp_Ally01",world:true),Fx("C.hit","Stealth_C_Decoy_Chunk_Head_Ally01",world:true),Fx("C.flash","Stealth_C_Decoy_Shatter_Ally01",world:true)],[],"",[],"R_WeaponPointSocket");
        }
        if(slot=='Q'){
            const string f="Ability_Q";return new("","",-6,[Clip("equip",f,"Q_Blind_Equip"),Clip("equip.hold",f,"Q_Blind_Idle_Base",true),Clip("cast",f,"Q_Blind_Cast")],
                [new("Q.equip","equip",["Play_Stealth_AbilQ_Equip"]),new("Q.cast","cast",["Play_Stealth_AbilQ_Cast"],Ends:["Q.equip"]),new("Q.fly","",["Play_Stealth_AbilQ_ProjectileLoop"],From:From.Thrown),
                 new("Q.bounce","",["Play_Stealth_AbilQ_ProjectileBounce"],From:From.Place),new("Q.windup","",["Play_Stealth_AbilQ_ThemedWindup"],From:From.Thrown),
                 new("Q.flash","",["Play_Stealth_AbilQ_ThemedFlash"],Stops:["Play_Stealth_AbilQ_ProjectileLoop"],From:From.Place,Ends:["Q.fly","Q.windup"]),new("Q.fizzle","",Stops:["Play_Stealth_AbilQ_ProjectileLoop"],From:From.Place,Ends:["Q.fly","Q.windup"]),new("Q.cancel","",Ends:["Q.equip"])],
                [Fx("Q.equip","ps_Q_orbHand_01","Bone:R_WeaponPoint",off:[5.853165,-3.1230032,1.1344703]),Fx("Q.equip","ps_Q_equip"),Fx("Q.fly","ps_Q_projectile",world:true),Fx("Q.bounce","ps_Q_bounceSplash",world:true),Fx("Q.windup","ps_Q_projectileLight",world:true),Fx("Q.flash","ps_Q_flashBangExplosion_01",world:true),Fx("Q.fizzle","ps_Q_flash_frizzle",world:true)],[],"",[],"R_WeaponPointSocket");
        }
        if(slot=='E'){
            const string f="Ability_E";return new("","",-6,[Clip("equip",f,"E_Teleport_Equip"),Clip("equip.hold",f,"E_Teleport_Idle_base",true),Clip("cast",f,"E_Teleport_Cast"),Clip("drop",f,"E_Teleport_Beacon_Drop"),Clip("teleport",f,"E_DimensionalPull_Teleport")],
                [new("E.equip","equip",["Play_Stealth_AbilE_Equip"]),new("E.cast","cast",["Play_Stealth_AbilE_Cast"],Ends:["E.equip"]),new("E.drop","drop",["Play_Stealth_AbilE_Cast"],Ends:["E.equip"]),
                 new("E.target","",From:From.Thrown),new("E.untarget","",From:From.Place,Ends:["E.target"]),new("E.beacon","",["Play_Stealth_AbilE_Missile_Loop"],From:From.Thrown),new("E.teleport","teleport",["Play_Stealth_AbilE_TeleportStart_Revised","Play_Stealth_AbilE_TeleportStart"],From:From.Place),
                 new("E.arrive","",["Play_Stealth_AbilE_TeleportExit_3P"],Stops:["Play_Stealth_AbilE_Missile_Loop"],From:From.Place,Ends:["E.beacon"]),new("E.fakeSelf","",["Play_Stealth_AbilE_TeleportStart_Fake"],From:From.Place),new("E.fake","",["Play_Stealth_AbilE_TeleportExit_Fake"],Stops:["Play_Stealth_AbilE_Missile_Loop"],From:From.Place,Ends:["E.beacon"]),
                 new("E.destroy","",Stops:["Play_Stealth_AbilE_Missile_Loop"],From:From.Place,Ends:["E.beacon"]),new("E.expire","",["Play_Stealth_AbilE_ProjectileTimeOut"],Stops:["Play_Stealth_AbilE_Missile_Loop"],From:From.Place,Ends:["E.beacon"]),new("E.cancel","",Ends:["E.equip"])],
                [Fx("E.equip","ps_E_orb","Bone:R_WeaponPoint"),Fx("E.equip","ps_E_armEnergyStart","Bone:R_Wrist_Inner"),Fx("E.target","ps_E_targeter",world:true),Fx("E.beacon","ps_E_groundHole_oRB",world:true),Fx("E.beacon","ps_E_groundHole",world:true),Fx("E.cast","ps_E_castSplash_01"),Fx("E.teleport","ps_E_cameraPortal"),Fx("E.arrive","ps_E_targetTeleport",world:true),Fx("E.fake","ps_E_targetTeleport_Fake",world:true),Fx("E.destroy","ps_E_targetTeleportFailed",world:true)],[],"",[],"R_WeaponPointSocket");
        }
        if(slot=='X'){
            const string f="Ability_X";string model=root+f+"/1P/Models/AB_Stealth_S0_X_Skelmesh";return new(model,model,-1,
                [new("equip",A(f,"X_Invis_Equip"),H("X_Invis_Equip")),new("equip.hold",A(f,"X_Invis_Equip_IdleBase"),H("X_Invis_Equip_Idle"),Repeats:true),new("cast",A(f,"X_Invis_Activate"),H("X_Invis_Activate")),Clip("cloak",f,"X_Invis_Cloak_IdleBase",true),Clip("cloak.run",f,"X_Invis_Cloak_Run",true),Clip("cloak.idle",f,"X_Invis_Cloak_IdleBase",true),Clip("cloak.walk",f,"X_Invis_Cloak_Walk",true),new("exit",root+f+"/1P/Anims/FP_StealthPrototype_S0_X_DimensionalStep_DeCloak",H("X_DimensionalStep_DeCloak"))],
                [new("X.equip","equip",["Play_Stealth_AbilX_Equip"]),new("X.cast","cast",["Play_Stealth_AbilX_TeleportEnter"],Ends:["X.equip"]),
                 new("X.cloak","cloak",["Play_Stealth_AbilX_InStealthLoop_b"],Ends:["X.cast"]),new("X.near","",["Play_Stealth_AbilX_RangeWarning_Loop"]),new("X.nearEnd","",Stops:["Play_Stealth_AbilX_RangeWarning_Loop"],Ends:["X.near"]),new("X.exit","exit",["Play_Stealth_AbilX_TeleportExit"],Stops:["Play_Stealth_AbilX_InStealthLoop_b","Play_Stealth_AbilX_RangeWarning_Loop"],Ends:["X.cloak","X.near"]),new("X.cancel","",Ends:["X.equip"])],
                [Fx("X.equip","ps_ultMaskPortal_01","Bone:L_WeaponPoint"),Fx("X.cast","ps_ultMaskPortalEnd","Bone:L_WeaponPoint"),Fx("X.cloak","ps_X_maskTexture","Camera"),Fx("X.cloak","ps_X_worldverse_01","Camera"),Fx("X.cloak","ps_X_cameraPortal","Camera"),Fx("X.near","ps_worldverse_HUD","Camera",off:[50,0,0]),Fx("X.exit","ps_X_worldverseEnd_v2"),Fx("X.exit","ps_X_cameraPortal_end_01"),Fx("X.exit","ps_X_maskTextureDissolve","Camera")],[],"",[],"R_WeaponPointSocket");
        }
        throw new InvalidDataException("Unknown Stealth slot");
    }
}





