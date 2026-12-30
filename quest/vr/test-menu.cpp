#include "controls.h"
#include <initializer_list>
#include <cassert>
#include <cstdio>
struct Pose {struct {float x,y,z,w;} orientation; struct {float x,y,z;} position;};
static void near(float a,float b){assert(std::abs(a-b)<.002f);}
static void testPanel(){
    MenuPanel panel;
    Pose head={{0,0,0,1},{1.3f,1.6f,-2.8f}};
    assert(!panel.point(head).valid());
    static_assert(MenuPanel::pixelsX==1920 && MenuPanel::pixelsY==1080);
    near(panel.width/panel.height,16.f/9);
    for(int angle=0;angle<360;++angle){
        float half=angle*3.14159265f/360;
        float s=std::sin(half),c=std::cos(half);
        head.orientation={0,s,0,c};
        assert(panel.place(head));
        Pose screen;
        panel.pose(screen);
        near(screen.position.y,head.position.y);
        near(std::hypot(screen.position.x-head.position.x,screen.position.z-head.position.z),2);
        auto aim=head;
        near(panel.point(aim).x,960);near(panel.point(aim).y,540);
        // Horizontal translation changes the hit, independently of the head.
        aim.position.x+=.25f*panel.width*std::cos(2*half);
        aim.position.z-=.25f*panel.width*std::sin(2*half);
        aim.position.y+=.25f*panel.height;
        near(panel.point(aim).x,1440);near(panel.point(aim).y,270);
        aim.position.y+=panel.height;
        assert(!panel.point(aim).valid());
        aim=head;aim.orientation={0,c,0,-s};
        assert(!panel.point(aim).valid());
        aim=head;aim.position.x-=3*std::sin(2*half);aim.position.z-=3*std::cos(2*half);
        assert(!panel.point(aim).valid());
        // Aim up from below and to the left, targeting the panel centre.
        aim=head;
        float pitch=.14f;
        aim.orientation={c*std::sin(pitch),s*std::cos(pitch),-s*std::sin(pitch),c*std::cos(pitch)};
        aim.position.y-=panel.distance*std::tan(2*pitch);
        near(panel.point(aim).x,960);near(panel.point(aim).y,540);
    }
    Pose front={{0,0,0,1},{}};
    panel.place(front);
    Pose side={{0,std::sqrt(.5f),0,std::sqrt(.5f)},{}};
    assert(!panel.point(side).valid());
    front.position={-panel.width/2,panel.height/2,0};
    near(panel.point(front).x,0);near(panel.point(front).y,0);
    front.position={panel.width/2,-panel.height/2,0};
    near(panel.point(front).x,1919);near(panel.point(front).y,1079);
    front.position.x+=.01f;
    assert(!panel.point(front).valid());
    front.orientation={std::sqrt(.5f),0,0,std::sqrt(.5f)};
    assert(!panel.place(front));
}
static void testTurns(){
    TurnPanel panel;
    panel.available=panel.open=true;
    assert(panel.limit()==72 && panel.hit({1300,680})==TurnPanel::Miss);
    panel.supported=3;
    assert(panel.hit({600,680})==TurnPanel::Rate);
    assert(panel.hit({900,680})==TurnPanel::Rate+1);
    assert(panel.hit({1300,680})==TurnPanel::Miss);
    TurnSettings turn;
    turn.load(false,20,-1);
    assert(turn.angle==30 && turn.speed==90 && !turn.smooth);
    for(int angle:turn.angles){
        turn.load(false,angle,90);
        CombatControls c;
        float degrees=0;
        assert(!c.gesture(-1,0,true,degrees,false,false,turn,.01f) && degrees==-angle);
        degrees=0;
        assert(!c.gesture(1,0,true,degrees,false,false,turn,.01f) && !degrees);
        c.gesture(0,0,true,degrees,false,false,turn,.01f);
        assert(!c.gesture(1,0,true,degrees,false,false,turn,.01f) && degrees==angle);
    }
    for(int fps:{60,72,90,120})for(int speed:turn.speeds){
        turn.load(true,45,speed);
        CombatControls c;
        float total=0;
        for(int i=0;i<fps;i++){
            float degrees=0;
            assert(!c.gesture(-1,0,true,degrees,false,false,turn,1.f/fps));
            total+=degrees;
        }
        near(total,-speed);
        float d=0;
        assert(!c.gesture(.1f,.9f,true,d,false,false,turn,.01f) && !d);
        c.gesture(0,0,true,d,false,false,turn,.01f);
        assert(c.gesture(.2f,1,true,d,false,false,turn,.01f)==MenuControls::WheelDown && !d);
        assert(!c.gesture(1,0,true,d,false,false,turn,.01f) && !d);
        c.gesture(0,0,true,d,false,false,turn,.01f);
        c.gesture(.625f,0,true,d,false,false,turn,.01f);
        near(d,speed*.005f);
    }
    MenuControls pad;
    MenuKeys keys{};
    auto frame=[&](int mask,bool available=true){
        return pad.filter(keys,true,true,mask,{1700,50},available);
    };
    assert(frame(1,false)==1 && !keys.turn.open);
    frame(0);
    assert(frame(1)==0 && keys.turn.open);
    assert(frame(1|64)==0 && keys.turn.open && !keys.visible);
    frame(0);
    assert(frame(8)==0 && !keys.turn.open);
    assert(frame(8)==0);
    frame(0);frame(4);assert(keys.turn.open);
    assert(frame(4,false)==0 && !keys.turn.open);
}
int main(){
    testPanel();
    testTurns();
    MenuControls pad;
    MenuKeys keys{};
    MenuPoint pointer{960,120};
    auto frame=[&](int mask=0){return pad.filter(keys,true,true,mask,pointer);};
    assert(frame(MenuControls::A)==MenuControls::Trigger);
    assert(frame()==0);
    assert(frame(MenuControls::B)==MenuControls::Back);
    frame();
    assert(frame(MenuControls::Trigger|MenuControls::Alt)==3);
    pointer={};
    assert(frame(3)==0 && !keys.pointer.valid());
    assert(frame(3|4|16|128)==0);
    pointer={960,120};
    assert(frame(3|4|16|128)==0);
    frame();
    for(int side=0;side<2;++side){
        pointer={500.f,side?900.f:120.f};
        frame();
        assert(frame(MenuControls::X)==0 && keys.visible && keys.atTop==bool(side));
        assert(frame(MenuControls::X)==0 && keys.visible && !keys.typed);
        float top=keys.top();
        for(int i=0;i<40;++i){
            pointer={keys.left+(i%10+.5f)*keys.col,top+(i/10+.5f)*keys.row};
            frame();
            assert(frame(MenuControls::A)==0 && keys.selected==i && keys.typed==MenuKeys::label(i,false));
            assert(frame(MenuControls::A)==0 && !keys.typed);
            frame();
            assert(frame(MenuControls::Alt|MenuControls::Trigger)==0 && keys.typed==MenuKeys::label(i,true));
            near(keys.top(),top);
        }
        pointer={2,5};
        frame(); frame(MenuControls::A);
        assert(!keys.typed && keys.selected==-1);
        frame(); frame(MenuControls::Y);
        assert(keys.typed==8);
        frame();
        assert(frame(MenuControls::B)==0 && !keys.visible);
        assert(frame(MenuControls::B)==0);
        frame();
    }
    assert(frame(MenuControls::Trigger)==1);
    assert(pad.filter(keys,false,true,1,{})==0);
    assert(pad.filter(keys,false,true,0,{})==0);
    assert(pad.filter(keys,false,true,1,{})==1);
    assert(frame(1)==0);
    frame();
    frame(MenuControls::X);
    assert(keys.visible);
    assert(pad.filter(keys,true,false,0,{})==0 && !keys.visible);
    assert(frame(MenuControls::X)==0 && !keys.visible);
    frame();
    for(int i=0;i<2048;i++)assert(pad.filter(keys,false,true,i,{})==i);
    puts("Fixed panel, 360 yaw angles, edge hits, misses, 80 keyboard hits, VR Options, snap and smooth rates, focus and gameplay passed");
}
