sealed partial class Weapon {
    static AbilitySet Paprika(char slot){
        const string root="/Game/Characters/Paprika/S0/";
        string F(string f)=>root+f+"/1P/";
        string A(string f,string n)=>F(f)+"Anims/FP_Paprika_S0_"+n;
        string H(string f,string n)=>F(f)+"Anims/AB_Paprika_S0_"+n;
        string M(string f,string n)=>F(f)+"Models/AB_Paprika_S0_"+n+"_Skelmesh";
        AbilityClip Clip(string n,string f,string a,string? h=null,bool loop=false)=>new(n,A(f,a),h==null?null:H(f,h),Repeats:loop);
        AbilityEffect Fx(string e,string path,string point="Camera",bool world=false)=>new(e,root+"VFX/"+path,point,World:world);
        if(slot=='C'){
            const string f="Ability_4";string model=M(f,"4_Bracelet");
            return new("", "",-6,[Clip("cast",f,"4_PullBlast_Cast"),Clip("activate",f,"4_PullBlast_Activate_Front"),Clip("equip.hold",f,"4_PullBlast_HandsDown",loop:true)],
                [new("C.cast","cast",["Play_Paprika_AbilC_Dash_Cast","Play_Paprika_AbilC_Dash_Cast_Windup"]),new("C.anchor","",["Play_Paprika_AbilC_Dash_Anchor_Charge"],From:From.Place),
                 new("C.activate","activate",["Play_Paprika_AbilC_Dash_Cast_Launch"],Ends:["C.cast"]),new("C.burst","",["Play_Paprika_AbilC_Dash_Anchor_Explo"],From:From.Place,Ends:["C.anchor"]),new("P.interact","",["Play_Paprika_AbilF_Tele_Pickup_Catch"])],
                [Fx("C.cast","C/Paprika_C_1P_BeadBuildup_PS","Socket:R_WeaponPointSocket"),Fx("C.anchor","C/Paprika_C_Anchor_Windup_PS",world:true),Fx("C.activate","C/Paprika_C_1PSwipes_PS"),Fx("C.activate","C/Paprika_C_HUD_PS"),Fx("C.burst","C/Paprika_C_Anchor_Burst_PS",world:true),Fx("P.interact","_Passive/Paprika_P_1P_CastBurst_PS"),Fx("P.interact","_Passive/Paprika_P_1P_Cast_PS")],[],"",[],"R_WeaponPointSocket");
        }
        if(slot=='Q'){
            const string f="Ability_Q";string model=M(f,"Q_RedirectGrenade");return new(model,model,-3,[Clip("equip",f,"Q_RedirectFlash_Equip","Q_RedirectFlash_Equip"),Clip("equip.hold",f,"Q_RedirectFlash_IdlePose","Q_RedirectFlash_Idle",true),Clip("cast",f,"Q_RedirectFlash_Cast","Q_RedirectFlash_Cast"),Clip("under",f,"Q_RedirectFlash_Underhand_Cast","Q_RedirectFlash_Underhand_Cast"),Clip("redirect",f,"Q_Redirect_Forward")],
                [new("Q.equip","equip",["Play_Paprika_AbilQ_Flash_Equip"]),new("Q.cast","cast",["Play_Paprika_AbilQ_Flash_Cast"],Ends:["Q.equip"]),new("Q.under","under",["Play_Paprika_AbilQ_Flash_Cast_UH"],Ends:["Q.equip"]),
                 new("Q.fly","",From:From.Thrown),new("Q.redirect","redirect",["Play_Paprika_AbilQ_Flash_Projectile_Loop_Redirect"],Ends:["Q.fly"]),new("Q.windup","",["Play_Paprika_AbilQ_Flash_Windup_Loop"],From:From.Place,Ends:["Q.fly"]),new("Q.burst","",From:From.Place,Ends:["Q.fly","Q.redirect","Q.windup"],Stops:["Play_Paprika_AbilQ_Flash_Windup_Loop"]),new("Q.blinded","",["Play_Buff_Blind_Base"]),new("Q.fizzle","",["Play_Paprika_AbilQ_Flash_TimeOut"],From:From.Place,Ends:["Q.fly","Q.redirect"]),new("Q.cancel","",Ends:["Q.equip"])],
                [Fx("Q.equip","Q/Paprika_Q_1P_Equippable_PS","HeldBone:Grenade_Body"),Fx("Q.cast","_Shared/Paprika_1P_ProjectileCast_PS"),Fx("Q.fly","Q/Paprika_Q_Projectile_PS",world:true),Fx("Q.redirect","_Shared/Paprika_1P_Redirect_Forward_PS"),Fx("Q.windup","Q/Paprika_Q_FlashWindup_PS",world:true),Fx("Q.burst","Q/Paprika_Q_FlashExplode_PS",world:true),Fx("Q.fizzle","Q/Paprika_Q_3P_Hover_Fizzle_PS",world:true)],[],"",[],"R_WeaponPointSocket");
        }
        if(slot=='E'){
            const string f="Ability_E";return new("","",-6,[Clip("equip",f,"E_GravNade_Equip"),Clip("equip.hold",f,"E_GravNade_IdlePose",loop:true),Clip("cast",f,"E_GravNade_Cast"),Clip("under",f,"E_GravNade_Underhand_Cast"),Clip("redirect",f,"E_Redirect_Forward")],
                [new("E.equip","equip",["Play_Paprika_AbilE_Pull_Equip"]),new("E.cast","cast",["Play_Paprika_AbilE_Pull_Cast"],Ends:["E.equip"]),new("E.under","under",["Play_Paprika_AbilE_Pull_Cast_UH"],Ends:["E.equip"]),
                 new("E.fly","",["Play_Paprika_AbilE_Pull_Projectile_Loop"],From:From.Thrown),new("E.redirect","redirect",["Play_Paprika_AbilE_Pull_Redirect","Play_Paprika_AbilE_Pull_Projectile_Loop_Redirected"],Ends:["E.fly"]),
                 new("E.windup","",["Play_Paprika_AbilE_Pull_Windup"],From:From.Place,Ends:["E.fly"]),new("E.burst","",["Play_Paprika_AbilE_Pull_Explo"],From:From.Place,Ends:["E.fly","E.redirect","E.windup"],Stops:["Play_Paprika_AbilE_Pull_Windup"]),new("E.pulled","",["Play_Paprika_AbilE_Pull_Displace_1P"]),new("E.pulledEnd","",Ends:["E.pulled"]),new("E.fizzle","",["Play_Paprika_AbilE_Pull_TimeOut"],From:From.Place,Ends:["E.fly","E.redirect"]),new("E.cancel","",Ends:["E.equip"])],
                [Fx("E.equip","E/Paprika_1P_Equip_Pull_PS","Socket:R_WeaponPointSocket"),Fx("E.equip","E/Paprika_E_1P_EquipSwipe_PS"),Fx("E.cast","_Shared/Paprika_E_1P_ProjectileCast_PS1"),Fx("E.fly","_Shared/Paprika_E_Projectile_PS",world:true),Fx("E.redirect","_Shared/Paprika_1P_Redirect_Forward_PS"),Fx("E.windup","E/Paprika_E_Beads_3P_PS",world:true),Fx("E.burst","E/Paprika_E_PullExplosion_PS",world:true),Fx("E.pulled","E/Paprika_HUD_3P_Pushed_PS")],[],"",[],"R_WeaponPointSocket");
        }
        if(slot=='X'){
            const string f="Ability_X";return new("","",-6,[Clip("equip",f,"X_Lift_Equip"),Clip("equip.hold",f,"X_Lift_IdlePose",loop:true),Clip("cast",f,"X_Lift_CastIntro"),Clip("fly",f,"X_Lift_ProjectileLoopPose",loop:true),Clip("burst",f,"X_Lift_CastCommit")],
                [new("X.equip","equip",["Play_Paprika_AbilX_Levitate_Equip"]),new("X.cast","cast",["Play_Paprika_AbilX_Levitate_Cast"],Ends:["X.equip"]),new("X.fly","fly",["Play_Paprika_AbilX_Levitate_Projectile_Loop"],From:From.Thrown),new("X.marker","",From:From.Thrown),new("X.markerEnd","",From:From.Place,Ends:["X.marker"]),new("X.victim",""),new("X.victimEnd","",Ends:["X.victim"]),new("X.burst","burst",["Play_Paprika_AbilX_Levitate_Explo_C_Snap","Play_Paprika_AbilX_Levitate_Explo_Zone"],From:From.Place,Ends:["X.fly"]),new("X.end","",["Play_Paprika_AbilX_Levitate_Explo_Zone_End"],From:From.Place,Ends:["X.burst"]),new("X.cancel","",Ends:["X.equip"])],
                [Fx("X.equip","X/Paprika_X_1P_Equip_PS"),Fx("X.cast","X/Paprika_X_1P_Cast_PS"),Fx("X.fly","X/PS_Paprika_X_Projectile_PS",world:true),Fx("X.fly","X/Paprika_ProjectilePlasma_PS",world:true),Fx("X.marker","_Shared/Paprika_Projectile_GroundMarker_PS",world:true),Fx("X.victim","X/Paprika_X_1P_Levitated_HUD_PS"),Fx("X.victim","X/Paprika_X_1P_Levitated_PS"),Fx("X.burst","X/PS_Paprika_X_ProjectileOutro_PS",world:true),Fx("X.burst","X/Paprika_X_Debris_PS",world:true)],[],"",[],"R_WeaponPointSocket");
        }
        throw new InvalidDataException("Unknown Paprika slot");
    }
}


