from pathlib import Path
import os
import tarfile
root=Path(__file__).resolve().parents[2]
up=root/'.local/upstream'
eng=up/'UT2004-Android-55/engine'
vr=root/'quest/vr'
archive=tarfile.open(up/'release.tar.gz')
def load(name):
    global path,s
    path=eng/name
    s=archive.extractfile(str(path.relative_to(up))).read().decode('latin1')
def change(a,b,n=1):
    global s
    assert a in s, a
    s=s.replace(a,b,n)
def save():
    data=s.encode('latin1')
    if path.read_bytes()!=data:path.write_bytes(data)
def engine(name):
    load('Source/Engine/Src/'+name+'.cpp')
    change('#include "EnginePrivate.h"', '#include "EnginePrivate.h"\n#include "utquest.h"')
for dest,src in [('utquest.h','engine.h'),('bridge.h','bridge.h'),('weapon.h','weapon.h'),('panel.h','panel.h'),
                 ('utrepair.h','repair.h'),('menu.h','menu.h'),('turn.h','turn.h'),('utkeyboard.h','keyboard.h'),
                 ('wheel.h','wheel.h'),('utloadout.h','loadout.h'),('utwheel-draw.h','wheel-draw.h'),
                 ('views.h','views.h'),('dodge.h','dodge.h'),('beam.h','beam.h'),('tracer.h','tracer.h')]:
    target=eng/'Source/Engine/Src'/dest
    data=(vr/src).read_bytes()
    if not target.exists() or target.read_bytes()!=data:target.write_bytes(data)
load('Source/SDLLaunch/CMakeLists.txt')
s+='\nif(ANDROID)\n  target_link_libraries(SDLLaunch "${CMAKE_BINARY_DIR}/libscreen.so")\nendif()\n'
save()
load('Source/SDLLaunch/Src/SDLLaunch.cpp')
if os.environ.get('UT_BENCHMARK'):
    # Do not use UE's -benchmark. It changes the simulation clock.
    change('Engine = InitEngine();','''{
            INT vrSeed=0;
            if(Parse(appCmdLine(),TEXT("VRSEED="),vrSeed))appRandInit(vrSeed);
            Engine = InitEngine();
        }''')
else:
    # Replace only the static config lookup. The existing SDL limiter waits for
    # the remaining frame budget after XR, and retains lower server tick limits.
    change('#include <time.h>', 'extern "C" float utFrameLimit();\n#include <time.h>')
    start=s.index('// [Engine.Engine] FrameRateCap=')
    end=s.index('if( MaxFps > 0.f',start)
    s=s[:start]+'const FLOAT MaxFps = utFrameLimit();\n        '+s[end:]
save()
# Keep the original batch size, object lifetimes and cleanup order.
fields=(vr/'plain-fields.h').read_text().replace('#pragma once','')
load('Source/Core/Src/UnClass.cpp')
mark='void UStruct::CleanupDestroyed( BYTE* Data )'
change(mark,fields+'\n'+mark)
change('''for( UProperty* Ref=RefLink; Ref; Ref=Ref->NextRef )
			Ref->CleanupDestroyed(Data+Ref->Offset);''','''for( UProperty* Ref=RefLink; Ref; Ref=Ref->NextRef ){
            BYTE* slot=Data+Ref->Offset;
            if(!utEmptyField(Ref,slot))Ref->CleanupDestroyed(slot);
        }''')
save()
load('Source/Core/Src/UnProp.cpp')
mark='void UArrayProperty::CleanupDestroyed( BYTE* Data ) const'
change(mark,fields+'\n'+mark)
i=s.index('for(int j=0; j<A->Num(); j++)',s.index(mark))
s=s[:i]+'''if(utSkipArrayCleanup(A->Num(),GIsEditor,Inner) || utCleanupObjectArray(A,GIsEditor,Inner))continue;
        '''+s[i:]
save()
load('Deps/gl4es/src/gl/framebuffers.c')
# GL4ES restores its logical framebuffer zero when a mirror or a GUI preview
# finishes. During an eye pass, zero must resolve to that eye's borrowed FBO.
change('void APIENTRY_GL4ES gl4es_glBindFramebuffer(', '''static int utLayered;
int utLayeredDrawing(void) {
    return utLayered && !glstate->fbo.current_fb->id;
}
void utGl4esTarget(unsigned target,int layered) {
    glstate->fbo.mainfbo_fbo = target;
    utLayered = target && layered;
}

void APIENTRY_GL4ES gl4es_glBindFramebuffer(''')
save()
# Layered shaders need a separate GL4ES cache key. The menu and offscreen
# textures continue to use regular GLES programs even in a stereo session.
load('Deps/gl4es/src/gl/fpe.h')
change('} fpe_state_t;', '''    uint32_t utLayered:1;
    uint32_t utVariableLight:1;
    uint32_t utLightSet:1;
    uint32_t utDepthFog:1;
    uint32_t utReserved:28;
} fpe_state_t;''')
save()
load('Deps/gl4es/src/gl/program.h')
change('builtin_matrix[MAT_MAX];','''builtin_matrix[MAT_MAX];
    unsigned utMatrixSerial;
    GLint utMatrixLocation;
    // Zero means absent, otherwise uniform location plus one.
    GLint utOptionsLocation;
    unsigned utSceneOptions;''')
save()
load('Deps/gl4es/src/gl/fpe_cache.c')
# Reduce the cost of switching programs on a draw. Keep the cache's
# full key comparison and the separate on-disk format unchanged.
start=s.index('static kh_inline khint_t _hash_fpe(')
stop=s.index('#define kh_fpe_hash_func',start)
assert '#define kh_fpe_hash_equal(a, b) (memcmp(a, b, sizeof(fpe_state_t)) == 0)' in s
s=s[:start]+(vr/'state-bucket.h').read_text().replace('#pragma once','')+'''
static kh_inline khint_t _hash_fpe(fpe_state_t *p){
    return utStateBucket(p,sizeof(*p));
}
'''+s[stop:]
change('int fpe_GetProgramPSA(GLuint program, fpe_state_t* state)\n{',
       (vr/'program-cache.h').read_text()+'''
int fpe_GetProgramPSA(GLuint program, fpe_state_t* state)
{
    if(utProgramDirectory())return utLoadProgram(program,state);''')
change('void fpe_AddProgramPSA(GLuint program, fpe_state_t* state)\n{','''void fpe_AddProgramPSA(GLuint program, fpe_state_t* state)
{
    if(utProgramDirectory()){utStoreProgram(program,state);return;}''')
save()
load('Deps/gl4es/src/gl/fpe.c')
# The first range follows the regular GL4ES path. Reuse that state only
# with the original GPU index buffer and no temporary attribute conversions.
ranges=(vr/'static-ranges.h').read_text().replace('#pragma once','')
name='void APIENTRY_GL4ES fpe_glDrawElements('
change(name,ranges+'\nUTStaticRanges* utPendingRanges;\n'+name)
change('    gles_glDrawElements(mode, count, type, indices);','''    gles_glDrawElements(mode, count, type, indices);
    UTStaticRanges* r=utPendingRanges;
    if(r && use_vbo && !scratch.size && mode==GL_TRIANGLES && type==GL_UNSIGNED_SHORT &&
       utMatchRanges(r,glstate->vao->elements->buffer,glstate->vao->elements->size,(uintptr_t)indices,count)){
        for(int i=1;i<r->count;++i)
            gles_glDrawElements(mode,r->part[i].indices,type,(const void*)((uintptr_t)r->part[i].first*2));
        r->submitted=1;
    }''')
change('int APIENTRY_GL4ES fpe_program(int ispoint) {',(vr/'shader-key.h').read_text()+'''
extern int utLayeredDrawing(void);
extern int utSharedLights(void);
static GLfloat utMatrices[32];
static unsigned utMatrixSerial=1;
void utGl4esMatrices(const float *pair) {
    if(memcmp(utMatrices,pair,sizeof(utMatrices))){
        memcpy(utMatrices,pair,sizeof(utMatrices));
        ++utMatrixSerial;
    }
}
int APIENTRY_GL4ES fpe_program(int ispoint) {
    fpe_state_t* live=glstate->fpe_state;
    live->utLayered=utLayeredDrawing();
    live->utVariableLight=live->lighting && live->light && !live->vertex_prg_enable &&
                          !live->fragment_prg_enable && utSharedLights();
    live->utLightSet=live->utDepthFog=live->utReserved=0;''')
change('fpe_ReleventState(&state, glstate->fpe_state, 1);','''fpe_ReleventState(&state, glstate->fpe_state, 1);
    utShaderKey(&state);''')
# The fixed-function emulator sets whole blocks of light, matrix and sampler
# parameters. Don't compute arguments or enter the GL wrappers for absent
# uniforms. Keep public entry points and user-program error checks unchanged.
start=s.index('int realize_glenv(')
stop=s.index('\n}',start)
for name in ('GoUniformfv','GoUniformiv','GoUniformMatrix4fv','GoUniformMatrix3fv'):
    assert name+'(' in s[start:stop]
    s=s[:stop]+'\n#undef '+name+s[stop:]
    s=s[:start]+f'#define {name}(p,loc,...) do {{ GLint u=(loc); if(u!=-1){name}(p,u,__VA_ARGS__); }} while(0)\n'+s[start:]
    stop=s.index('\n}',start)
if os.environ.get('UT_BENCHMARK'):
    change('glstate->fpe->prog = gl4es_glCreateProgram();','''double utStart=fpe_Milliseconds();
        glstate->fpe->prog = gl4es_glCreateProgram();''')
    change('        // now find the program','''        extern void utProfileBuild(int,double);
        utProfileBuild(0,fpe_Milliseconds()-utStart);
        // now find the program''')
change('    // Texture Unit managements','''    if(utLayeredDrawing() && glprogram->utMatrixSerial!=utMatrixSerial){
        LOAD_GLES2(glGetUniformLocation);
        LOAD_GLES2(glUniformMatrix4fv);
        if(!glprogram->utMatrixSerial){
            glprogram->utMatrixLocation=gles_glGetUniformLocation(glprogram->id,"utEyeProjection[0]");
            glprogram->utOptionsLocation=gles_glGetUniformLocation(glprogram->id,"utScene")+1;
            glprogram->utSceneOptions=~0u;
        }
        gles_glUniformMatrix4fv(glprogram->utMatrixLocation,2,GL_FALSE,utMatrices);
        glprogram->utMatrixSerial=utMatrixSerial;
    }
    if(glprogram->utOptionsLocation){
        const unsigned lights=glstate->fpe_state->light;
        const unsigned fog=glstate->fpe_state->fog;
        // Reusing a program can change the mask even within the same eye pair.
        const unsigned bits=lights|(fog<<8);
        if(bits!=glprogram->utSceneOptions){
            LOAD_GLES2(glUniform2f);
            gles_glUniform2f(glprogram->utOptionsLocation-1,lights,fog);
            glprogram->utSceneOptions=bits;
        }
    }
    // Texture Unit managements''')

change('if(glprogram->builtin_lights[i].has) {','''if(glprogram->utOptionsLocation && !(glstate->fpe_state->light & (1u<<i)))continue;
            if(glprogram->builtin_lights[i].has) {''')

# Select the same source for asynchronous linking, direct builds and error logs.
# Only the shared programs need the expanded light mask or the fog branch.
for func in ("fpe_VertexShader", "fpe_FragmentShader"):
    src=func+"(NULL, glstate->fpe_state)"
    assert s.count(src)==4
    change(src,func+"(NULL, (fpe->state.utLightSet || fpe->state.utDepthFog) ? &fpe->state : glstate->fpe_state)")
    change(src,func+"(NULL, (state.utLightSet || state.utDepthFog) ? &state : glstate->fpe_state)",-1)

save()
# Only the engine's dynamic vertex stream can promise a never-before-used
# range. Leave public GL4ES map/subdata and static resources untouched.
load('Deps/gl4es/src/gl/buffers.c')
change('void APIENTRY_GL4ES gl4es_glBufferSubData(','''extern int utMappedUpload(int,int,const void*);
int utWriteUnusedRange(int offset,int size,const void* data){
    GLenum target=GL_ARRAY_BUFFER;
    glbuffer_t* buff=getbuffer_buffer(target);
    if(!buff || !buff->data || !buff->real_buffer || buff->mapped ||
       offset<0 || size<=0 || offset>buff->size || size>buff->size-offset)return 0;
    VaoSharedClear(glstate->vao);
    LOAD_GLES(glBindBuffer);
    bindBuffer(target,buff->real_buffer);
    if(!utMappedUpload(offset,size,data))return 0;
    // GL4ES keeps a host copy for attribute conversion and emulated draws.
    memcpy((char*)buff->data+offset,data,size);
    noerrorShim();
    return 1;
}
void APIENTRY_GL4ES gl4es_glBufferSubData(''')
save()
load('Source/GL4ESDrv/Inc/GL4ESResource.h')
change('class FGL4ESIndexBufferARB_VBO : public FGL4ESIndexBuffer', '''struct UTIndexPool;
class FGL4ESIndexBufferARB_VBO : public FGL4ESIndexBuffer''')
idx=s.index('class FGL4ESIndexBufferARB_VBO')
s=s[:idx]+s[idx:].replace('public:', '''UTIndexPool* utPool=nullptr;
    GLuint utSelected=0;
public:''',1).replace('((PTRINT) Buffer)', '((PTRINT) (utSelected?utSelected:Buffer))',1)
save()
load('Source/GL4ESDrv/Src/GL4ESResource.cpp')
change('#include "GL4ESDrv.h"', '#include "GL4ESDrv.h"\nextern "C" int utStreamBuffers();')
change('guard(FGL4ESIndexBufferARB_VBO::~FGL4ESIndexBufferARB_VBO);','''guard(FGL4ESIndexBufferARB_VBO::~FGL4ESIndexBufferARB_VBO);
    if(utPool){utPool->release(RenDev);delete utPool;}''')
change('FGL4ESIndexBufferARB_VBO::~FGL4ESIndexBufferARB_VBO()',
       (vr/'index-pool.h').read_text()+'''
extern "C" int utCacheIndices();
FGL4ESIndexBufferARB_VBO::~FGL4ESIndexBufferARB_VBO()''')
if os.environ.get('UT_BENCHMARK'):
    change('void FGL4ESTexture::Cache(','''extern "C" void utProfileBuild(int,double);
struct UTTextureTimer {
    double start=appSeconds();
    ~UTTextureTimer(){utProfileBuild(1,(appSeconds()-start)*1000.);}
};
void FGL4ESTexture::Cache(''')
    change('guard(FGL4ESTexture::Cache);','guard(FGL4ESTexture::Cache);\n    UTTextureTimer utCacheTime;')
# Fill each stream once. The dynamic index path replaces the entire store
# on a miss. Dynamic vertices can use aligned ranges within a larger store.
bind_indices='RenDev->glBindBufferARB( GL_ELEMENT_ARRAY_BUFFER_ARB, Buffer );'
idx=s.index('INT FGL4ESIndexBufferARB_VBO::AddIndices(')
assert bind_indices in s[idx:]
s=s[:idx]+s[idx:].replace(bind_indices,'utSelected=0;',1)
for target,fill in [('GL_ARRAY_BUFFER_ARB','Stream->GetStreamData'),
                    ('GL_ELEMENT_ARRAY_BUFFER_ARB','IndexBuffer->GetContents')]:
    old=f'RenDev->glBufferDataARB( {target}, Size, NULL, GL_DYNAMIC_DRAW_ARB );'
    bind=bind_indices if target=='GL_ELEMENT_ARRAY_BUFFER_ARB' else ''
    change(old,f'''if(Size>0 && utStreamBuffers()){{
        FMemMark memory(GMem);
        BYTE* stream=New<BYTE>(GMem,Size);
        {fill}(stream);
        {bind}
        RenDev->glBufferDataARB({target},Size,stream,GL_DYNAMIC_DRAW_ARB);
        memory.Pop();
        return 0;
    }}
    {bind}
    {old}''')
name='INT FGL4ESVertexStreamARB_VBO::AddVertices(FVertexStream* Stream)'
change(name, (vr/'vertex-stream.h').read_text().replace('#pragma once','')+'''
extern "C" int utWriteUnusedRange(int,int,const void*);
'''+name)
idx=s.index(name)
tail=s[idx:]
assert 'INT Size = Abs(Stream->GetSize());' in tail
s=s[:idx]+tail.replace('INT Size = Abs(Stream->GetSize());',
    'const INT requested=Stream->GetSize();\n    INT Size=Abs(requested);',1)
change('''RenDev->glBufferDataARB(GL_ARRAY_BUFFER_ARB,Size,stream,GL_DYNAMIC_DRAW_ARB);
        memory.Pop();
        return 0;''','''const INT base=UTVertexStream::upload(RenDev,Tail,CachedSize,stream,Size,
            Stream->GetStride(),requested<0,utWriteUnusedRange);
        memory.Pop();
        return base;''')
change('RenDev->glBufferDataARB( GL_ARRAY_BUFFER_ARB, Size, NULL, GL_DYNAMIC_DRAW_ARB );',
       '''Tail=0;
    RenDev->glBufferDataARB( GL_ARRAY_BUFFER_ARB, Size, NULL, GL_DYNAMIC_DRAW_ARB );''')
change('IndexBuffer->GetContents(stream);','''IndexBuffer->GetContents(stream);
        if(Size<=UTIndexPool::limit && utCacheIndices()){
            if(!utPool)utPool=new UTIndexPool;
            bool hit=false;
            utSelected=utPool->select(RenDev,stream,Size,hit);
            if(utSelected){memory.Pop();return 0;}
        }''')
if os.environ.get('UT_BENCHMARK'):
    change('extern "C" int utCacheIndices();','''unsigned utIndexHits,utIndexAttempts;
extern "C" int utCacheIndices();''')
    change('if(utSelected){memory.Pop();return 0;}','''++utIndexAttempts;
            utIndexHits+=hit;
            if(utSelected){memory.Pop();return 0;}''')
save()
load('Deps/gl4es/src/gl/fpe_shader.c')
# The original generator specializes both the point/directional and the
# spotlight branches for every light. Emit both original calculations once
# and let the already uploaded position and cosine select them per draw.
change('int lighting = state->lighting;', '''int lighting = state->lighting;
    const int variableLights = state->utVariableLight && !need;''')
change('(state->light_direction>>i&1)?1:0, i);',
       '(variableLights || (state->light_direction>>i&1))?1:0, i);')
change('if((state->light_direction>>i&1)==0) { // flag',r'''if(variableLights) {
                    sprintf(buff, "if(_gl4es_LightSource_%d.position.w == 0.) {\n", i);
                    ShadAppend(buff);
                }
                if(variableLights || (state->light_direction>>i&1)==0) { // flag''')
change(r'''                } else {
                    sprintf(buff, "VP = _gl4es_LightSource_%d.position.xyz - vertex.xyz;\n", i);''',r'''                }
                if(variableLights) ShadAppend("} else {\n");
                if(variableLights || (state->light_direction>>i&1)!=0) {
                    sprintf(buff, "VP = _gl4es_LightSource_%d.position.xyz - vertex.xyz;\n", i);''')
# GL4ES light.c accepts 0..90 degrees or exactly 180. At 90 degrees
# cosf may be slightly negative. Only the disabled cone has cosine -1.
change(r'''                // spot depend on spotlight cutoff angle
                if((state->light_cutoff180>>i&1)==0) {
                    //ShadAppend("spot = 1.0;\n");
                } else {''',r'''                if(variableLights) {
                    ShadAppend("}\n");
                    sprintf(buff, "if(_gl4es_LightSource_%d.spotCosCutoff > -0.5) {\n", i);
                    ShadAppend(buff);
                }
                if(variableLights || (state->light_cutoff180>>i&1)!=0) {''')
change(r'ShadAppend("att *= spot;\n");',r'''ShadAppend("att *= spot;\n");
                    if(variableLights) ShadAppend("}\n");''')
change(r'ShadAppend("gl_Position = gl_ModelViewProjectionMatrix * gl_Vertex;\n");',r'''if(state->utLayered)
        ShadAppend("gl_Position = utEyeProjection[int(gl_ViewID_OVR)] * (gl_ModelViewMatrix * gl_Vertex);\n");
    else ShadAppend("gl_Position = gl_ModelViewProjectionMatrix * gl_Vertex;\n");''')

change(r'ShadAppend("\nvoid main() {\n");',r'''if(state->utLightSet && !need)ShadAppend("uniform mediump vec2 utScene;\n");
    ShadAppend("\nvoid main() {\n");''')
change('                // enabled light i',r'''                if(state->utLightSet && !need && i){
                    sprintf(buff,"if (utScene.x >= %d.) {\n",1<<i);
                    ShadAppend(buff);
                }
                // enabled light i''')
change(r'''                if(comments) {
                    sprintf(buff, "// end of light %d\n", i);''',r'''                if(state->utLightSet && !need && i)ShadAppend("}\n");
                if(comments) {
                    sprintf(buff, "// end of light %d\n", i);''')
change(r'ShadAppend("void main() {\n");',r'''if(state->utDepthFog && is_default)ShadAppend("uniform mediump vec2 utScene;\n");
    ShadAppend("void main() {\n");''')
# Wrap only the original default fragment program's fog computation.
p=s.index('//*** Fog')
i=s.index('        char fogsrc[50];',p)
s=s[:i]+r'''        if(state->utDepthFog && is_default)ShadAppend("if (utScene.y > 0.) {\n");
'''+s[i:]
end=r'ShadAppend("fColor.rgb = mix(gl_Fog.color.rgb, fColor.rgb, FogF);\n");'
i=s.index(end,s.index(end,p)+len(end))+len(end)
s=s[:i]+r'''
        if(state->utDepthFog && is_default)ShadAppend("}\n");'''+s[i:]

save()
load('Deps/gl4es/src/gl/shaderconv.c')
change('''  if(hardext.esversion>2)
    Tmp = ConvertToESSL300(Tmp, &tmpsize, isVertex);''',r'''  extern int utLayeredDrawing(void);
  int layered=utLayeredDrawing();
  if(hardext.esversion>2 || layered)
    Tmp = ConvertToESSL300(Tmp, &tmpsize, isVertex);
  if(layered && isVertex){
    Tmp=gl4es_inplace_replace_simple(Tmp,&tmpsize,"#version 300 es\n",
      "#version 300 es\n#extension GL_OVR_multiview2 : require\n");
    Tmp=gl4es_inplace_replace_simple(Tmp,&tmpsize,"#define GL4ES\n",
      "#define GL4ES\nlayout(num_views=2) in;\nuniform highp mat4 utEyeProjection[2];\n");
  }''')
save()
load('Source/GL4ESDrv/Inc/GL4ESRenderInterface.h')
name='class FGL4ESRenderInterface : public FRenderInterface'
change(name,(vr/'texture-stages.h').read_text().replace('#pragma once','')+'\n'+name)
change('// Deferred commit.', 'UTTextureStages utStages;\n    // Deferred commit.')
save()
load('Source/GL4ESDrv/Src/GL4ESRenderInterface.cpp')
change('#include "GL4ESDrv.h"','#include "GL4ESDrv.h"\nstatic FGL4ESRenderInterface* utLocked;')
change('guard(FGL4ESRenderInterface::Locked);','''guard(FGL4ESRenderInterface::Locked);
    utLocked=this;
    utStages.reset(RenDev->NumTextureUnits);''')
change('guard(FGL4ESRenderInterface::Unlocked);','''guard(FGL4ESRenderInterface::Unlocked);
    utLocked=nullptr;''')
change('''for( INT i=TexCoordCount; i<4; i++ )
			RenDev->glDisable( GL_TEXTURE_GEN_S + i );''',
       'utStages.finishTexGen(RenDev,s,TexCoordCount);')
change('''for( INT s=NewMaterialState->StagesUsed; s<RenDev->NumTextureUnits; s++ )
	{
		RenDev->glActiveTextureARB( GL_TEXTURE0 + s );
		RenDev->glDisable( GL_TEXTURE_2D );
		RenDev->glDisable( GL_TEXTURE_CUBE_MAP );
	}''','utStages.finishTextures(RenDev,NewMaterialState->StagesUsed);')
change('''for( INT StageIndex=CurrentState->MaterialPasses[Pass]->StagesUsed; StageIndex<RenDev->NumTextureUnits; StageIndex++ )
	{
		RenDev->glClientActiveTextureARB( GL_TEXTURE0 + StageIndex );
		RenDev->glDisableClientState( GL_TEXTURE_COORD_ARRAY );
	}''','utStages.finishArrays(RenDev,CurrentState->MaterialPasses[Pass]->StagesUsed);')
change('#include "GL4ESDrv.h"','#include "GL4ESDrv.h"\nextern "C" void utStereoProjection(const FMatrix&);\nextern "C" int utLayeredDrawing();')
# The custom bicubic program uses ftransform() and a single projection.
# GL4ES's built-in lightmap path also handles two-layer framebuffers.
change('if( RenDev->UseBicubicLightmaps &&', 'if( !utLayeredDrawing() && RenDev->UseBicubicLightmaps &&')
change('RenDev->glMatrixMode( GL_PROJECTION );','''utStereoProjection(CurrentState->CameraToScreen);
        RenDev->glMatrixMode( GL_PROJECTION );''')
if os.environ.get('UT_BENCHMARK'):
    # Count the passes actually sent down the GL4ES path, not the number of
    # actors. No timer calls and no cross-library dispatch in the draw loop.
    change('void FGL4ESRenderInterface::DrawPrimitive(','''static unsigned utPassCount,utPrimitiveCount;
extern unsigned utIndexHits,utIndexAttempts;
extern "C" void utSceneWork(unsigned,unsigned,unsigned,unsigned);
extern "C" void utFlushWork(){
    utSceneWork(utPassCount,utPrimitiveCount,utIndexHits,utIndexAttempts);
    utIndexHits=utIndexAttempts=0;
    utPassCount=utPrimitiveCount=0;
}
void FGL4ESRenderInterface::DrawPrimitive(''')
    change('SetLightmapProgram( CurrentState->MaterialPasses[Pass] );','''SetLightmapProgram( CurrentState->MaterialPasses[Pass] );
        ++utPassCount;
        utPrimitiveCount+=NumPrimitives;''')
# Scope the ranges to this synchronous DrawPrimitive call. Shadow renderers,
# sorted surfaces, multipass materials and client-memory indices stay separate.
s+='\n'+ranges+'''
extern "C" UTStaticRanges* utPendingRanges;
int utDrawSections(FRenderInterface* ri,FStaticMeshBatch& batch,INT* visible,INT count){
    if(count<2 || count>UT_MAX_RANGES || batch.Sorted || utPendingRanges ||
       !utLocked || ri!=utLocked || !utLayeredDrawing() ||
       !utLocked->RenDev->SUPPORTS_GL_ARB_vertex_buffer_object ||
       utLocked->RenDev->SUPPORTS_GL_ATI_element_array)return 0;
    auto* state=utLocked->CurrentState;
    if(!state || state->NumMaterialPasses!=1 || !state->IndexBuffer)return 0;
    UTStaticRanges r;
    r.buffer=(GLuint)(PTRINT)state->IndexBuffer->GetIndexData();
    r.count=r.end=r.triangles=r.submitted=0;
    const INT bytes=batch.Indices.GetSize();
    for(INT i=0;i<count;++i){
        const auto& e=batch.Elements(visible[i]);
        if(!utAddRange(&r,bytes,e.FirstIndex,e.NumPrimitives))return 0;
    }
    const auto& first=batch.Elements(visible[0]);
    struct Scope {
        Scope(UTStaticRanges& r){utPendingRanges=&r;}
        ~Scope(){utPendingRanges=nullptr;}
    } scope(r);
    ri->DrawPrimitive(PT_TriangleList,first.FirstIndex,first.NumPrimitives,first.MinVertexIndex,first.MaxVertexIndex);
    if(!r.submitted)return 1;
'''
if os.environ.get('UT_BENCHMARK'):
    s+='''    utPassCount+=count-1;
    utPrimitiveCount+=r.triangles-first.NumPrimitives;
'''
s+='''    return count;
}
'''
save()
engine('UnRenderBatch')
change('void FStaticMeshBatchList::Render(','''extern int utDrawSections(FRenderInterface*,FStaticMeshBatch&,INT*,INT);
void FStaticMeshBatchList::Render(''')
mark='RI->SetIndexBuffer(&Batch.Indices,0);'
change(mark,mark+'''
            const INT utDrawn=SceneNode->Viewport->Precaching ? 0 : utDrawSections(RI,Batch,
                VisibleBatchElements[Batches[BatchIndex]],NumVisibleBatchElements[Batches[BatchIndex]]);''')
mark='RI->DrawPrimitive(PT_TriangleList,Element.FirstIndex,Element.NumPrimitives,Element.MinVertexIndex,Element.MaxVertexIndex);'
change(mark,'if(ElementIndex>=utDrawn)'+mark)
save()
engine('UnRenderVisibility')
change('static void RenderActor(FRenderState& RenderState,FDynamicActor* DynamicActor)',
       (vr/'shadow-visibility.h').read_text().replace('#pragma once','')+'''
extern "C" int utLayeredDrawing();
static void RenderActor(FRenderState& RenderState,FDynamicActor* DynamicActor)''')
# Filter the deduplicated list. Testing inside the BSP leaf loop would
# repeatedly transform the same mesh for every rejected projector.
change('UBOOL RenderBatched = 1;','''if(ActorProjectors && RenderActor->bStatic && RenderActor->DrawType==DT_StaticMesh &&
       RenderActor->StaticMesh && !RenderState.SceneNode->Parent && utLayeredDrawing()){
        for(auto** it=&ActorProjectors;*it;){
            auto* p=(*it)->Element;
            if(p->Material && p->Material->IsA(UShadowBitmapMaterial::StaticClass()) &&
               !utReceivesShadow(DynamicActor->LocalToWorld,*RenderActor->StaticMesh,p->FrustumPlanes))
                *it=(*it)->Next;
            else it=&(*it)->Next;
        }
    }
    UBOOL RenderBatched = 1;''')
save()
engine('UnRenderStaticMesh')
# UE visits these sections twice. Only one of those passes draws a given
# section. Avoid rebuilding the material in the pass that skips the draw.
mark='Material = CalcMaterialOverride(Actor, Material); // sjs'
assert s.count(mark)==2
change(mark,'if((Pass!=0)!=!!RequiresSorting)continue;\n'+'\t'*6+mark,2)
pos=s.index('void RenderStaticMesh(')
for _ in range(2):
    pos=s.index('// Render the dynamic projectors hitting the static mesh.',pos)
    pos=s.index('if(!SceneNode->Viewport->IsWire()',pos)
    s=s[:pos]+'if(Projectors && '+s[pos+3:]
save()
load('Source/GL4ESDrv/Src/GL4ESRenderDevice.cpp')
change('#include "GL4ESDrv.h"', '''#include "GL4ESDrv.h"
extern "C" int utOwnsPresentation();
extern "C" void utSwapDuration(double);''')
change('SDL_GL_SwapWindow((SDL_Window*)Viewport->GetWindow());','''if(!utOwnsPresentation()){
        DOUBLE before = appSeconds();
        SDL_GL_SwapWindow((SDL_Window*)Viewport->GetWindow());
        utSwapDuration((appSeconds()-before)*1000.);
    }''')
save()
load('Source/SDL2Drv/Src/SDL2Viewport.cpp')
change('SDL_GL_CONTEXT_MAJOR_VERSION, 2','SDL_GL_CONTEXT_MAJOR_VERSION, 3')
change('''        if( !Window )
        {
            appErrorf( TEXT("SDL_CreateWindow failed: %s")''','''#if defined(__ANDROID__)
        // The initial surface sometimes vanishes while the headset wakes.
        // Retry this one transient condition, without spinning or delaying quit.
        for(int retry=0; !Window && retry<60 && !SDL_HasEvent(SDL_QUIT)
                && SDL_strstr(SDL_GetError(),"Could not fetch native window"); ++retry) {
            SDL_Delay(100);
            Window=SDL_CreateWindow("Unreal Tournament 2004", SDL_WINDOWPOS_CENTERED,
                SDL_WINDOWPOS_CENTERED,OpenX,OpenY,SDL_WINDOW_OPENGL|SDL_WINDOW_RESIZABLE);
        }
#endif
        if( !Window )
        {
            appErrorf( TEXT("SDL_CreateWindow failed: %s")''')
change('#include "SDL2Drv.h"','#include "SDL2Drv.h"\nextern "C" void utCloseScreen();')
change('SDL_GL_DeleteContext( GLContext );','utCloseScreen();\n        SDL_GL_DeleteContext( GLContext );')
# Touch drives the GUI's absolute coordinates. Android's system cursor is
# outside the OpenXR layer, so let the game draw its own cursor.
change('\n    bWindowsMouseAvailable = !(NewBlitFlags & BLIT_Fullscreen);',
       '\n    bWindowsMouseAvailable = 1;')
change('const UBOOL Shown = GPadCursor && GUIController && GUIController->bActive;',
       'const UBOOL Shown = GUIController && GUIController->bActive;')
save()
load('Source/XInterface/Src/UnGUICore.cpp')
change('IMPLEMENT_CLASS(UGUIController);',(vr/'edit.h').read_text()+(vr/'options-page.h').read_text()+'\nIMPLEMENT_CLASS(UGUIController);')
change('MouseReleased();\n\t\t\t}\n\t\t\tbIgnoreNextRelease=false;',
       'MouseReleased();\n                utClickEditor(this);\n            }\n            bIgnoreNextRelease=false;')
# The absolute hit used for hover and drag must agree with the drawn cursor,
# independent of the user's setting for mouse sensitivity.
change('guard(UGUIController::LookUnderCursor);','''guard(UGUIController::LookUnderCursor);
    if(ViewportOwner && ViewportOwner->bShowWindowsMouse){
        MouseX=ViewportOwner->WindowsMouseX;
        MouseY=ViewportOwner->WindowsMouseY;
    }''')
save()
engine('UnGame')
if os.environ.get('UT_BENCHMARK'):
    change('void UGameEngine::Tick( FLOAT DeltaSeconds )','''extern "C" const char* utNextArena();
void UGameEngine::Tick( FLOAT DeltaSeconds )''')
    change('if( Client && Client->Viewports.Num() && Client->Viewports(0)->TravelURL!=TEXT("") )',
           '''if(Client && Client->Viewports.Num() && Client->Viewports(0)->TravelURL==TEXT("")){
        if(const char* url=utNextArena())
            SetClientTravel(Client->Viewports(0),appFromAnsi(url),0,TRAVEL_Absolute);
    }
    if( Client && Client->Viewports.Num() && Client->Viewports(0)->TravelURL!=TEXT("") )''')
change('void UGameEngine::Draw(', '''#include "utkeyboard.h"
#include "utloadout.h"
#include "utwheel-draw.h"
extern "C" void utSyncEditor(UViewport*,bool);
extern "C" bool utOptionsPage(UViewport*);
static bool utLiftSeat(AVehicle* seat){
    // Chopper derivatives and Manta consume Rise. The Assault fighter uses
    // aUp for roll and flies up/down by pitch instead.
    for(auto* type=seat->GetClass();type;type=type->GetSuperClass()){
        const TCHAR* name=type->GetName();
        if(!appStricmp(name,TEXT("ONSChopperCraft")) ||
           !appStricmp(name,TEXT("ONSHoverBike")))return true;
    }
    return false;
}
UTView utVR;
extern "C" void utGl4esMatrices(const float*);
extern "C" void utStereoProjection(const FMatrix& projection){
    if(utVR.eye<0 || !utVR.frame.multiview)return;
    FMatrix pair[2];
    utVR.projections(projection,pair);
    utGl4esMatrices(&pair[0].M[0][0]);
}
void UGameEngine::Draw(''')
# Keep turret and cockpit transforms, suppress only the scripted view kick.
change('Viewport->Actor->eventPlayerCalcView(CameraActor,CameraLocation,CameraRotation);','''{
        auto* pc=Viewport->Actor;
        auto shake=pc->ShakeRot;
        auto offset=pc->ShakeOffset;
        if(Cast<AVehicle>(pc->Pawn)){
            pc->ShakeRot=FRotator(0,0,0);
            pc->ShakeOffset=FVector(0,0,0);
        }
        pc->eventPlayerCalcView(CameraActor,CameraLocation,CameraRotation);
        pc->ShakeRot=shake;
        pc->ShakeOffset=offset;
    }''')
change('FScopedAutoFov AutoFovScope( Viewport );','''// Change the logical target before Lock sets GL viewport and scissor.
    // The SDL surface stays put, so this never recreates the EGL context.
    const bool gui=Viewport->GUIController && Viewport->GUIController->bActive;
    const bool menu=gui || Viewport->bShowWindowsMouse || (Viewport->Canvas && !Viewport->Canvas->bRenderLevel);
    const INT width=menu?MenuPanel::pixelsX:vrEyeWidth;
    const INT height=menu?MenuPanel::pixelsY:vrEyeHeight;
    if(Viewport->SizeX!=width || Viewport->SizeY!=height){
        Viewport->SizeX=width;
        Viewport->SizeY=height;
        if(Viewport->GUIController)Viewport->GUIController->ResolutionChanged(width,height);
        VRLOG("Viewport %s %dx%d",menu?"panel":"stereo",width,height);
    }
    FScopedAutoFov AutoFovScope( Viewport );''')
start=s.index('FPlayerSceneNode',s.index('else if(Viewport->Lock(HitData,HitSize))',s.index('void UGameEngine::Draw(')))
s=s[:start]+'''auto* seat=Cast<AVehicle>(Viewport->Actor->Pawn);
        bool mounted=seat && seat->Health>0 && CameraActor==seat;
        bool lift=mounted && (Viewport->Actor->bIsSpaceFighter || utLiftSeat(seat));
        int eyeCount=utBegin(&utVR.frame,menu,gui && utOptionsPage(Viewport),mounted,lift,
                             !menu && UTView::freeSpectator(Viewport->Actor));
        utSyncEditor(gui?Viewport:NULL,utVR.frame.keys.visible || utVR.frame.keys.turn.open);
        if(eyeCount && Client)
            utVR.frame.ramp=DisplayRamp::from(Client->Brightness,Client->Contrast,Client->Gamma);
        if(eyeCount==1 && gui){
            const auto& keys=utVR.frame.keys;
            const auto& point=keys.pointer;
            bool overlay=keys.visible || keys.turn.open || keys.turn.hover==TurnPanel::Open;
            Viewport->bPadCursor=point.valid() && !overlay;
            if(!overlay){
                // Move off controls before a pending mouse-up on tracking loss.
                FLOAT x=point.valid()?point.x:-1.f;
                FLOAT y=point.valid()?point.y:-1.f;
                FLOAT dx=x-Viewport->WindowsMouseX;
                FLOAT dy=y-Viewport->WindowsMouseY;
                Viewport->WindowsMouseX=x;
                Viewport->WindowsMouseY=y;
                if(dx)InputEvent(Viewport,IK_MouseX,IST_Axis,dx);
                if(dy)InputEvent(Viewport,IK_MouseY,IST_Axis,-dy);
            }
        }
        if(eyeCount==1 && gui && utVR.frame.keys.typed){
            int typed=utVR.frame.keys.typed;
            if(typed==8){
                InputEvent(Viewport,IK_Backspace,IST_Press,1.f);
                InputEvent(Viewport,IK_Backspace,IST_Release,0.f);
            }else Key(Viewport,(EInputKey)typed,(TCHAR)typed);
        }
        // Deproject uses NEAR_CLIPPING_PLANE as homogeneous W. The CPU frustum
        // and the GPU projection must agree on this value for all portal tests.
        const FLOAT previousNear=NEAR_CLIPPING_PLANE;
        if(eyeCount==2)NEAR_CLIPPING_PLANE=1.5f;
        utVR.aiming=false;
        if(eyeCount!=2)utVR.dodge={};
        if(eyeCount==2){
            utVR.prepare(Viewport->Actor,CameraLocation,CameraRotation,mounted);
            auto* game=GLevel->GetLevelInfo()->Game;
            auto* package=GLevel->GetOuter();
            static const UObject* lastPackage=nullptr;
            if(package && lastPackage!=package && Viewport->RenDev && Client)
                VRLOG("Graphics detail=%d extraTextures=%d minRate=%.1f batch=%d",
                    int(GLevel->GetLevelInfo()->DetailMode),int(Viewport->RenDev->DetailTextures),
                    Client->MinDesiredFrameRate,int(UseStaticMeshBatching && GLevel->UseStaticMeshBatching));
            utMatchState(package, package && lastPackage!=package?appToAnsi(package->GetName()):nullptr,
                game && !game->bWaitingToStartMatch,game?game->NumBots:-1,
                utVR.pawn && utVR.pawn->Health>0);
            lastPackage=package;
        }
        static UTLoadout wheel;
        AWeapon* wheelItems[UTLoadout::limit]={};
        auto* choice=wheel.update(utVR.aiming?utVR.pawn:nullptr,utVR.frame.wheel,wheelItems);
        const bool layered=eyeCount==2 && utVR.frame.multiview;
        for(int eye=0;eye<(layered?1:eyeCount);++eye){
            unsigned target=utRenderEye(eye);
            if(layered && !target)break;
            utGl4esTarget(target,layered);
            if(eyeCount==2){
                utVR.selectEye(eye);
                CameraLocation=utVR.camera;
                CameraRotation=utVR.cameraRot;
            }
        '''+s[start:]
if os.environ.get('UT_BENCHMARK'):
    change('UTView utVR;', '''UTView utVR;
extern "C" void utFlushWork();
extern "C" void utCombat(int,int,int,int);''')
    change('            lastPackage=package;', '''            lastPackage=package;
            auto* pawn=utVR.pawn;
            auto* gun=pawn && pawn->Health>0 ? pawn->Weapon : nullptr;
            auto* pri=Viewport->Actor->PlayerReplicationInfo;
            int firing=0;
            if(gun)for(int i=0;i<2;++i)
                if(gun->FireMode[i] && gun->FireMode[i]->bIsFiring)firing|=(1<<i);
            utCombat(firing,pawn?pawn->Health:0,pri?pri->Kills:-1,pri?int(pri->Deaths):-1);''')
idx=s.index('// Update level audio.',start)
s=s[:start]+s[start:idx].replace('Viewport->RI->Clear(0,FColor(0,0,0)', 'Viewport->RI->Clear(1,FColor(0,0,0)')+s[idx:]
s=s[:idx]+s[idx:].replace('if(Audio)','if(Audio && !eye)',1)
idx=s.index('Viewport->Precaching = 1;',idx)
s=s[:idx]+'''if(eyeCount==2 && wheel.count){
            utVR.inHUD=true;
            drawWeaponWheel(Viewport,wheel,wheelItems);
            utVR.inHUD=false;
        }else if(eyeCount==2)utVR.reticle(SceneNode,Viewport);
        if(eyeCount==1 && gui && (utVR.frame.keys.visible || utVR.frame.keys.turn.available))
            drawMenuOverlay(Viewport,utVR.frame.keys);
        utGl4esTarget(0,0);
        utFinishEye(eye);
        Viewport->LodSceneNode=NULL;
        }
        NEAR_CLIPPING_PLANE=previousNear;
        utVR.eye=-1;
        if(choice && Viewport->Actor->Pawn==utVR.pawn && utVR.pawn->Health>0)
            Viewport->Exec(*FString::Printf(TEXT("GetWeapon %s"),choice->GetPathName()),*GLog);
        if(mounted && eyeCount==2 && utVR.frame.toggleView && Viewport->Actor->Pawn==seat)
            Viewport->Exec(TEXT("ToggleBehindView"),*GLog);
        utEnd();
        '''+s[idx:]
if os.environ.get('UT_BENCHMARK'):
    change('        utEnd();','        utFlushWork();\n        utEnd();')
save()
engine('UnRender')
# Matinee's widescreen crop stretches the camera Y axis and narrows the GL
# viewport. In VR that also scales the eye offsets and lens centres. Both
# eyes must keep their native viewports and a rigid world-to-camera basis.
assert s.count('if( Viewport->bRenderCinematics )')==2
change('if( Viewport->bRenderCinematics )','if( utVR.eye<0 && Viewport->bRenderCinematics )',2)
change('guard(FLevelSceneNode::Render);','''guard(FLevelSceneNode::Render);
    UTSkyScope utSky(GetSkySceneNode()!=nullptr);''')
change('guard(FPlayerSceneNode::Render);','''guard(FPlayerSceneNode::Render);
    UTNameQueue utNames;''')
# The middle pixel is off the optical axis in an asymmetric frustum. Measure
# the distance-fog limit along camera forward, not through that pixel.
change('(Deproject(FPlane(0,0,0,NEAR_CLIPPING_PLANE)) - ViewOrigin).SafeNormal();',
       '''utVR.eye>=0 ? CameraToWorld.TransformNormal(FVector(0,0,1)).SafeNormal() :
                (Deproject(FPlane(0,0,0,NEAR_CLIPPING_PLANE)) - ViewOrigin).SafeNormal();''')
change('return ViewFrustum;','''if(utVR.eye>=0 && utVR.frame.multiview && !Viewport->IsOrtho()){
        const float padding=(utVR.eyePosition[0]-utVR.eyePosition[1]).Size()*.5f;
        for(int i=0;i<ViewFrustum.NumPlanes;++i)ViewFrustum.BoundingPlanes[i].W+=padding;
    }
    return ViewFrustum;''')
change('RI->SetCullMode(DynamicActor->Determinant * Determinant < 0.0f ? CM_CCW : CM_CW);',
       'RI->SetCullMode(utVR.drawingModel ? CM_None : (DynamicActor->Determinant * Determinant < 0.0f ? CM_CCW : CM_CW));')
idx=s.index('ScreenToCamera = CameraToScreen.Inverse();',s.index('void FCameraSceneNode::UpdateMatrices'))
s=s[:idx]+'''if(utVR.eye>=0 && !Viewport->IsOrtho())utVR.projection(CameraToScreen);
    '''+s[idx:]
change('Viewport->Actor->myHUD->eventPostRender(Viewport->Canvas);','''utVR.inHUD=utVR.eye>=0;
            utVR.marker={};
            UBOOL cross=Viewport->Actor->myHUD->bCrosshairShow;
            if(utVR.inHUD)Viewport->Actor->myHUD->bCrosshairShow=0;
            Viewport->Actor->myHUD->eventPostRender(Viewport->Canvas);
            if(utVR.inHUD && Viewport->Canvas->pCanvasUtil)Viewport->Canvas->pCanvasUtil->Flush();
            Viewport->Actor->myHUD->bCrosshairShow=cross;
            utVR.inHUD=false;''')
save()
for unit,count in [('UnPawn',2),('UnVehicle',3)]:
    engine(unit)
    projected='FPlane  screenLoc = SceneNode->Project(SceneNode->CameraToWorld.TransformFVector(camLoc));'
    assert s.count(projected)==count
    change(projected,projected+'''
        UTLabelScope utLabel(SceneNode->Viewport->Canvas,screenLoc.W);''',count)
    mark='INT index = pc->PlayerNameArray.AddZeroed();'
    change(mark,mark+'\n        utVR.rememberName(index,screenLoc.W);')
    save()
engine('UnController')
mark='SceneNode->Viewport->Canvas->Color = PlayerNameArray(i).mColor;'
change(mark,'UTLabelScope utLabel(SceneNode->Viewport->Canvas,utVR.nameDepth(i));\n        '+mark)
save()
engine('UnRenderUtil')
change('RI->SetTransform(TT_CameraToScreen,CanvasToScreen);','RI->SetTransform(TT_CameraToScreen,utVR.hud(CanvasToScreen));')
save()
engine('UnTerrain')
# A visible terrain sector can contain hundreds of off-screen instances.
# Restrict the second test to the four padded sides of the shared frustum.
# Leave the original visibility, fog, distance fade and sorting intact.
change('guard(ATerrainInfo::RenderDecorations);','''guard(ATerrainInfo::RenderDecorations);
    const bool testDetails=utVR.eye>=0 && utVR.frame.cullDetails && utVR.frame.multiview
        && !SceneNode->Viewport->IsOrtho();
    FConvexVolume details;
    if(testDetails){
        details=SceneNode->GetViewFrustum();
        if(details.NumPlanes>4)details.NumPlanes=4;
    }''')
change('INT Rendered = 0;','''const FBox& bounds=DecoLayer.StaticMesh->BoundingBox;
            const DecorationBounds local=testDetails && bounds.IsValid ?
                DecorationBounds(bounds.Min,bounds.Max) : DecorationBounds();
            INT Rendered = 0;''')
change('if ( Distance > DecoLayer.FadeoutRadius.Max )','''if ( Distance > DecoLayer.FadeoutRadius.Max ||
                    (testDetails && bounds.IsValid && !(details.SphereCheck(
                      FSphere(DecoInfo->Location,local.radius(DecoInfo->Scale))) & CF_Inside)) )''')
save()
engine('UnCanvas')
# Project vehicle lock points using the rendered head pose, not a second
# PlayerCalcView from the neutral seat. Return HUD coordinates, not eye pixels.
i=s.index('APlayerController*',s.index('guard(UCanvas::execWorldToScreen);'))
s=s[:i]+'''if(utVR.inHUD && utVR.mounted && utVR.eye>=0){
        auto d=FInverseRotationMatrix(utVR.cameraRot).TransformNormal(Location-utVR.camera);
        float shift=utVR.frame.multiview?0.f:(utVR.eye==0?.016f:-.016f);
        auto& marker=utVR.marker;
        marker.project(d.X,d.Y,d.Z,View->SizeX,View->SizeY,shift);
        float z=View->LodSceneNode && d.X>1.f?View->LodSceneNode->Project(Location).Z:0.f;
        *(FVector*)Result=FVector(marker.x,marker.y,z);
        return;
    }
    '''+s[i:]
# Isolate the game's green alignment indicator from head-locked HUD batches.
change('UMaterial* PrevMaterial = Material;', '''UMaterial* PrevMaterial = Material;
    bool target=utVR.inHUD && utVR.mounted && utVR.frame.multiview &&
        utVR.marker.nearTile(X+XL*.5f,Y+YL*.5f,XL,YL);
    if(target){
        pCanvasUtil->Flush();
        utVR.markerDepth=utVR.marker.depth;
    }
    bool sight=false;
    if(!target && utVR.mounted && utVR.eye>=0 && Abs(X+XL*.5f-Viewport->SizeX*.5f)<2.f){
        const auto* name=Material->GetName();
        // Remote-view masks otherwise become opaque head-locked rectangles.
        if(XL>=Viewport->SizeX && YL>=Viewport->SizeY &&
           (!appStricmp(name,TEXT("TransCamFB")) || !appStricmp(name,TEXT("TurretHud2")) ||
            !appStricmp(name,TEXT("DOMPLinesGp"))))return;
        sight=!appStricmp(name,TEXT("tankBarrelAligned")) || !appStricmp(name,TEXT("Crosshair_Circle1")) ||
              !appStricmp(name,TEXT("LinkZoomTickBar")) || !appStricmp(name,TEXT("LinkZoomTickRot"));
    }
    if(sight){
        auto d=FInverseRotationMatrix(utVR.cameraRot).TransformNormal(utVR.hit-utVR.camera);
        if(d.X<=1)return;
        ViewLens lens=utVR.coverage;
        if(!utVR.frame.multiview)lens.set(utVR.frame.eyes[utVR.eye],0,0,0);
        XL*=.59f*lens.sx;
        YL*=.47f*lens.sy;
        X=(1+lens.ox+lens.sx*d.Y/d.X)*.5f*Viewport->SizeX-XL*.5f;
        Y=(1-lens.oy-lens.sy*d.Z/d.X)*.5f*Viewport->SizeY-YL*.5f;
        pCanvasUtil->Flush();
        utVR.reticleDepth=d.X;
    }''')
mark='pCanvasUtil->DrawTile(X,Y,X + XL,Y + YL,U,V,U + UL,V + VL,0.0f,Material,Color);'
change(mark,mark+'''
    if(sight){pCanvasUtil->Flush();utVR.reticleDepth=0;}
    if(target){pCanvasUtil->Flush();utVR.markerDepth=0;}''')
change('FActorSceneNode(Viewport,&Viewport->RenderTarget,Actor,CameraActor,CameraLocation,CameraRotation,DisplayFOV).Render(Viewport->RI);','''{
            bool hand=utVR.eye>=0 && utVR.aiming && Actor==utVR.pawn->Weapon;
            bool flash=utVR.eye>=0 && utVR.localFlash(Actor);
            auto prevLoc=Actor->Location; auto prevRot=Actor->Rotation;
            auto prevScale=Actor->DrawScale;
            if(utVR.eye>=0){
                CameraLocation=utVR.camera;
                CameraRotation=utVR.cameraRot;
                if(Actor->IsA(AWeapon::StaticClass()) && !utVR.aiming && !utVR.mounted){
                    Viewport->Actor->RendMap=OldRendMap;
                    return;
                }
                if(flash){
                    Actor->Location=utVR.flashPosition(Actor);
                    Actor->Rotation=utVR.aim;
                    Actor->ClearRenderData();
                }
                if(hand){
                    Actor->Rotation=utVR.aim;
                    Actor->DrawScale=prevScale*.4f*utVR.fit.ratio();
                    Actor->Location=utVR.modelOrigin;
                    // Dual Assault Rifle draws the same actor twice, with opposite Y scales.
                    // Mirror its pivot and leave room for the stock beside the player's head.
                    if(Actor->DrawScale3D.Y<0 && !strcmp(utVR.fit.mesh,"AssaultRifle")){
                        float pivot=utVR.fit.muzzleY*utVR.fit.ratio();
                        Actor->Location+=FRotationMatrix(utVR.aim).TransformNormal(FVector(0,pivot-17.f,0));
                    }
                    Actor->ClearRenderData();
                    utVR.drawingModel=true;
                }
            }
            FActorSceneNode(Viewport,&Viewport->RenderTarget,Actor,CameraActor,CameraLocation,CameraRotation,DisplayFOV).Render(Viewport->RI);
            if(hand)utVR.drawingModel=false;
            if(hand || flash){
                Actor->Location=prevLoc; Actor->Rotation=prevRot; Actor->DrawScale=prevScale;
                Actor->ClearRenderData();
            }
        }''')
save()
engine('UnLevTic')
change('Player->ReadInput( DeltaSeconds );','''if(utVR.aiming && this==utVR.player && Pawn==utVR.pawn){
                    Rotation=FRotator(utVR.aim.Pitch,utVR.aim.Yaw,0);
                    bAimingHelp=0;
                }
                Player->ReadInput( DeltaSeconds );
                if(this==utVR.player && utVR.frame.spectator && UTView::freeSpectator(this)){
                    // BaseSpectating obtains X/Y from Rotation and adds aUp in
                    // world Z. Include pitch and the accumulated VR yaw, never roll.
                    auto head=UTView::rotation(utVR.frame.eyes[0].pose);
                    Rotation=FRotator(head.Pitch,head.Yaw+utVR.yaw,0);
                    const auto& axes=utVR.frame.move;
                    aBaseY=axes.active?5000.f*axes.forward:0.f;
                    aStrafe=axes.active?5000.f*axes.right:0.f;
                    aUp=5000.f*utVR.frame.rise;
                }
                if(this==utVR.player && PlayerInput && Pawn && Pawn==utVR.pawn){
                    if(utVR.mounted && utVR.frame.move.active){
                        // PlayerDriving divides by 5000. The desktop Joy axes saturate
                        // well before full deflection and leave little steering range.
                        aBaseY=5000.f*utVR.frame.move.forward;
                        aStrafe=5000.f*utVR.frame.move.right;
                    }
                    if(utVR.mounted && utVR.frame.look.active){
                        // PlayerDriving consumes rates, applying FOV, dt and native pitch limits.
                        aTurn+=utVR.frame.look.right*512.f;
                        aLookUp+=utVR.frame.look.forward*384.f;
                    }
                    if(utVR.mounted && utVR.frame.rise!=0.f){
                        // AS fighters use aUp for roll. Climb/dive by pitching
                        // the aircraft, leaving the stick free for normal aiming.
                        if(bIsSpaceFighter)aLookUp=Clamp(aLookUp+384.f*utVR.frame.rise,-384.f,384.f);
                        else aUp=5000.f*utVR.frame.rise;
                    }
                    const TouchMove stick=utVR.aiming ? utVR.frame.move : TouchMove{};
                    auto tap=utVR.dodge.read(stick,DeltaSeconds);
                    // Leave Active, Done and the original UT dodge timer alone.
                    if((!stick.active || tap==DodgeGate::First) &&
                       DoubleClickDir>=DCLICK_Left && DoubleClickDir<=DCLICK_Back)
                        DoubleClickDir=DCLICK_None;
                    // B supplies the first tap and a single matching edge.
                    // UT still checks the pawn, physics, cooldown and game rules.
                    if(utVR.frame.dodge && stick.active && PlayerInput->bEnableDodging &&
                       PlayerInput->DoubleClickTime>0 && DoubleClickDir<=DCLICK_Back &&
                       (aStrafe!=0 || aBaseY!=0)){
                        DoubleClickDir=Abs(aStrafe)>Abs(aBaseY)
                            ? (aStrafe>0?DCLICK_Right:DCLICK_Left)
                            : (aBaseY>0?DCLICK_Forward:DCLICK_Back);
                        PlayerInput->DoubleClickTimer=PlayerInput->DoubleClickTime;
                        tap=DodgeGate::Repeat;
                    }
                    utVR.frame.dodge=false;
                    DodgeGate::gate(*PlayerInput,aStrafe,aBaseY,tap);
                }''')
save()
engine('UnBeamEmitter')
change('Direction = BeamDistanceRange.GetRand() * Particle.Velocity;', '''Direction = BeamDistanceRange.GetRand() * Particle.Velocity;
        // Mine Layer encodes its destination as a direction and distance from
        // a desktop socket. Retain that endpoint, including the original hit.
        if(utVR.aiming && Owner && Owner->Instigator==utVR.pawn &&
           !strcmp(utVR.fit.mesh,"MineLayer_1st") &&
           !appStricmp(Owner->GetClass()->GetName(),TEXT("ONSMineLayerTargetBeamEffect"))){
            Direction+=Particle.Location-utVR.muzzle;
            Particle.StartLocation=Particle.OldLocation=Particle.Location=utVR.muzzle;
        }''')
save()
engine('UnParticleEmitter')
change('DeferredParticles += Amount;','''if(Amount>0 && utVR.minigunTracer(Owner))
        utVR.tracers.enqueue(this,DeferredParticles,utVR.pawn->Weapon,Owner->Level->TimeSeconds,
                             utVR.muzzle,utVR.aim.Vector());
    DeferredParticles += Amount;''')
# Apply after the stock velocity transforms and before the particle moves.
i=s.index('SpawnParticle( ParticleIndex, 0 );',s.index('// Deferred spawning.'))
j=s.index('if ( bInterpolate && CoordinateSystem == PTCS_Independent )',i)
s=s[:j]+'''if ( !utVR.tracers.apply(this,i,Particles(ParticleIndex)) && bInterpolate && CoordinateSystem == PTCS_Independent )'''+s[j+len('if ( bInterpolate && CoordinateSystem == PTCS_Independent )'):]
change('DeferredParticles = 0;','''if(utVR.tracers.emitter==this)utVR.tracers.count=0;
        DeferredParticles = 0;''')
save()
engine('UnScript')
change('*(DWORD*)Result = GetLevel()->FarMoveActor( this, NewLocation );','''// Shock calls SetLocation before spawning its flash and coil. Link calls
    // it every tick with a desktop-only offset behind the first-person mesh.
    // Reflected Shock segments have no Instigator and retain their own origin.
    UTBeam beam=utVR.localBeam(this);
    if(utVR.localFlash(this))NewLocation=utVR.flashPosition(this);
    else if(beam==UTBeam::Shock || continuousBeam(beam) ||
       utVR.minigunTracer(this) || (utVR.aiming && Instigator==utVR.pawn &&
       (!appStricmp(GetClass()->GetName(),TEXT("NewMinigunMFlash")) ||
        !appStricmp(GetClass()->GetName(),TEXT("ClassicSniperSmoke")))))
        NewLocation=utVR.muzzle;
    *(DWORD*)Result = GetLevel()->FarMoveActor( this, NewLocation );''')
change('// Trace the line.\n\tFCheckResult Hit(1.0f);\n\tDWORD TraceFlags;', '''// Only the local weapon's initial ray is relocated. Secondary bounces retain their origin.
    const bool localFire=utVR.localShot(this,Stack.Object);
    const TCHAR* fireClass=localFire && Stack.Object && Stack.Object->IsA(UWeaponFire::StaticClass())
        ? Stack.Object->GetClass()->GetName() : nullptr;
    // The mine designator deliberately traces the world without actors.
    const bool localRay=localFire && (bTraceActors ||
        (fireClass && !appStricmp(fireClass,TEXT("ONSMineLayerAltFire"))));
    const bool sniper=localRay && fireClass && !appStricmp(fireClass,TEXT("SniperFire"));
    const bool link=localRay && fireClass && !appStricmp(fireClass,TEXT("LinkFire"));
    const FVector originalEnd=TraceEnd;
    // SniperFire traces again from impact points, including near the player.
    // Only the initial InstantFire ray starts at Pawn.EyePosition().
    bool primary=!sniper || (TraceStart-(utVR.pawn->Location+FVector(0,0,utVR.pawn->EyeHeight)
                             +utVR.pawn->WalkBob)).SizeSquared()<.01f;
    if(localRay && primary && (TraceStart-utVR.base).SizeSquared()<6400.f){
        FVector ray=TraceEnd-TraceStart;
        if(ray.SizeSquared()>2500.f && (ray.SafeNormal()|utVR.aim.Vector())>.75f){
            TraceStart=utVR.muzzle; TraceEnd=TraceStart+ray;
            static unsigned rays=0;
            if(rays++%40==0)VRLOG("local hitscan %s alignment %.3f",appToAnsi(Stack.Object->GetName()),ray.SafeNormal()|utVR.aim.Vector());
        }
    }
    FCheckResult Hit(1.0f);
    DWORD TraceFlags;''')
mark='GetLevel()->SingleLineCheck( Hit, TraceActor, TraceEnd, TraceStart, TraceFlags, TraceExtent );'
change(mark,mark+'''
    if(fireClass && (!appStricmp(fireClass,TEXT("MinigunFire")) ||
                     !appStricmp(fireClass,TEXT("MinigunAltFire"))) &&
       (TraceStart-utVR.muzzle).SizeSquared()<.01f)
        utVR.tracers.record(utVR.pawn->Weapon,utVR.pawn->Level->TimeSeconds,
                            TraceStart,Hit.Actor?Hit.Location:TraceEnd);
    if(sniper){
        utVR.boltStart=TraceStart;
        utVR.boltPending=true;
    }
    if(link){
        // On a miss the script reuses its unadjusted EndTrace. Retain just
        // the translation, never replace an impact or linked pawn's position.
        utVR.linkMiss=!Hit.Actor;
        utVR.linkMissEnd=originalEnd;
        utVR.linkMissDelta=TraceEnd-originalEnd;
    }''')
change('// Spawn and return actor.','''if(SpawnClass && utVR.aiming && utVR.pawn && utVR.pawn->Weapon &&
       (this==utVR.pawn->Weapon || this==utVR.pawn->Weapon->ThirdPersonActor) &&
       muzzleEffect(appToAnsi(SpawnClass->GetName())))
        SpawnLocation=utVR.muzzle;
    // Redeemer uses a longer launch offset than the usual 80 UU neighbourhood.
    if(SpawnClass && utVR.localShot(this,Stack.Object) &&
       ((SpawnClass->IsChildOf(AProjectile::StaticClass()) && (SpawnLocation-utVR.base).SizeSquared()<6400.f) ||
        !appStricmp(SpawnClass->GetName(),TEXT("RedeemerProjectile")) ||
        !appStricmp(SpawnClass->GetName(),TEXT("RedeemerWarhead"))))
    {
        bool grenade=!strcmp(utVR.fit.mesh,"AssaultRifle") &&
                     !appStricmp(SpawnClass->GetName(),TEXT("Grenade"));
        SpawnLocation=grenade?utVR.rifleMuzzle(true,false):utVR.muzzle;
        VRLOG("local projectile %s alignment %.3f",appToAnsi(SpawnClass->GetName()),SpawnRotation.Vector()|utVR.aim.Vector());
    }
    // Lightning's branches are generated from Location during initialization.
    // Supply the trace origin before SpawnActor, leaving ChildLightningBolt alone.
    if(SpawnClass && utVR.aiming && utVR.pawn && this==utVR.pawn->Weapon &&
       SpawnClass->IsChildOf(AxEmitter::StaticClass()) &&
       beamKind(appToAnsi(SpawnClass->GetName()))==UTBeam::Bolt){
        SpawnLocation=utVR.boltPending?utVR.boltStart:utVR.muzzle;
        utVR.boltPending=false;
    }
    // Spawn and return actor.''')
save()
engine('xParticleMgr')
mark='Start         = pEmitter->Location;'
change(mark,'''// A sustained beam follows the hand sampled for this render, including
    // its child strands. Instantaneous discharges stay in the firing frame.
    UTBeam beam=utVR.localBeam(pEmitter);
    const bool attached=continuousBeam(beam);
    Start=attached ? utVR.muzzle : pEmitter->Location;''')
change('End = pEmitter->mSpawnVecA;', '''End = pEmitter->mSpawnVecA;
        if(attached && beam!=UTBeam::Painter && utVR.linkMiss && (End-utVR.linkMissEnd).SizeSquared()<.01f)
            End+=utVR.linkMissDelta;''')
change('StartFadeDist = pEmitter->mAttenKa;', '''StartFadeDist = (attached || beam==UTBeam::Shock) ? 0.f : pEmitter->mAttenKa;''')
change('SecEnd2 = Start + pEmitter->Rotation.Vector() * BeamPos;',
       'SecEnd2 = Start + (attached?utVR.aim.Vector():pEmitter->Rotation.Vector()) * BeamPos;')
save()
engine('UnSkeletalMesh')
change('AttachedActor->Rotation = WorldBoneCoords.OrthoRotation();','''AttachedActor->Rotation = WorldBoneCoords.OrthoRotation();
        // Bone-bound flashes bypass Canvas.DrawActor. Use the same clipped
        // world-space muzzle as the local shot, without moving other attachments.
        if(utVR.drawingModel && Actor==utVR.pawn->Weapon && utVR.localFlash(AttachedActor)){
            AttachedActor->Location=utVR.flashPosition(AttachedActor);
            AttachedActor->Rotation=utVR.aim;
        }''')
change('void USkeletalMeshInstance::Render(', '#include "utrepair.h"\nvoid USkeletalMeshInstance::Render(')
change('if( (ForcedLodModel > 0 ) && (ForcedLodModel <= SkelMesh->LODModels.Num()) )',
       'if(utVR.drawingModel && Actor==utVR.pawn->Weapon)CurrentLODLevel=0; else if( (ForcedLodModel > 0 ) && (ForcedLodModel <= SkelMesh->LODModels.Num()) )')
start=s.index('RI->SetIndexBuffer( &(SkelMesh->LODModels(CurrentLODLevel).RigidIndexBuffer)')
end=s.index('INT JointIndex = Section.MaxInfluences;',start)
block=s[start:end]
for member,buffer in [('RigidIndexBuffer','rigidIndex'),('RigidVertexStream','rigidStream'),('RigidSections','rigidSections')]:
    block=block.replace('SkelMesh->LODModels(CurrentLODLevel).'+member,buffer)
s=s[:start]+"""auto& rigidLOD=SkelMesh->LODModels(CurrentLODLevel);
        static HeldSurface held;
        bool repair=utVR.drawingModel && Actor==utVR.pawn->Weapon &&
                    utVR.fit.repair() && held.prepare(rigidLOD,utVR.fit);
        auto& rigidIndex=repair?held.index:rigidLOD.RigidIndexBuffer;
        auto& rigidStream=repair?held.stream:rigidLOD.RigidVertexStream;
        auto& rigidSections=repair?held.sections:rigidLOD.RigidSections;
        """+block+s[end:]
save()
