sealed partial class Weapon {
    static AbilitySet Sequoia(char slot){
        const string root="/Game/Characters/Sequoia/S0/";
        string F(string f,string a)=>root+f+"/1P/Anims/FP_Sequoia_S0_"+a;
        AbilityClip Clip(string n,string f,string a,bool loop=false)=>new(n,F(f,a),Repeats:loop);
        AbilityEffect Fx(string n,string file,string bone="Camera",bool world=false)=>new(n,"?"+file,bone,World:world);
        if(slot=='C'){
            const string f="Ability_4";
            return new("","",-6,[Clip("equip",f,"4_Wall_Equip"),Clip("equip.hold",f,"4_Wall_Idle_Pose",true),Clip("cast",f,"4_Wall_Cast")],
            [new("C.equip","equip",["Play_Sequoia_AbilC_Wall_Equip","Play_Sequoia_AbilC_Wall_Equipped"]),new("C.cancel","",Stops:["Play_Sequoia_AbilC_Wall_Equipped"],Ends:["C.equip"]),new("C.cast","cast",["Play_Sequoia_AbilQ_Wall_Cast"],Stops:["Play_Sequoia_AbilC_Wall_Equipped"],Ends:["C.equip"]),new("C.wall","",["Play_Sequoia_AbilC_Wall_Form","Play_Sequoia_AbilC_Wall_Loop"],From:From.Thrown),new("C.end","",["Play_Sequoia_AbilC_Wall_Near_End_OS"],Stops:["Play_Sequoia_AbilC_Wall_Loop"],From:From.Place,Ends:["C.wall"])],
            [Fx("C.equip","SEQ_C_EquipCORE_init_PS"),Fx("C.equip","SEQ_C_Equip_init_LeftHand_PS"),Fx("C.equip","SEQ_C_Equip_init_RightHand_PS"),Fx("C.cast","SEQ_C_1P_Cast_PS"),Fx("C.wall","SEQ_C_Wave_Idle_Resizeable_PS",world:true)],[],"",[]);
        }
        if(slot=='Q'){
            const string f="Ability_Q";
            return new("","",-6,[Clip("equip",f,"Q_Fragile_Equip"),Clip("equip.hold",f,"Q_Fragile_IdlePose",true),Clip("cast",f,"Q_Fragile_Cast")],
            [new("Q.equip","equip",["Play_Sequoia_AbilQ_Fragile_Equip","Play_Sequoia_AbilQ_Equipped"]),new("Q.cancel","",Stops:["Play_Sequoia_AbilQ_Equipped"],Ends:["Q.equip"]),new("Q.cast","cast",["Play_Sequoia_AbilQ_Fragile_Cast"],Stops:["Play_Sequoia_AbilQ_Equipped"],Ends:["Q.equip"]),new("Q.fly","",["Play_Sequoia_AbilC_Fragile_Projectile_Loop"],From:From.Thrown),new("Q.end","",Stops:["Play_Sequoia_AbilC_Fragile_Projectile_Loop"],From:From.Place,Ends:["Q.fly"])],
            [Fx("Q.equip","SEQ_Q_1P_GatheringEnergy_PS"),Fx("Q.cast","SEQ_Q_Cast_VFX"),Fx("Q.fly","SEQ_Q_ProjectileMissile_PS",world:true)],[],"",[]);
        }
        if(slot=='E'){
            const string f="Ability_E";
            return new("","",-6,[Clip("cast",f,"E_Cast")],
            [new("E.cast","cast",["Play_Sequoia_AbilE_GridShot_Equip_Revised","Play_Sequoia_AbilE_GridShot_Charge_OS"]),new("E.focus","",["Play_Sequoia_AbilE_GridShot_Ready"],Ends:["E.focus"]),new("E.shield","",["Play_Sequoia_AbilE_GridShot_Orb_Shield_Form"],Ends:["E.shield"]),new("E.break","",["Play_Sequoia_AbilE_Shield_Break"],Ends:["E.shield"]),new("E.focusEnd","",["Play_Sequoia_AbilE_GridShot_End"],Ends:["E.focus"]),new("E.shieldEnd","",["Play_Sequoia_AbilE_Shield_Timeout"],Ends:["E.shield"]),new("E.orb","",["Play_Sequoia_AbilE_GridShot_Orb_Spawn"],From:From.Place),new("E.ultOrb","",["Play_Sequoia_AbilE_GridShot_Orb_Spawn"],From:From.Place),new("E.collect","",["Play_Sequoia_AbilE_GridShot_Orb_Shield_Refresh"],From:From.Place,Ends:["E.orb","E.ultOrb"]),new("E.orbEnd","",["Play_Sequoia_AbilE_Orb_Timed_Out"],From:From.Place,Ends:["E.orb","E.ultOrb"])],
            [Fx("E.cast","SEQ_E_CastCommitShield_PS"),Fx("E.focus","SEQ_E_HUD_Focus_PS"),Fx("E.shield","SEQ_E_HUD_Shield_PS"),Fx("E.break","SEQ_E_ShieldBreak_PS"),Fx("E.shieldEnd","SEQ_E_ShieldDown_PS"),Fx("E.orb","SEQ_E_ShieldOrb_PS",world:true),Fx("E.ultOrb","SEQ_E_ShieldOrbUlt_PS",world:true),Fx("E.collect","SEQ_E_ShieldOrbBreak_PS",world:true),Fx("E.orbEnd","SEQ_E_ShieldOrbDestroy_PS",world:true)],[],"",[]);
        }
        if(slot=='X'){
            const string f="Ability_X";
            return new("","",-6,[Clip("equip",f,"X_Arena_Equip"),Clip("equip.hold",f,"X_Arena_Idle_Pose",true),Clip("cast",f,"X_Arena_Cast")],
            [new("X.equip","equip",["Play_Sequoia_AbilX_Equip","Play_Sequoia_AbilX_Equipped_Idle"]),new("X.cancel","",Stops:["Play_Sequoia_AbilX_Equipped_Idle"],Ends:["X.equip"]),new("X.cast","cast",["Play_Sequoia_AbilX_Cast"],Stops:["Play_Sequoia_AbilX_Equipped_Idle"],Ends:["X.equip"]),new("X.match","",["Play_Sequoia_AbilX_Match_Start"]),new("X.miss"),new("X.enter","",["Play_Sequoia_AbilX_Arena_Intro","Play_Sequoia_AbilX_Arena_Ambience"]),new("X.arenaIntro","",["Play_Sequoia_AbilX_Enter_Arena"],From:From.Place),new("X.arenaOutro","",From:From.Place,Ends:["X.arenaIntro"]),new("X.cover","",["Play_Sequoia_AbilX_Wall_Form"],From:From.Thrown),new("X.coverEnd","",From:From.Thrown,Ends:["X.cover"]),new("X.marker","",["Play_Sequoia_AbilX_Waypoint_Loop"],From:From.Place),new("X.exit","",["Play_Sequoia_AbilX_Arena_Outro"],Stops:["Play_Sequoia_AbilX_Arena_Ambience"],Ends:["X.enter"]),new("X.markerEnd","",["Play_Sequoia_AbilX_Waypoint_End"],Stops:["Play_Sequoia_AbilX_Waypoint_Loop"],Ends:["X.marker"])],
            [Fx("X.equip","SEQ_X_1P_equip_PS"),Fx("X.equip","SEQ_X_1P_Idle_PS"),Fx("X.enter","SEQ_X_1P_transitionToRadianiteWorld_PS"),Fx("X.marker","SEQ_X_3p_Marker_PS",world:true),Fx("X.arenaIntro","SEQ_X_Map_Intro_PS",world:true),Fx("X.arenaOutro","SEQ_X_Map_Outro_PS",world:true),Fx("X.cover","SEQ_X_Wave_Idle_PS",world:true),Fx("X.exit","SEQ_X_1P_transitionToRadianiteWorld_PS")],[],"",[]);
        }
        throw new InvalidDataException("Unknown Sequoia slot");
    }
}