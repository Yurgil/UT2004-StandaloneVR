#pragma once
#include <cmath>

struct MenuPoint {
    float x=-1, y=-1;
    bool valid()const{return x>=0 && y>=0 && x<1920 && y<1080;}
};

// The quad and the pointer share this one level, yaw-only LOCAL transform.
// No reference to the current head pose is needed to intersect a controller ray.
struct MenuPanel {
    static constexpr int pixelsX=1920, pixelsY=1080;
    static constexpr float distance=2.f, width=2.8f, height=width*pixelsY/pixelsX;
    bool placed=false;
    float x=0,y=0,z=0,s=0,c=1,qy=0,qw=1;
    template<class P> bool place(const P& head){
        const auto& q=head.orientation;
        float fx=2*(q.x*q.z+q.w*q.y), fz=1-2*(q.x*q.x+q.y*q.y);
        if(!(fx*fx+fz*fz>.0001f))return false;
        float yaw=std::atan2(fx,fz);
        s=std::sin(yaw); c=std::cos(yaw);
        qy=std::sin(yaw*.5f); qw=std::cos(yaw*.5f);
        x=head.position.x-s*distance;
        y=head.position.y;
        z=head.position.z-c*distance;
        placed=true;
        return true;
    }
    template<class P> void pose(P& out)const{
        out.orientation={0,qy,0,qw};
        out.position={x,y,z};
    }
    template<class P> MenuPoint point(const P& aim)const{
        const auto& q=aim.orientation;
        float dx=-2*(q.x*q.z+q.w*q.y), dy=2*(q.w*q.x-q.y*q.z), dz=2*(q.x*q.x+q.y*q.y)-1;
        float ox=aim.position.x-x, oy=aim.position.y-y, oz=aim.position.z-z;
        float depth=ox*s+oz*c, approach=-(dx*s+dz*c);
        if(!placed || !(depth>0 && approach>.0001f))return {};
        float t=depth/approach;
        float u=.5f+((ox+t*dx)*c-(oz+t*dz)*s)/width;
        float v=.5f-(oy+t*dy)/height;
        if(!(u>=0 && u<=1 && v>=0 && v<=1))return {};
        return {std::fmin(u*pixelsX,float(pixelsX-1)),std::fmin(v*pixelsY,float(pixelsY-1))};
    }
};
