#pragma once
#include <cmath>

// A decoration is scaled about its mesh origin, then rotated and translated.
// Bound every corner, including meshes with a pivot outside their own box.
struct DecorationBounds {
    float x=0,y=0,z=0;
    DecorationBounds()=default;
    static float farthest(float a,float b){
        return std::fmax(std::fabs(a),std::fabs(b));
    }
    template<class Vector>
    DecorationBounds(const Vector& lo,const Vector& hi):
        x(farthest(lo.X,hi.X)),y(farthest(lo.Y,hi.Y)),z(farthest(lo.Z,hi.Z)){}
    template<class Vector>
    float radius(const Vector& scale)const{
        float a=x*scale.X,b=y*scale.Y,c=z*scale.Z;
        return std::sqrt(a*a+b*b+c*c)+1.f;
    }
};

// UE uses row vectors with camera-space right, up and forward in X, Y and Z.
// A shared model-view ends at the centre of the head. Shift the *3D* vertex
// into eye space before applying that eye's asymmetric OpenXR projection.
struct ViewLens {
    float sx, sy, ox, oy, x, y, z;
    template<class Eye>
    static ViewLens coverage(const Eye& a,const Eye& b) {
        // Keep the vertical asymmetry of the lenses. The visibility pass only
        // needs the union of the two fields, expanded by half the IPD in world space.
        Eye both{};
        both.left=a.left<b.left?a.left:b.left;
        both.right=a.right>b.right?a.right:b.right;
        both.bottom=a.bottom<b.bottom?a.bottom:b.bottom;
        both.top=a.top>b.top?a.top:b.top;
        ViewLens l;
        l.set(both,0,0,0);
        return l;
    }
    template<class Eye>
    void set(const Eye& eye, float right, float up, float forward) {
        sx=2.f/(eye.right-eye.left);
        sy=2.f/(eye.top-eye.bottom);
        ox=-(eye.right+eye.left)/(eye.right-eye.left);
        oy=-(eye.top+eye.bottom)/(eye.top-eye.bottom);
        x=right; y=up; z=forward;
    }
    void perspective(float m[4][4],bool sky=false) const {
        m[0][0]=sx; m[1][1]=sy;
        m[2][0]=ox; m[2][1]=oy;
        // UE2's sky zone is a miniature scene centred on a fixed camera.
        // Match the two-pass view: keep the lens, cancel all eye translation.
        if(sky)return;
        for(int j=0;j<4;++j)m[3][j]-=x*m[0][j]+y*m[1][j]+z*m[2][j];
    }
    void marker(float m[4][4],const ViewLens& c,float right,float up,float depth)const{
        float d=depth-z>.01f?depth-z:.01f;
        m[3][0]+=ox+sx*(right-x)/d-(c.ox+c.sx*right/depth);
        m[3][1]+=oy+sy*(up-y)/d-(c.oy+c.sy*up/depth);
    }
    // A beacon and its text are built in the shared canvas. Undo the shared
    // lens at the actual anchor depth, then project the whole quad in each eye.
    void label(float m[4][4],const ViewLens& c,float depth)const{
        float d=depth-z>.01f?depth-z:.01f;
        float ax=sx*depth/(c.sx*d),ay=sy*depth/(c.sy*d);
        float bx=ox-ax*c.ox-sx*x/d,by=oy-ay*c.oy-sy*y/d;
        for(int j=0;j<4;++j){
            m[j][0]=m[j][0]*ax+m[j][3]*bx;
            m[j][1]=m[j][1]*ay+m[j][3]*by;
        }
    }
    void canvas(float m[4][4],float shiftX,float shiftY) const {
        for(int j=0;j<4;++j){
            m[j][0]=m[j][0]*sx+m[j][3]*(ox+shiftX*sx);
            m[j][1]=m[j][1]*sy+m[j][3]*(oy+shiftY*sy);
        }
    }
};

// WorldToScreen returns logical HUD pixels. The HUD projection applies lens
// asymmetry and stereo once, after UnrealScript lays out the marker pieces.
struct VehicleMarker {
    float x=0,y=0,depth=0;
    void project(float forward,float right,float up,float w,float h,float eyeShift){
        depth=forward;
        if(forward<=1){x=y=-100000.f;return;}
        x=.5f*w*(1.f+(right/forward-eyeShift)/.59f);
        y=.5f*h*(1.f-up/forward/.47f);
    }
    bool nearTile(float cx,float cy,float width,float height)const{
        // Stock spinning reticles, side brackets and missile ticks are
        // separate tiles. Leave large HUD backgrounds on the normal plane.
        return depth>1 && std::fabs(width)<600 && std::fabs(height)<600 &&
            std::fabs(x-cx)<120 && std::fabs(y-cy)<120;
    }
};
