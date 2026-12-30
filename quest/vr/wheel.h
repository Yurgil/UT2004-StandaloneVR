#pragma once
#include <cmath>

struct WheelInput {
    bool held=false, released=false;
    float x=0,y=0;
    // Clockwise from twelve o'clock. The center cancels instead of selecting slot zero.
    int sector(int count)const{
        if(count<=0 || !(x*x+y*y>=.45f*.45f))return -1;
        float slot=std::atan2(x,y)*count/6.28318530718f;
        return int(std::floor(slot+.5f)+count)%count;
    }
};

struct WheelGrip {
    bool down=false, blocked=false;
    WheelInput sample(bool valid,bool pressed,float x,float y){
        if(!valid){
            blocked|=down || pressed;
            down=false;
            return {};
        }
        if(!pressed)blocked=false;
        bool held=pressed && !blocked;
        bool released=down && !pressed;
        down=held;
        return {held,released,x,y};
    }
};
