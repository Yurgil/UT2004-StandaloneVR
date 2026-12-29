#pragma once
// The original view meshes omit faces pointing away from the fixed camera.
// Keep a single, GPU-cacheable set of replacement buffers for the held mesh.
// Mirroring in bind space preserves UVs and the original animated joint transforms.
struct HeldSurface {
    FSkinVertexStream stream;
    FRawIndexBuffer index;
    TArray<FSkelMeshSection> sections;
    QWORD source=0;
    static QWORD pointKey(FVector p){
        QWORD k=0;
        for(int i=0;i<3;i++)k=(k<<21)|(appRound(p.Component(i)*1000.f)&0x1fffff);
        return k;
    }
    bool prepare(FStaticLODModel& lod,const WeaponFit& fit){
        if(source==lod.RigidVertexStream.CacheId)return true;
        auto& in=lod.RigidVertexStream.Vertices;
        auto& ids=lod.RigidIndexBuffer.Indices;
        int n=in.Num();
        if(!n || n>32767 || ids.Num()>65535/8)return false;
        auto& out=stream.Vertices;
        auto& faces=index.Indices;
        out=in;
        faces.Empty();
        sections=lod.RigidSections;
        FVector normal=FVector(fit.nx,fit.ny,fit.nz).SafeNormal();
        TMap<QWORD,INT> welded;
        TArray<INT> point;
        TArray<FLOAT> side;
        for(int i=0;i<n;++i){
            FAnimMeshVertex v=in(i);
            // Weld positions only for adjacency. UV seams remain split in the draw.
            QWORD key=pointKey(v.Position);
            if(!welded.Find(key))welded.Set(key,i);
            point.AddItem(*welded.Find(key));
            float d=(v.Position|normal)-fit.distance;
            side.AddItem(d);
            v.Position-=normal*(1.985f*d);
            v.Normal-=normal*(2.f*(v.Normal|normal));
            out.AddItem(v);
        }
        auto edge=[&](int a,int b)->DWORD{
            int x=point(a),y=point(b);
            return (Min(x,y)<<16)|Max(x,y);
        };
        TMap<DWORD,INT> uses;
        for(int i=0;i<ids.Num();i+=3){
            for(int j=0;j<3;j++){
                DWORD e=edge(ids(i+j),ids(i+(j+1)%3));
                if(auto* count=uses.Find(e))++*count;
                else uses.Set(e,1);
            }
        }
        for(int s=0;s<sections.Num();s++){
            auto& section=sections(s);
            int start=section.FirstIndex,end=start+section.TotalFaces*3;
            section.FirstIndex=faces.Num();
            auto triangle=[&](int a,int b,int c){
                faces.AddItem(a);faces.AddItem(b);faces.AddItem(c);
            };
            for(int i=start;i<end;i+=3){
                int a=ids(i),b=ids(i+1),c=ids(i+2);
                triangle(a,b,c);
                if(Min(side(a),Min(side(b),side(c)))>=-.01f)continue;
                triangle(n+a,n+c,n+b);
                // Bridge the open silhouette to its reflection, including the underside.
                for(int j=0;j<3;j++){
                    int v=ids(i+j),w=ids(i+(j+1)%3);
                    if(*uses.Find(edge(v,w))!=1)continue;
                    triangle(v,n+v,w);triangle(w,n+v,n+w);
                }
            }
            section.TotalFaces=(faces.Num()-section.FirstIndex)/3;
            section.MaxIndex+=n;
        }
        stream.Revision++;
        index.Revision++;
        source=lod.RigidVertexStream.CacheId;
        VRLOG("closed %s rigid triangles %d -> %d",fit.mesh,ids.Num()/3,faces.Num()/3);
        return true;
    }
};
