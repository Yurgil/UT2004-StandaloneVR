#define XR_USE_PLATFORM_ANDROID
#define XR_USE_GRAPHICS_API_OPENGL_ES
#include <jni.h>
#include <android/log.h>
#include <EGL/egl.h>
#include <GLES3/gl3.h>
#include <GLES2/gl2ext.h>
#include <openxr/openxr.h>
#include <openxr/openxr_platform.h>
#include "space.h"
#include "controls.h"
#include <atomic>
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <unistd.h>
#ifdef UT_BENCHMARK
#include "tests/combat.h"
#include <string>
#endif

#define LOG(...) __android_log_print(ANDROID_LOG_INFO,"UTStereo",__VA_ARGS__)
#define CHECK(call) do { XrResult result=(call); if(XR_FAILED(result)){LOG("%s: %d",#call,result);return false;} } while(0)
#include "perf.h"
#include "refresh.h"
#include "display.h"
static std::atomic<bool> quit{false};

static JavaVM* vm;
static jobject activity;
struct Stereo {
    JNIEnv* env=nullptr;
    XrInstance instance{};
    XrSession session{};
    XrSpace local{},view{};
    XrActionSet set{};
    XrAction actions[15]{};
    XrSpace aim{},grip{};
    // Two conventional eye targets, native menu and a two-layer eye array.
    static constexpr int stereoSlot=3;
    XrSwapchain chains[4]{};
    MenuPanel panel;
    QuestDisplay colors;
    XrTime spaceChange=0;
    XrSwapchainImageOpenGLESKHR textures[4][16]{};
    XrPerformance perf;
    QuestRefresh refresh;
    unsigned options=0;
#ifdef UT_BENCHMARK
    float movement=0,fireTime=0;
    std::vector<std::string> route;
    size_t nextMap=1;
    int windows=0;
#endif
    bool direct=false;
    GLuint targets[4][16]{}, depth[2]{}, currentTarget=0;
    GLuint stereoDepth=0;
    PFNGLFRAMEBUFFERTEXTUREMULTIVIEWOVRPROC attachViews=nullptr;
    int currentSlot=-1;
    bool acquired=false;
    XrView views[2]={{XR_TYPE_VIEW},{XR_TYPE_VIEW}};
    XrSessionState state=XR_SESSION_STATE_UNKNOWN;
    jmethodID input{},saveOptions{};
    bool optionsPage=false, lift=false, spectator=false;
    bool running=false, center=true, held=false, mounted=false, begun=false;
    static constexpr int w=vrEyeWidth, h=vrEyeHeight;
    int previousMask=-1,count=0,submitted=0,frameNo=0;
    bool lastMenu=false, presented=false;
    XrTime last=0;
    VRFrame* poses=nullptr;
    MenuControls menuControls;
    XrFrameState frame{XR_TYPE_FRAME_STATE};
    void close(){
        if(!instance)return;
        colors.close();
        for(auto& group:targets)glDeleteFramebuffers(16,group);
        glDeleteRenderbuffers(2,depth);
        if(stereoDepth)glDeleteTextures(1,&stereoDepth);
        xrDestroyInstance(instance);
        auto turn=menuControls.panel.settings;
        unsigned saved=options;
        *this=Stereo{};
        options=saved;
        menuControls.panel.settings=turn;
    }
    bool bindActions(){
        XrActionSetCreateInfo ci{XR_TYPE_ACTION_SET_CREATE_INFO};
        strcpy(ci.actionSetName,"game"); strcpy(ci.localizedActionSetName,"UT2004");
        CHECK(xrCreateActionSet(instance,&ci,&set));
        const char* bindings[]={"left/input/thumbstick","right/input/thumbstick",
            "right/input/trigger/value","left/input/trigger/value","right/input/a/click",
            "right/input/b/click","right/input/squeeze/value","left/input/menu/click",
            "left/input/x/click","left/input/squeeze/value","left/input/y/click",
            "right/input/thumbstick/click","left/input/thumbstick/click","right/input/aim/pose","right/input/grip/pose"};
        XrActionSuggestedBinding out[15]{};
        for(int i=0;i<15;++i){
            XrActionCreateInfo info{XR_TYPE_ACTION_CREATE_INFO};
            snprintf(info.actionName,sizeof(info.actionName),"ut%d",i);
            strcpy(info.localizedActionName,bindings[i]);
            info.actionType=i>=13?XR_ACTION_TYPE_POSE_INPUT:i<2?XR_ACTION_TYPE_VECTOR2F_INPUT:XR_ACTION_TYPE_BOOLEAN_INPUT;
            CHECK(xrCreateAction(set,&info,&actions[i]));
            char path[96]; snprintf(path,sizeof(path),"/user/hand/%s",bindings[i]);
            CHECK(xrStringToPath(instance,path,&out[i].binding));
            out[i].action=actions[i];
        }
        XrInteractionProfileSuggestedBinding suggested{XR_TYPE_INTERACTION_PROFILE_SUGGESTED_BINDING};
        CHECK(xrStringToPath(instance,"/interaction_profiles/oculus/touch_controller",&suggested.interactionProfile));
        suggested.suggestedBindings=out; suggested.countSuggestedBindings=15;
        CHECK(xrSuggestInteractionProfileBindings(instance,&suggested));
        XrSessionActionSetsAttachInfo attach{XR_TYPE_SESSION_ACTION_SETS_ATTACH_INFO};
        attach.countActionSets=1; attach.actionSets=&set;
        CHECK(xrAttachSessionActionSets(session,&attach));
        XrActionSpaceCreateInfo ac{XR_TYPE_ACTION_SPACE_CREATE_INFO};
        ac.poseInActionSpace.orientation.w=1;
        ac.action=actions[13]; CHECK(xrCreateActionSpace(session,&ac,&aim));
        ac.action=actions[14]; CHECK(xrCreateActionSpace(session,&ac,&grip));
        return true;
    }
    CombatControls combat;
    WheelGrip wheelGrip;
    bool viewHeld=false;
    void controls(bool focused,float dt){
        XrActiveActionSet active{set,XR_NULL_PATH};
        XrActionsSyncInfo sync{XR_TYPE_ACTIONS_SYNC_INFO};
        sync.countActiveActionSets=1; sync.activeActionSets=&active;
        XrVector2f sticks[2]{};
        int mask=0,valid=0;
        bool gripActive=false;
        focused=focused && xrSyncActions(session,&sync)==XR_SUCCESS;
        if(focused){
            for(int i=0;i<13;++i){
                XrActionStateGetInfo get{XR_TYPE_ACTION_STATE_GET_INFO};
                get.action=actions[i];
                if(i<2){
                    XrActionStateVector2f state{XR_TYPE_ACTION_STATE_VECTOR2F};
                    if(XR_SUCCEEDED(xrGetActionStateVector2f(session,&get,&state)) && state.isActive){
                        sticks[i]=state.currentState; valid|=1<<i;
                    }
                } else {
                    XrActionStateBoolean state{XR_TYPE_ACTION_STATE_BOOLEAN};
                    if(XR_SUCCEEDED(xrGetActionStateBoolean(session,&get,&state)) && state.isActive){
                        if(i==9)gripActive=true;
                        if(state.currentState)mask|=1<<(i-2);
                    }
                }
            }
        }
        if(valid!=previousMask){LOG("Touch sticks active L/R mask=%d",valid);previousMask=valid;}
        const bool menu=count==1;
        constexpr int rightClick=512,leftClick=1024;
        // The options and keyboard panels consume clicks in filter(). Check
        // the raw edge before placing the panel and projecting the pointer.
        if(menu && (mask&rightClick) && !(menuControls.previous&rightClick))panel.placed=false;

        if(count){
            if(menu && !lastMenu)panel.placed=false;
            lastMenu=menu;
        }
        if(menu && !panel.placed && state==XR_SESSION_STATE_FOCUSED){
            XrSpaceLocation head{XR_TYPE_SPACE_LOCATION};
            if(XR_SUCCEEDED(xrLocateSpace(view,local,last,&head)) && (head.locationFlags&3)==3 &&
               panel.place(head.pose))
                LOG("Panel LOCAL %dx%d centre %.3f %.3f %.3f yaw %.3f",panel.pixelsX,panel.pixelsY,
                    panel.x,panel.y,panel.z,atan2f(panel.s,panel.c));
        }
        MenuPoint pointer;
        poses->tracked=0;
        if(focused){
            XrActionStateGetInfo info{XR_TYPE_ACTION_STATE_GET_INFO};
            info.action=actions[13];
            XrActionStatePose activePose{XR_TYPE_ACTION_STATE_POSE};
            XrSpaceLocation a{XR_TYPE_SPACE_LOCATION};
            if(XR_SUCCEEDED(xrGetActionStatePose(session,&info,&activePose)) && activePose.isActive &&
               XR_SUCCEEDED(xrLocateSpace(aim,local,last,&a)) && (a.locationFlags&15)==15){
                if(menu)pointer=panel.point(a.pose);
                else{
                    poses->weapon=utPose(a.pose);
                    XrSpaceLocation g{XR_TYPE_SPACE_LOCATION};
                    if(XR_SUCCEEDED(xrLocateSpace(grip,local,last,&g)) && (g.locationFlags&3)==3) {
                        auto hand=utPose(g.pose);
                        memcpy(poses->weapon.position,hand.position,sizeof(hand.position));
                    }
                    poses->tracked=1;
                }
            }
        }
        mask=menuControls.filter(poses->keys,menu,focused,mask,pointer,optionsPage);
        auto& panelState=menuControls.panel;
        if(focused)refresh.update(session,panelState,last);
        if(poses->keys.turn.available)poses->keys.turn=panelState;
        const auto& turn=panelState.settings;
        if(panelState.changed)
            env->CallVoidMethod(activity,saveOptions,int(turn.smooth),turn.angle,turn.speed,turn.hz);
        if(menu)sticks[0]=sticks[1]={};
        poses->spectator=spectator && count==2 && focused;
        bool tracked=spectator?(valid&1)!=0:poses->tracked!=0;
        if(count==2)mask=combat.filter(mask,tracked,mounted,lift || spectator);
        bool recenter=mask&(!menu && lift?leftClick:rightClick);
        if(count==2 && recenter && !held)center=true;
        held=recenter;
        bool cycle=mounted && (mask&(lift?MenuControls::X:MenuControls::Alt));
        bool leftGrip=mask&MenuControls::WheelUp;
        bool viewButton=lift?(mask&rightClick)!=0:leftGrip;
        poses->wheel=wheelGrip.sample(focused && count==2 && !mounted && !spectator && poses->tracked &&
            gripActive && (valid&2),leftGrip,sticks[1].x,sticks[1].y);
        poses->toggleView=mounted && count==2 && viewButton && !viewHeld && poses->tracked;
        viewHeld=viewButton;
        if(count==2){
            if((lift || spectator) && tracked)poses->rise=CombatControls::vertical(mask);
            mask=combat.buttons(mask,mounted,lift,spectator,poses->dodge);
            if((mask&leftClick) && !lift && !spectator)mask|=4;
        }
        if(!focused || count!=2){
            combat.deflected=true;
            combat.turning=false;
        }
        if(focused && count==2) {
#if defined(UT_CALIBRATION) || defined(UT_BENCHMARK)
            // Offline developer fixture, compiled out of the playable APK.
            if(!poses->tracked){
                auto& head=poses->eyes[0].pose;
                poses->weapon=head;
                for(int k=0;k<3;k++){
                    poses->weapon.position[k]=(head.position[k]+poses->eyes[1].pose.position[k])*.5f+
                        head.forward[k]*.39f+head.right[k]*.18f-head.up[k]*.15f;
                }
                poses->tracked=1;
#ifdef UT_BENCHMARK
                fireTime+=dt;
                if(fireTime>=7.5f)fireTime-=7.5f;
                int t=int(fireTime*72);
#else
                int t=frameNo%540;
#endif
#ifdef UT_BENCHMARK
                if(options&131072)mask|=combatInput(*poses,fireTime);
                else
#endif
                {
                    if(t>=90 && t<150)mask|=1;
                    if(t>=225 && t<260)mask|=2;
                }
#ifdef UT_BENCHMARK
                if(options&65536){
                    movement+=dt;
                    if(movement>=2.f){poses->turn=45.f;movement-=2.f;}
                    if(movement<1.2f)sticks[0].y=.85f;
                    else sticks[0].x=.65f;
                }
#endif
            }
#endif
            int scroll=combat.gesture(sticks[1].x,sticks[1].y,
                poses->tracked && (valid&2) && !poses->wheel.held && !poses->wheel.released,
                poses->turn,mounted,cycle,turn,dt);
            if(!spectator)mask|=scroll;
            if(mounted && poses->tracked && (valid&2) && !combat.suppressLook)
                poses->look={CombatControls::look(sticks[1].x),CombatControls::look(sticks[1].y),true};
            if(!poses->tracked && !spectator)sticks[0]=sticks[1]={};
            // Spectator axes go directly to BaseSpectating in head space.
            poses->move={sticks[0].x,sticks[0].y,(valid&1)!=0 && (poses->tracked || spectator)};
            if(mounted || spectator){
                poses->move.right=CombatControls::drive(sticks[0].x);
                poses->move.forward=CombatControls::drive(sticks[0].y);
                sticks[0]={};
            }else if(poses->tracked){
                auto& hand=poses->weapon;
                auto& head=poses->eyes[0].pose;
                float d=atan2f(head.forward[1],head.forward[0])-atan2f(hand.forward[1],hand.forward[0]);
                float c=cosf(d),s=sinf(d);
                auto v=sticks[0]; sticks[0]={v.x*c+v.y*s,v.y*c-v.x*s};
            }
        }
        if(count==2 && !poses->tracked)mask&=~3;
        poses->recenter=center;
        env->CallVoidMethod(activity,input,sticks[0].x,sticks[0].y,mask&511);
    }
    bool start(){
        if(vm->GetEnv((void**)&env,JNI_VERSION_1_6)!=JNI_OK) return false;
        PFN_xrInitializeLoaderKHR init{};
        CHECK(xrGetInstanceProcAddr(XR_NULL_HANDLE,"xrInitializeLoaderKHR",(PFN_xrVoidFunction*)&init));
        XrLoaderInitInfoAndroidKHR loader{XR_TYPE_LOADER_INIT_INFO_ANDROID_KHR};
        loader.applicationVM=vm; loader.applicationContext=activity;
        CHECK(init((XrLoaderInitInfoBaseHeaderKHR*)&loader));
        const char* extensions[6]={XR_KHR_ANDROID_CREATE_INSTANCE_EXTENSION_NAME,XR_KHR_OPENGL_ES_ENABLE_EXTENSION_NAME};
        XrInstanceCreateInfoAndroidKHR android{XR_TYPE_INSTANCE_CREATE_INFO_ANDROID_KHR};
        android.applicationVM=vm; android.applicationActivity=activity;
        XrInstanceCreateInfo ci{XR_TYPE_INSTANCE_CREATE_INFO,&android};
        strcpy(ci.applicationInfo.applicationName,"UT2004 Quest");
        ci.applicationInfo.apiVersion=XR_MAKE_VERSION(1,0,34);
        ci.enabledExtensionCount=2;
        perf.extensions(extensions,ci.enabledExtensionCount,refresh.enabled);
        ci.enabledExtensionNames=extensions;
        CHECK(xrCreateInstance(&ci,&instance));
        XrSystemGetInfo si{XR_TYPE_SYSTEM_GET_INFO}; si.formFactor=XR_FORM_FACTOR_HEAD_MOUNTED_DISPLAY;
        XrSystemId system;
        CHECK(xrGetSystem(instance,&si,&system));
        PFN_xrGetOpenGLESGraphicsRequirementsKHR req{};
        CHECK(xrGetInstanceProcAddr(instance,"xrGetOpenGLESGraphicsRequirementsKHR",(PFN_xrVoidFunction*)&req));
        XrGraphicsRequirementsOpenGLESKHR requirements{XR_TYPE_GRAPHICS_REQUIREMENTS_OPENGL_ES_KHR};
        CHECK(req(instance,system,&requirements));
        EGLDisplay display=eglGetCurrentDisplay();
        EGLContext context=eglGetCurrentContext();
        EGLint id,found;
        if(!context || !eglQueryContext(display,context,EGL_CONFIG_ID,&id))return false;
        EGLint attrs[]={EGL_CONFIG_ID,id,EGL_NONE};
        EGLConfig config;
        if(!eglChooseConfig(display,attrs,&config,1,&found)||!found)return false;
        LOG("Current EGL config %d GLES %s, eye framebuffer %dx%d",id,glGetString(GL_VERSION),w,h);
        XrGraphicsBindingOpenGLESAndroidKHR graphics{XR_TYPE_GRAPHICS_BINDING_OPENGL_ES_ANDROID_KHR};
        graphics.display=display; graphics.config=config; graphics.context=context;
        XrSessionCreateInfo sc{XR_TYPE_SESSION_CREATE_INFO,&graphics};
        sc.systemId=system;
        CHECK(xrCreateSession(instance,&sc,&session));
        XrReferenceSpaceCreateInfo sp{XR_TYPE_REFERENCE_SPACE_CREATE_INFO};
        sp.poseInReferenceSpace.orientation.w=1;
        sp.referenceSpaceType=XR_REFERENCE_SPACE_TYPE_LOCAL;
        CHECK(xrCreateReferenceSpace(session,&sp,&local));
        sp.referenceSpaceType=XR_REFERENCE_SPACE_TYPE_VIEW;
        CHECK(xrCreateReferenceSpace(session,&sp,&view));
        if(!bindActions())return false;
        direct=options&2;
        if(direct && (options&64)){
            const char* extensions=(const char*)glGetString(GL_EXTENSIONS);
            if(extensions && strstr(extensions,"GL_OVR_multiview2"))
                attachViews=(PFNGLFRAMEBUFFERTEXTUREMULTIVIEWOVRPROC)
                    eglGetProcAddress("glFramebufferTextureMultiviewOVR");
            if(attachViews && !createChain(stereoSlot))attachViews=nullptr;
        }
        if(!createChain(2) || (!attachViews && (!createChain(0) || !createChain(1))))return false;
        colors.open(attachViews!=nullptr);
        LOG("XR render options=%u direct=%d multiview=%d",options,direct,attachViews!=nullptr);
        jclass cls=env->GetObjectClass(activity);
        input=env->GetMethodID(cls,"controls","(FFI)V");
        saveOptions=env->GetMethodID(cls,"saveOptions","(IIII)V");
        return input && saveOptions;
    }
    bool createChain(int slot){
        if(chains[slot])return true;
        XrSwapchainCreateInfo swap{XR_TYPE_SWAPCHAIN_CREATE_INFO};
        swap.width=slot==2?panel.pixelsX:w;
        swap.height=slot==2?panel.pixelsY:h;
        swap.faceCount=swap.sampleCount=swap.mipCount=1;
        swap.arraySize=slot==stereoSlot?2:1;
        swap.usageFlags=XR_SWAPCHAIN_USAGE_COLOR_ATTACHMENT_BIT|XR_SWAPCHAIN_USAGE_TRANSFER_DST_BIT;
        swap.format=GL_SRGB8_ALPHA8;
        CHECK(xrCreateSwapchain(session,&swap,&chains[slot]));
        for(auto& tex:textures[slot])tex.type=XR_TYPE_SWAPCHAIN_IMAGE_OPENGL_ES_KHR;
        uint32_t n;
        CHECK(xrEnumerateSwapchainImages(chains[slot],16,&n,(XrSwapchainImageBaseHeader*)textures[slot]));
        return n>0;
    }
    bool begin(bool menu){
        XrEventDataBuffer ev{XR_TYPE_EVENT_DATA_BUFFER};
        while(xrPollEvent(instance,&ev)==XR_SUCCESS){
            if(ev.type==XR_TYPE_EVENT_DATA_SESSION_STATE_CHANGED){
                state=((XrEventDataSessionStateChanged*)&ev)->state;
                LOG("XR state %d",state);
                if(state==XR_SESSION_STATE_READY){
                    XrSessionBeginInfo info{XR_TYPE_SESSION_BEGIN_INFO};
                    info.primaryViewConfigurationType=XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO;
                    CHECK(xrBeginSession(session,&info)); running=true; panel.placed=false;
                    // A brief suspend while looking aside must not redefine the seat.
                    // LOCAL space changes and explicit recenter still take precedence.
                    if(!mounted)center=true;
                    perf.activate(instance,session,options);
                    refresh.activate(instance,session,menuControls.panel);
                } else if(state==XR_SESSION_STATE_STOPPING){
                    count=0; controls(false,0); CHECK(xrEndSession(session)); running=false;
                    presented=false;
                    perf.previous=0;
                } else if(state==XR_SESSION_STATE_LOSS_PENDING || state==XR_SESSION_STATE_EXITING){
                    quit=true; return false;
                }
            } else if(ev.type==XR_TYPE_EVENT_DATA_DISPLAY_REFRESH_RATE_CHANGED_FB){
                auto& rate=*reinterpret_cast<XrEventDataDisplayRefreshRateChangedFB*>(&ev);
                refresh.observe(menuControls.panel,rate.toDisplayRefreshRate);
            } else if(ev.type==XR_TYPE_EVENT_DATA_PERF_SETTINGS_EXT){
                auto& event=*reinterpret_cast<XrEventDataPerfSettingsEXT*>(&ev);
                LOG("XR performance change domain=%d subdomain=%d level=%d",event.domain,event.subDomain,event.toLevel);
            } else if(ev.type==XR_TYPE_EVENT_DATA_REFERENCE_SPACE_CHANGE_PENDING){
                auto& change=*reinterpret_cast<XrEventDataReferenceSpaceChangePending*>(&ev);
                if(change.referenceSpaceType==XR_REFERENCE_SPACE_TYPE_LOCAL)spaceChange=change.changeTime;
            }
            ev.type=XR_TYPE_EVENT_DATA_BUFFER; ev.next=nullptr;
        }
        if(!running){usleep(10000);return false;}
        perf.beforeWait();
        CHECK(xrWaitFrame(session,nullptr,&frame));
        CHECK(xrBeginFrame(session,nullptr));
        perf.afterWait();
        begun=true;
        auto now=frame.predictedDisplayTime;
        float dt=last && now>last ? std::min(float(now-last)*1e-9f,0.05f):1.f/72;
        last=now;
        if(spaceChange && now>=spaceChange){center=true;panel.placed=false;spaceChange=0;}
        XrViewLocateInfo locate{XR_TYPE_VIEW_LOCATE_INFO};
        locate.viewConfigurationType=XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO;
        locate.displayTime=now; locate.space=local;
        XrViewState vs{XR_TYPE_VIEW_STATE};
        uint32_t num=0;
        count=0;
        CHECK(xrLocateViews(session,&locate,&vs,2,&num,views));
        if(frame.shouldRender && num==2 && (vs.viewStateFlags&3)==3){
            count=menu?1:2;
            poses->cullDetails=options&16384;
            if(count==2 && direct && attachViews){
                const auto& a=views[0].pose.orientation;
                const auto& b=views[1].pose.orientation;
                // Only share a view rotation for parallel eyes.
                poses->multiview=fabsf(a.x*b.x+a.y*b.y+a.z*b.z+a.w*b.w)>.999999f;
            }
            if(count==2 && !poses->multiview && (!createChain(0) || !createChain(1))){
                count=0;
                quit=true;
            }
            for(int i=0;i<2;i++){
                auto f=views[i].fov;
                poses->eyes[i]={utPose(views[i].pose),tanf(f.angleLeft),tanf(f.angleRight),tanf(f.angleDown),tanf(f.angleUp)};
            }
        }
        controls(state==XR_SESSION_STATE_FOCUSED && count!=0,dt);
        if(count==2 && state==XR_SESSION_STATE_FOCUSED)center=false;
        if(frameNo++%240==0)LOG("frame %d eyes=%d aim=%d IPD vector mm=(%.2f %.2f %.2f) FOV tangents %.3f %.3f %.3f %.3f",
            frameNo,count,poses->tracked,1000*(views[1].pose.position.x-views[0].pose.position.x),
            1000*(views[1].pose.position.y-views[0].pose.position.y),1000*(views[1].pose.position.z-views[0].pose.position.z),
            poses->eyes[0].left,poses->eyes[0].right,poses->eyes[0].bottom,poses->eyes[0].top);
        return true;
    }
    // Every image keeps its own FBO. Depth is scratch storage shared by
    // sequential eyes, never submitted to the compositor. A failed depth
    // attachment falls back to a colour-only blit at the exact same extent.
    bool acquire(int eye){
        if(!begun || acquired || eye>=count)return false;
        const int slot=count==1?2:poses->multiview?stereoSlot:eye;
        const int width=slot==2?panel.pixelsX:w, height=slot==2?panel.pixelsY:h;
        uint32_t index;
        CHECK(xrAcquireSwapchainImage(chains[slot],nullptr,&index));
        XrSwapchainImageWaitInfo wait{XR_TYPE_SWAPCHAIN_IMAGE_WAIT_INFO}; wait.timeout=XR_INFINITE_DURATION;
        XrResult ready;
        do{ready=xrWaitSwapchainImage(chains[slot],&wait);}while(ready==XR_TIMEOUT_EXPIRED);
        if(XR_FAILED(ready)){
            LOG("Swapchain wait failed, closing XR session: %d",int(ready));
            quit=true;
            return false;
        }
        acquired=true;
        currentSlot=slot;
        GLuint& target=targets[slot][index];
        if(!target){
            glGenFramebuffers(1,&target);
            glBindFramebuffer(GL_FRAMEBUFFER,target);
            if(slot==stereoSlot){
                if(!stereoDepth){
                    GLint old=0;
                    glGetIntegerv(GL_TEXTURE_BINDING_2D_ARRAY,&old);
                    glGenTextures(1,&stereoDepth);
                    glBindTexture(GL_TEXTURE_2D_ARRAY,stereoDepth);
                    glTexStorage3D(GL_TEXTURE_2D_ARRAY,1,GL_DEPTH24_STENCIL8,w,h,2);
                    glBindTexture(GL_TEXTURE_2D_ARRAY,old);
                }
                attachViews(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,textures[slot][index].image,0,0,2);
                attachViews(GL_FRAMEBUFFER,GL_DEPTH_STENCIL_ATTACHMENT,stereoDepth,0,0,2);
            }else glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,textures[slot][index].image,0);
            if(direct && slot!=stereoSlot){
                auto& buffer=depth[slot==2];
                if(!buffer){
                    GLint old=0;
                    glGetIntegerv(GL_RENDERBUFFER_BINDING,&old);
                    glGenRenderbuffers(1,&buffer);
                    glBindRenderbuffer(GL_RENDERBUFFER,buffer);
                    glRenderbufferStorage(GL_RENDERBUFFER,GL_DEPTH24_STENCIL8,width,height);
                    glBindRenderbuffer(GL_RENDERBUFFER,old);
                }
                glFramebufferRenderbuffer(GL_FRAMEBUFFER,GL_DEPTH_STENCIL_ATTACHMENT,GL_RENDERBUFFER,buffer);
                if(!buffer || glCheckFramebufferStatus(GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE){
                    LOG("FBO depth unavailable, falling back to blit");
                    glFramebufferRenderbuffer(GL_FRAMEBUFFER,GL_DEPTH_STENCIL_ATTACHMENT,GL_RENDERBUFFER,0);
                    direct=false;
                }
            }
            GLenum status=glCheckFramebufferStatus(GL_FRAMEBUFFER);
            LOG("XR target slot=%d image=%u %dx%d mode=%s status=%x err=%x",slot,index,width,height,
                slot==stereoSlot?"multiview":direct?"direct":"copy",status,glGetError());
            glBindFramebuffer(GL_FRAMEBUFFER,0);
            if(status!=GL_FRAMEBUFFER_COMPLETE){
                if(slot==stereoSlot)attachViews=nullptr;
                glDeleteFramebuffers(1,&target);target=0;
                acquired=false;
                CHECK(xrReleaseSwapchainImage(chains[slot],nullptr));
                return false;
            }
        }
        currentTarget=target;
        return true;
    }
    GLuint render(int eye){
        double before=clockMs();
        if(direct && acquire(eye)){
            // acquire() can switch to the blit fallback on an incomplete target.
            if(direct)glBindFramebuffer(GL_FRAMEBUFFER,currentTarget);
        }
        perf.marker=clockMs();
        perf.single.transfer+=perf.marker-before;
        return direct && acquired?currentTarget:0;
    }
    bool finish(int eye){
        double before=clockMs();
        perf.single.scene[eye]=before-perf.marker;
        if(!acquired && (direct || !acquire(eye)))return false;
        const int slot=currentSlot;
        const int width=slot==2?panel.pixelsX:w, height=slot==2?panel.pixelsY:h;
        if(direct){
            colors.apply(slot==stereoSlot,width,height,poses->ramp);
            // Do not store tile depth/stencil between frames. Colour stays owned by OpenXR.
            const GLenum discard[]={GL_DEPTH_ATTACHMENT,GL_STENCIL_ATTACHMENT};
            glInvalidateFramebuffer(GL_FRAMEBUFFER,2,discard);
            glBindFramebuffer(GL_FRAMEBUFFER,0);
        }else{
            GLboolean scissor=glIsEnabled(GL_SCISSOR_TEST);
            if(scissor)glDisable(GL_SCISSOR_TEST);
            glBindFramebuffer(GL_READ_FRAMEBUFFER,0);
            glBindFramebuffer(GL_DRAW_FRAMEBUFFER,currentTarget);
            glBlitFramebuffer(0,0,width,height,0,0,width,height,GL_COLOR_BUFFER_BIT,GL_NEAREST);
            colors.apply(false,width,height,poses->ramp);
            glBindFramebuffer(GL_FRAMEBUFFER,0);
            if(scissor)glEnable(GL_SCISSOR_TEST);
        }
        if(frameNo<6 || frameNo%360==0)LOG("slot=%d err=%x",slot,glGetError());
        glFlush();
        acquired=false;
        currentTarget=0;
        CHECK(xrReleaseSwapchainImage(chains[slot],nullptr));
        submitted+=slot==stereoSlot?2:1;
        perf.single.transfer+=clockMs()-before;
        return true;
    }
    bool end(){
        if(!begun)return false;
        XrCompositionLayerProjectionView eyes[2]{};
        for(int i=0;i<2;++i){
            eyes[i].type=XR_TYPE_COMPOSITION_LAYER_PROJECTION_VIEW;
            eyes[i].pose=views[i].pose; eyes[i].fov=views[i].fov;
            eyes[i].subImage.swapchain=chains[poses->multiview?stereoSlot:i];
            eyes[i].subImage.imageArrayIndex=poses->multiview?i:0;
            eyes[i].subImage.imageRect.extent={w,h};
        }
        XrCompositionLayerProjection scene{XR_TYPE_COMPOSITION_LAYER_PROJECTION};
        scene.space=local; scene.viewCount=2; scene.views=eyes;
        XrCompositionLayerQuad quad{XR_TYPE_COMPOSITION_LAYER_QUAD};
        quad.space=local; quad.eyeVisibility=XR_EYE_VISIBILITY_BOTH;
        panel.pose(quad.pose);
        quad.size={panel.width,panel.height};
        quad.subImage.swapchain=chains[2];
        quad.subImage.imageRect.extent={panel.pixelsX,panel.pixelsY};
        auto* layer=count==2?(XrCompositionLayerBaseHeader*)&scene:(XrCompositionLayerBaseHeader*)&quad;
        XrFrameEndInfo endInfo{XR_TYPE_FRAME_END_INFO};
        endInfo.displayTime=last; endInfo.environmentBlendMode=XR_ENVIRONMENT_BLEND_MODE_OPAQUE;
        endInfo.layerCount=(submitted==count && (count==2 || (count==1 && panel.placed)))?1:0; endInfo.layers=&layer;
        begun=false; submitted=0;
        perf.marker=clockMs();
        CHECK(xrEndFrame(session,&endInfo));
        presented=endInfo.layerCount>0;
        perf.finish(session,endInfo.layerCount?count:0,state==XR_SESSION_STATE_FOCUSED,
                    frame.predictedDisplayPeriod*1e-6);
        return true;
    }
};
static Stereo xr;
// SDLLaunch and the XR frame loop run on the same thread.
extern "C" float utFrameLimit(){return float(xr.menuControls.panel.limit());}
static char programDir[368]{};
extern "C" const char* utProgramDirectory(){return programDir[0]?programDir:nullptr;}
extern "C" void utProgramEvent(int hit,int bytes){
    auto& p=xr.perf;
#ifdef UT_BENCHMARK
    if(hit)++p.window.binary;
    else ++p.window.compiled;
#endif
    if(hit)++p.loaded;
    else ++p.stored;
    if(p.loaded+p.stored==1)LOG("GL program cache first %s %d bytes",hit?"hit":"write",bytes);
}
extern "C" int utStreamBuffers(){return xr.options&512;}
// A store starting at zero can still be in flight on Adreno, even after
// glBufferData(NULL). Let the driver rename or synchronize it. Only append
// operations within that store are known not to overlap previous draws.
extern "C" int utMappedUpload(int offset,int bytes,const void* source){
    const GLbitfield access=GL_MAP_WRITE_BIT |
        (offset ? GL_MAP_UNSYNCHRONIZED_BIT : GL_MAP_INVALIDATE_BUFFER_BIT);
    void* destination=glMapBufferRange(GL_ARRAY_BUFFER,offset,bytes,access);
    if(destination){
        memcpy(destination,source,bytes);
        if(glUnmapBuffer(GL_ARRAY_BUFFER))return 1;
    }
    LOG("VBO map failed, reverting to whole-buffer uploads");
    return 0;
}
extern "C" int utCacheIndices(){return xr.options&32768;}
extern "C" int utSharedLights(){return xr.options&128;}
#ifdef UT_BENCHMARK
extern "C" const char* utNextArena(){
    if(xr.nextMap>=xr.route.size() || xr.perf.qualified<xr.windows)return nullptr;
    xr.perf.qualified=0;
    xr.perf.previous=0;
    xr.movement=0;
    const char* url=xr.route[xr.nextMap++].c_str();
    LOG("Benchmark travel %s",url);
    return url;
}
extern "C" void utCombat(int firing,int health,int kills,int deaths){
    auto& p=xr.perf;
    p.firing=firing;
    p.health=health;
    p.kills=kills;
    p.deaths=deaths;
}
extern "C" void utSceneWork(unsigned passes,unsigned primitives,unsigned hits,unsigned attempts){
    xr.perf.passes=passes;
    xr.perf.primitives=primitives;
    xr.perf.indexHits=hits;
    xr.perf.indexAttempts=attempts;
}
extern "C" void utProfileBuild(int type,double ms){
    auto& p=xr.perf;
    if(!xr.begun)return;
    if(type){p.textureMs+=ms;p.textures++;}
    else {p.shaderMs+=ms;p.shaders++;}
}
#endif
extern "C" JNIEXPORT void JNICALL Java_com_ut2004_android_GameActivity_runScreen(
        JNIEnv* env,jobject obj,jint options,jobjectArray itinerary,jint windows,jstring cacheDir,
        jint smooth,jint angle,jint speed,jint hz){
    xr.menuControls.panel.settings.load(smooth!=0,angle,speed,hz);
    xr.options=options;
    programDir[0]=0;
#ifdef __ANDROID__
    if(cacheDir){
        const char* path=env->GetStringUTFChars(cacheDir,nullptr);
        if(path){
            if(strlen(path)<sizeof(programDir))strcpy(programDir,path);
            env->ReleaseStringUTFChars(cacheDir,path);
        }
    }
#endif
#ifdef UT_BENCHMARK
    xr.route.clear(); xr.nextMap=1; xr.windows=windows;
    if(itinerary)for(int i=0;i<env->GetArrayLength(itinerary);++i){
        auto url=(jstring)env->GetObjectArrayElement(itinerary,i);
        const char* value=env->GetStringUTFChars(url,nullptr);
        if(value){
            xr.route.emplace_back(value);
            env->ReleaseStringUTFChars(url,value);
        }
        env->DeleteLocalRef(url);
    }
#endif
    env->GetJavaVM(&vm);
    activity=env->NewGlobalRef(obj); quit=false;
}
extern "C" JNIEXPORT void JNICALL Java_com_ut2004_android_GameActivity_stopScreen(JNIEnv* env,jobject obj){
    // SDLActivity.onDestroy has joined the render thread before this call.
    if(activity && env->IsSameObject(obj,activity)){
        quit=true;
        env->DeleteGlobalRef(activity);
        activity=nullptr;
    }
}
extern "C" int utBegin(VRFrame* poses,bool menu,bool optionsPage,bool mounted,bool lift,bool spectator){
    xr.spectator=spectator;
    xr.optionsPage=optionsPage;
    xr.lift=lift;
    xr.mounted=mounted;
    if(!vm || quit)return 0;
    xr.poses=poses; *poses={};
    if(!xr.instance){
        if(!xr.start()){LOG("XR setup failed");quit=true;xr.close();return 0;}
    }
    if(!xr.begin(menu))return 0;
    return xr.count;
}
extern "C" void utMatchState(const void* level,const char* name,int ready,int bots,int alive){
    auto& p=xr.perf;
    if(p.package!=level){
        p.package=level;
        p.previous=0;
#ifdef UT_BENCHMARK
        p.qualified=0;
        xr.movement=xr.fireTime=0;
#endif
        snprintf(p.arena,sizeof(p.arena),"%s",name?name:"unknown");
        LOG("Level %s",p.arena);
    }
    p.ready=ready;
    p.bots=bots;
    p.alive=alive;
}
extern "C" unsigned utRenderEye(int eye){return xr.render(eye);}
extern "C" void utFinishEye(int eye){xr.finish(eye);}
extern "C" int utOwnsPresentation(){return xr.running && xr.presented && (xr.options&1);}
extern "C" void utCloseScreen(){xr.close();}
extern "C" void utSwapDuration(double ms){xr.perf.single.swap+=ms;}
extern "C" void utEnd(){xr.end(); if(quit)xr.close();}

#ifdef __ANDROID__
#include "ime.h"
#endif
