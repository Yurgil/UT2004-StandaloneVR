#pragma once

// The BSP pass tests the entire actor's box. A hollow mesh can enclose a
// shadow projector without a single triangle crossing its four side planes.
// Keep both depth directions, a two-unit margin and all uncertain cases.
template<class Transform,class Mesh,class Planes>
static bool utReceivesShadow(Transform& world,Mesh& mesh,Planes& planes){
    const int n=mesh.VertexStream.Vertices.Num();
    unsigned char mask[2048];
    if(n<=0 || n>int(sizeof(mask)) || !mesh.Sections.Num())return true;
    unsigned common=15;
    for(int i=0;i<n;++i){
        const auto p=world.TransformFVector(mesh.VertexStream.Vertices(i).Position);
        unsigned outside=0;
        for(int j=1;j<=4;++j)
            if(planes[j].PlaneDot(p)<-2.f)outside|=1u<<(j-1);
        if(!outside)return true;
        mask[i]=outside;
        common&=outside;
    }
    if(common)return false;
    const auto& indices=mesh.IndexBuffer.Indices;
    for(int i=0;i<mesh.Sections.Num();++i){
        const auto& section=mesh.Sections(i);
        int first=section.FirstIndex,end=first+3*section.NumPrimitives;
        if(section.IsStrip || end>indices.Num())return true;
        for(int j=first;j<end;j+=3){
            const int a=indices(j),b=indices(j+1),c=indices(j+2);
            if(a>=n || b>=n || c>=n || !(mask[a]&mask[b]&mask[c]))return true;
        }
    }
    return false;
}
