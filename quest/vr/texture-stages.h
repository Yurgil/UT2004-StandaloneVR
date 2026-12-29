#pragma once

// GL4ESDrv owns the fixed-function texture enables while the viewport is
// locked. Only the stages between the new count and the old count can still
// need disabling. Retain the original postcondition on both active units.
struct UTTextureStages {
    int textures=0,arrays=0,generated[8]{};

    void reset(int units){
        textures=arrays=units;
        for(auto& count:generated)count=4;
    }
    template<class Device> void finishTextures(Device* d,int used){
        for(int i=used;i<textures;++i){
            d->glActiveTextureARB(GL_TEXTURE0+i);
            d->glDisable(GL_TEXTURE_2D);
            d->glDisable(GL_TEXTURE_CUBE_MAP);
        }
        if(textures<d->NumTextureUnits && used<d->NumTextureUnits)
            d->glActiveTextureARB(GL_TEXTURE0+d->NumTextureUnits-1);
        textures=used;
    }
    template<class Device> void finishArrays(Device* d,int used){
        for(int i=used;i<arrays;++i){
            d->glClientActiveTextureARB(GL_TEXTURE0+i);
            d->glDisableClientState(GL_TEXTURE_COORD_ARRAY);
        }
        if(arrays<d->NumTextureUnits && used<d->NumTextureUnits)
            d->glClientActiveTextureARB(GL_TEXTURE0+d->NumTextureUnits-1);
        arrays=used;
    }
    template<class Device> void finishTexGen(Device* d,int stage,int used){
        for(int i=used;i<generated[stage];++i)d->glDisable(GL_TEXTURE_GEN_S+i);
        generated[stage]=used;
    }
};
