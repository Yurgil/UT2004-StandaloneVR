#pragma once
#include <cmath>

// Keep running on the normal analog axes. Only the double-tap detector
// needs to know if the player physically released and pushed the stick.
struct TouchMove {
    float right=0,forward=0;
    bool active=false;
};
struct DodgeGate {
    bool armed=false;
    float centered=0,lastX=0,lastY=0;
    unsigned samples=0;
    enum Tap { None, First, Repeat };
    Tap read(TouchMove stick,float dt){
        if(!stick.active){
            *this={};
            return None;
        }
        float r2=stick.right*stick.right+stick.forward*stick.forward;
        if(r2<=.22f*.22f){
            centered+=dt;
            if(++samples>=2 && centered>=.024f)armed=true;
            return None;
        }
        centered=0;
        samples=0;
        if(!armed || r2<.78f*.78f)return None;
        armed=false;
        float r=std::sqrt(r2),x=stick.right/r,y=stick.forward/r;
        bool same=x*lastX+y*lastY>=.8f;
        lastX=x;lastY=y;
        return same?Repeat:First;
    }
    // PlayerInput computes rising edges by comparing the axis signs to
    // bWas*. A physical tap can raise only the dominant in-game direction.
    template<class Input>
    static void gate(Input& input,float right,float forward,Tap tap){
        bool lateral=std::fabs(right)>std::fabs(forward);
        bool side=tap!=None && lateral, front=tap!=None && !lateral;
        input.bWasForward=forward>0 && !front;
        input.bWasBack=forward<0 && !front;
        input.bWasLeft=right<0 && !side;
        input.bWasRight=right>0 && !side;
    }
};
