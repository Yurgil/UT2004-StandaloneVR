#pragma once
#include "bridge.h"
#include <cmath>
// OpenXR axes (+X right, +Y up, -Z forward) to UT (+X forward, +Y right, +Z up).
template<class P> VRPose utPose(const P& p) {
    const auto& q=p.orientation;
    float x=q.x,y=q.y,z=q.z,w=q.w;
    return {{-p.position.z,p.position.x,p.position.y},
        {1-2*(x*x+y*y),-2*(x*z+w*y),-2*(y*z-w*x)},
        {-2*(x*z-w*y),1-2*(y*y+z*z),2*(x*y+w*z)},
        {-2*(y*z+w*x),2*(x*y-w*z),1-2*(x*x+z*z)}};
}
