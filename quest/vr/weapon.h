#pragma once
#include <string.h>

// Measurements in cm in the aim basis at the calibration multiplier 0.4.
// Keep the first-person proportions, scaling the full length to the world model.
// Use the visible barrel centre for rotating barrels and narrow muzzles.
// Last four values describe a plane in bind-pose mesh coordinates, if cut away.
struct WeaponFit {
    const char* mesh;
    float length, minX, maxX;
    float muzzleX, muzzleY, muzzleZ;
    float tip, bore;
    float nx=0, ny=0, nz=0, distance=0;
    float ratio() const {return length/(maxX-minX);}
    bool repair() const {return nx!=0 || ny!=0 || nz!=0;}
};
static constexpr WeaponFit stockWeapons[]={
    {"AssaultRifle",64.6f,-5.9f,63.3f, 62.f,9.95f,-3.1f, 39,13.6f, -.215f,.971f,-.104f,14.6f},
    {"Sniper_1st",121.8f,12.8f,49.9f, 49.5f,5.7f,-7.7f, 99.1f,11.8f, 0,1,0,20},
    {"Flak_1st",90.4f,28.7f,121.9f, 115.4f,19.4f,-19.7f, 86,7.4f, 1,-.027f,-.02f,24.5f},
    {"ShockRifle",87.4f,2.3f,62.9f, 62.9f,8.65f,-13.1f, 71,10, 0,1,0,0},
    {"Minigun_1st",121.4f,4.3f,47.8f, 47.86f,10.4f,-9.2f, 117.6f,6.7f},
    {"RocketLauncher_1st",103.7f,38.9f,145.4f, 145,26.3f,-26.9f, 95.4f,17},
    {"FatLinkGun",65.8f,27.2f,93, 94,21.2f,-17.7f, 60.4f,6.5f},
    {"ShieldGun_1st",78.3f,2.4f,37.8f, 37.9f,12.5f,-2.7f, 56.4f,14.8f},
    {"BioRifle_1st",44.5f,19.7f,56.8f, 57.4f,17.5f,-19.4f, 42.2f,7.7f, .75f,.63f,.2f,21},
    {"Redeemer_1st",109.9f,3,66.9f, 67.9f,15.3f,12.6f, 96.6f,17, 0,1,0,0},
    {"Painter_1st",88.6f,-7.5f,82.5f, 82.5f,26.7f,-24.4f, 84.8f,8.5f},
    {"NewTranslauncher_1st",49.2f,-12.6f,26.7f, 26.7f,0,2.6f, 39.3f,5.2f, 0,1,0,0},
    {"SniperRifle_1st",125.5f,-44,44, 44,0,3.3f, 85,9.7f, .8660254f,-.5f,0,-56.05f},
    {"AVRiL_1st",172.6f,-120.8f,131.7f, 131.7f,-1.5f,3.3f, 133.6f,13.6f, 0,1,0,0},
    {"GrenadeLauncher_1st",96.9f,-99,115.3f, 100.5f,6.5f,34.4f, 56,13.8f, 0,1,0,93.125f},
    {"MineLayer_1st",94.8f,-68.6f,67.1f, 59.3f,-1.6f,25.1f, 73.8f,10, 0,1,0,0},
    {"TargetPainter",160.7f,-61.4f,128.6f, 128.6f,14.9f,19.95f, 129.1f,10.5f, 0,1,0,12.3f},
};
inline WeaponFit weaponFit(const char* mesh){
    for(const auto& fit:stockWeapons)if(!strcmp(mesh,fit.mesh))return fit;
    return {"other",60,0,60,60,0,0,55,8};
}
