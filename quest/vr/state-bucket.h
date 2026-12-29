#pragma once
#include <stdint.h>
#include <string.h>

// In-memory GL4ES lookup only. Read the packed key in parallel lanes.
// The original full memcmp still verifies identity, including the tail.
static inline uint32_t utStateBucket(const void* state,size_t size){
    const unsigned char* data=(const unsigned char*)state;
    uint32_t mix[4]={0};
    for(;size>=16;data+=16,size-=16){
        uint32_t words[4];
        memcpy(words,data,sizeof(words));
        for(int i=0;i<4;++i)mix[i]=mix[i]*16777619u+words[i];
    }
    uint32_t h=0;
    for(int i=0;i<4;++i)h=h*0x9e3779b1u+mix[i];
    for(size_t i=0;i<size;++i)h=h*257u+data[i];
    h=(h^(h>>16))*0x85ebca6bu;
    return h^(h>>13);
}
