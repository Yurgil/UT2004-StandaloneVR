#include <cassert>
#include <cstdio>
#include <cstring>
#include <vector>
enum { GL_ARRAY_BUFFER_ARB=1,GL_DYNAMIC_DRAW_ARB=2 };
#include "vertex-stream.h"

struct Driver {
    std::vector<unsigned char> data;
    int tail=0,allocated=0,replaced=0,maps=0,used=0;
    bool fail=false;
    void glBufferDataARB(int target,int bytes,const void* src,int usage){
        assert(target==GL_ARRAY_BUFFER_ARB && usage==GL_DYNAMIC_DRAW_ARB);
        data.assign(bytes,0);
        if(src)std::memcpy(data.data(),src,bytes);
        ++replaced;
        used=0;
    }
    int push(int size,int stride,bool discard=false){
        std::vector<unsigned char> bytes(size,(maps+replaced)%254+1);
        auto write=[&](int offset,int count,const void* p){
            ++maps;
            assert(offset>=used && count==size && offset+count<=int(data.size()));
            if(fail)return false;
            std::memcpy(data.data()+offset,p,count);
            used=offset+count;
            return true;
        };
        auto previous=data;
        int next=used,n=replaced;
        int base=UTVertexStream::upload(this,tail,allocated,bytes.data(),size,stride,discard,write);
        assert(allocated==int(data.size()) && base>=0);
        if(n==replaced && next)assert(!std::memcmp(data.data(),previous.data(),next));
        if(base)assert(base+size/stride<=65535);
        assert(!std::memcmp(data.data()+base*stride,bytes.data(),size));
        return base;
    }
};

int main(){
    Driver d;
    assert(!d.push(60,20));
    assert(d.push(96,32)==2);
    assert(d.push(48,24)==7);
    assert(d.replaced==1 && d.tail==216);
    assert(!d.push(44,44,true) && d.replaced==2);
    for(int i=0;i<1800;++i){
        int stride=4*(1+(i*17)%19);
        d.push(stride*(1+(i*47)%350),stride);
    }
    assert(d.replaced>20 && d.maps==1804);
    assert(!d.push(UTVertexStream::capacity+16,16) && !d.tail);
    assert(!d.push(8,0) && !d.push(7,4) && !d.tail);
    assert(!d.push(65535,1) && !d.push(1,1) && d.tail==1);
    assert(!d.push(65536,1) && !d.tail);
    d.fail=true;
    assert(!d.push(96,24) && d.tail<0 && d.allocated==96);
    int attempts=d.maps;
    assert(!d.push(192,32) && d.maps==attempts && d.allocated==192);
    std::puts("Dynamic vertices: stride, non-overlap, wrap, discard and fallback passed");
}
