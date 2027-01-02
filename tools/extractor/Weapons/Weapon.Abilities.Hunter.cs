// Per-slot authored bindings for original Hunter resources. Slot names use the player's C/Q/E/X, not
// the historical internal package folder names (E=drone, 4=shock, Q=recon).
sealed partial class Weapon {
    static AbilitySet Hunter(char slot) {
        const string root="/Game/Characters/Hunter/S0/";
        const string bow=root+"Ability_X/1P/Models/AB_Hunter_S0_X_Bow_Skelmesh";
        string S(string n)=>"Play_Hunter_"+n;
        AbilityEffect Fx(string action,string name,bool world=false)=>new(action,ParticleNamed(name),World:world);
        AbilityClip Clip(string name,string folder,string fp,string? ab=null,bool loop=false) =>
            new(name,root+folder+"/1P/Anims/FP_Hunter_S0_"+fp,ab==null?null:root+folder+"/1P/Anims/AB_Hunter_S0_"+ab,Repeats:loop);
        if(slot=='C')return new(root+"Ability_E/1P/Models/AB_Hunter_S0_E_Skelmesh","",-2,
            [Clip("equip","Ability_E","E_Equip","E_Equip"),Clip("equip.hold","Ability_E","E_IdlePose",loop:true),Clip("deploy","Ability_E","E_Deploy","E_Deploy")],
            [new("C.equip","equip",[S("AbilE_Equip")]),new("C.deploy","deploy",[S("AbilE_Deploy")]),new("C.possess","",["Play_Abil_Hunter_E_Drone_Idle"]),new("C.dart","",[S("AbilE_Missile")]),new("C.destroy","",[S("AbilE_Drone_Destroyed")],From:From.Place),new("C.exit","",Stops:["Play_Abil_Hunter_E_Drone_Idle"],Ends:["C.possess"])],
            [],[],"",[], "Gauntlet_CosmeticSocket",[90,0,-90]);
        if(slot=='Q'||slot=='E'){
            bool shock=slot=='Q';string tag=slot.ToString();string prefix=shock?"Abil4_":"AbilQ_";
            string equip=shock?S("Abil4_Equip_Bow_Mvt_A"):"Play_Hunter_S0_AB_Q_SonarBolt_Equip_Bow_Mvt_C";
            string impact=shock?S("Abil4_Deployed_Start"):S("AbilQ_Hit_3P");
            string fire=shock?S("Abil4_Missile_Loop_01"):S("AbilQ_Cast");
            return new(bow,root+(shock?"Ability_4/1P/Models/AB_Hunter_S0_4_Arrow_Staticmesh":"Ability_Q/1P/Models/AB_Hunter_S0_Q_Arrow_Staticmesh"),-3,
            [Clip("equip","Ability_Q","Q_Bow_EquipV2","Q_Bow_EquipV2"),Clip("equip.hold","Ability_Q","Q_Bow_IdlePose","Q_Bow_IdleV2",true),
             Clip("charge","Ability_Q","Q_Bow_DrawV2","Q_Bow_DrawV2"),Clip("charge.hold","Ability_Q","Q_Bow_DrawHoldV2","Q_Bow_DrawHoldV2",true),
             Clip("fire","Ability_Q","Q_Bow_Fire","Q_Bow_Fire"),Clip("cancel","Ability_Q","Q_Bow_Cancel","Q_Bow_Cancel")],
            [new(tag+".equip","equip",[equip]),new(tag+".charge","charge",[S(prefix+"Charge")]),new(tag+".fire","fire",Stops:[S(prefix+"Charge")],Ends:[tag+".equip",tag+".charge"]),
             new(tag+".fly","",[fire],From:From.Thrown),new(tag+".impact","",[impact],Stops:[fire],From:From.Place,Ends:[tag+".fly"]),new(tag+".cancel","cancel",Stops:[S(prefix+"Charge")],Ends:[tag+".equip",tag+".charge"]),new(tag+".expire","",Stops:[fire],From:From.Thrown,Ends:[tag+".fly"]),new(tag+".destroy","",[S("AbilQ_Destroyed")],From:From.Place),new(tag+".blast","",From:From.Place,Ends:[tag+".impact"]),new(tag+".blastAudio","",[S("Abil4_ShockBolt_Explode")],From:From.Place)],
            [Fx(tag+".fly",shock?"Hunter_4_TeslaTrail_VFX":"Hunter_Q_SonarTrail_VFX",true),Fx(tag+".impact",shock?"Hunter_4_AOE_Radius_VFX":"Hunter_Q_BoltImpact_VFX",true),Fx(tag+".blast","Hunter_4_AOE_Revised_Vfx",true),Fx(tag+".pulse","Hunter_Q_SonarImpact_VFX",true)],[],"",[],"L_WeaponMasterSocket");
        }
        if(slot=='X')return new(bow,root+"Ability_X/1P/Models/AB_Hunter_S0_X_Arrow_Staticmesh",-3,
            [Clip("equip","Ability_X","X_Bow_Super_Equip","X_Bow_Super_Equip"),Clip("equip.hold","Ability_X","X_Bow_Super_Idle","X_Bow_SuperBow_Idle",true),
             Clip("charge","Ability_X","X_Bow_Charge","X_Bow_Charge"),Clip("charge.hold","Ability_X","X_Bow_Charge_Idle","X_Bow_Charge_Idle",true),
             Clip("fire","Ability_X","X_Bow_Super_Fire","X_Bow_SuperBow_Fire"),Clip("fire.hold","Ability_X","X_Bow_Super_Idle","X_Bow_SuperBow_Idle",true)],
            [new("X.equip","equip",[S("AbilX_Equip_BowMvt_A"),S("AbilX_Equip_Energy")]),new("X.charge","charge",[S("AbilX_Channel")]),new("X.fire","fire",[S("AbilX_Fire")],Stops:[S("AbilX_Channel")],Ends:["X.charge"]),new("X.warn","",From:From.Thrown),new("X.stopwarn","",From:From.Thrown,Ends:["X.warn"]),new("X.beam","",From:From.Thrown)],
            [Fx("X.fire","Hunter_X_1P_FireFlash"),Fx("X.fire","Hunter_X_1P_LightningArrow"),Fx("X.warn","Hunter_X_3P_AimLaser",true),Fx("X.beam","Hunter_X_3P_2_VFX",true)],[],"",[],"L_WeaponMasterSocket");
        throw new InvalidDataException("Unknown Hunter ability slot");
    }
}

