#pragma once
#include "menu.h"
#include <cmath>

// Physical buttons are filtered across focus/menu transitions before mapping.
// Keep the menu's two scroll buttons and keyboard modifier intact.
struct CombatControls {
    bool deflected=false, suppressLook=false;
    int blocked=0;
    int buttons(int mask,bool tracked){
        using M=MenuControls;
        constexpr int fire=M::Trigger|M::WheelDown;
        if(!tracked)blocked|=mask&fire;
        blocked&=mask;
        mask&=~blocked;
        int result=mask&~(M::Alt|M::WheelDown|M::WheelUp);
        if(mask&M::WheelDown)result|=M::Alt;
        return result;
    }
    int gesture(float x,float y,bool active,float& snap,bool mounted,bool cycle){
        float ax=std::fabs(x),ay=std::fabs(y);
        // Releasing the modifier before centering the stick must not pitch the
        // vehicle. A stick already held for steering cannot select a target.
        if(!mounted || !active || (ax<=.18f && ay<=.18f))suppressLook=false;
        else if(cycle)suppressLook=true;
        if(!active){deflected=true;return 0;}
        if(ax<.35f && ay<.35f)deflected=false;
        if(deflected || (ax<=.7f && ay<=.7f))return 0;
        deflected=true;
        if(mounted && !cycle)return 0;
        if(ay>ax)return y>0?MenuControls::WheelDown:MenuControls::WheelUp;
        if(!mounted)snap=x>0?30.f:-30.f;
        return 0;
    }
    static float drive(float value){
        float v=(std::fabs(value)-.16f)/.84f;
        return v>0?std::copysign(v,value):0;
    }
    static float look(float value){
        float v=(std::fabs(value)-.18f)/.82f;
        return v>0?std::copysign(v*v,value):0;
    }
};
