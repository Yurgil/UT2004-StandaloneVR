#pragma once
#include "bridge.h"
#include "weapon.h"
#include "beam.h"
#include "tracer.h"
#include "views.h"
#include <android/log.h>
#define VRLOG(...) __android_log_print(ANDROID_LOG_INFO,"UTGameVR",__VA_ARGS__)
struct UTView {
    VRFrame frame;
    DodgeGate dodge;
    TracerShots<FVector> tracers;
    VehicleMarker marker;
    float markerDepth=0;
    int eye=-1;
    bool inHUD=false, initialized=false, aiming=false;
    int yaw=0;
    bool mounted=false;
    static bool freeSpectator(APlayerController* pc){
        if(pc->Pawn || pc->ViewTarget!=pc || !pc->GetStateFrame())return false;
        for(auto* state=pc->GetStateFrame()->StateNode;state;state=state->GetSuperState()){
            if(!appStricmp(state->GetName(),TEXT("AttractMode")))return false;
            if(!appStricmp(state->GetName(),TEXT("BaseSpectating")))return true;
        }
        return false;
    }
    int seatYaw=0;
    FMatrix seatBasis;
    FRotator seatEye(const VRPose& pose)const{
        auto forward=seatBasis.TransformNormal(vector(pose.forward));
        auto right=seatBasis.TransformNormal(vector(pose.right));
        auto up=seatBasis.TransformNormal(vector(pose.up));
        auto r=forward.Rotation();
        r.Roll=appRound(appAtan2(-right.Z,up.Z)*32768.f/PI);
        return r;
    }
    UMesh* mesh=nullptr;
    WeaponFit fit=weaponFit("");
    FVector modelOrigin, modelTip;
    FVector boltStart, linkMissEnd, linkMissDelta;
    bool boltPending=false, linkMiss=false;
    bool drawingModel=false;
    void placeWeapon(AWeapon* w){
        auto* current=w?w->Mesh:nullptr;
        if(mesh!=current){
            mesh=current;
            fit=weaponFit(mesh?appToAnsi(mesh->GetName()):"");
            if(mesh)VRLOG("first-person %s length %.1f cm scale %.3f",appToAnsi(mesh->GetName()),fit.length,fit.ratio()*.4f);
        }
        float units=.5f;
        auto basis=FRotationMatrix(aim);
        modelTip=grip+basis.TransformNormal(FVector(fit.tip,0,fit.bore)*units);
        FVector fromPivot(fit.muzzleX,fit.muzzleY,fit.muzzleZ);
        modelOrigin=modelTip-basis.TransformNormal(fromPivot*(fit.ratio()*units));
    }
    APlayerController* player=nullptr;
    APawn* pawn=nullptr;
    FVector origin, base, muzzle, grip, hit, camera, eyePosition[2];
    ViewLens lenses[2]{},coverage{};
    float reticleDepth=0, labelDepth=0;
    bool sky=false;
    TArray<FLOAT>* nameDepths=nullptr;
    void rememberName(INT index,float depth){
        if(!nameDepths)return;
        if(index>=nameDepths->Num())nameDepths->AddZeroed(index+1-nameDepths->Num());
        (*nameDepths)(index)=depth;
    }
    float nameDepth(INT index)const{
        return nameDepths && index<nameDepths->Num()?(*nameDepths)(index):0.f;
    }
    FRotator aim, cameraRot;
    static FVector vector(const float* v){return FVector(v[0],v[1],v[2]);}
    static FRotator rotation(const VRPose& p){
        auto r=vector(p.forward).Rotation();
        r.Roll=appRound(appAtan2(-p.right[2],p.up[2])*32768.f/PI);
        return r;
    }
    FVector offset(const float* v)const{
        return FRotationMatrix(FRotator(0,yaw,0)).TransformNormal((vector(v)-origin)*50.f);
    }
    FVector safeLocation(FVector start,FVector target,float pad){
        FCheckResult wall(1.f);
        if(!pawn->GetLevel()->SingleLineCheck(wall,pawn,target,start,TRACE_World,FVector(pad,pad,pad)))
            return start+(target-start)*Max(0.f,wall.Time-0.025f);
        return target;
    }
    void prepare(APlayerController* pc,const FVector& location,const FRotator& rot,bool riding){
        bool changedSeat=mounted!=riding || player!=pc || pawn!=pc->Pawn;
        bool leaving=mounted && !riding;
        mounted=riding;
        if(player!=pc || pawn!=pc->Pawn || frame.recenter)dodge={};
        if(!frame.tracked || pawn!=pc->Pawn || !pc->Pawn || !pc->Pawn->Weapon || mesh!=pc->Pawn->Weapon->Mesh)
            linkMiss=false;
        boltPending=false;
        player=pc; pawn=pc->Pawn;
        if(mounted){
            // Preserve UE's camera bone, orbit, obstruction test and vehicle-specific
            // view. Apply the same rigid transform to IPD, room motion and gaze.
            if(changedSeat || frame.recenter || !initialized){
                origin=(vector(frame.eyes[0].pose.position)+vector(frame.eyes[1].pose.position))*.5f;
                seatYaw=rotation(frame.eyes[0].pose).Yaw;
                initialized=true;
            }
            FRotator seatRotation=rot;
            seatRotation.Roll=0;
            seatBasis=FRotationMatrix(FRotator(0,-seatYaw,0))*FRotationMatrix(seatRotation);
            hit=location+seatRotation.Vector()*10000.f;
        }else if(frame.recenter || !initialized || leaving){
            origin=(vector(frame.eyes[0].pose.position)+vector(frame.eyes[1].pose.position))*.5f;
            yaw=(initialized?cameraRot.Yaw:rot.Yaw)-rotation(frame.eyes[0].pose).Yaw;
            initialized=true;
        }
        if(!mounted && frame.turn!=0){
            // Turn around the current head, not around the origin of the play area.
            FVector center=(vector(frame.eyes[0].pose.position)+vector(frame.eyes[1].pose.position))*.5f;
            int delta=appRound(frame.turn*65536.f/360.f);
            origin=center-FRotationMatrix(FRotator(0,-delta,0)).TransformNormal(center-origin);
            yaw=(yaw+delta)&65535;
        }
        base=location;
        if(!mounted && pawn && pawn->Health>0 && !pc->bBehindView)
            base=pawn->Location+FVector(0,0,pawn->BaseEyeHeight);
        for(int i=0;i<2;++i){
            const float* pos=frame.eyes[i].pose.position;
            eyePosition[i]=base+(mounted?seatBasis.TransformNormal((vector(pos)-origin)*50.f):offset(pos));
        }
        if(pawn && pawn->Health>0){
            FVector middle=(eyePosition[0]+eyePosition[1])*.5f;
            FVector adjustment=safeLocation(base,middle,3.f)-middle;
            eyePosition[0]+=adjustment;
            eyePosition[1]+=adjustment;
        }
        aiming=!mounted && frame.tracked && pawn && pawn->Health>0 && !pc->bBehindView;
        if(!aiming){mesh=nullptr;dodge={};}
        if(aiming){
            aim=rotation(frame.weapon); aim.Yaw+=yaw;
            grip=safeLocation(base,base+offset(frame.weapon.position),1.f);
            FVector front=aim.Vector();
            placeWeapon(pawn->Weapon);
            auto desired=modelTip;
            muzzle=safeLocation(base,safeLocation(grip,desired,1.5f),1.5f);
            hit=muzzle+front*10000.f;
            FCheckResult impact(1.f);
            if(!pawn->GetLevel()->SingleLineCheck(impact,pawn,hit,muzzle,TRACE_ProjTargets))hit=impact.Location;
            pc->Rotation=FRotator(aim.Pitch,aim.Yaw,0);
        }
    }
    void selectEye(int i){
        eye=i;
        const auto& p=frame.eyes[i].pose;
        if(mounted)cameraRot=seatEye(p);
        else {cameraRot=rotation(p); cameraRot.Yaw+=yaw;}
        camera=eyePosition[i];
        if(frame.multiview){
            camera=(eyePosition[0]+eyePosition[1])*.5f;
            coverage=ViewLens::coverage(frame.eyes[0],frame.eyes[1]);
            FInverseRotationMatrix inv(cameraRot);
            for(int j=0;j<2;++j){
                FVector d=inv.TransformNormal(eyePosition[j]-camera);
                lenses[j].set(frame.eyes[j],d.Y,d.Z,d.X);
            }
        }
    }
    void projection(FMatrix& m)const{
        if(frame.multiview){
            // Only used for CPU culling, scene queries and the crosshair.
            coverage.perspective(m.M);
            return;
        }
        auto f=frame.eyes[eye];
        m.M[0][0]=2.f/(f.right-f.left);
        m.M[1][1]=2.f/(f.top-f.bottom);
        m.M[2][0]=-(f.right+f.left)/(f.right-f.left);
        m.M[2][1]=-(f.top+f.bottom)/(f.top-f.bottom);
    }
    void projections(const FMatrix& center,FMatrix pair[2])const{
        for(int i=0;i<2;++i){
            pair[i]=center;
            const auto& l=lenses[i];
            auto& m=pair[i].M;
            if(center.M[2][3]!=0 && center.M[3][3]==0){
                l.perspective(m,sky);
            }else if(labelDepth>0){
                l.label(m,coverage,labelDepth);
            }else if(reticleDepth>0){
                // Project only the marker centre. Its pixel diameter stays constant.
                auto d=FInverseRotationMatrix(cameraRot).TransformNormal(hit-camera);
                l.marker(m,coverage,d.Y,d.Z,reticleDepth);
            }else if(inHUD){
                float depth=markerDepth>1.f?markerDepth:100.f;
                l.canvas(m,-l.x/depth,-l.y/depth);
            }
        }
    }
    FMatrix hud(const FMatrix& canvas)const{
        if(!inHUD || eye<0 || reticleDepth>0)return canvas;
        if(frame.multiview)return canvas*FScaleMatrix(FVector(.59f,.47f,1));
        FMatrix p=FMatrix::Identity; projection(p);
        float x=(eye==0?1.f:-1.f)*0.016f;
        return canvas*FScaleMatrix(FVector(.59f*p.M[0][0],.47f*p.M[1][1],1))*
            FTranslationMatrix(FVector(p.M[2][0]+x*p.M[0][0],p.M[2][1],0));
    }
    void reticle(FPlayerSceneNode& scene,UViewport* viewport){
        if(!mounted && (!aiming || !pawn->Weapon))return;
        FPlane point=scene.WorldToScreen.TransformFPlane(FPlane(hit,1));
        if(point.W<=1.f)return;
        float x=(1.f+point.X/point.W)*.5f*viewport->SizeX;
        float y=(1.f-point.Y/point.W)*.5f*viewport->SizeY;
        FCanvasUtil mark(&viewport->RenderTarget,viewport->RI);
        mark.DrawPoint(x-3,y-3,x+3,y+3,0,FColor(12,10,8));
        mark.DrawPoint(x-2,y-2,x+2,y+2,0,FColor(255,202,50));
        if(frame.multiview){
            reticleDepth=point.W;
            mark.Flush();
            reticleDepth=0;
        }
    }
    bool localShot(AActor* actor,UObject* caller)const{
        if(!aiming || !pawn || !actor)return false;
        if(actor!=pawn && actor!=player && actor->Instigator!=pawn)return false;
        UWeaponFire* fire=Cast<UWeaponFire>(caller);
        return (fire && fire->Instigator==pawn) || (caller==pawn->Weapon) || actor==pawn->Weapon;
    }
    bool localFlash(const AActor* actor)const{
        if(!aiming || !pawn || !pawn->Weapon || !actor)return false;
        if(actor->Instigator==pawn && !strcmp(fit.mesh,"ShieldGun_1st") &&
           (!appStricmp(actor->GetClass()->GetName(),TEXT("ShieldEffect")) ||
            !appStricmp(actor->GetClass()->GetName(),TEXT("ShieldCharge"))))return true;
        for(auto* mode:pawn->Weapon->FireMode)
            if(mode && (actor==mode->FlashEmitter || actor==mode->SmokeEmitter))return true;
        return false;
    }
    FVector flashPosition(const AActor* actor){
        if(strcmp(fit.mesh,"AssaultRifle"))return muzzle;
        auto* weapon=pawn->Weapon;
        auto* alt=weapon->FireMode[1];
        bool grenade=alt && (actor==alt->FlashEmitter || actor==alt->SmokeEmitter);
        return rifleMuzzle(grenade,weapon->DrawScale3D.Y<0);
    }
    FVector rifleMuzzle(bool grenade,bool mirrored){
        if(!grenade && !mirrored)return muzzle;
        // Bone_Flash b sits 4.1 cm back and 4.9 cm below a at calibration scale.
        float k=grenade?.5f*fit.ratio():0.f;
        auto basis=FRotationMatrix(aim);
        auto side=basis.TransformNormal(FVector(0,mirrored?-17.f:0,0));
        auto barrel=modelTip+side+basis.TransformNormal(FVector(-4.1f*k,0,-4.9f*k));
        auto hand=mirrored?safeLocation(base,grip+side,1.f):grip;
        return safeLocation(base,safeLocation(hand,barrel,1.5f),1.5f);
    }
    bool minigunTracer(const AActor* actor)const{
        return aiming && actor && actor->Instigator==pawn && pawn && pawn->Weapon &&
            pawn->Weapon->Mesh==mesh && !strcmp(fit.mesh,"Minigun_1st") &&
            !appStricmp(actor->GetClass()->GetName(),TEXT("NewTracer"));
    }
    UTBeam localBeam(const AActor* emitter)const{
        if(!aiming || !pawn || !emitter || emitter->Instigator!=pawn ||
           !emitter->IsA(AxEmitter::StaticClass()))return UTBeam::Other;
        const UTBeam beam=beamKind(appToAnsi(emitter->GetClass()->GetName()));
        if(beam==UTBeam::Painter)
            return pawn->Weapon && pawn->Weapon->Mesh==mesh &&
                (!strcmp(fit.mesh,"Painter_1st") || !strcmp(fit.mesh,"TargetPainter"))?beam:UTBeam::Other;
        if(continuousBeam(beam)){
            // Link can use either generation of first-person mesh. A fading
            // beam must not move onto another weapon after a switch.
            const auto* gun=pawn->Weapon;
            const auto* fire=gun?gun->FireMode[1]:nullptr;
            if(!fire || gun->Mesh!=mesh || appStricmp(fire->GetClass()->GetName(),TEXT("LinkFire")))
                return UTBeam::Other;
        }
        return beam;
    }
};
extern UTView utVR;

// One scene may recursively render a sky, a portal, or both. Pop the flag
// before the parent's first draw after the child restores the RI state.
struct UTSkyScope {
    bool previous=utVR.sky;
    explicit UTSkyScope(bool isSky){utVR.sky=previous || isSky;}
    ~UTSkyScope(){utVR.sky=previous;}
};

// PlayerController draws names later than APawn draws the icons. Keep depth
// alongside the temporary name queue without changing its script-visible ABI.
struct UTNameQueue {
    TArray<FLOAT> depths;
    TArray<FLOAT>* previous=utVR.nameDepths;
    UTNameQueue(){
        utVR.nameDepths=utVR.eye>=0 && utVR.frame.multiview?&depths:nullptr;
    }
    ~UTNameQueue(){utVR.nameDepths=previous;}
};
struct UTLabelScope {
    UCanvas* canvas;
    float previous=utVR.labelDepth;
    void flush(){if(canvas->pCanvasUtil)canvas->pCanvasUtil->Flush();}
    UTLabelScope(UCanvas* c,float depth)
        :canvas(utVR.eye>=0 && utVR.frame.multiview && depth>0.f ? c : nullptr){
        if(canvas){flush();utVR.labelDepth=depth;}
    }
    ~UTLabelScope(){
        if(canvas){flush();utVR.labelDepth=previous;}
    }
};
