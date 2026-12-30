#pragma once
#include "menu.h"
#include "dodge.h"
#include "wheel.h"
constexpr int vrEyeWidth=1680, vrEyeHeight=1760;
struct VRPose {
    float position[3], forward[3], right[3], up[3];
};
struct VREye {
    VRPose pose;
    float left,right,bottom,top;
};
// UE2 programmed a 16-bit desktop display ramp after all drawing and blending.
// Convert its three live UClient settings to normalized output coefficients.
struct DisplayRamp {
    float gain=1.f, bias=0.f, exponent=1.f;
    static DisplayRamp from(float brightness,float contrast,float gamma){
        if(!(brightness>=0 && brightness<=1 && contrast>=0 && contrast<=2 &&
             gamma>=.5f && gamma<=2.5f))return {};
        return {contrast+.5f,(brightness-contrast)*(32768.f/65535.f),1.f/gamma};
    }
    bool identity()const{return gain==1.f && bias==0.f && exponent==1.f;}
};
struct VRFrame {
    VREye eyes[2];
    VRPose weapon;
    DisplayRamp ramp;
    bool multiview, cullDetails, toggleView;
    int tracked;
    int recenter;
    float turn, rise;
    bool dodge,spectator;
    WheelInput wheel;
    TouchMove move,look;
    MenuKeys keys;
};
extern "C" int utBegin(VRFrame*, bool menu, bool options, bool mounted, bool lift, bool spectator);
extern "C" void utMatchState(const void* level,const char* name,int ready,int bots,int alive);
extern "C" unsigned utRenderEye(int);
extern "C" void utFinishEye(int);
extern "C" void utGl4esTarget(unsigned,int);
extern "C" void utEnd();
