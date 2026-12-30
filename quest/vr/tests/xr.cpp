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
static bool gripActive=true;
static XrTime originChange=0;
static float hz=72,requested=0,rateEvent=0;
static bool rejectRate=false;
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
    if(rateEvent){
        auto& e=*reinterpret_cast<XrEventDataDisplayRefreshRateChangedFB*>(out);
        e.type=XR_TYPE_EVENT_DATA_DISPLAY_REFRESH_RATE_CHANGED_FB;
        e.toDisplayRefreshRate=hz=rateEvent;rateEvent=0;
        return XR_SUCCESS;
    }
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
XrResult testRates(XrSession,uint32_t capacity,uint32_t* n,float* values){
    *n=4;
    if(capacity){assert(capacity>=4);values[0]=72;values[1]=80;values[2]=90;values[3]=120;}
    return XR_SUCCESS;
}
XrResult testCurrent(XrSession,float* value){*value=hz;return XR_SUCCESS;}
XrResult testRequest(XrSession,float value){
    requested=value;
    return rejectRate?XR_ERROR_DISPLAY_REFRESH_RATE_UNSUPPORTED_FB:XR_SUCCESS;
}
XrResult xrGetInstanceProcAddr(XrInstance,const char* name,PFN_xrVoidFunction* fn){
    if(!strcmp(name,"xrEnumerateDisplayRefreshRatesFB"))*fn=reinterpret_cast<PFN_xrVoidFunction>(testRates);
    else if(!strcmp(name,"xrGetDisplayRefreshRateFB"))*fn=reinterpret_cast<PFN_xrVoidFunction>(testCurrent);
    else if(!strcmp(name,"xrRequestDisplayRefreshRateFB"))*fn=reinterpret_cast<PFN_xrVoidFunction>(testRequest);
    else return XR_ERROR_FUNCTION_UNSUPPORTED;
    return XR_SUCCESS;
}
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
    a->isActive=i!=7 || gripActive;a->currentState=(buttons&(1<<i))!=0;return XR_SUCCESS;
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
    hz=72;requested=0;app.refresh.enabled=true;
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
    draw(2,2);assert(jni.mask==8);
    draw(2,17);assert(jni.mask==3);
    draw(2,16);assert(jni.mask==2);
    validAim=false;draw(2,16);assert(!jni.mask);
    validAim=true;draw(2,16);assert(!jni.mask);
    draw(2);draw(2,16);assert(jni.mask==2);
    rightStick={.3f,.9f};
    draw(2);assert(jni.mask==16 && !frame.turn);
    draw(2);assert(!jni.mask && !frame.turn);
    rightStick={-.9f,.1f};draw(2);assert(!frame.turn);
    rightStick={};draw(2);
    rightStick={0,-1};draw(2);assert(jni.mask==128);
    rightStick={};draw(2);
    rightStick={.96f,-.2f};draw(2);assert(frame.turn==30 && !jni.mask);
    rightStick={};draw(2);
    rightStick={0,1};draw(2,256);assert(jni.mask==(256|16)); // Y is use, never a scale modifier
    draw(2);assert(!jni.mask);
    rightStick={};
    draw(2,64);assert(jni.mask==64);
    // On foot the left grip owns the stick until release and re-centering.
    draw(2,128);assert(!jni.mask && !frame.toggleView && frame.wheel.held);
    rightStick={1,0};draw(2,128);assert(!frame.turn && frame.wheel.sector(4)==1);
    rightStick={0,1};draw(2,128);assert(!jni.mask && !frame.turn);
    draw(2);assert(!jni.mask && frame.wheel.released && frame.wheel.sector(4)==0);
    draw(2);assert(!frame.wheel.released && !jni.mask);
    draw(2,128);
    gripActive=false;draw(2);assert(!frame.wheel.held && !frame.wheel.released);
    gripActive=true;draw(2);assert(!frame.wheel.released);
    draw(2,128);validAim=false;draw(2,128);assert(!frame.wheel.released);
    validAim=true;draw(2,128);assert(!frame.wheel.held);
    rightStick={};draw(2);
    draw(2,128);events={XR_SESSION_STATE_VISIBLE};draw(2);assert(!frame.wheel.released);
    events={XR_SESSION_STATE_FOCUSED};draw(2);assert(!frame.wheel.released);
    stick=true;
    draw(2,8);assert(frame.dodge && !jni.mask && frame.move.active);
    draw(2,8);assert(!frame.dodge && !jni.mask);
    draw(2);
    validAim=false;draw(2,8);assert(!frame.dodge);
    validAim=true;draw(2,8);assert(!frame.dodge);
    draw(2);draw(2,8);assert(frame.dodge);
    stick=false;
    draw(2);
    app.mounted=true;
    stick=true;
    rightStick={.9f,-.6f};draw(2,128);
    assert(frame.move.active && !jni.stickInput);
    assert(std::fabs(frame.move.forward+1.f/6)<1.e-5f);
    assert(std::fabs(frame.move.right-37.f/42)<1.e-5f);
    stick=false;
    assert(!frame.wheel.held && frame.toggleView && !frame.turn && !jni.mask && frame.look.active);
    assert(frame.look.forward<0 && frame.look.right>0);
    draw(2,128);assert(!frame.toggleView);
    draw(2,2);assert(!jni.mask && !frame.turn && !frame.look.active);
    rightStick={};draw(2,2);
    rightStick={.1f,.9f};draw(2,2);assert(jni.mask==16 && !frame.look.active && !frame.turn);
    draw(2,2);assert(!jni.mask && !frame.look.active);
    draw(2);assert(!jni.mask && !frame.look.active);
    rightStick={};draw(2);assert(frame.look.active);
    rightStick={0,-1};draw(2,2|16);assert(jni.mask==(128|2) && !frame.look.active);
    // Returning the stick first also ends the gesture. The very next movement
    // after releasing the trigger must steer without a second trip to neutral.
    rightStick={};draw(2,2);
    rightStick={.8f,0};draw(2);assert(!frame.turn && frame.look.right>.5f && !jni.mask);
    rightStick={};draw(2);
    rightStick={1,0};draw(2,2);assert(!frame.turn && !jni.mask && !frame.look.active);
    rightStick={};draw(2);
    rightStick={0,-1};draw(2);assert(!jni.mask && frame.look.forward==-1 && !frame.turn);
    validAim=false;draw(2,16);assert(!frame.look.active && !frame.move.active && !jni.mask);
    validAim=true;draw(2,16);assert(!jni.mask);
    draw(2);
    rightStick={};draw(2,16);assert(jni.mask==2 && !frame.look.right);
    draw(2,8);assert(jni.mask==8 && !frame.dodge);
    draw(2,256);assert(jni.mask==256);
    app.lift=true;
    rightStick={.5f,1};draw(2);
    assert(frame.look.right>0 && frame.look.forward==1 && !frame.rise && !jni.mask);
    rightStick={0,-1};draw(2,2);
    assert(frame.rise==1 && frame.look.forward==-1 && !jni.mask);
    draw(2,128);assert(frame.rise==-1 && frame.look.active && !frame.toggleView);
    draw(2,128|2);assert(!frame.rise && frame.look.active && !frame.toggleView);
    draw(2,512);assert(frame.toggleView && !frame.recenter && !jni.mask && frame.look.forward==-1);
    draw(2,512);assert(!frame.toggleView);
    rightStick={};draw(2,1024);assert(frame.recenter && !jni.mask && !frame.toggleView);
    draw(2,64);assert(!frame.recenter && !frame.toggleView && !jni.mask);
    rightStick={0,1};draw(2,64);assert(!frame.toggleView && !frame.rise && !frame.look.active && jni.mask==16);
    draw(2);assert(!frame.rise && !frame.look.active && !jni.mask);
    rightStick={};draw(2);
    validAim=false;draw(2,2);assert(!frame.rise);
    validAim=true;draw(2,2);assert(!frame.rise);
    draw(2);app.lift=false;
    events={XR_SESSION_STATE_STOPPING};
    assert(!app.begin(false) && !app.running && !jni.mask);
    events={XR_SESSION_STATE_READY,XR_SESSION_STATE_FOCUSED};
    draw(2);assert(!frame.recenter);
    draw(2,512);assert(frame.recenter);
    draw(2);assert(!frame.recenter);
    draw(2,8|128);
    app.mounted=false;
    draw(2,8|128);assert(!frame.dodge && !jni.mask);
    draw(2);
    app.spectator=true;stick=true;
    draw(2,2);assert(frame.spectator && frame.rise==1 && !jni.mask && !jni.stickInput);
    assert(frame.move.active && std::fabs(frame.move.right-37.f/42)<1.e-5f);
    draw(2,128);assert(frame.rise==-1 && !frame.wheel.held && !frame.toggleView && !jni.mask);
    draw(2,130);assert(!frame.rise);
    rightStick={0,1};draw(2);assert(!jni.mask);
    validAim=false;draw(2,2);assert(frame.rise==1 && frame.move.active);
    events={XR_SESSION_STATE_VISIBLE};draw(2);assert(!frame.rise && !frame.spectator);
    events={XR_SESSION_STATE_FOCUSED};validAim=true;rightStick={};draw(2);
    app.spectator=false;stick=false;draw(2);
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
    app.optionsPage=true;
    auto click=[&](int id){
        auto r=app.menuControls.panel.rect(id);
        auto& p=app.panel;
        float x=((r.x+r.w*.5f)/p.pixelsX-.5f)*p.width;
        hand=head;
        hand.position.x=p.x+p.s*p.distance+x*p.c;
        hand.position.y=p.y+(.5f-(r.y+r.h*.5f)/p.pixelsY)*p.height;
        hand.position.z=p.z+p.c*p.distance-x*p.s;
        draw(1);assert(frame.keys.turn.hover==id);
        draw(1,4);assert(!jni.mask);
        draw(1);assert(!jni.mask);
    };
    click(TurnPanel::Open);assert(frame.keys.turn.open);
    // The modal consumes gameplay clicks, but holding recenter still places
    // the menu only once. The panel must stay fixed as the head moves.
    int placements=headLocations;
    draw(1,512);draw(1,512);draw(1);
    assert(headLocations==placements+1 && frame.keys.turn.open);
    click(TurnPanel::Choice+1);assert(jni.savedAngle==45);
    click(TurnPanel::Smooth);assert(jni.savedSmooth==1);
    click(TurnPanel::Choice+3);assert(jni.savedSpeed==180);
    auto& panel=app.menuControls.panel;
    assert(panel.supported==7 && panel.activeHz==72 && panel.limit()==72);
    click(TurnPanel::Rate+1);
    assert(requested==90 && panel.pendingHz==90 && panel.limit()==72 && jni.savedHz==72);
    rateEvent=90;draw(1);
    assert(panel.limit()==90 && !panel.pendingHz && jni.savedHz==90);
    rejectRate=true;click(TurnPanel::Rate+2);
    assert(panel.refused && !panel.pendingHz && panel.limit()==90 && jni.savedHz==90);
    rejectRate=false;click(TurnPanel::Rate+2);
    assert(requested==120 && panel.pendingHz==120);
    hz=120;draw(1);assert(panel.activeHz==120 && panel.limit()==120 && jni.savedHz==120);
    rateEvent=72;draw(1);assert(panel.limit()==72 && jni.savedHz==120);
    events={XR_SESSION_STATE_STOPPING};
    assert(!app.begin(true));
    events={XR_SESSION_STATE_READY,XR_SESSION_STATE_FOCUSED};
    requested=0;draw(1);assert(requested==120 && panel.pendingHz==120);
    now+=3100000000LL;draw(1);
    assert(!panel.pendingHz && panel.refused && panel.limit()==72);
    click(TurnPanel::Open);
    click(TurnPanel::Rate);assert(panel.limit()==72 && jni.savedHz==72);
    click(TurnPanel::Done);assert(!frame.keys.turn.open);
    draw(2);
    rightStick={1,0};draw(2);assert(std::fabs(frame.turn-180*deltaMs*.001f)<.0001f);
    draw(2);assert(frame.turn>0 && !jni.mask);
    draw(2,128);assert(!frame.turn && frame.wheel.held);
    draw(2);assert(!frame.turn && frame.wheel.released);
    draw(2);assert(!frame.turn);
    events={XR_SESSION_STATE_VISIBLE};draw(2);assert(!frame.turn);
    events={XR_SESSION_STATE_FOCUSED};draw(2);assert(!frame.turn);
    rightStick={};draw(2);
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
