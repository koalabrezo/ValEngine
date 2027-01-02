sealed partial class Weapon {
    static AbilitySet Grenadier(char slot){
        const string root="/Game/Characters/Grenadier/S0/";
        string F(string f)=>root+f+"/1P/";
        string A(string f,string n)=>F(f)+"Anims/FP_Grenadier_S0_"+n;
        string H(string f,string n)=>F(f)+"Anims/AB_Grenadier_S0_"+n;
        string M(string f,string n)=>F(f)+"Models/AB_Grenadier_S0_"+n+"_Skelmesh";
        AbilityClip Clip(string n,string f,string a,string? h=null,bool loop=false)=>new(n,A(f,a),h==null?null:H(f,h),Repeats:loop);
        AbilityClip Overlay(string n,string f,string a,string c,bool loop=false)=>new(n,A(f,a),A(f,c),Repeats:loop);
        AbilityEffect Fx(string e,string name,string point="Camera",bool world=false)=>new(e,root+"VFX/"+name,point,World:world);
        if(slot=='C'){
            const string f="Ability_Q";return new("","",-6,[Overlay("equip",f,"Q_Equip","Q_Equip_Cosmetic"),Overlay("equip.hold",f,"Q_Idle_Pose","Q_Idle_Cosmetic",true),Overlay("cast",f,"Q_Cast","Q_Cast_Cosmetic"),Overlay("under",f,"Q_Cast_UH","Q_Cast_UH_Cosmetic")],
                [new("C.equip","equip",["Play_Grenadier_Semtex_Equip"]),new("C.cast","cast",["Play_Grenadier_Semtex_Cast"],Ends:["C.equip"]),new("C.under","under",["Play_Grenadier_Semtex_Cast"],Ends:["C.equip"]),new("C.fly","",["Play_Grenadier_Semtex_Projectile"],From:From.Thrown),new("C.land","",["Play_Grenadier_Semtex_Land","Play_Grenadier_Semtex_ChargeUp"],Stops:["Play_Grenadier_Semtex_Projectile"],From:From.Place,Ends:["C.fly"]),new("C.pulse","",["Play_Grenadier_Semtex_Explosion"],From:From.Place),new("C.close","",From:From.Place,Ends:["C.land"]),new("C.cancel","",Ends:["C.equip"])],
                [Fx("C.equip","Ability_C/ps_C_equipElements","Bone:R_WeaponPoint"),Fx("C.equip","Ability_C/ps_nanogel_L_stable_1P","Bone:L_WeaponPoint"),Fx("C.fly","Ability_C/ps_semtex_projectile_01",world:true),Fx("C.land","Ability_C/ps_grenadeIntro",world:true),Fx("C.pulse","Ability_C/ps_C_explosion",world:true)],[],"",[]);
        }
        if(slot=='Q'){
            const string f="Ability_4";string model=M(f,"4");return new(model,model,-3,[Clip("equip",f,"4_Equip","4_Equip"),Clip("equip.hold",f,"4_Idle_Pose","4_Idle",true),Clip("cast",f,"4_Cast"),Clip("under",f,"4_Cast_UH")],
                [new("Q.equip","equip",["Play_Grenadier_Flash_Equip"]),new("Q.cast","cast",["Play_Grenadier_Flash_Cast"],Ends:["Q.equip"]),new("Q.under","under",["Play_Grenadier_Flash_Cast"],Ends:["Q.equip"]),new("Q.fly","",["Play_Grenadier_AbilQ_WindUp"],From:From.Thrown),new("Q.bounce","",["Play_Grenadier_AbilGrenade_Flash_Bounce"],From:From.Place),new("Q.flash","",["Play_Grenadier_AbilQ_Flash_Explo"],Stops:["Play_Grenadier_AbilQ_WindUp"],From:From.Place,Ends:["Q.fly"]),new("Q.cancel","",Ends:["Q.equip"])],
                [Fx("Q.equip","Ability_Q/ps_lightraysGrenade","Held"),Fx("Q.fly","Ability_Q/ps_trail_01",world:true),Fx("Q.flash","Ability_Q/ps_flashbang_explosion",world:true)],[],"",[],"R_WeaponPointSocket");
        }
        if(slot=='E'){
            const string f="Ability_E";string model=M(f,"E_Knife");return new(model,model,-3,[Clip("equip",f,"E_Knife_Equip","E_Knife_Equip"),Clip("equip.hold",f,"E_Knife_Idle_Pose","E_Knife_Idle",true),Clip("cast",f,"E_Knife_Cast","E_Knife_Cast"),Clip("world.idle",f,"E_Knife_Idle_Pose","E_Knife_Activated_Intro",true)],
                [new("E.equip","equip",["Play_Grenadier_AbilE_Equip"]),new("E.cast","cast",["Play_Grenadier_AbilE_Cast"],Ends:["E.equip"]),new("E.fly","",["Play_Grenadier_AbilE_Projectile"],From:From.Thrown),new("E.land","",["Play_Grenadier_AbilE_Knife_Wall_Impact","Play_Grenadier_AbilE_Projectile_Windup"],Stops:["Play_Grenadier_AbilE_Projectile"],From:From.Place,Ends:["E.fly"]),new("E.pulse","",["Play_Grenadier_AbilE_Explosion","Play_Grenadier_AbilE_Knife_Suppression_Start"],From:From.Place,Ends:["E.land"]),new("E.destroy","",["Play_Grenadier_AbilE_Knife_Destroyed"],Stops:["Play_Grenadier_AbilE_Projectile_Windup"],From:From.Place,Ends:["E.land","E.fly"]),new("E.cancel","",Ends:["E.equip"])],
                [Fx("E.equip","Ability_E/ps_blade_01","Held"),Fx("E.fly","Ability_E/ps_knifeTrail",world:true),Fx("E.land","Ability_E/ps_E_attraction1",world:true),Fx("E.land","Ability_E/ps_E_grenadierDecal",world:true),Fx("E.pulse","Ability_E/ps_grenadier_E_explosion_02",world:true),Fx("E.destroy","Ability_E/ps_E_explosionDeactive",world:true)],[],"",[],"R_WeaponPointSocket");
        }
        if(slot=='X'){
            const string f="Ability_X";return new("","",-6,[Overlay("cast",f,"X_Cast","X_Cast_Cosmetic"),Overlay("downed",f,"X_Downed_Intro","X_Downed_Intro_Cosmetic"),Overlay("downed.hold",f,"X_Downed_Idle_Pose","X_Downed_Idle_Cosmetic",true),Overlay("revive",f,"X_Downed_Revive","X_Downed_Revive_Cosmetic")],
                [new("X.cast","cast",["Play_Grenadier_AbilX_Cast"]),new("X.pulse","",["Play_Grenadier_AbilX_Supression_Pulse"],From:From.Place),new("X.last","",["Play_Grenadier_AbilX_Supression_LastPulse"],From:From.Place),new("X.down","downed",["Play_Grenadier_AbilX_PowerDown","Play_Grenadier_AbilX_Downed_Loop_1P"],Ends:["X.cast"]),new("X.revive","revive",["Play_Grenadier_AbilX_Revive"],Stops:["Play_Grenadier_AbilX_Downed_Loop_1P"],Ends:["X.down"]),new("X.death","",["Play_Grenadier_AbilX_SelfDestruct"],Stops:["Play_Grenadier_AbilX_Downed_Loop_1P"],Ends:["X.down"])],
                [Fx("X.cast","Ability_X/ps_x_equip_01","Bone:R_WeaponPoint"),Fx("X.cast","Ability_X/ps_nanogel_L_1P","Bone:L_WeaponPoint"),Fx("X.pulse","Ability_X/ps_x_emp_intro_3P",world:true),Fx("X.last","Ability_X/ps_x_emp_intro_3P",world:true),Fx("X.down","Ability_X/ps_downed_1P1"),Fx("X.revive","Ability_X/ps_reviveGlow"),Fx("X.death","Ability_X/ps_death",world:true)],[],"",[]);
        }
        throw new InvalidDataException("Unknown Grenadier slot");
    }
}