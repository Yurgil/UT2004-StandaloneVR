// Contract test only. No Android game code, XR loader or game files are used.
static bool verbose=false;
#include "runtime.cpp"
#include <cassert>
#include <deque>
static JNIEnv jni;
static XrViewStateFlags flags=3;
static bool shouldRender=true,badDepth=false,badAcquire=false,validAim=true;
static int layers=0,deltaMs=14,headLocations=0,blits=0,flushes=0,acquires=0,releases=0,invalidations=0,buttons=0;
static bool layered=false,canted=false,stick=false;
static XrVector2f rightStick{};
static XrTime originChange=0;
static int images[4]={};
static int outstanding=-1;
static GLuint fb=0,nextHandle=1,depthAttachment=0;
static unsigned char mapped[32];
static bool mapFailure=false,unmapFailure=false;
// State left by a representative GL4ES draw before presenting an XR image.
static GLint program=17,vao=19,viewport[4]={2,5,310,220};
static GLboolean colorMask[4]={1,0,1,0},caps[65536]={};
static GLint extensionCount=2,ramps=0;
static GLuint monoProgram=0,stereoProgram=0;
static XrTime now=1000000000;
static XrPosef head{{0,0,0,1},{0,1.7f,0}},hand=head,panelPose{};
static std::deque<XrSessionState> events;
static XrSwapchain chain(int i){return reinterpret_cast<XrSwapchain>(intptr_t(i+1));}
static int slot(XrSwapchain ch){int i=int(intptr_t(ch)-1);assert(i>=0 && i<4);return i;}
static void extent(int w,int h){if(outstanding==2)assert(w==1920 && h==1080);else assert(w==1680 && h==1760);}
extern "C" {
XrResult xrPollEvent(XrInstance,XrEventDataBuffer* out){
    if(originChange){
        auto& e=*reinterpret_cast<XrEventDataReferenceSpaceChangePending*>(out);
        e.type=XR_TYPE_EVENT_DATA_REFERENCE_SPACE_CHANGE_PENDING;
        e.referenceSpaceType=XR_REFERENCE_SPACE_TYPE_LOCAL;
        e.changeTime=originChange;
        originChange=0;
        return XR_SUCCESS;
    }
    if(events.empty())return XR_EVENT_UNAVAILABLE;
    auto& state=*reinterpret_cast<XrEventDataSessionStateChanged*>(out);
    state.type=XR_TYPE_EVENT_DATA_SESSION_STATE_CHANGED;
    state.state=events.front();
    events.pop_front();
    return XR_SUCCESS;
}
XrResult xrGetInstanceProcAddr(XrInstance,const char*,PFN_xrVoidFunction*){return XR_ERROR_FUNCTION_UNSUPPORTED;}
XrResult xrPathToString(XrInstance,XrPath,uint32_t,uint32_t*,char*){return XR_ERROR_PATH_INVALID;}
XrResult xrBeginSession(XrSession,const XrSessionBeginInfo*){return XR_SUCCESS;}
XrResult xrEndSession(XrSession){return XR_SUCCESS;}
XrResult xrBeginFrame(XrSession,const XrFrameBeginInfo*){return XR_SUCCESS;}
XrResult xrWaitFrame(XrSession,const XrFrameWaitInfo*,XrFrameState* f){
    now+=deltaMs*1000000;
    f->predictedDisplayTime=now;f->predictedDisplayPeriod=13888889;f->shouldRender=shouldRender;
    return XR_SUCCESS;
}
XrResult xrLocateViews(XrSession,const XrViewLocateInfo* loc,XrViewState* vs,uint32_t cap,uint32_t* n,XrView* vs2){
    assert(loc->displayTime==now && cap==2);
    *n=2;vs->viewStateFlags=flags;
    for(int i=0;i<2;++i){
        vs2[i].pose=head;
        if(canted && i)vs2[i].pose.orientation={0,0,0,1};
        vs2[i].pose.position.x+=(i?.032f:-.032f);
        vs2[i].fov={-.75f,.75f,.8f,-.8f};
    }
    return XR_SUCCESS;
}
XrResult xrSyncActions(XrSession,const XrActionsSyncInfo*){return XR_SUCCESS;}
XrResult xrGetActionStateVector2f(XrSession,const XrActionStateGetInfo* info,XrActionStateVector2f* a){
    a->isActive=true;a->currentState=intptr_t(info->action)==2?rightStick:stick?XrVector2f{.9f,-.3f}:XrVector2f{};return XR_SUCCESS;
}
XrResult xrGetActionStateBoolean(XrSession,const XrActionStateGetInfo* info,XrActionStateBoolean* a){
    int i=int(intptr_t(info->action))-3;
    a->isActive=true;a->currentState=(buttons&(1<<i))!=0;return XR_SUCCESS;
}
XrResult xrGetActionStatePose(XrSession,const XrActionStateGetInfo*,XrActionStatePose* p){p->isActive=validAim;return XR_SUCCESS;}
XrResult xrLocateSpace(XrSpace space,XrSpace,XrTime t,XrSpaceLocation* l){
    assert(t==now);
    if(space==(XrSpace)1){headLocations++;l->pose=head;}else{l->pose=hand;}
    l->locationFlags=15;
    return XR_SUCCESS;
}
XrResult xrAcquireSwapchainImage(XrSwapchain ch,const XrSwapchainImageAcquireInfo*,uint32_t* idx){
    if(badAcquire)return XR_ERROR_RUNTIME_FAILURE;
    assert(outstanding<0);
    outstanding=slot(ch);
    *idx=images[outstanding]++%3;
    ++acquires;
    return XR_SUCCESS;
}
XrResult xrWaitSwapchainImage(XrSwapchain ch,const XrSwapchainImageWaitInfo*){assert(slot(ch)==outstanding);return XR_SUCCESS;}
XrResult xrReleaseSwapchainImage(XrSwapchain ch,const XrSwapchainImageReleaseInfo*){
    assert(slot(ch)==outstanding && !fb);outstanding=-1;++releases;return XR_SUCCESS;
}
XrResult xrEndFrame(XrSession,const XrFrameEndInfo* end){
    assert(end->displayTime==now && outstanding==-1 && end->layerCount<=1);
    layers=0;
    if(!end->layerCount)return XR_SUCCESS;
    auto* layer=end->layers[0];
    assert(layer->space==(XrSpace)2);
    if(layer->type==XR_TYPE_COMPOSITION_LAYER_QUAD){
        layers=1;
        auto& menu=*reinterpret_cast<const XrCompositionLayerQuad*>(layer);
        assert(menu.subImage.swapchain==chain(2) && menu.subImage.imageRect.extent.width==1920 &&
            menu.subImage.imageRect.extent.height==1080 && menu.eyeVisibility==XR_EYE_VISIBILITY_BOTH);
        panelPose=menu.pose;
    }else{
        layers=2;
        auto& p=*reinterpret_cast<const XrCompositionLayerProjection*>(layer);
        assert(p.viewCount==2);
        const bool shared=layered && !canted;
        for(int i=0;i<2;i++)assert(p.views[i].subImage.swapchain==chain(shared?3:i) &&
            p.views[i].subImage.imageArrayIndex==(shared?i:0) &&
            p.views[i].pose.position.x==head.position.x+(i?.032f:-.032f) &&
            p.views[i].pose.orientation.y==(canted && i?0:head.orientation.y) &&
            p.views[i].subImage.imageRect.extent.width==1680 && p.views[i].subImage.imageRect.extent.height==1760);
    }
    return XR_SUCCESS;
}
XrResult xrCreateSwapchain(XrSession,const XrSwapchainCreateInfo*,XrSwapchain*){abort();}
XrResult xrEnumerateSwapchainImages(XrSwapchain,uint32_t,uint32_t*,XrSwapchainImageBaseHeader*){abort();}
void glBindTexture(GLenum,GLuint){}
void glTexStorage3D(GLenum mode,GLsizei,GLenum fmt,GLsizei w,GLsizei h,GLsizei d){
    assert(mode==GL_TEXTURE_2D_ARRAY && fmt==GL_DEPTH24_STENCIL8 && d==2);extent(w,h);
}
void glGenTextures(GLsizei,GLuint* t){*t=nextHandle++;}
void multiview(GLenum target,GLenum,GLuint,GLint,GLint base,GLsizei views){
    assert(outstanding==3 && fb && base==0 && views==2);
}
void glBindFramebuffer(GLenum,GLuint f){fb=f;}
void glBindRenderbuffer(GLenum,GLuint){}
void glGetIntegerv(GLenum what,GLint* v){
    if(what==GL_VIEWPORT)std::memcpy(v,viewport,sizeof(viewport));
    else if(what==GL_VERTEX_ARRAY_BINDING)*v=vao;
    else if(what==GL_CURRENT_PROGRAM)*v=program;
    else if(what==GL_NUM_EXTENSIONS)*v=extensionCount;
    else *v=0;
}
const GLubyte* glGetStringi(GLenum name,GLuint i){
    assert(name==GL_EXTENSIONS && i<2);
    return (const GLubyte*)(i?"GL_EXT_shader_framebuffer_fetch":"GL_EXT_sRGB_write_control");
}
void glGetBooleanv(GLenum what,GLboolean* v){
    assert(what==GL_COLOR_WRITEMASK);std::memcpy(v,colorMask,sizeof(colorMask));
}
void glColorMask(GLboolean r,GLboolean g,GLboolean b,GLboolean a){colorMask[0]=r;colorMask[1]=g;colorMask[2]=b;colorMask[3]=a;}
void glViewport(GLint x,GLint y,GLsizei w,GLsizei h){viewport[0]=x;viewport[1]=y;viewport[2]=w;viewport[3]=h;}
GLuint glCreateShader(GLenum){return nextHandle++;}
void glShaderSource(GLuint,GLsizei,const GLchar*const*,const GLint*){}
void glCompileShader(GLuint){}
void glGetShaderiv(GLuint,GLenum,GLint* ok){*ok=1;}
void glGetShaderInfoLog(GLuint,GLsizei,GLsizei*,GLchar*){abort();}
void glDeleteShader(GLuint){}
GLuint glCreateProgram(){return nextHandle++;}
void glAttachShader(GLuint,GLuint){}
void glLinkProgram(GLuint){}
void glGetProgramiv(GLuint,GLenum,GLint* ok){*ok=1;}
void glGetProgramInfoLog(GLuint,GLsizei,GLsizei*,GLchar*){abort();}
void glDeleteProgram(GLuint){}
GLint glGetUniformLocation(GLuint,const GLchar*){return 3;}
void glUniform3f(GLint loc,GLfloat gain,GLfloat bias,GLfloat power){
    assert(loc==3 && gain==1.2f && bias>.05f && bias<.05001f && power==1.25f);
}
void glGenVertexArrays(GLsizei,GLuint* v){*v=nextHandle++;}
void glDeleteVertexArrays(GLsizei,const GLuint*){}
void glBindVertexArray(GLuint v){vao=v;}
void glUseProgram(GLuint p){program=p;}
void glDrawArrays(GLenum primitive,GLint first,GLsizei n){
    assert(fb && primitive==GL_TRIANGLES && first==0 && n==3);
    assert(program==GLint(outstanding==3?stereoProgram:monoProgram) && vao!=19);
    for(auto cap:{GL_FRAMEBUFFER_SRGB_EXT,GL_BLEND,GL_DEPTH_TEST,GL_SCISSOR_TEST,GL_DITHER})assert(!caps[cap]);
    assert(!viewport[0] && !viewport[1] && colorMask[1] && colorMask[3]);
    extent(viewport[2],viewport[3]);
    ++ramps;
}
void* glMapBufferRange(GLenum target,GLintptr offset,GLsizeiptr size,GLbitfield access){
    assert(target==GL_ARRAY_BUFFER && offset>=0 && size>0 && size+offset<=GLsizeiptr(sizeof(mapped)));
    if(offset==0){
        assert(access==(GL_MAP_WRITE_BIT|GL_MAP_INVALIDATE_BUFFER_BIT));
        std::memset(mapped,0,sizeof(mapped));
    }else assert(access==(GL_MAP_WRITE_BIT|GL_MAP_UNSYNCHRONIZED_BIT));
    return mapFailure?nullptr:mapped+offset;
}
GLboolean glUnmapBuffer(GLenum target){
    assert(target==GL_ARRAY_BUFFER && !mapFailure);
    return unmapFailure?GL_FALSE:GL_TRUE;
}
void glGenFramebuffers(GLsizei,GLuint* f){*f=nextHandle++;}
void glGenRenderbuffers(GLsizei,GLuint* b){*b=nextHandle++;}
void glDeleteFramebuffers(GLsizei,const GLuint*){}
void glFramebufferTexture2D(GLenum,GLenum,GLenum,GLuint,GLint){assert(fb);}
void glFramebufferRenderbuffer(GLenum,GLenum,GLenum,GLuint rb){depthAttachment=rb;}
void glRenderbufferStorage(GLenum,GLenum,GLsizei w,GLsizei h){extent(w,h);}
GLenum glCheckFramebufferStatus(GLenum){return badDepth&&depthAttachment?GL_FRAMEBUFFER_INCOMPLETE_ATTACHMENT:GL_FRAMEBUFFER_COMPLETE;}
GLenum glGetError(){return 0;}
void glFlush(){++flushes;}
GLboolean glIsEnabled(GLenum cap){return caps[cap];}
void glEnable(GLenum cap){caps[cap]=1;}
void glDisable(GLenum cap){caps[cap]=0;}
void glInvalidateFramebuffer(GLenum,GLsizei n,const GLenum* a){assert(fb && n==2 && *a==GL_DEPTH_ATTACHMENT);++invalidations;}
void glBlitFramebuffer(GLint,GLint,GLint w,GLint h,GLint,GLint,GLint w2,GLint h2,GLbitfield,GLenum){
    assert(fb && w==w2 && h==h2);extent(w,h);++blits;
}
}
static void run(bool direct,bool failDepth){
    Stereo app;
    VRFrame frame{};
    app.poses=&frame;app.env=&jni;app.view=(XrSpace)1;app.local=(XrSpace)2;
    app.aim=(XrSpace)3;app.grip=(XrSpace)4;
    app.direct=direct;badDepth=failDepth;headLocations=blits=invalidations=acquires=releases=flushes=0;
    if(layered)app.attachViews=multiview;
    glEnable(GL_FRAMEBUFFER_SRGB_EXT);glEnable(GL_BLEND);glEnable(GL_DEPTH_TEST);glEnable(GL_SCISSOR_TEST);
    app.colors.open(layered);
    monoProgram=app.colors.passes[0].program;
    stereoProgram=app.colors.passes[1].program;
    assert(monoProgram && !!stereoProgram==layered && !caps[GL_FRAMEBUFFER_SRGB_EXT]);
    ramps=0;
    for(int i=0;i<4;i++)app.chains[i]=chain(i);
    for(int i=0;i<15;i++)app.actions[i]=(XrAction)(intptr_t)(i+1);
    head={{0,0,0,1},{0,1.7f,0}};hand=head;
    events={XR_SESSION_STATE_READY,XR_SESSION_STATE_FOCUSED};
    auto draw=[&](int count,int mask=0){
        frame={};buttons=mask;
        assert(app.begin(count==1));
        frame.ramp=DisplayRamp::from(.8f,.7f,.8f);
        assert(frame.multiview==(layered && !canted && count==2));
        for(int i=0;i<(frame.multiview?1:app.count);++i){
            GLuint target=app.render(i);
            assert(target==fb);
            assert(app.finish(i)!=badAcquire);
            assert(ramps==releases && vao==19 && program==17 && !colorMask[1] && !colorMask[3]);
            assert(viewport[0]==2 && viewport[1]==5 && viewport[2]==310 && viewport[3]==220);
            assert(caps[GL_SCISSOR_TEST] && caps[GL_DEPTH_TEST] && caps[GL_BLEND] && !caps[GL_DITHER]);
        }
        assert(app.end() && layers==(badAcquire?0:count));
        assert(acquires==releases && releases==flushes);
    };
    draw(1);assert(headLocations==1 && panelPose.position.z==-2 && frame.keys.pointer.x==960);
    head.position={.6f,1.8f,-.1f};
    head.orientation={0,.4f,0,std::sqrt(.84f)};
    stick=true;
    for(int i=0;i<10;i++)draw(1);
    assert(!frame.move.active);
    assert(!jni.stickInput && headLocations==1 && panelPose.position.x==0 && frame.keys.pointer.x==960);
    stick=false;
    events={XR_SESSION_STATE_VISIBLE};
    draw(1);
    events={XR_SESSION_STATE_FOCUSED};
    draw(1);assert(headLocations==1 && panelPose.position.x==0);
    draw(1,16);assert(jni.mask==16);
    draw(1,128);assert(jni.mask==128);
    draw(1,2);assert(jni.mask==2);
    draw(1,4);assert(jni.mask==1);
    validAim=false;draw(1,4);assert(jni.mask==0 && !frame.keys.pointer.valid());
    validAim=true;draw(1,4);assert(jni.mask==0);
    draw(1);draw(1,512);assert(headLocations==2 && panelPose.position.x!=0);
    hand=head;
    draw(1,512);assert(headLocations==2);
    draw(1);draw(1,1);assert(jni.mask==1);
    draw(2,1);assert(!jni.mask && frame.tracked);
    draw(2);draw(2,1);assert(jni.mask==1);
    draw(2,2);assert(jni.mask==0);
    draw(2,17);assert(jni.mask==3);
    draw(2,16);assert(jni.mask==2);
    validAim=false;draw(2,16);assert(!jni.mask);
    validAim=true;draw(2,16);assert(!jni.mask);
    draw(2);draw(2,16);assert(jni.mask==2);
    rightStick={.3f,.9f};
    draw(2);assert(jni.mask==16 && !frame.snap);
    draw(2);assert(!jni.mask && !frame.snap);
    rightStick={-.9f,.1f};draw(2);assert(!frame.snap);
    rightStick={};draw(2);
    rightStick={0,-1};draw(2);assert(jni.mask==128);
    rightStick={};draw(2);
    rightStick={.96f,-.2f};draw(2);assert(frame.snap==30 && !jni.mask);
    rightStick={};draw(2);
    rightStick={0,1};draw(2,256);assert(jni.mask==256);
    draw(2);assert(!jni.mask);
    app.mounted=true;
    stick=true;
    rightStick={.9f,-.6f};draw(2,128);
    assert(frame.move.active && !jni.stickInput);
    assert(std::fabs(frame.move.forward+1.f/6)<1.e-5f);
    assert(std::fabs(frame.move.right-37.f/42)<1.e-5f);
    stick=false;
    assert(frame.toggleView && !frame.snap && !jni.mask && frame.look.active);
    assert(frame.look.forward<0 && frame.look.right>0);
    draw(2,128);assert(!frame.toggleView);
    draw(2,2);assert(!jni.mask && !frame.snap && !frame.look.active);
    rightStick={};draw(2,2);
    rightStick={.1f,.9f};draw(2,2);assert(jni.mask==16 && !frame.look.active && !frame.snap);
    draw(2,2);assert(!jni.mask && !frame.look.active);
    draw(2);assert(!jni.mask && !frame.look.active);
    rightStick={};draw(2);assert(frame.look.active);
    rightStick={0,-1};draw(2,2|16);assert(jni.mask==(128|2) && !frame.look.active);
    // Returning the stick first also ends the gesture. The very next movement
    // after releasing the trigger must steer without a second trip to neutral.
    rightStick={};draw(2,2);
    rightStick={.8f,0};draw(2);assert(!frame.snap && frame.look.right>.5f && !jni.mask);
    rightStick={};draw(2);
    rightStick={1,0};draw(2,2);assert(!frame.snap && !jni.mask && !frame.look.active);
    rightStick={};draw(2);
    rightStick={0,-1};draw(2);assert(!jni.mask && frame.look.forward==-1 && !frame.snap);
    validAim=false;draw(2,16);assert(!frame.look.active && !frame.move.active && !jni.mask);
    validAim=true;draw(2,16);assert(!jni.mask);
    draw(2);
    rightStick={};draw(2,16);assert(jni.mask==2 && !frame.look.right);
    events={XR_SESSION_STATE_STOPPING};
    assert(!app.begin(false) && !app.running && !jni.mask);
    events={XR_SESSION_STATE_READY,XR_SESSION_STATE_FOCUSED};
    draw(2);assert(!frame.recenter);
    draw(2,512);assert(frame.recenter);
    draw(2);assert(!frame.recenter);
    app.mounted=false;
    draw(2);
    hand.orientation={0,0,0,1};
    canted=true;stick=true;draw(2);assert(jni.stickInput);
    assert(frame.move.active && frame.move.right==.9f && frame.move.forward==-.3f);
    validAim=false;draw(2);assert(!frame.move.active);
    validAim=true;hand=head;
    canted=false;stick=false;
    for(int i=0;i<14;i++)draw(2);
    flags=0;draw(0);assert(!frame.move.active);flags=3;
    shouldRender=false;draw(0);shouldRender=true;
    badAcquire=true;draw(2);badAcquire=false;
    draw(1);assert(headLocations==3);
    events={XR_SESSION_STATE_STOPPING};
    assert(!app.begin(true) && !app.running);
    events={XR_SESSION_STATE_READY,XR_SESSION_STATE_FOCUSED};
    draw(1);assert(headLocations==4);
    head.position.x+=.4f;
    originChange=now+2*deltaMs*1000000;
    draw(1);assert(headLocations==4);
    draw(1);assert(headLocations==5);
    draw(1);assert(headLocations==5);
    assert((direct && !failDepth)?(blits==0 && invalidations==releases):(blits==releases && invalidations==0));
    app.colors.close();assert(caps[GL_FRAMEBUFFER_SRGB_EXT]);
}
int main(){
    QuestDisplay output;
    for(extensionCount=0;extensionCount<2;++extensionCount){
        glEnable(GL_FRAMEBUFFER_SRGB_EXT);
        output.open(true);
        assert(!output.vao && caps[GL_FRAMEBUFFER_SRGB_EXT]==!extensionCount);
        output.close();assert(caps[GL_FRAMEBUFFER_SRGB_EXT]);
    }
    glDisable(GL_FRAMEBUFFER_SRGB_EXT);
    output.open(true);
    output.apply(true,100,100,{}); // The identity ramp must skip the draw.
    output.close();assert(!caps[GL_FRAMEBUFFER_SRGB_EXT] && !ramps);
    assert(utMappedUpload(0,4,"abcd") && utMappedUpload(4,4,"efgh"));
    assert(!std::memcmp(mapped,"abcdefgh",8));
    assert(utMappedUpload(0,4,"next") && !std::memcmp(mapped,"next",4));
    mapFailure=true;
    assert(!utMappedUpload(4,4,"lost"));
    mapFailure=false;unmapFailure=true;
    assert(!utMappedUpload(0,4,"lost"));
    unmapFailure=false;
    run(false,false);run(true,false);run(true,true);layered=true;run(true,false);
    puts("XR simulation passed: VBO mapping, fixed quad, ray, recenter, stereo, tracking loss, resume, direct FBO, fallback, display state and failed acquire");
}
