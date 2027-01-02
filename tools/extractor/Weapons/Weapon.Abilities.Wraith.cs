// Omen uses authored first-person hand animations and particle-only powers, not generic mesh placeholders.
sealed partial class Weapon {
    static AbilitySet Wraith(char slot){
        const string root="/Game/Characters/Wraith/S0/";
        AbilityClip Clip(string name,string folder,string anim,bool loop=false,float rate=1)=>new(name,root+folder+"/1P/Anims/FP_Wraith_S0_"+anim,Rate:rate,Repeats:loop);
        AbilityEffect Fx(string action,string name,string point="Camera",float scale=1,bool world=false,double[]? offset=null)=>new(action,ParticleNamed(name),point,Scale:scale,World:world,Offset:offset);
        if(slot=='C')return new("","",0,
            [Clip("equip","Ability_E","E_Teleport_Equip"),Clip("equip.hold","Ability_E","E_Teleport_IdleBasePose",true),
             Clip("depart","Ability_E","E_Teleport_Activate",rate:2.35f),Clip("arrive","Ability_E","E_ShortTeleport_Arrive",rate:.7f)],
            [new("C.equip","equip",["Play_Wraith_Abil_ShadowStep_Equip","Play_Abil_Wraith_ShadowStep_Equip_Idle"]),new("C.target","",From:From.Thrown),
             new("C.targetBlocked","",From:From.Thrown),new("C.unblocked","",From:From.Thrown,Ends:["C.targetBlocked"]),new("C.untarget","",From:From.Thrown,Ends:["C.target","C.targetBlocked"]),
             new("C.depart","depart",["Play_Abil_Wraith_ShadowStep_Depart"],Stops:["Play_Abil_Wraith_ShadowStep_Equip_Idle"],Ends:["C.equip"]),
             new("C.destination","",From:From.Place),new("C.destinationEnd","",From:From.Place,Ends:["C.destination"]),new("C.arrive","arrive",Ends:["C.depart"]),new("C.cancel","",Stops:["Play_Abil_Wraith_ShadowStep_Equip_Idle"],Ends:["C.equip","C.depart"])],
            [Fx("C.equip","Omen_E_Equip"),Fx("C.equip","Omen_E_Equipped-Idle"),Fx("C.target","Wraith_E_1P_TargetTeleport_VFX",world:true,offset:[0,0,-94]),new("C.targetBlocked","/Game/Characters/Global/FXC/VFX/Global_Arrow_3P_GroundDecal_2color_VFX",World:true,Offset:[0,0,-14]),Fx("C.depart","Omen_E_1P_Activate_17speed_VFX"),Fx("C.destination","Omen_E_3P_TargetTeleport_ALLY_VFX",world:true),Fx("C.destinationEnd","Wraith_E_3P_TeleportOutro_ALLY_VFX",world:true)],[],"",[]);
        if(slot=='Q')return new("","",0,
            [Clip("equip","Ability_Q","Q_DarkSight_Equip"),Clip("equip.hold","Ability_Q","Q_DarkSight_IdleBasePose",true),Clip("fire","Ability_Q","Q_DarkSight_Fire",rate:1.5f)],
            [new("Q.equip","equip",["Play_Wraith_Abil_Q_Equip","Play_Wraith_Abil_Q_Equip_Idle"]),new("Q.fire","fire",["Play_Abil_Wraith_Q_Cast"],Stops:["Play_Wraith_Abil_Q_Equip_Idle"],Ends:["Q.equip"]),
             new("Q.travel","",From:From.Thrown),new("Q.expire","",From:From.Thrown,Ends:["Q.travel"]),new("Q.cancel","",Stops:["Play_Wraith_Abil_Q_Equip_Idle"],Ends:["Q.equip"])],
            [Fx("Q.equip","Q_Equiped_Strands","Bone:root",offset:[70,-26,154]),Fx("Q.equip","Q_Equiped_Charging","Bone:L_WeaponPoint"),Fx("Q.fire","Wraith_Q_Charge","Bone:L_WeaponPoint"),Fx("Q.fire","Wraith_Q_Charge","Bone:R_WeaponPoint"),Fx("Q.travel","Wraith_Q_Projectile_updated",scale:1.5f,world:true)],[],"",[]);
        if(slot=='E')return new("","",0,
            [Clip("equip","Ability_E","E_ShortTeleport_Equip"),Clip("equip.hold","Ability_E","E_ShortTeleport_IdlePose",true),new("fire",root+"Ability_4/1P/Anims/FP_Wraith_4_SmokeMissile_Activate")],
            [new("E.equip","equip",["Play_Wraith_Abil_SmokeDome_Equip"]),
             new("E.viewEnter","",["Play_Wraith_Abil_SmokeDome_Transition_In","Play_Wraith_Abil_SmokeDome_GlobalView"]),
             new("E.viewExit","",["Play_Wraith_Abil_SmokeDome_Transition_Out"],Stops:["Play_Wraith_Abil_SmokeDome_GlobalView"],Ends:["E.viewEnter"]),
             new("E.target","",From:From.Thrown),new("E.untarget","",From:From.Thrown,Ends:["E.target"]),new("E.fire","fire",["Play_Wraith_Abil_SmokeDome_Transition_Out"],Stops:["Play_Wraith_Abil_SmokeDome_GlobalView"],Ends:["E.equip"]),
             new("E.travel","",["Play_Wraith_Abil_SmokeDome_Cast","Play_Wraith_Abil_SmokeDome_Activate","Play_Wraith_Abil_SmokeDome_Proj_Attached_LP"],From:From.Thrown),
             new("E.form","",Stops:["Play_Wraith_Abil_SmokeDome_Proj_Attached_LP"],From:From.Place,Ends:["E.travel"]),
             new("E.open","",["Play_Wraith_Abil_SmokeDome_Explode","Play_Wraith_Abil_SmokeDome_Persistent_LP"],From:From.Place,Ends:["E.form"]),
             new("E.warn","",["Play_Sarge_Abil4_Smoke_RampDown"],From:From.Place),new("E.close","",["Play_Wraith_Abil_SmokeDome_DeActivate"],Stops:["Play_Wraith_Abil_SmokeDome_Persistent_LP"],From:From.Place,Ends:["E.open","E.warn"]),
             new("E.cancel","",["Play_Wraith_Abil_SmokeDome_Transition_Out"],Stops:["Play_Wraith_Abil_SmokeDome_GlobalView"],Ends:["E.equip"])],
            [Fx("E.viewEnter","Omen_Land_Dome"),Fx("E.target","Omen_Land_Marker",scale:.85f,world:true),Fx("E.target","Wraith_4_3P_GroundDecal_2color_VFX",world:true,offset:[50,0,0]),
             Fx("E.fire","Wraith_4_1P_Form_VFX1","Bone:R_WeaponPoint"),Fx("E.travel","Wraith_4_3P_Proj_VFX",world:true),Fx("E.form","Wraith_4_3P_Initiate_VFX",world:true),Fx("E.open","Wraith_4_DomeTwist_ALLY_VFX",scale:.82f,world:true),Fx("E.warn","PS_SmokeWarn",world:true),Fx("E.close","Wraith_4_DomeTwistOutro_ALLY_VFX",scale:.82f,world:true)],[],"",[]);
        if(slot=='X')return new("","",0,
            [Clip("equip","Ability_X","X_Teleport_Equip"),Clip("equip.hold","Ability_X","X_Teleport_Idle",true),Clip("depart","Ability_X","X_Teleport_Activate"),Clip("shadow","Ability_X","X_Teleport_Ethereal",true)],
            [new("X.equip","equip",["Play_Wraith_Abil_GlobalTeleport_Equip","Play_Wraith_Abil_GlobalTeleport_EquipIdle_LP"]),new("X.depart","depart",["Play_Wraith_Abil_GlobalTeleport_Depart"],Stops:["Play_Wraith_Abil_GlobalTeleport_EquipIdle_LP"],Ends:["X.equip"]),
             new("X.shadow","shadow"),new("X.destination","",From:From.Place),new("X.destinationEnd","",From:From.Place,Ends:["X.destination"]),new("X.arrive","",Ends:["X.depart","X.shadow"]),new("X.cancel","",["Play_Wraith_Abil_GlobalTeleport_Equip_Cancel"],Stops:["Play_Wraith_Abil_GlobalTeleport_EquipIdle_LP"],Ends:["X.equip","X.depart","X.shadow"])],
            [Fx("X.equip","Wraith_Teleport_EquipStart_1P"),Fx("X.equip","Wraith_Teleport_EquipLoop_1P_ALLY"),Fx("X.depart","Wraith_Teleport_EquipEnd_1P"),Fx("X.depart","Wraith_X_1P_Activate_VFX"),Fx("X.destination","Wraith_Teleport_Activate_ALLY",world:true)],[],"",[]);
        throw new InvalidDataException("Unknown Wraith ability slot");
    }
}

