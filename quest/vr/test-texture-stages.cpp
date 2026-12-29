#include <cassert>
#include <cstdio>
enum {GL_TEXTURE_2D=1,GL_TEXTURE_CUBE_MAP,GL_TEXTURE_COORD_ARRAY,GL_TEXTURE_GEN_S,GL_TEXTURE0=16};
#include "texture-stages.h"

struct FakeGL {
    int NumTextureUnits=0,active=0,client=0;
    bool texture[8]{},cube[8]{},array[8]{},gen[8][4]{};
    int calls=0;
    void glActiveTextureARB(int unit){active=unit-GL_TEXTURE0;++calls;}
    void glClientActiveTextureARB(int unit){client=unit-GL_TEXTURE0;++calls;}
    void glDisable(int what){
        ++calls;
        if(what==GL_TEXTURE_2D)texture[active]=false;
        else if(what==GL_TEXTURE_CUBE_MAP)cube[active]=false;
        else gen[active][what-GL_TEXTURE_GEN_S]=false;
    }
    void glDisableClientState(int what){
        assert(what==GL_TEXTURE_COORD_ARRAY);
        array[client]=false;
        ++calls;
    }
};

int main(){
    UTTextureStages stages;
    FakeGL gl;
    for(int units=2;units<=8;units++){
        gl.NumTextureUnits=units;
        for(int previous=0;previous<=units;++previous){
            // A fresh lock starts with unknown GL state, including texture
            // coordinates on units that are disabled in the first material.
            for(int i=0;i<units;++i){
                gl.texture[i]=gl.cube[i]=gl.array[i]=true;
                for(bool& coordinate:gl.gen[i])coordinate=true;
            }
            stages.reset(units);
            for(int k=0;k<5*(units+1);k++){
                int used=k ? (k+previous)%(units+1) : previous;
                int arrays=k ? (units-used) : previous;
                for(int i=0;i<used;++i){
                    gl.glActiveTextureARB(GL_TEXTURE0+i);
                    gl.texture[i]=true;
                    gl.cube[i]=(k+i)%2;
                    int coordinates=(k+i+previous)%5;
                    for(int c=0;c<coordinates;++c)gl.gen[i][c]=true;
                    stages.finishTexGen(&gl,i,coordinates);
                    for(int c=0;c<4;++c)assert(gl.gen[i][c]==(c<coordinates));
                }
                stages.finishTextures(&gl,used);
                for(int i=0;i<arrays;++i){
                    gl.glClientActiveTextureARB(GL_TEXTURE0+i);
                    gl.array[i]=(k+i)%2;
                }
                stages.finishArrays(&gl,arrays);
                for(int i=0;i<units;++i){
                    assert(gl.texture[i]==(i<used));
                    assert(gl.cube[i]==(i<used && (k+i)%2));
                    assert(gl.array[i]==(i<arrays && (k+i)%2));
                }
                assert(gl.active==units-1 && gl.client==units-1);
                gl.calls=0;
                stages.finishTextures(&gl,used);
                stages.finishArrays(&gl,arrays);
                assert(gl.calls<=2);
            }
        }
    }
    std::puts("Texture stages: 2–8 units, texgen, client state and lock reset passed");
}
