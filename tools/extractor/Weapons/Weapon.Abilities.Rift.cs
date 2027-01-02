sealed partial class Weapon {
    static AbilitySet Rift(char slot){
        const string root="/Game/Characters/Rift/S0/";
        string F(string f,string a)=>root+f+"/1P/Anims/FP_Rift_S0_"+a;
        AbilityClip Clip(string n,string f,string a,bool loop=false)=>new(n,F(f,a),Repeats:loop);
        AbilityEffect Fx(string n,string file,string bone="Camera",bool world=false)=>new(n,"?"+file,bone,World:world);
        if(slot=='C'){
            const string f="Ability_4";
            return new("","",-6,[Clip("cast",f,"4_BlackHole_Cast")],
                [new("C.cast","cast",["Play_Rift_AbilC_Cast"]),new("C.windup","",["Play_Rift_AbilC_StartForm","Play_Rift_AbilC_RampUp","Play_Rift_AbilC_RampUp_Loop"],From:From.Place),new("C.burst","",["Play_Rift_AbilC_Explode"],Stops:["Play_Rift_AbilC_RampUp_Loop"],From:From.Place,Ends:["C.windup"])],
                [Fx("C.cast","C_Cast_1p"),Fx("C.windup","C_Trap_Real",world:true),Fx("C.windup","Rift_C_Warning",world:true)],[],"",[]);
        }
        if(slot=='Q'){
            const string f="Ability_Q";
            return new("","",-6,[Clip("cast",f,"Q_Concuss_Cast")],
                [new("Q.cast","cast",["Play_Rift_AbilQ_Cast"]),new("Q.windup","",["Play_Rift_AbilQ_StartForm","Play_Rift_AbilQ_RampUp"],From:From.Place),new("Q.burst","",["Play_Rift_AbilQ_Fire"],Stops:["Play_Rift_AbilQ_RampUp"],From:From.Place,Ends:["Q.windup"])],
                [Fx("Q.cast","Q_cast_1p_01"),Fx("Q.windup","Q_Concuss_Windup_1point25",world:true),Fx("Q.burst","Q_Concuss_Snap",world:true)],[],"",[]);
        }
        if(slot=='E'){
            const string f="Ability_E";
            return new("","",-6,[Clip("cast",f,"E_Smoke_Cast")],
                [new("E.cast","cast",["Play_Rift_AbilE_Cast"]),new("E.open","",["Play_Rift_AbilE_StartForm","Play_Rift_AbilE_Loop"],From:From.Place),new("E.close","",["Play_Rift_AbilE_End"],Stops:["Play_Rift_AbilE_Loop"],From:From.Place,Ends:["E.open"]),new("E.fake","",["Play_Rift_AbilE_StartForm","Play_Rift_AbilE_Loop"],From:From.Place),new("E.fakeClose","",["Play_Rift_AbilE_End_Fake"],Stops:["Play_Rift_AbilE_Loop"],From:From.Place,Ends:["E.fake"])],
                [Fx("E.cast","E_Cast2_1p"),Fx("E.open","Nebula",world:true),Fx("E.close","Nebula_Outro",world:true),Fx("E.fake","Nebula",world:true),Fx("E.fakeClose","Nebula_Outro",world:true)],[],"",[]);
        }
        if(slot=='X'){
            const string f="Ability_X";
            return new("","",-6,[Clip("equip",f,"X_AstroForm_Equip"),Clip("equip.hold",f,"X_AstroForm_IdlePose",true),Clip("place",f,"X_AstroForm_Cast_v02"),Clip("exit",f,"X_AstroForm_Unequip"),Clip("wallEquip",f,"X_Wall_Equip"),Clip("wallEquip.hold",f,"X_Wall_IdlePose",true),Clip("wallCast",f,"X_Wall_Cast")],
                [new("X.enter","equip",["Play_Rift_AbilX_Equip","Play_Rift_AbilX_Astral"]),new("X.exit","exit",Stops:["Play_Rift_AbilX_Astral"],Ends:["X.enter","X.preview","X.wallEquip"]),new("X.place","place",["Play_Rift_AbilX_Cast_Tear_1P"]),new("X.star","",["Play_Rift_AbilX_Tear_Spawn"],From:From.Place),new("X.starReady","",["Play_Rift_AbilX_Tear_Idle_3P"],From:From.Place,Ends:["X.star"]),new("X.starEnd","",["Play_Rift_AbilX_Tear_Deactivate"],Stops:["Play_Rift_AbilX_Tear_Idle_3P"],From:From.Place,Ends:["X.star","X.starReady"]),new("X.recall","",From:From.Place),new("X.preview","",From:From.Thrown),new("X.previewEnd","",From:From.Place,Ends:["X.preview"]),new("X.wallEquip","wallEquip",Ends:["X.preview"]),new("X.wallCancel","equip.hold",Ends:["X.wallEquip"]),new("X.pivot"),new("X.wallCast","wallCast",["Play_Rift_AbilX_Wall_Cast"],Ends:["X.wallEquip"]),new("X.wall","",["Play_Rift_AbilX_Wall_Global_Spawn","Play_Rift_AbilX_Wall_Global_Form","Play_Rift_AbilX_Wall_Global_Loop"],From:From.Thrown),new("X.wallEnd","",["Play_Rift_AbilX_Wall_Global_End"],Stops:["Play_Rift_AbilX_Wall_Global_Loop"],From:From.Place,Ends:["X.wall"])],
                [Fx("X.enter","Rift_Smoke_ShadowWorldScreenCoverTemp_Fast"),Fx("X.place","X_Cast_Tear_1p"),Fx("X.star","Tear_InactiveToActive",world:true),Fx("X.starReady","Star_Idle",world:true),Fx("X.starEnd","Tear_ActiveToDeactive",world:true),Fx("X.recall","Star_Recover_Preround",world:true),Fx("X.preview","Rift_X_Marker_Selected",world:true),Fx("X.wallCast","X_Channel_Pop_Ult"),Fx("X.wall","X_Wall",world:true)],[],"",[]);
        }
        throw new InvalidDataException("Unknown Rift slot");
    }
}