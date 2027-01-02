sealed partial class Weapon {
    static AbilitySet Terra(char slot){
        const string root="/Game/Characters/Terra/S0/";
        string F(string f,string a)=>root+f+"/1P/Anims/FP_Terra_S0_"+a;
        AbilityClip Clip(string n,string f,string a,bool loop=false)=>new(n,F(f,a),Repeats:loop);
        AbilityEffect Fx(string n,string file,string bone="Camera",bool world=false)=>new(n,ParticleNamed(file),bone,World:world);
        if(slot=='C'){
            const string f="Ability_4";
            return new("","",-6,[Clip("equip",f,"4_SlowGrenade_Equip"),Clip("equip.hold",f,"4_SlowGrenade_Idle",true),Clip("cast",f,"4_SlowGrenade_Cast")],
            [new("C.equip","equip",["Play_Terra_AbilC_Equip_A_1P","Play_Terra_AbilC_Equipped_Idle"]),new("C.cancel","",Stops:["Play_Terra_AbilC_Equipped_Idle"],Ends:["C.equip"]),new("C.cast","cast",["Play_Terra_AbilC_Cast"],Stops:["Play_Terra_AbilC_Equipped_Idle"],Ends:["C.equip"]),new("C.fly","",From:From.Thrown),new("C.drop","",From:From.Place),new("C.bounce","",From:From.Place),new("C.land","",["Play_Terra_AbilC_Pre_Explosion","Play_Terra_AbilC_Pre_Explosion_Loop"],From:From.Place,Ends:["C.fly"]),new("C.burst","",["Play_Terra_AbilC_Explode"],Stops:["Play_Terra_AbilC_Pre_Explosion_Loop"],From:From.Place,Ends:["C.land"]),new("C.expire","",From:From.Place,Ends:["C.fly","C.land"])],
            [Fx("C.equip","TER_C_Equip_1P_AfterImage_PS"),Fx("C.equip","TER_C_EquipIdle_PS"),Fx("C.cast","TER_C_1P_CastSwipe_PS"),Fx("C.cast","TER_C_1P_Cast_PS"),Fx("C.fly","TER_C_Projectile_PS",world:true),Fx("C.drop","TER_C_DropBurst_PS",world:true),Fx("C.land","TER_C_PreExplosion_PS",world:true),Fx("C.burst","TER_C_Explosion_PS",world:true)],[],"",[]);
        }
        if(slot=='Q'){
            const string f="Ability_Q";
            return new("","",-6,[Clip("equip",f,"Q_Dash_Equip"),Clip("equip.hold",f,"Q_Dash_Idle",true),Clip("first",f,"Q_Dash_First"),Clip("second",f,"Q_Dash_Second"),Clip("end",f,"Q_Dash_Unequip")],
            [new("Q.equip","equip",["Play_Terra_AbilQ_Equip","Play_Terra_AbilQ_Equipped_Idle"]),new("Q.cancel","",Stops:["Play_Terra_AbilQ_Equipped_Idle"],Ends:["Q.equip"]),new("Q.first","first",["Play_Terra_AbilQ_DoubleDash_A","Play_Terra_AbilQ_Dash_Forward"],Stops:["Play_Terra_AbilQ_Equipped_Idle"],Ends:["Q.equip"]),new("Q.single","first",["Play_Terra_AbilQ_DoubleDash_A","Play_Terra_AbilQ_SingleDash"],Stops:["Play_Terra_AbilQ_Equipped_Idle"],Ends:["Q.equip"]),new("Q.second","second",["Play_Terra_AbilQ_DoubleDash_B","Play_Terra_AbilQ_Dash_Forward_2nd"],Ends:["Q.first"]),new("Q.end","end",["Play_Terra_AbilQ_Arrive_B_1P"],Ends:["Q.first","Q.single","Q.second"])],
            [Fx("Q.equip","TER_Q_1P_Idle_PS"),Fx("Q.equip","TER_Q_1P_EquipSwipe_PS"),Fx("Q.first","TER_Q_HUD_PS"),Fx("Q.single","TER_Q_HUD_PS"),Fx("Q.second","TER_Q_HUD_PS")],[],"",[]);
        }
        if(slot=='E'){
            const string f="Ability_E";
            return new("","",-6,[Clip("equip",f,"E_Rewind_Equip"),Clip("equip.hold",f,"E_Rewind_Idle",true),Clip("arrive",f,"E_Rewind_Respawn")],
            [new("E.record","",["Play_Terra_AbilE_Cast"]),new("E.marker","",["Play_Terra_AbilE_Waypoint_Loop"],From:From.Place),new("E.ready","",["Play_Terra_AbilE_Timer_Started","Play_Terra_AblilE_Timer_Loop"],Ends:["E.record"]),new("E.expire","",Stops:["Play_Terra_AblilE_Timer_Loop"],Ends:["E.ready","E.record"]),new("E.begin","equip",["Play_Terra_AbilE_Depart"],Stops:["Play_Terra_AblilE_Timer_Loop"],Ends:["E.ready","E.record"]),new("E.rewind","equip.hold",["Play_Terra_AbilE_Rewind_Loop"]),new("E.arrive","arrive",["Play_Terra_AbilE_Arrive"],Stops:["Play_Terra_AbilE_Rewind_Loop"],Ends:["E.rewind","E.begin"]),new("E.markerEnd","",["Play_Terra_AbilE_Waypoint_End"],Stops:["Play_Terra_AbilE_Waypoint_Loop"],From:From.Place,Ends:["E.marker"])],
            [Fx("E.record","TER_E_HUD_Charge_PS"),Fx("E.marker","TER_E_3P_Marker_PS",world:true),Fx("E.ready","TER_E_HUD_Timer_PS"),Fx("E.begin","TER_E_HUD_EmergeImpact_PS"),Fx("E.rewind","TER_E_HUD_Rewinding_PS"),Fx("E.arrive","TER_E_HUD_Emerge_PS"),Fx("E.markerEnd","TER_E_3P_Marker_Outro_PS",world:true)],[],"",[]);
        }
        if(slot=='X'){
            const string f="Ability_X";
            return new("","",-6,[Clip("equip",f,"X_Ult_Equip"),Clip("equip.hold",f,"X_Ult_IdlePose",true),Clip("cast",f,"X_Ult_Cast")],
            [new("X.equip","equip",["Play_Terra_AbilX_Equip","Play_Terra_AbilX_Equipped_Idle"]),new("X.preview","",From:From.Thrown),new("X.previewEnd","",From:From.Place,Ends:["X.preview"]),new("X.cancel","",Stops:["Play_Terra_AbilX_Equipped_Idle"],Ends:["X.equip"]),new("X.cast","cast",["Play_Terra_AbilX_Cast"],Stops:["Play_Terra_AbilX_Equipped_Idle"],Ends:["X.equip"]),new("X.handFire",""),new("X.warning","",["Play_Terra_AbilX_Floor_Decal"],From:From.Thrown),new("X.fire","",["Play_Terra_AbilX_Detonate","Play_Terra_AbilX_Wall_L","Play_Terra_AbilX_Wall_R"],From:From.Thrown,Ends:["X.warning"]),new("X.haste","",["Play_Terra_AbilX_Stim_OS","Play_Terra_AbilX_Stimmed"]),new("X.hasteEnd","",Stops:["Play_Terra_AbilX_Stimmed"],Ends:["X.haste"]),new("X.end","",["Play_Terra_AbilX_Wall_End"],Stops:["Play_Terra_AbilX_Floor_Decal"],From:From.Place,Ends:["X.warning","X.fire"])],
            [Fx("X.equip","TER_X_1P_L_IdleParticles_PS"),Fx("X.equip","TER_X_1P_R_IdleParticles_PS"),Fx("X.preview","TER_X_UltTargetter_PS",world:true),Fx("X.warning","TER_X_Decal4_PS",world:true),Fx("X.handFire","TER_X_1P_CastIdle_PS"),Fx("X.warning","TER_X_Decal_FloatingParticles_PS",world:true),Fx("X.fire","TER_X_DecalParticles_PS",world:true),Fx("X.haste","TER_X_1P_StimHUD_PS")],[],"",[]);
        }
        throw new InvalidDataException("Unknown Terra slot");
    }
}