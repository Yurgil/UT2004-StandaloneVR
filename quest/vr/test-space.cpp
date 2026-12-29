#include "space.h"
#include "weapon.h"
#include "views.h"
#include "tests/combat.h"
#include <cassert>
#include <initializer_list>
#include <cstdio>
struct Pose { struct {float x,y,z,w;} orientation; struct {float x,y,z;} position; };
static void near(float a,float b){assert(std::abs(a-b)<.00001f);}
static float dot(const float* a,const float* b){return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];}
static void testRamp(){
    assert(DisplayRamp::from(.5f,.5f,1.f).identity());
    assert(DisplayRamp::from(.5f,.5f,0.f).identity());
    assert(DisplayRamp::from(.5f,NAN,1.f).identity());
    // Compare the shader coefficients with the D3DDrv 16-bit gamma table,
    // including the original 32768 bias constant and saturation at both ends.
    for(float b:{0.f,.3f,.5f,.8f,1.f})for(float c:{0.f,.5f,.7f,2.f})
        for(float g:{.5f,.8f,1.f,1.7f,2.5f}){
            auto ramp=DisplayRamp::from(b,c,g);
            for(int i=0;i<256;++i){
                float x=i/255.f;
                float expected=(c+.5f)*std::pow(x,1.f/g)*65535.f+
                    (b-.5f)*32768.f-c*32768.f+16384.f;
                float actual=ramp.gain*std::pow(x,ramp.exponent)+ramp.bias;
                auto clip=[](float v){return std::fmin(1.f,std::fmax(0.f,v));};
                assert(std::fabs(clip(actual)-clip(std::round(expected)/65535.f))<1.f/65535);
            }
        }
}
static void testCombat(){
    VRFrame frame{};
    frame.eyes[0].pose=frame.eyes[1].pose=utPose(Pose{{.6f,0,0,.8f},{0,1.6f,0}});
    frame.eyes[0].pose.position[1]=-.032f;
    frame.eyes[1].pose.position[1]=.032f;
    int buttons=0;
    for(int i=0;i<540;i++){
        int mask=combatInput(frame,i/72.f);
        assert((mask&(mask-1))==0);
        buttons|=mask;
        auto& p=frame.weapon;
        near(dot(p.forward,p.forward),1);
        near(dot(p.right,p.right),1);
        near(dot(p.up,p.up),1);
        near(dot(p.forward,p.right),0);
        near(dot(p.forward,p.up),0);
        near(dot(p.right,p.up),0);
        near(p.position[0],.39f);near(p.position[1],.16f);
        assert(p.forward[2]<.03f && p.forward[2]>-.16f);
        near(frame.eyes[0].pose.forward[2],.96f);
    }
    assert(buttons==(MenuControls::A|MenuControls::Trigger|MenuControls::Alt|MenuControls::WheelDown));
    assert(!combatInput(frame,0) && !combatInput(frame,7.49f));
}
int main(){
    testRamp();
    testCombat();
    auto p=utPose(Pose{{0,0,0,1},{.2f,.4f,-.9f}});
    near(p.position[0],.9f);near(p.position[1],.2f);near(p.position[2],.4f);
    near(p.forward[0],1);near(p.right[1],1);near(p.up[2],1);
    float h=std::sqrt(.5f);
    near(utPose(Pose{{0,-h,0,h},{}}).forward[1],1);
    near(utPose(Pose{{h,0,0,h},{}}).forward[2],1);
    near(utPose(Pose{{0,0,-h,h},{}}).right[2],-1);
    for(int i=0;i<360;i++){
        float t=i*3.14159265f/360;
        float f=std::sin(t)/std::sqrt(3.f);
        Pose a={{f,f,f,std::cos(t)},{}};
        auto axes=utPose(a);
        near(dot(axes.forward,axes.forward),1);near(dot(axes.right,axes.right),1);near(dot(axes.up,axes.up),1);
        near(dot(axes.forward,axes.right),0);near(dot(axes.forward,axes.up),0);near(dot(axes.up,axes.right),0);
        const float ipd=.0672f;
        a.position={axes.right[1]*ipd,axes.right[2]*ipd,-axes.right[0]*ipd};
        near(dot(utPose(a).position,axes.right),ipd);
    }
    VREye pair[2]={{{},-1.376f,.839f,-1.428f,.966f},{{},-.839f,1.353f,-1.411f,.971f}};
    ViewLens shared=ViewLens::coverage(pair[0],pair[1]);
    near(-1.376f*shared.sx+shared.ox,-1);
    near(1.353f*shared.sx+shared.ox,1);
    near(-1.428f*shared.sy+shared.oy,-1);
    near(.971f*shared.sy+shared.oy,1);
    for(int i=0;i<2;++i){
        const auto& eye=pair[i];
        ViewLens l;
        l.set(eye,i?1.68f:-1.68f,.02f,-.03f);
        float projection[4][4]={{1},{0,1},{0,0,1.001f,1},{0,0,-1.5f,0}};
        shared.perspective(projection);
        l.perspective(projection);
        // Compare layered vertex positions with two independent eye cameras.
        for(float z=2;z<10000;z*=1.3f){
            for(float x=-1;x<=1;x+=.25f){
                float y=x*.75f;
                float depth=z+projection[3][3];
                near(depth,z-l.z);
                near((projection[0][0]*x+projection[2][0]*z+projection[3][0])/depth,
                    2*((x-l.x)/depth-eye.left)/(eye.right-eye.left)-1);
                near((projection[1][1]*y+projection[2][1]*z+projection[3][1])/depth,
                    2*((y-l.y)/depth-eye.bottom)/(eye.top-eye.bottom)-1);
                near((projection[2][2]*z+projection[3][2])/depth,1.001f-1.5f/depth);
                float marker[4][4]={};
                l.marker(marker,shared,x,y,z);
                near(shared.sx*x/z+shared.ox+marker[3][0],l.sx*(x-l.x)/depth+l.ox);
                near(shared.sy*y/z+shared.oy+marker[3][1],l.sy*(y-l.y)/depth+l.oy);
            }
            // Each frustum's corner translated by the eye offset must be
            // inside the CPU volume padded by half the measured IPD.
            float pad=std::sqrt(l.x*l.x+l.y*l.y+l.z*l.z);
            for(float side : {eye.left,eye.right}){
                float q=(side*z+l.x)*shared.sx+shared.ox*(z+l.z);
                float dz=shared.ox-(q>0?1.f:-1.f);
                assert(std::abs(q)<=z+l.z+pad*std::sqrt(dz*dz+shared.sx*shared.sx));
            }
            for(float side : {eye.bottom,eye.top}){
                float q=(side*z+l.y)*shared.sy+shared.oy*(z+l.z);
                float dz=shared.oy-(q>0?1.f:-1.f);
                assert(std::abs(q)<=z+l.z+pad*std::sqrt(dz*dz+shared.sy*shared.sy));
            }
        }
        float hud[4][4]={{.59f},{0,.47f},{0,0,1},{0,0,0,1}};
        l.canvas(hud,-l.x/100,-l.y/100);
        near(hud[3][0],l.ox-l.x*l.sx/100);
        near(hud[3][1],l.oy-l.y*l.sy/100);
        near(hud[0][0],.59f*l.sx);
    }
    static_assert(sizeof(stockWeapons)/sizeof(WeaponFit)==17);
    struct Vertex { float X,Y,Z; };
    for(int i=-8;i<=8;++i){
        Vertex lo={i*3.f,-5.f,2.f},hi={lo.X+9.f,4.f,48.f};
        DecorationBounds bounds(lo,hi);
        for(int k=-20;k<=20;++k){
            Vertex scale={k*.2f,1.5f-k*.05f,k*-.12f};
            float radius=bounds.radius(scale);
            for(float x:{lo.X,hi.X})for(float y:{lo.Y,hi.Y})for(float z:{lo.Z,hi.Z}){
                float a=x*scale.X,b=y*scale.Y,c=z*scale.Z;
                assert(a*a+b*b+c*c<radius*radius);
            }
        }
    }
    for(const auto& fit:stockWeapons){
        const auto selected=weaponFit(fit.mesh);
        near(selected.tip,fit.tip);
        assert(fit.ratio()>0 && fit.bore>0);
        for(float size=.6f;size<1.41f;size+=.2f){
            float scale=fit.ratio()*size;
            float origin=fit.tip*size-fit.muzzleX*scale;
            assert(std::abs((fit.maxX-fit.minX)*scale-fit.length*size)<.0001f);
            assert(std::abs(origin+fit.muzzleX*scale-fit.tip*size)<.0001f);
        }
    }
    assert(weaponFit("AssaultRifle").repair());
    assert(!weaponFit("Minigun_1st").repair());
    assert(!weaponFit("Unknown").repair());
    puts("OpenXR/UE2 pose, eye separation, 17 weapon fits, combat inputs and 25,600 display ramp samples passed");
}
