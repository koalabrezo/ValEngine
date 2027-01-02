// Authored per-slot presentation extracted from the local Clay ability packages.
sealed partial class Weapon {
    static AbilitySet Clay(char slot) {
        const string root="/Game/Characters/Clay/S0/";
        string Folder(string folder)=>root+folder+"/1P/";
        string Model(string folder,string name)=>Folder(folder)+"Models/AB_Clay_S0_"+name;
        AbilityClip Clip(string name,string folder,string fp,string? ab=null,bool loop=false,float rate=1) =>
            new(name,Folder(folder)+"Anims/FP_Clay_S0_"+fp,ab==null?null:Folder(folder)+"Anims/AB_Clay_S0_"+ab,Rate:rate,Repeats:loop);
        AbilityEffect Fx(string action,string name,bool world=true)=>new(action,ParticleNamed(name),World:world);
        if(slot=='C'){
            string model=Model("Ability_E","E_Skelmesh");
            return new(model,model,-3,
                [Clip("equip","Ability_E","E_Equip","E_Equip"),Clip("equip.hold","Ability_E","E_Idle_Pose","E_Idle",true),
                 Clip("deploy","Ability_E","E_Cast"),Clip("world.idle","Ability_E","E_Idle_Pose","E_Boomba_Idle",true),Clip("world.alert","Ability_E","E_Idle_Pose","E_Boomba_Alert_Idle",true),Clip("world.jump","Ability_E","E_Idle_Pose","E_Boomba_Explode_Jump",true)],
                [new("C.equip","equip"),new("C.deploy","deploy",["Play_Clay_Boomba_Cast"]),new("C.spawn","",["Play_Abil_Boomba_TinTank_Drop_Impact_Deployed","Play_Clay_Boomba_SeekLoop"],From:From.Thrown),
                 new("C.seek","",["Play_Clay_Boomba_SeekLoop"],Stops:["Play_Clay_Boomba_SpottedLoop"],From:From.Thrown,Ends:["C.alert"]),new("C.alert","",["Play_Clay_Boomba_SpottedLoop","Play_Abil_Boomba_EnemySpottedAlert_1"],Stops:["Play_Clay_Boomba_SeekLoop"],From:From.Thrown,Ends:["C.spawn","C.seek"]),
                 new("C.blast","",["Play_Abil_Boomba_TinTank_Explo_C"],Stops:["Play_Clay_Boomba_SeekLoop","Play_Clay_Boomba_SpottedLoop"],From:From.Place,Ends:["C.spawn","C.seek","C.alert"]),new("C.expire","",["Play_Abil_Boomba_TinTank_Die_Time_Out"],Stops:["Play_Clay_Boomba_SeekLoop","Play_Clay_Boomba_SpottedLoop"],From:From.Place,Ends:["C.spawn","C.seek","C.alert"]),
                 new("C.destroy","",["Play_Clay_Boomba_Destroyed"],Stops:["Play_Clay_Boomba_SeekLoop","Play_Clay_Boomba_SpottedLoop"],From:From.Place,Ends:["C.spawn","C.seek","C.alert"])],
                [Fx("C.spawn","Searching_Boomba"),Fx("C.seek","Searching_Boomba"),Fx("C.alert","Angry_Boomba"),Fx("C.blast","C_Blast_New"),Fx("C.destroy","Boomba_Killed")],[],"",[new("Play_VO_Clay_AbilityCCast",["C.deploy"],2)],"R_WeaponPointSocket");
        }
        if(slot=='Q'){
            string model=Model("Ability_Q","Q_Satchel_Skelmesh");
            return new(model,model,-3,
                [new("throw",Folder("Ability_Q")+"Anims/FP_Clay_Quickcast_C4",Rate:.75f)],
                [new("Q.throw","throw",["Play_Abil_Clay_Jump_Satchel_Throw"]),new("Q.fly","",From:From.Thrown),
                 new("Q.wind","",["Play_Raze_Rampup_Activate_Beep"],From:From.Place),new("Q.armed","",From:From.Place),new("Q.destroy","",["Play_Clay_Satchel_Destroyed"],From:From.Place,Ends:["Q.fly"]),new("Q.blast","",["Play_Abil_Clay_Satchel_Charge_Explo_Lv2"],From:From.Place,Ends:["Q.fly"]),new("Q.smallblast","",["Play_Clay_Satchel_ExplosionSmall_1st"],From:From.Place,Ends:["Q.fly"])],
                [Fx("Q.blast","Q_Blast_New"),Fx("Q.smallblast","Q_Blast_Unarmed"),Fx("Q.destroy","ps_small_destroy_Clay")],[],"",[new("Play_VO_Clay_AbilityQCast",["Q.throw"],2)],"R_WeaponPointSocket");
        }
        if(slot=='E'){
            string model=Model("Ability_4","4_Skelmesh");
            return new(model,model,-3,
                [Clip("equip","Ability_4","4_Equip","4_Equip"),Clip("equip.hold","Ability_4","4_Idle_Pose","4_Idle",true),
                 new("overhand","?FP_Core_Grenade_OverhandThrow",Rate:.8f),new("underhand","?FP_Core_Grenade_UnderhandThrow",Rate:.8f)],
                [new("E.equip","equip"),new("E.overhand","overhand",["Play_Clay_Cluster_Throw_Overhand"]),new("E.underhand","underhand"),
                 new("E.fly","",["Play_Wp_Cluster_Projectile_Beep"],From:From.Thrown),new("E.bounce","",["Play_Wp_Grenade_Bounce_Cluster_Main"],From:From.Place),
                 new("E.blast","",["Play_Wp_Cluster_Main_Explo"],Stops:["Play_Wp_Cluster_Projectile_Beep"],From:From.Place,Ends:["E.fly"]),
                 new("E.cluster","",From:From.Thrown),new("E.clusterbounce","",["Play_Wp_Grenade_Bounce_Cluster_Submunition"],From:From.Place),
                 new("E.clusterblast","",["Play_Wp_Cluster_Submunition_Explo"],From:From.Place,Ends:["E.cluster"]),new("E.expire","",Stops:["Play_Wp_Cluster_Projectile_Beep"],From:From.Place,Ends:["E.fly"]),new("E.clusterexpire","",From:From.Place,Ends:["E.cluster"])],
                [Fx("E.fly","VFX_Clay_4_ProjectileTrail_Ally"),Fx("E.cluster","VFX_Clay_4_ProjectileTrail_Ally"),Fx("E.blast","E_Blast_NEW"),Fx("E.clusterblast","E2a_Blast_NEW")],[],"",[new("Play_VO_Clay_AbilityECast",["E.overhand","E.underhand"],2)],"R_WeaponPointSocket");
        }
        if(slot=='X'){
            string model=Model("Ability_X","X_RocketLauncher_Skelmesh");
            return new(model,"",-3,
                [Clip("equip","Ability_X","X_RocketLauncher_Equip","X_RocketLauncher_Equip"),Clip("equip.hold","Ability_X","X_RocketLauncher_Idle_Pose","X_RocketLauncher_Idle",true),
                 Clip("fire","Ability_X","X_RocketLauncher_Fire","X_RocketLauncher_Fire"),Clip("reequip","Ability_X","X_RocketLauncher_Fast_Equip","X_RocketLauncher_Fast_Equip"), new("timeout",Folder("Ability_X")+"Anims/FP_Clay_S0_X_RocketLauncher_Timeout_Montage_TEMP")],
                [new("X.equip","equip"),new("X.reequip","reequip"),new("X.timeout","timeout"),new("X.fire","fire",["Play_Wp_RocketLauncher_Fire"]),new("X.fly","",["Play_Wp_Rocket_Launcher_Projectile_Loop"],From:From.Thrown),
                 new("X.blast","",["Play_Wp_Rocket_Launcher_Explo"],Stops:["Play_Wp_Rocket_Launcher_Projectile_Loop"],From:From.Place,Ends:["X.fly"]),new("X.expire","",Stops:["Play_Wp_Rocket_Launcher_Projectile_Loop"],From:From.Place,Ends:["X.fly"])],
                [Fx("X.fire","Ult_Cast_1p",false),Fx("X.fly","Ult_Trail"),Fx("X.blast","X_Blast_Variant13_Scalable")],[],"",[new("Play_VO_Clay_AbilityXEquip",["X.equip"],4),new("Play_VO_Clay_AbilityXCast",["X.fire"],3)],"R_WeaponPointSocket");
        }
        throw new InvalidDataException("Unknown Clay ability slot");
    }
}


