#pragma once
#include <cstring>

// Match the emitter, never the weapon currently in someone's hands. A bolt,
// reflected segment or child effect can outlive the frame in which it fired.
enum class UTBeam { Other, Link, LinkChild, Shock, Bolt, Painter };
inline UTBeam beamKind(const char* name){
    if(!std::strcmp(name,"LinkBeamEffect"))return UTBeam::Link;
    if(!std::strcmp(name,"LinkBeamChild"))return UTBeam::LinkChild;
    if(!std::strcmp(name,"ShockBeamEffect") || !std::strcmp(name,"SuperShockBeamEffect") ||
       !std::strcmp(name,"BlueSuperShockBeam"))return UTBeam::Shock;
    if(!std::strcmp(name,"NewLightningBolt") || !std::strcmp(name,"LightningBolt"))return UTBeam::Bolt;
    if(!std::strcmp(name,"PainterBeamEffect"))return UTBeam::Painter;
    return UTBeam::Other;
}
inline bool continuousBeam(UTBeam kind){
    return kind==UTBeam::Link || kind==UTBeam::LinkChild || kind==UTBeam::Painter;
}

// Called only for the local weapon or its own attachment, never for impacts.
inline bool muzzleEffect(const char* name){
    return !std::strcmp(name,"NewTracer") || !std::strcmp(name,"NewMinigunMFlash") ||
           !std::strcmp(name,"ClassicSniperSmoke") || !std::strcmp(name,"ShieldCharge") ||
           !std::strcmp(name,"ForceRingA") || !std::strcmp(name,"PainterBeamEffect");
}
