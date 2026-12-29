// Shared by the engine's GL4ES renderer and the fixed-function draw path.
// One immutable index buffer, one material pass, original submission order.
#pragma once
#include <stdint.h>

enum { UT_MAX_RANGES = 256 };
typedef struct UTStaticRanges {
    unsigned buffer;
    int count, end, triangles, submitted;
    struct { int first, indices; } part[UT_MAX_RANGES];
} UTStaticRanges;

static inline int utAddRange(UTStaticRanges* r,int bytes,int first,int triangles){
    if(r->count>=UT_MAX_RANGES || bytes<=0 || bytes%2 || first<0 ||
       triangles<=0 || triangles>65535 || first>bytes/2-3*triangles)return 0;
    r->part[r->count].first=first;
    r->part[r->count++].indices=3*triangles;
    r->triangles+=triangles;
    if(r->end<first+3*triangles)r->end=first+3*triangles;
    return 1;
}

static inline int utMatchRanges(const UTStaticRanges* r,unsigned name,int bytes,
                                uintptr_t offset,int indices){
    return r && !r->submitted && r->count>1 && name && r->buffer==name && bytes>0 &&
           r->end<=bytes/2 && indices==r->part[0].indices && offset==2u*r->part[0].first;
}
