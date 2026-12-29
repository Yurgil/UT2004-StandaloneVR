#include "beam.h"
#include "dodge.h"
#include "views.h"
#include <cassert>
#include <cstdio>
#include <initializer_list>

static void near(float a,float b){assert(std::fabs(a-b)<.000004f);}
struct Eye {float left,right,bottom,top;};
static void stereo(){
    const Eye eyes[]={{-1.376f,.839f,-1.428f,.966f},{-.839f,1.353f,-1.411f,.971f}};
    auto shared=ViewLens::coverage(eyes[0],eyes[1]);
    for(int i=0;i<2;i++){
        ViewLens lens;
        lens.set(eyes[i],i?1.68f:-1.68f,i?.02f:-.02f,i?-.03f:.03f);
        for(bool sky:{true,false,true,false}){
            float m[4][4]={{1},{0,1},{0,0,1.001f,1},{0,0,-1.5f,0}};
            shared.perspective(m);
            lens.perspective(m,sky);
            for(float z:{3.f,17.f,40.f,300.f,5000.f}){
                float w=z+m[3][3];
                float x=(.3f*z*m[0][0]+z*m[2][0]+m[3][0])/w;
                float y=(-.4f*z*m[1][1]+z*m[2][1]+m[3][1])/w;
                // Recover the submitted ray. A miniature sky has no parallax.
                near((x-lens.ox)/lens.sx,sky?.3f:(.3f*z-lens.x)/(z-lens.z));
                near((y-lens.oy)/lens.sy,sky?-.4f:(-.4f*z-lens.y)/(z-lens.z));
            }
        }
        for(float z:{3.f,25.f,100.f,260.f,1024.f,4000.f}){
            float canvas[4][4]={{2.f/1680},{0,-2.f/1760},{0,0,1},{-1,1,0,1}};
            lens.label(canvas,shared,z);
            for(float u:{-.75f,0.f,.65f})for(float v:{-.7f,.1f,.45f}){
                float px=(1+shared.sx*u+shared.ox)*840,py=(1-shared.sy*v-shared.oy)*880;
                // Name, icon, health and glyph corners must all lie on the same plane.
                for(float dx:{-36.f,0.f,74.f})for(float dy:{-25.f,0.f,9.f}){
                    float x=canvas[0][0]*(px+dx)+canvas[3][0];
                    float y=canvas[1][1]*(py+dy)+canvas[3][1];
                    near(x,lens.sx*((u+dx/(840*shared.sx))*z-lens.x)/(z-lens.z)+lens.ox);
                    near(y,lens.sy*((v-dy/(880*shared.sy))*z-lens.y)/(z-lens.z)+lens.oy);
                }
            }
        }
    }
}
struct Input {
    bool bWasLeft=false,bWasRight=false,bWasForward=false,bWasBack=false;
    int press(float right,float forward){
        if(forward>0 && !bWasForward)return 1;
        if(forward<0 && !bWasBack)return 2;
        if(right<0 && !bWasLeft)return 3;
        if(right>0 && !bWasRight)return 4;
        return 0;
    }
};
static void motion(){
    // Quest 3 reproduction: hold the left stick forward while sweeping
    // the weapon from straight ahead to the right. In gun space the left
    // axis repeatedly leaves the dead zone within the 250 ms dodge window.
    {
        DodgeGate gate;
        Input filtered;
        float dt=1.f/72;
        for(int n=0;n<5;n++)gate.read({0,0,true},dt);
        int previous=-100,duplicates=0,presses=0;
        bool wasLeft=false;
        for(int n=0;n<130;n++){
            float yaw=n<5?0.f:.30f*(1.f-std::cos(.535f*(n-5)));
            float x=-.95f*std::sin(yaw),y=.95f*std::cos(yaw);
            if(std::fabs(x)<.16f)x=0;
            if(x<0 && !wasLeft){
                if((n-previous)*dt<.25f)duplicates++;
                previous=n;
            }
            wasLeft=x<0;
            auto tap=gate.read({0,.95f,true},dt);
            gate.gate(filtered,x,y,tap);
            if(int dir=filtered.press(x,y)){assert(dir==1);presses++;}
        }
        assert(duplicates>=8 && presses==1);
    }
    for(float dt:{1.f/60,1.f/72,1.f/90,1.f/120}){
        DodgeGate gate;
        Input input;
        auto sample=[&](TouchMove stick,float side,float ahead){
            auto tap=gate.read(stick,dt);
            gate.gate(input,side,ahead,tap);
            return input.press(side,ahead);
        };
        auto rest=[&](){for(int i=0;i<5;i++)assert(!sample({0,0,true},0,0));};
        rest();
        assert(sample({0,1,true},0,1)==1);
        for(int n=0;n<1800;n++){
            float a=n*.35f;
            assert(!sample({0,1,true},std::sin(a),std::cos(a)));
        }
        // One frame of zero, jitter around zero or a controller dropout
        // cannot create a second edge on a held stick.
        assert(!sample({0,0,true},0,0));
        assert(!sample({0,1,true},1,0));
        for(int n=0;n<150;n++)assert(!sample({.26f,0,true},n%2?.05f:-.05f,0));
        assert(!sample({},0,0));
        assert(!sample({0,1,true},0,1));
        for(int i=1;i<=4;i++){
            float x=i==3?-1:i==4?1:0,y=i==1?1:i==2?-1:0;
            rest();
            assert(gate.read({x,y,true},dt)==DodgeGate::First);
            rest();
            auto tap=gate.read({x,y,true},dt);
            assert(tap==DodgeGate::Repeat);
            gate.gate(input,x,y,tap);
            assert(input.press(x,y)==i);
            assert(!sample({x,y,true},x,y));
        }
    }
}
int main(){
    stereo();motion();
    assert(continuousBeam(beamKind("PainterBeamEffect")));
    for(auto name:{"NewTracer","ClassicSniperSmoke","ShieldCharge","ForceRingA","PainterBeamEffect"})
        assert(muzzleEffect(name));
    for(auto name:{"PainterBeamSpot","WallSparks","BulletDecal","ChildLightningBolt","NewRedeemerTrail"})
        assert(!muzzleEffect(name));
    assert(continuousBeam(beamKind("LinkBeamEffect")));
    assert(continuousBeam(beamKind("LinkBeamChild")));
    for(auto name:{"ShockBeamEffect","BlueSuperShockBeam","SuperShockBeamEffect"})
        assert(beamKind(name)==UTBeam::Shock);
    for(auto name:{"LightningBolt","NewLightningBolt"})assert(beamKind(name)==UTBeam::Bolt);
    for(auto name:{"ChildLightningBolt","LinkSparks","ShockImpactFlare","IonLightBeam","ShockBeamCoil"})
        assert(beamKind(name)==UTBeam::Other);
    puts("Stereo sky, world-space name planes, Touch dodge gate and weapon effect selection passed");
}
