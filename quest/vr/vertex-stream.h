#pragma once

// One dynamic VBO. Keep old ranges untouched until glBufferData gives us a
// new store. The engine addresses a stream by vertex number, not byte offset.
struct UTVertexStream {
    static constexpr int capacity=256*1024;
    template<class Device,class Writer>
    static int upload(Device* device,int& tail,int& allocated,const unsigned char* bytes,
                      int size,int stride,bool discard,Writer writeUnused){
        const int target=GL_ARRAY_BUFFER_ARB;
        if(tail>=0 && size>0 && size<=capacity && stride>0 && size%stride==0 &&
           size/stride<=65535){
            int base=(tail+stride-1)/stride;
            if(discard || !tail || base*stride>capacity-size || base+size/stride>65535){
                device->glBufferDataARB(target,capacity,nullptr,GL_DYNAMIC_DRAW_ARB);
                allocated=capacity;
                base=0;
            }
            const int offset=base*stride;
            if(writeUnused(offset,size,bytes)){
                tail=offset+size;
                return base;
            }
            // Unsupported driver or failed mapping. Use full stores for this
            // VBO until the device recreates it. No stale offsets may escape.
            tail=-1;
        }
        if(tail>=0)tail=0;
        device->glBufferDataARB(target,size,bytes,GL_DYNAMIC_DRAW_ARB);
        allocated=size;
        return 0;
    }
};
