#include "static-ranges.h"
#include "shadow-visibility.h"
#include <cassert>
#include <cstdio>
#include <vector>

static void ranges(){
    UTStaticRanges group{};
    group.buffer=21;
    assert(!utAddRange(&group,600,-1,1));
    assert(!utAddRange(&group,600,1,100));
    assert(!utAddRange(&group,600,0,0));
    assert(!utAddRange(&group,599,0,1));
    assert(utAddRange(&group,600,270,10));
    assert(!utMatchRanges(&group,21,600,540,30));
    assert(utAddRange(&group,600,6,13));
    assert(utAddRange(&group,600,84,2));
    assert(group.triangles==25 && group.count==3 && group.end==300);
    assert(group.part[1].first==6 && group.part[1].indices==39);
    assert(group.part[2].first==84 && group.part[2].indices==6);
    assert(utMatchRanges(&group,21,600,540,30));
    assert(!utMatchRanges(&group,20,600,540,30));
    assert(!utMatchRanges(&group,21,598,540,30));
    assert(!utMatchRanges(&group,21,600,270,30));
    assert(!utMatchRanges(&group,21,600,540,10));
    group.submitted=1;
    assert(!utMatchRanges(&group,21,600,540,30));
    for(int i=3;i<UT_MAX_RANGES;++i)assert(utAddRange(&group,600,0,1));
    assert(!utAddRange(&group,600,0,1));
}

template<class T> struct List : std::vector<T> {
    int Num()const{return int(this->size());}
    const T& operator()(int i)const{return this->at(i);}
    T& operator()(int i){return this->at(i);}
};
struct Point {float x,y;};
struct World {
    float scale=1,shift=0;
    Point TransformFVector(Point p){return {scale*p.x+shift,p.y};}
};
struct Plane {
    float x,y;
    float PlaneDot(Point p)const{return 10+x*p.x+y*p.y;}
};
struct Vertex {Point Position;};
struct Section {unsigned short FirstIndex,NumPrimitives;bool IsStrip=false;};
struct Model {
    struct {List<Vertex> Vertices;} VertexStream;
    struct {List<unsigned short> Indices;} IndexBuffer;
    List<Section> Sections;
};

static void shadows(){
    World world;
    Plane sides[]={{},{1,0},{-1,0},{0,1},{0,-1},{}};
    Model mesh;
    auto visible=[&]{return utReceivesShadow(world,mesh,sides);};
    assert(visible());
    for(float x:{-20.f,20.f})
        for(float y:{-1.f,15.f,-15.f})mesh.VertexStream.Vertices.push_back({{x,y}});
    for(auto i:{0,1,2,3,4,5})mesh.IndexBuffer.Indices.push_back(i);
    mesh.Sections.push_back({0,1});
    mesh.Sections.push_back({3,1});
    assert(!visible()); // Two pieces lie outside opposite sides.
    world.scale=-1;
    assert(!visible());
    world.shift=8;
    assert(visible()); // Margin touches the projector.
    world.shift=0;
    mesh.IndexBuffer.Indices(3)=0;
    assert(visible()); // All vertices outside, one triangle crosses the light.
    mesh.IndexBuffer.Indices(3)=6;
    assert(visible());
    mesh.IndexBuffer.Indices(3)=3;
    mesh.Sections(1).IsStrip=true;
    assert(visible());
    mesh.Sections(1).IsStrip=false;
    world.shift=100;
    assert(!visible());
    mesh.VertexStream.Vertices.resize(2049);
    assert(visible());
}

int main(){
    ranges();
    shadows();
    puts("Static draw ranges, VBO identity, fallback, shadow planes and crossing triangles passed");
}
