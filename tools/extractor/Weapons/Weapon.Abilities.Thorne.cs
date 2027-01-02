using System.Numerics;
using CUE4Parse.UE4.Objects.Core.Math;
sealed partial class Weapon {
    static AbilitySet Thorne(char slot){
        const string root="/Game/Characters/Thorne/S0/";
        AbilityClip Clip(string name,string folder,string anim,bool loop=false)=>new(name,root+folder+"/1P/Anims/FP_Thorne_S0_"+anim,Repeats:loop);
        AbilityEffect Fx(string action,string name,string point="Camera",bool world=false,double[]? rot=null,float scale=1){
            var q=rot==null?new FRotator(0,0,0).Quaternion():new FRotator(rot[0],rot[1],rot[2]).Quaternion();
            return new(action,ParticleNamed(name),point,Scale:scale,World:world,Rotation:[q.X,q.Y,q.Z,q.W]);
        }
        if(slot=='C')return new("","barrier:"+root+"Ability_E/3P/Models/AB_Thorne_S0_E",0,
            [Clip("equip","Ability_E","E_Equip"),Clip("equip.hold","Ability_E","E_IdlePose",true),Clip("cast","Ability_E","E_Wall_Cast")],
            [new("C.equip","equip",["Play_Thorne_AbilE_Equip"]),new("C.cast","cast",["Play_Thorne_AbilE_Cast"],Ends:["C.equip"]),new("C.preview","",From:From.Thrown),new("C.previewEnd","",From:From.Place,Ends:["C.preview"]),new("C.wall","",["Play_Thorne_AbilE_Erupt"],From:From.Place),new("C.barrier","",From:From.Place),new("C.destroy","",["Play_Thorne_AbilE_WallCrumble"],From:From.Place,Ends:["C.barrier"]),new("C.cancel","",Ends:["C.equip"])],
            [Fx("C.equip","Thorne_E_1P_OrbEquip","Bone:MasterWeapon",rot:[275,-90,0]),Fx("C.cast","Thorne_E_1P_Activate"),Fx("C.preview","VineWall_Projection",world:true),Fx("C.barrier","WallForm_1",world:true),Fx("C.destroy","Thorne_E_Destroyed",world:true)],[],"",[]);
        if(slot=='Q')return new("","",0,[Clip("equip","Ability_4","4_SlowGrenade_Equip"),Clip("equip.hold","Ability_4","4_SlowGrenade_IdlePose",true),Clip("cast","Ability_4","4_SlowGrenade_Activate")],
            [new("Q.equip","equip",["Play_Thorne_Abil4_Equip"]),new("Q.cast","cast",["Play_Thorne_Abil4_Cast"],Ends:["Q.equip"]),new("Q.fly","",From:From.Thrown),new("Q.impact","",From:From.Place,Ends:["Q.fly"]),new("Q.open","",["Play_Thorne_Abil4_Explode"],From:From.Place),new("Q.close","",From:From.Place,Ends:["Q.open"]),new("Q.cancel","",Ends:["Q.equip"])],
            [Fx("Q.equip","Thorne_4_1P_OrbEquip","Bone:MasterWeapon",rot:[110,0,270]),Fx("Q.cast","Thorne_4_1P_Activate"),Fx("Q.fly","Thorne_4_Projectile",world:true),Fx("Q.open","Thorne_4_3P_Impact",world:true),Fx("Q.open","Thorne_4_3P_SlowZone",world:true)],[],"",[]);
        if(slot=='E')return new("","",0,[Clip("equip","Ability_Q","Q_Equip"),Clip("equip.hold","Ability_Q","Q_IdlePose",true),Clip("self","Ability_Q","Q_Self_Cast"),Clip("ally","Ability_Q","Q_Ally_Cast")],
            [new("E.equip","equip",["Play_Thorne_AbilQ_Equip"]),new("E.self","self",["Play_Thorne_AbilQ_Cast_Self"],Ends:["E.equip"]),new("E.ally","ally",["Play_Thorne_AbilQ_Cast_Ally"],Ends:["E.equip"]),new("E.target","",From:From.Thrown),new("E.targetEnd","",From:From.Place,Ends:["E.target"]),new("E.close","",Ends:["E.self","E.ally"]),new("E.cancel","",Ends:["E.equip"])],
            [Fx("E.equip","Thorne_Q_1P_OrbEquip","Bone:MasterWeapon",rot:[270,0,270]),Fx("E.equip","Thorne_Q_1P_OrbEquip_B"),Fx("E.self","Thorne_Q_1P_HealSelf_Activate"),Fx("E.ally","Thorne_Q_1P_HealAlly_Activate"),Fx("E.target","Thorne_Q_3P_BuffAllyHeal",world:true)],[],"",[]);
        if(slot=='X')return new("","cocoon:"+root+"Ability_X/3P/Models/AB_Thorne_S0_X_Body",0,[Clip("equip","Ability_X","X_Resurrect_Equip"),Clip("equip.hold","Ability_X","X_Resurrect_IdlePose",true),Clip("cast","Ability_X","X_Resurrect_Activate")],
            [new("X.equip","equip",["Play_Thorne_AbilX_Equip"]),new("X.cast","cast",Ends:["X.equip"]),new("X.rez","",["Play_Thorne_AbilX_Rez"],From:From.Place),new("X.end","",From:From.Place,Ends:["X.rez"]),new("X.cancel","",Ends:["X.equip"])],
            [Fx("X.equip","Thorne_X_1P_Equip"),Fx("X.equip","Thorne_X_1P_Idle"),Fx("X.cast","Thorne_X_1P_Activate"),Fx("X.rez","Thorne_X_3P_Res",world:true)],[],"",[]);
        throw new InvalidDataException("Unknown Thorne slot");
    }
}