#pragma once
#include "../bridge.h"
#include <cmath>

// A 7.5 s controller trace for offline stress tests. The headset is often on
// a stand facing upwards. Sweep the hand across the horizon independently.
// No access to enemies, game state, damage, ammunition or the camera.
static inline int combatInput(VRFrame& frame, float seconds){
    auto& a=frame.eyes[0].pose;
    auto& b=frame.eyes[1].pose;
    float yaw=std::atan2(a.forward[1],a.forward[0]);
    float phase=seconds*(6.2831853f/7.5f);
    float angle=yaw+.29f*std::sin(phase*2);
    float pitch=-.065f+.092f*std::sin(phase*3);
    float x=std::cos(angle),y=std::sin(angle),c=std::cos(pitch),s=std::sin(pitch);
    float u=std::cos(yaw),v=std::sin(yaw);
    frame.weapon={{(a.position[0]+b.position[0])*.5f+.39f*u-.16f*v,
                   (a.position[1]+b.position[1])*.5f+.39f*v+.16f*u,
                   (a.position[2]+b.position[2])*.5f-.16f+.04f*std::cos(phase)},
                  {x*c,y*c,s},{-y,x,0},{-x*s,-y*s,c}};
    if((seconds>=.35f && seconds<2.65f) || (seconds>=4.7f && seconds<6.5f))
        return MenuControls::Trigger;
    if(seconds>=2.8f && seconds<2.95f)return MenuControls::A;
    if(seconds>=3.2f && seconds<4.15f)return MenuControls::Alt;
    if(seconds>=6.8f && seconds<6.95f)return MenuControls::WheelDown;
    return 0;
}
