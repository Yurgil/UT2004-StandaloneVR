"""Compare emitted GL4ES shader pairs before and after minimizing the cache key."""
from pathlib import Path
import re
import subprocess

gl=Path(".local/upstream/UT2004-Android-55/engine/Deps/gl4es/src/gl")
header=(gl/"fpe.h").read_text("latin1")
source=(gl/"fpe_shader.c").read_text("latin1")
# Use the pinned generator and its actual string functions on the host. Only
# driver-dependent declarations and the separate custom-program path are omitted.
test=r"""
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "string_utils.h"
#define MAX_TEX 16
#define MAX_LIGHT 8
typedef struct { int need_color,need_fogcoord,need_secondary,need_texs; } shaderconv_need_t;
static struct { int maxtex,maxplanes,maxlights,highp; } hardext={8,6,8,1};
static struct { int comments, normalize; } globals4es;
"""+header[header.index("#define FPE_FOG_"):header.index("typedef struct fpe_fpe_s")]+source[
    source.index("//#define DEBUG"):source.index("const char* const* fpe_CustomVertexShader(")]+r"""
#include "shader-key.h"
int main(void){
    int cases=0;
    for(int rgb=0;rgb<=FPE_CR_MOD_SUB;++rgb)
    for(int alpha=0;alpha<=FPE_CR_MOD_SUB;++alpha)
    for(int fmt=0;fmt<=FPE_TEX_DEPTH;++fmt)
    for(int variant=0;variant<6;++variant){
        fpe_state_t s={0};
        s.lighting=variant&1;
        s.light=3;
        s.fog=(variant>>1)&1;
        s.texenv[4].texenv=FPE_COMBINE;
        for(int i=0;i<2;i++){
            s.texture[i].textype=FPE_TEX_2D;
            s.texture[i].texformat=fmt;
            s.texenv[i].texenv=variant<4?FPE_COMBINE:variant==4?FPE_COMBINE4:FPE_MODULATE;
            s.texcombine[i]=rgb+(alpha<<4);
            s.texenv[i].texsrcrgb0=FPE_SRC_TEXTURE;
            s.texenv[i].texsrcrgb1=FPE_SRC_PREVIOUS;
            s.texenv[i].texsrcrgb2=FPE_SRC_SECONDARY_COLOR;
            s.texenv[i].texsrcrgb3=FPE_SRC_CONSTANT;
            s.texenv[i].texsrcalpha0=FPE_SRC_TEXTURE;
            s.texenv[i].texsrcalpha1=FPE_SRC_PRIMARY_COLOR;
            s.texenv[i].texsrcalpha2=FPE_SRC_CONSTANT;
            s.texenv[i].texsrcalpha3=FPE_SRC_PREVIOUS;
            s.texenv[i].texopalpha1=s.texenv[i].texoprgb2=1;
        }
        fpe_state_t reduced=s;
        utShaderKey(&reduced);
        for(int v=0;v<2;v++){
            const char* const* (*shader)(shaderconv_need_t*,fpe_state_t*)=v?fpe_VertexShader:fpe_FragmentShader;
            char* original=strdup(*shader(NULL,&s));
            const char* canonical=*shader(NULL,&reduced);
            if(strcmp(original,canonical)){
                fprintf(stderr,"Shader mismatch %d %d %d %d %d\n%s\n%s\n",rgb,alpha,fmt,variant,v,original,canonical);
                return 1;
            }
            free(original);
        }
        ++cases;
    }
    fprintf(stderr,"GL4ES generated identical vertex and fragment code for %d cache-key cases\n",cases);
    // Exercise each position / spotlight choice independently, including
    // the six and eight light materials that create the biggest stalls.
    for(int count=0;count<=8;++count)
    for(int j=0;j<32;++j){
        fpe_state_t lit={0};
        lit.lighting=lit.light_localviewer=1;
        lit.color_material=j&1;
        lit.cm_front_mode=lit.cm_back_mode=FPE_CM_EMISSION;
        lit.fog=(j>>1)&1;
        lit.fogmode=FPE_FOG_LINEAR;
        lit.utLayered=(j>>2)&1;
        lit.light=(1u<<count)-1;
        lit.light_direction=((j&8)?lit.light:j*37)&lit.light;
        lit.light_cutoff180=((j&16)?lit.light:j*97)&lit.light;
        fpe_state_t shared=lit;
        shared.utVariableLight=count!=0;
        utShaderKey(&shared);
        int grouped=lit.utLayered && count>0 && count<=4;
        if(shared.light!=(grouped?15:lit.light) || shared.light_direction || shared.light_cutoff180 ||
           shared.utLightSet!=grouped || shared.utDepthFog!=lit.utLayered)return 2;
        printf("%d %d %d %d %d %d\n",count,lit.light_direction,lit.light_cutoff180,lit.fog,
               shared.utLightSet,shared.utDepthFog);
        puts(*fpe_VertexShader(NULL,&lit));
        puts("--end--");
        puts(*fpe_VertexShader(NULL,&shared));
        puts("--end--");
        puts(*fpe_FragmentShader(NULL,&lit));
        puts("--end--");
        puts(*fpe_FragmentShader(NULL,&shared));
        puts("--end--");
    }
    fpe_state_t special={0};
    special.lighting=special.utLayered=special.utVariableLight=special.fog=1;
    special.fogmode=FPE_FOG_LINEAR;
    special.fogsource=FPE_FOG_SRC_COORD;
    special.light=5;
    utShaderKey(&special);
    if(special.utLightSet || special.utDepthFog || special.light!=5)return 3;
    special.vertex_prg_enable=1;
    special.light=3;
    special.fog=0;
    fpe_state_t before=special;
    utShaderKey(&special);
    if(memcmp(&special,&before,sizeof(before)))return 4;
    return 0;
}
"""
binary="build/test-shader"
subprocess.run(["clang","-std=gnu11","-O1","-Wno-logical-not-parentheses","-Iquest/vr","-I"+str(gl),str(gl/"string_utils.c"),
                "-x","c","-","-o",binary],input=test.encode("latin1"),check=True)
output=subprocess.run([binary],check=True,stdout=subprocess.PIPE,text=True).stdout
# Specialize the emitted runtime branches for the supplied uniform values.
# Compare the complete results, including both eye transforms, with GL4ES.
def unwrap(shader,start,keep):
    i=shader.index(start)
    j=i+len(start)
    level=1
    for m in re.finditer('[{}]',shader[j:]):
        level+=1 if m[0]=='{' else -1
        if level==0:
            assert shader[j+m.end()]=='\n'
            return shader[:i]+(shader[j:j+m.start()] if keep else '')+shader[j+m.end()+1:]
    raise RuntimeError('lost closing brace')
def specialize(v,w,f,g,mask,fog,lightset,depth):
    if lightset:
        w=w.replace("uniform mediump vec2 utScene;\n","")
        for idx in range(1,4):
            keep=mask&(1<<idx)
            w=unwrap(w,"if (utScene.x >= %d.) {\n"%(1<<idx),keep)
            if not keep:
                w=re.sub(r"^uniform _gl4es_FPELightSourceParameters1 _gl4es_LightSource_%d;\n"%idx,"",w,flags=re.M)
                w=re.sub(r"^uniform _gl4es_LightProducts _gl4es_(Back|Front)LightProduct_%d;\n"%idx,"",w,flags=re.M)
    if depth:
        g=g.replace("uniform mediump vec2 utScene;\n","")
        g=unwrap(g,"if (utScene.y > 0.) {\n",fog)
        if not fog:
            w=re.sub(r"^varying \w+ float FogSrc;\n|^FogSrc = vertex.z;\n","",w,flags=re.M)
            g=re.sub(r"^varying \w+ float FogSrc;\n","",g,flags=re.M)
            if 'vertex =' not in v and w.count('vertex')==1:
                w=re.sub(r"^.*\bvec4 vertex = [^;]+;\n","",w,flags=re.M)
    return w,g
def canonical(s):
    tags=r"^(?:uniform|varying) \w+ [^\n;]*;\n"
    return ''.join(sorted(re.findall(tags,s,flags=re.M)))+re.sub(tags,'',s,flags=re.M)
chunks=output.split("--end--\n")
assert len(chunks)==4*9*32+1 and not chunks[-1]
for i in range(0,len(chunks)-1,4):
    flags,original=chunks[i].split("\n",1)
    count,position,spot,fog,lightset,depth=map(int,flags.split())
    variable,frag,shared=chunks[i+1:i+4]
    variable,shared=specialize(original,variable,frag,shared,(1<<count)-1,fog,lightset,depth)
    assert canonical(frag)==canonical(shared),flags
    for light in range(count):
        point=bool(position & (1<<light))
        name=f"_gl4es_LightSource_{light}"
        if not point:
            variable=variable.replace(f"_gl4es_FPELightSourceParameters1 {name};",
                                      f"_gl4es_FPELightSourceParameters0 {name};")
        start=re.escape(f"if({name}.position.w == 0.) {{\n")
        variable,n=re.subn(start+r"(.*?)\} else \{\n(.*?)\}\n",r"\2" if point else r"\1",
                           variable,flags=re.S)
        assert n==1
        start=re.escape(f"if({name}.spotCosCutoff > -0.5) {{\n")
        variable,n=re.subn(start+r"(.*?)\}\n",r"\1" if spot & (1<<light) else "",
                           variable,flags=re.S)
        assert n==1
    assert canonical(variable)==canonical(original),flags
print("Lighting and fog match original GL4ES programs for 288 mono/stereo cases")
