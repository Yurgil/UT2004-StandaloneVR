#include <cassert>
#include <cstdio>
#include <cstring>
#include <memory>
#include <vector>
enum {GL_ELEMENT_ARRAY_BUFFER_ARB=1,GL_DYNAMIC_DRAW_ARB=2};
#include "index-pool.h"

struct FakeDriver {
    unsigned bound=0,allocated=0,freed=0,writes=0;
    bool fail=false;
    std::vector<unsigned char> buffers[513];
    void glGenBuffersARB(int n,unsigned* out){
        assert(n==1);
        if(!fail)*out=++allocated;
    }
    void glDeleteBuffersARB(int n,const unsigned* id){
        assert(n==1 && *id<=allocated && !buffers[*id].empty());
        buffers[*id].clear();
        ++freed;
    }
    void glBindBufferARB(unsigned,unsigned id){bound=id;}
    void glBufferDataARB(unsigned,int size,const unsigned char* bytes,unsigned){
        assert(bound>0 && bound<=allocated);
        ++writes;
        buffers[bound].assign(bytes,bytes+size);
    }
};

int main(){
    FakeDriver gl;
    auto pool=std::make_unique<UTIndexPool>();
    unsigned char data[UTIndexPool::limit+2]={};
    bool hit=false;
    auto use=[&](int size){return pool->select(&gl,data,size,hit);};
    assert(!use(0) && !use(3) && !use(sizeof(data)));
    gl.fail=true;
    assert(!use(12) && !hit);
    gl.fail=false;
    unsigned id=use(12);
    assert(id && !hit && gl.writes==1);
    assert(use(12)==id && hit && gl.writes==1);
    data[3]=1; // Same short tag, different geometry.
    assert(use(12)==id && !hit && gl.writes==2 && gl.buffers[id][3]==1);
    for(unsigned i=0;i<32768;++i){
        int size=2+int((i*17)%2048)*2;
        data[i%size]^=static_cast<unsigned char>(i*7);
        id=use(size);
        assert(id && gl.buffers[id].size()==size_t(size));
        assert(!memcmp(data,gl.buffers[id].data(),size));
        gl.bound=0;
        assert(use(size)==id && hit && gl.bound==id);
    }
    pool->release(&gl);
    pool->release(&gl);
    assert(gl.allocated<=512 && gl.allocated==gl.freed);
    std::puts("Dynamic index reuse, content collisions and resource release passed");
}
