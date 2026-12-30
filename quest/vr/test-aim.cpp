#include "views.h"
#include "tracer.h"
#include <cassert>
#include <cstdio>
#include <initializer_list>

struct Vec {
    float x,y,z;
    Vec operator*(float k)const{return {x*k,y*k,z*k};}
    Vec operator+(Vec v)const{return {x+v.x,y+v.y,z+v.z};}
    Vec operator-(Vec v)const{return {x-v.x,y-v.y,z-v.z};}
    float Size()const{return std::sqrt(x*x+y*y+z*z);}
};
struct Particle {Vec StartLocation,OldLocation,Location,Velocity;float MaxLifetime;};
static void tracer(){
    TracerShots<Vec> t{};
    int gun=0,emitter=0,other=0;
    Vec muzzle{4,7,0},aim{1,0,0};
    Vec hit{104,10,4};
    t.record(&gun,1,muzzle,hit);
    t.enqueue(&emitter,0,&gun,1,muzzle,aim);
    // The hand has since turned and hit a different wall before the queue drains.
    t.record(&gun,2,{0,5,0},{0,205,0});
    t.enqueue(&emitter,1,&gun,2,{0,5,0},{0,1,0});
    Particle p{{},{},{},{0,10000,0},1};
    assert(!t.apply(&other,0,p) && !t.apply(&emitter,2,p));
    assert(t.apply(&emitter,0,p));
    assert((p.StartLocation-muzzle).Size()==0 && (p.Location-p.OldLocation).Size()==0);
    assert((p.Location+p.Velocity*p.MaxLifetime-hit).Size()<.0001f);
    assert(std::fabs(p.Velocity.Size()-10000)<.002f);
    p.MaxLifetime=1;
    assert(t.apply(&emitter,1,p) && p.Velocity.y>9999 && p.Velocity.x==0);
    t.record(&gun,3,muzzle,hit);
    t.enqueue(&emitter,0,&gun,4,muzzle,aim);
    assert(t.apply(&emitter,0,p) && p.Velocity.y==0 && p.Velocity.x>9999);
}
static void marker(){
    struct Eye {float left,right,bottom,top;};
    VehicleMarker m;
    m.project(-1,0,0,1680,1760,0);
    assert(!m.nearTile(840,880,30,30));
    for(float side:{-1.f,1.f})for(float d:{70.f,250.f,1000.f,16000.f})
    for(int yaw=-28;yaw<=28;yaw++){
        float right=d*std::tan(yaw*.01745329252f);
        float up=.2f*d;
        ViewLens l;
        l.set(Eye{-1.23f,.85f,-1.f,1.15f},side*1.6f,0,0);
        m.project(d,right,up,1680,1760,0);
        assert(m.nearTile(m.x-54,m.y+30,21,45));
        assert(!m.nearTile(m.x,m.y,1680,1760));
        float mat[4][4]={{.59f},{0,.47f},{},{0,0,0,1}};
        l.canvas(mat,-l.x/m.depth,0);
        float x=(m.x/840-1)*mat[0][0]+mat[3][0];
        float y=(1-m.y/880)*mat[1][1]+mat[3][1];
        assert(std::fabs(x-(l.ox+l.sx*(right-l.x)/d))<1.e-5f);
        assert(std::fabs(y-(l.oy+l.sy*up/d))<1.e-5f);
        // Two-pass uses the actual eye as its camera and adds a fixed HUD shift.
        float shift=-side*.016f;
        m.project(d,right-l.x,up,1680,1760,shift);
        assert(std::fabs(l.ox+l.sx*((m.x/840-1)*.59f+shift)-x)<1.e-5f);
    }
}
int main(){
    tracer();marker();
    puts("Deferred Minigun shots, stale hits and vehicle markers at 456 stereo eye positions passed");
}
