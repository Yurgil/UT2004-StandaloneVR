// Host contract test. No game resources, driver binaries or headset required.
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

typedef unsigned GLuint;
typedef unsigned GLenum;
typedef struct {
    unsigned vertex_prg_enable,fragment_prg_enable,vertex_prg_id,fragment_prg_id,layered;
} fpe_state_t;
static struct {int prgbin_n;} hardext={1};
static char path[]=".local/tmp/ut-program-test-XXXXXX";
static const char sample[]="test-program";
static int hits,writes,accept=1;
const char* utProgramDirectory(void){return path;}
void utProgramEvent(int hit,int bytes){
    assert(bytes==sizeof(sample));
    hits+=hit; writes+=!hit;
}
static int gl4es_getProgramBinary(GLuint program,int* size,GLenum* format,void** bytes){
    assert(program==42);
    *size=sizeof(sample); *format=7;
    *bytes=malloc(sizeof(sample));
    memcpy(*bytes,sample,sizeof(sample));
    return *size;
}
static int gl4es_useProgramBinary(GLuint program,int size,GLenum format,void* bytes){
    assert(program==62 && size==sizeof(sample) && format==7);
    assert(!memcmp(bytes,sample,sizeof(sample)));
    return accept;
}
#include "program-cache.h"
#include "state-bucket.h"

static void packedKeys(void){
    unsigned char key[355],copy[sizeof(key)+16];
    for(size_t i=0;i<sizeof(key);++i)key[i]=(unsigned char)(i*101);
    for(size_t padding=0;padding<16;++padding){
        unsigned char* p=copy+padding;
        memcpy(p,key,sizeof(key));
        for(size_t n=1;n<=sizeof(key);++n){
            uint32_t bucket=utStateBucket(key,n);
            assert(bucket==utStateBucket(p,n));
            p[n-1]^=1;
            assert(bucket!=utStateBucket(p,n));
            p[n-1]^=1;
        }
    }
}

int main(void){
    packedKeys();
    assert(mkdtemp(path));
    fpe_state_t state={0};
    assert(!utLoadProgram(62,&state));
    utStoreProgram(42,&state);
    assert(utLoadProgram(62,&state) && hits==1 && writes==1);
    state.layered=1;
    assert(!utLoadProgram(62,&state));
    state.layered=0;
    accept=0;
    assert(!utLoadProgram(62,&state) && hits==1);
    accept=1;
    char name[512];
    assert(utProgramPath(&state,name,sizeof(name)));
    assert(!truncate(name,sizeof(state)+sizeof(GLenum)+sizeof(int)+1));
    assert(!utLoadProgram(62,&state));
    utStoreProgram(42,&state);
    assert(utLoadProgram(62,&state) && hits==2 && writes==2);
    state.vertex_prg_id=1;
    assert(!utLoadProgram(62,&state));
    assert(!unlink(name) && !rmdir(path));
    puts("Packed state buckets, program cache miss, reload, view separation, truncation and driver rejection passed");
}
