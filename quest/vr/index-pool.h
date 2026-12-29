// The renderer submits many identical, small terrain and decal index lists.
// Own a bounded pool only on the dynamic index buffer. A short tag locates a
// slot, but only an exact comparison can skip an upload. Vertex data is live.
struct UTIndexPool {
    static constexpr int limit=4096;
    struct Entry {
        unsigned name=0;
        int length=0;
        unsigned char bytes[limit];
    } entries[512];

    template<class Device>
    unsigned select(Device* device,const unsigned char* data,int size,bool& hit){
        hit=false;
        if(size<=0 || size>limit || (size&1))return 0;
        unsigned key=unsigned(size)*2654435761u;
        key^=unsigned(data[0]) | (unsigned(data[size/2])<<8) |
            (unsigned(data[size-2])<<16) | (unsigned(data[size-1])<<24);
        key=(key^(key>>16))*2246822519u;
        Entry& slot=entries[key>>23];
        if(!slot.name)device->glGenBuffersARB(1,&slot.name);
        if(!slot.name)return 0;
        device->glBindBufferARB(GL_ELEMENT_ARRAY_BUFFER_ARB,slot.name);
        hit=slot.length==size && memcmp(slot.bytes,data,size)==0;
        if(!hit){
            device->glBufferDataARB(GL_ELEMENT_ARRAY_BUFFER_ARB,size,data,GL_DYNAMIC_DRAW_ARB);
            memcpy(slot.bytes,data,size);
            slot.length=size;
        }
        return slot.name;
    }
    template<class Device>
    void release(Device* device){
        for(auto& slot:entries)if(slot.name){
            device->glDeleteBuffersARB(1,&slot.name);
            slot.name=0;
            slot.length=0;
        }
    }
};
