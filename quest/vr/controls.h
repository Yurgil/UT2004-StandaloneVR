#pragma once
#include "menu.h"
#include <cmath>

// Physical buttons are filtered across focus/menu transitions before mapping.
// Keep the menu's two scroll buttons and keyboard modifier intact.
struct CombatControls {
    bool deflected=false, suppressLook=false, turning=false, dodgeHeld=false;
    bool wasMounted=false, wasVertical=false;
    int blocked=0, previous=0;
    // An input already held while changing seats cannot activate its new binding.
    int filter(int mask,bool tracked,bool mounted,bool vertical){
        using M=MenuControls;
        if(mounted!=wasMounted || vertical!=wasVertical){
            blocked|=previous&(M::WheelUp|M::Alt|M::B|M::X|512|1024);
            wasMounted=mounted;
            wasVertical=vertical;
            turning=false;
        }
        previous=mask;
        if(!tracked)blocked|=mask&(M::Trigger|M::WheelDown|M::Alt|M::B|M::WheelUp|M::Y|M::X|512|1024);
        blocked&=mask;
        return mask&~blocked;
    }
    int buttons(int mask,bool mounted,bool lift,bool spectator,bool& dodge){
        using M=MenuControls;
        dodge=!mounted && !spectator && (mask&M::B) && !dodgeHeld;
        dodgeHeld=mask&M::B;
        int result=mask&~(M::Alt|M::WheelDown|M::WheelUp|M::B);
        if(mask&M::WheelDown)result|=M::Alt;
        if(!spectator && (mask&(mounted?M::B:M::Alt)))result|=M::B;
        if(lift)result&=~M::X; // Target selection modifier in flight.
        return result;
    }
    static float vertical(int mask){
        return float(bool(mask&MenuControls::Alt))-float(bool(mask&MenuControls::WheelUp));
    }
    int gesture(float x,float y,bool active,float& turn,bool mounted,bool cycle,
                const TurnSettings& settings,float dt){
        float ax=std::fabs(x),ay=std::fabs(y);
        // Releasing the modifier before centering the stick must not pitch the
        // vehicle. A stick already held for steering cannot select a target.
        if(!mounted || !active || (ax<=.18f && ay<=.18f))suppressLook=false;
        else if(cycle)suppressLook=true;
        if(!active){deflected=true;turning=false;return 0;}
        float center=settings.smooth && !mounted?.25f:.35f;
        if(ax<center && ay<center){deflected=false;turning=false;}
        // Lock a horizontal stroke to turning so a diagonal cannot switch guns.
        if(settings.smooth && !mounted){
            if(!deflected && ax>.25f && ax>=ay)turning=deflected=true;
            if(turning){
                float amount=(ax-.25f)/.75f;
                if(amount>0)turn=std::copysign((amount>1?1:amount)*settings.speed*dt,x);
                return 0;
            }
        }else turning=false;
        if(deflected || (ax<=.7f && ay<=.7f))return 0;
        deflected=true;
        if(mounted && !cycle)return 0;
        if(ay>ax)return y>0?MenuControls::WheelDown:MenuControls::WheelUp;
        if(!mounted)turn=x>0?settings.angle:-settings.angle;
        return 0;
    }
    static float drive(float value){
        float v=(std::fabs(value)-.16f)/.84f;
        return v>0?std::copysign(v>1?1.f:v,value):0;
    }
    static float look(float value){
        float v=(std::fabs(value)-.18f)/.82f;
        return v>0?std::copysign(v*v,value):0;
    }
};
