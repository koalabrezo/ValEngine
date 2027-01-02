using System.Numerics;
sealed partial class Weapon {
    // WallMesh on the original Phoenix_Q_FlameWallManager is generated along its projectile path.
    // This is one authored 125-uu spline section with two subdivisions, height 675, and the original material.
    void WriteFlameWall(BinaryWriter w,string material,bool gas=false){
        w.Write(1);w.Write(1);Text(w,"Root");w.Write(-1);Write(w,new Pose(Quaternion.Identity,Vector3.Zero,Vector3.One));
        for(int i=0;i<16;i++)w.Write(i%5==0?1f:0f);
        // MaskedSideOffset=75 on the original WallMesh. The two sides and two end sections form its visible volume.
        float length=gas?200:125, height=gas?1000:675;
        var quads=new List<(Vector3 a,Vector3 b,Vector3 n)> {
            (new(-3,-75,0),new(length+3,-75,0),new(0,-1,0)),(new(length+3,75,0),new(-3,75,0),new(0,1,0))
            };
        if(gas){quads.Add((new(-3,75,0),new(-3,-75,0),new(-1,0,0)));quads.Add((new(length+3,-75,0),new(length+3,75,0),new(1,0,0)));}
        w.Write(quads.Count*9);w.Write(quads.Count*48);w.Write(1);
        foreach(var (a,b,n) in quads)for(int z=0;z<3;z++)for(int x=0;x<3;x++){
            var pos=Vector3.Lerp(a,b,x*.5f)+new Vector3(0,0,z*height*.5f);
            foreach(float f in new[]{pos.X,pos.Y,pos.Z,n.X,n.Y,n.Z,x*.5f,1-z*.5f})w.Write(f);
            w.Write(0);w.Write(1f);w.Write(0f);w.Write(0f);w.Write(0f);
        }
        foreach(var (a,b,n) in quads)for(int z=0;z<3;z++)for(int x=0;x<3;x++){
            var tangent=Vector3.Normalize(b-a);
            foreach(float f in new[]{tangent.X,tangent.Y,tangent.Z,n.X,n.Y,n.Z,1})w.Write(f);
            for(int i=0;i<4;i++){w.Write(x*.5f);w.Write(1-z*.5f);}w.Write(uint.MaxValue);
        }
        for(int m=0;m<quads.Count;m++)for(int z=0;z<2;z++)for(int x=0;x<2;x++){
            int a=m*9+z*3+x,b=a+1,c=a+3,d=c+1;foreach(int i in new[]{a,c,b,b,c,d,b,c,a,d,c,b})w.Write((uint)i);
        }
        int T(string name)=>mats.Tex(game.LoadPackageObject<CUE4Parse.UE4.Assets.Exports.Texture.UTexture2D>(name));
        if(gas){
            const string v="/Game/Characters/Pandemic/S0/VFX/Textures/";
            w.Write(allReady.Count);
            allReady.Add(new Material("Pandemic.ScreenWall",Mode.Opaque,T(v+"smoke_pan"),T(v+"wall_smoke_mask"),T(v+"Smoke_Dissolve_mask"),.02625f,.35f,.10459f){Color2=T(v+"wall_mask_3"),Options=32});paints.Add(null);
            allReady.Add(new Material("Pandemic.PitWall",Mode.Opaque,T(v+"PandemicTearAway_Dome"),T(v+"PandemicTearAway_Alt_TFX"),T(v+"Smoke_Dissolve_mask"),.006899f,.07f,.046425f){Color2=T(v+"wall_mask_3"),Options=32});
        }else{
            const string tex="/Game/Characters/Phoenix/S0/VFX/Textures/";
            int smoke=T(tex+"smoke_pan"),light=T(tex+"smoke_lightmask"),mask=T(tex+"Wall_dissolve_mask"),flame=T(tex+"bottom_wall_flames");
            w.Write(allReady.Count);
            allReady.Add(new Material(material,Mode.Opaque,smoke,light,mask,.75f,.17096f,.15f){Color2=flame,Options=32});
        }
        paints.Add(null);w.Write(0);w.Write(quads.Count*48);
    }
    static AbilitySet Phoenix(char slot){
        const string root="/Game/Characters/Phoenix/S0/";
        AbilityClip Clip(string name,string folder,string anim,bool loop=false,float rate=1)=>new(name,root+folder+"/1P/Anims/FP_Phoenix_S0_"+anim,Rate:rate,Repeats:loop);
        AbilityEffect Fx(string action,string name,string point="Camera",bool world=false,double[]? offset=null,float scale=1)=>new(action,ParticleNamed(name),point,World:world,Offset:offset,Scale:scale);
        if(slot=='C')return new("","wall:"+root+"VFX/Ability_C/Phoenix_Q_wallnew_Inst_Opaque",0,
            [Clip("equip","Ability_Q","Q_Wall_Equip"),Clip("equip.hold","Ability_Q","Q_Wall_IdlePose",true),Clip("fire","Ability_Q","Q_Wall_Fire")],
            [new("C.equip","equip",["Play_Phoenix_AbilQ_Equip"]),new("C.fire","fire",Ends:["C.equip","C.wire"]),new("C.lead","",["Play_Phoenix_AbilQ_Projectile"],From:From.Thrown),new("C.wall","",["Play_Phoenix_AbilQ_WallLoop"],From:From.Place,Stops:["Play_Phoenix_AbilQ_Projectile"],Ends:["C.lead"]),
             new("C.segment","",From:From.Place),new("C.segmentEnd","",From:From.Place,Ends:["C.segment"]),new("C.close","",["Play_Phoenix_AbilQ_WallDecay"],Stops:["Play_Phoenix_AbilQ_WallLoop"],From:From.Place,Ends:["C.wall","C.segment"]),new("C.cancel","",Ends:["C.equip","C.wire"]),new("C.wire","",From:From.Place)],
            [Fx("C.equip","WallEquipFlame","Camera",offset:[50,0,0]),Fx("C.equip","Phoenix_Q_1p_Idle","Bone:L_Hand"),Fx("C.equip","Phoenix_Q_1p_IdlleScreen","Camera"),Fx("C.lead","Phoenix_Q_ProjLeadHead",world:true),Fx("C.wire","Phoenix_Q_ProjLead",world:true),Fx("C.segment","Phoenix_Q_3p_GroundLoop",world:true),Fx("C.segmentEnd","Phoenix_Q_3p_GroundExit",world:true)],[],"",[]);
        if(slot=='Q')return new("","",0,
            [Clip("equip","Ability_E","E_FlashBang_Equip",rate:.67f),Clip("equip.hold","Ability_E","E_FlashBang_Idle",true),Clip("left","Ability_E","E_FlashBang_ThrowLeft"),Clip("right","Ability_E","E_FlashBang_ThrowRight")],
            [new("Q.equip","equip",["Play_Phoenix_AbilE_Equip"]),new("Q.left","left",Ends:["Q.equip"]),new("Q.right","right",Ends:["Q.equip"]),
             new("Q.fly","",["Play_Phoenix_AbilE_Projectile"],From:From.Thrown),new("Q.pre","",["Play_Phoenix_AbilE_BuildFlash"],From:From.Thrown),
             new("Q.flash","",["Play_Phoenix_AbilE_FlashWorld"],From:From.Place,Ends:["Q.fly","Q.pre"]),new("Q.blinded","",["Play_Phoenix_AbilE_FlashPlayer"]),new("Q.cancel","",Ends:["Q.equip"])],
            [Fx("Q.equip","Phoenix_E_1p_FlashSnap","Socket:R_WeaponPointSocket"),Fx("Q.equip","Phoenix_E_1p_FlashSnap_B"),Fx("Q.fly","Phoenix_E_3p_FlashProj",world:true),Fx("Q.flash","Phoenix_E_3p_FlashExplode",world:true)],[],"",[]);
        if(slot=='E')return new("","",0,
            [Clip("equip","Ability_4","4_FireBomb_Equip"),Clip("equip.hold","Ability_4","4_FireBomb_Pose",true),new("throw","?FP_Core_Grenade_OverhandThrow"),new("under","?FP_Core_Grenade_UnderhandThrow")],
            [new("E.equip","equip",["Play_Phoenix_Abil4_Equip"]),new("E.throw","throw",["Play_Phoenix_Abil4_Cast"],Ends:["E.equip"]),new("E.under","under",["Play_Phoenix_Abil4_Cast"],Ends:["E.equip"]),
             new("E.fly","",["Play_Phoenix_Abil4_Projectile"],From:From.Thrown),new("E.bounce","",["Play_Phoenix_Abil4_Bounce"],From:From.Place),new("E.drop","",From:From.Thrown),new("E.impact","",From:From.Place,Ends:["E.fly"]),new("E.open","",["Play_Phoenix_Abil4_Explode","Play_Phoenix_Abil4_Loop","Play_Phoenix_Abil4_Edge"],From:From.Place,Ends:["E.fly"]),new("E.close","",["Play_Phoenix_Abil4_ZoneDecay"],Stops:["Play_Phoenix_Abil4_Loop","Play_Phoenix_Abil4_Edge"],From:From.Place,Ends:["E.open"]),new("E.cancel","",Ends:["E.equip"])],
            [Fx("E.equip","Phoenix_4_1p_Fireball","Socket:R_Hand_VFX_Socket"),Fx("E.equip","Phoenix_E_1p_Ember","Bone:root"),Fx("E.fly","Phoenix_4_3p_FireballTrail",world:true),Fx("E.open","Phoenix_4_3p_Explosion",world:true),Fx("E.open","Phoenix_4_FireGround",world:true),Fx("E.open","ps_solarDecal",world:true)],[],"",[]);
        if(slot=='X')return new("","",0,
            [Clip("equip","Ability_X","X_Equip"),new("return",root+"Ability_X/3P/Anims/TP_Phoenix_S0_X_Outro")],
            [new("X.equip","equip",["Play_Phoenix_AbilX_Cast"]),new("X.marker","",["Play_Phoenix_AbilX_LoopAtLocation"],From:From.Place),new("X.active","",Ends:["X.equip"]),
             new("X.timeout","",["Play_Phoenix_AbilX_FormDecay"],Ends:["X.active"]),new("X.death","",["Play_Phoenix_AbilX_FormDecay"],Ends:["X.active"]),
             new("X.return","return"),new("X.reform","",["Play_Phoenix_AbilX_FormReturn"],Stops:["Play_Phoenix_AbilX_LoopAtLocation"],From:From.Place,Ends:["X.marker"]),
             new("X.end","",Ends:["X.active"])],
            [Fx("X.equip","Phoenix_X_1p_HandVFX","Bone:L_Hand"),Fx("X.equip","Phoenix_X_1p_HandRVFX","Bone:R_Hand"),Fx("X.active","VFX_Phoenix_X_ActiveHUD","Camera"),Fx("X.marker","Phoenix_X_3p_Marker",world:true),Fx("X.death","Phoenix_X_3p_AvatarDeath"),Fx("X.timeout","Phoenix_X_3p_AvatarTimeOut"),Fx("X.reform","Phoenix_X_3p_Return",world:true)],[],"",[]);
        throw new InvalidDataException("Unknown Phoenix ability slot");
    }
}
