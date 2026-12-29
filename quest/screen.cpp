#define XR_USE_PLATFORM_ANDROID
#define XR_USE_GRAPHICS_API_OPENGL_ES
#include <jni.h>
#include <android/log.h>
#include <EGL/egl.h>
#include <GLES3/gl3.h>
#include <openxr/openxr.h>
#include <openxr/openxr_platform.h>
#include <atomic>
#include <cstdio>
#include <cstring>
#include <unistd.h>
#include "vr/panel.h"

#define LOG(...) __android_log_print(ANDROID_LOG_INFO,"UTScreen",__VA_ARGS__)
#define CHECK(call) do { XrResult result=(call); if(XR_FAILED(result)){LOG("%s: %d",#call,result);return false;} } while(0)
static std::atomic<bool> quit{false};

struct Panel {
    JNIEnv* env;
    jobject activity;
    XrInstance instance{};
    XrSession session{};
    XrSpace local{},view{};
    XrSwapchain chain{};
    XrActionSet set{};
    XrAction actions[14]{};
    XrSpace aim{};
    MenuPanel panel;
    XrTime predicted=0;
    EGLDisplay display{};
    EGLContext context{};
    EGLSurface pbuffer{};
    jmethodID input{};
    bool center=true,held=false;
    int previousMask=-1;

    ~Panel(){
        if(chain) xrDestroySwapchain(chain);
        if(aim) xrDestroySpace(aim);
        if(view) xrDestroySpace(view);
        if(local) xrDestroySpace(local);
        if(session) xrDestroySession(session);
        if(set) xrDestroyActionSet(set);
        if(instance) xrDestroyInstance(instance);
        if(display && context){
            eglMakeCurrent(display,EGL_NO_SURFACE,EGL_NO_SURFACE,EGL_NO_CONTEXT);
            eglDestroyContext(display,context);
            if(pbuffer) eglDestroySurface(display,pbuffer);
        }
    }
    bool bindActions(){
        XrActionSetCreateInfo ci{XR_TYPE_ACTION_SET_CREATE_INFO};
        strcpy(ci.actionSetName,"game"); strcpy(ci.localizedActionSetName,"UT2004");
        CHECK(xrCreateActionSet(instance,&ci,&set));
        const char* bindings[]={"left/input/thumbstick","right/input/thumbstick",
            "right/input/trigger/value","left/input/trigger/value","right/input/a/click",
            "right/input/b/click","right/input/squeeze/value","left/input/menu/click",
            "left/input/x/click","left/input/squeeze/value","left/input/y/click",
            "right/input/thumbstick/click","left/input/thumbstick/click","right/input/aim/pose"};
        XrActionSuggestedBinding out[14]{};
        for(int i=0;i<14;++i){
            XrActionCreateInfo info{XR_TYPE_ACTION_CREATE_INFO};
            snprintf(info.actionName,sizeof(info.actionName),"ut%d",i);
            strcpy(info.localizedActionName,bindings[i]);
            info.actionType=i==13?XR_ACTION_TYPE_POSE_INPUT:i<2?XR_ACTION_TYPE_VECTOR2F_INPUT:XR_ACTION_TYPE_BOOLEAN_INPUT;
            CHECK(xrCreateAction(set,&info,&actions[i]));
            char path[96]; snprintf(path,sizeof(path),"/user/hand/%s",bindings[i]);
            CHECK(xrStringToPath(instance,path,&out[i].binding));
            out[i].action=actions[i];
        }
        XrInteractionProfileSuggestedBinding suggested{XR_TYPE_INTERACTION_PROFILE_SUGGESTED_BINDING};
        CHECK(xrStringToPath(instance,"/interaction_profiles/oculus/touch_controller",&suggested.interactionProfile));
        suggested.suggestedBindings=out; suggested.countSuggestedBindings=14;
        CHECK(xrSuggestInteractionProfileBindings(instance,&suggested));
        XrSessionActionSetsAttachInfo attach{XR_TYPE_SESSION_ACTION_SETS_ATTACH_INFO};
        attach.countActionSets=1; attach.actionSets=&set;
        CHECK(xrAttachSessionActionSets(session,&attach));
        XrActionSpaceCreateInfo ac{XR_TYPE_ACTION_SPACE_CREATE_INFO};
        ac.poseInActionSpace.orientation.w=1;
        ac.action=actions[13];
        CHECK(xrCreateActionSpace(session,&ac,&aim));
        return true;
    }
    void controls(bool focused,float dt){
        XrActiveActionSet active{set,XR_NULL_PATH};
        XrActionsSyncInfo sync{XR_TYPE_ACTIONS_SYNC_INFO};
        sync.countActiveActionSets=1; sync.activeActionSets=&active;
        XrVector2f sticks[2]{};
        int mask=0,valid=0;
        if(focused && xrSyncActions(session,&sync)==XR_SUCCESS){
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
                    if(XR_SUCCEEDED(xrGetActionStateBoolean(session,&get,&state)) && state.isActive && state.currentState)
                        mask|=1<<(i-2);
                }
            }
        }
        if(valid!=previousMask){LOG("Touch sticks active L/R mask=%d",valid);previousMask=valid;}
        if((mask&512) && !held) center=true;
        held=mask&512;
        if(mask&1024) mask|=4;
        if(center){
            XrSpaceLocation loc{XR_TYPE_SPACE_LOCATION};
            if(XR_SUCCEEDED(xrLocateSpace(view,local,predicted,&loc)) && (loc.locationFlags&3)==3)
                center=!panel.place(loc.pose);
        }
        MenuPoint pixel;
        if(focused && !center){
            XrActionStateGetInfo query{XR_TYPE_ACTION_STATE_GET_INFO};
            query.action=actions[13];
            XrActionStatePose pose{XR_TYPE_ACTION_STATE_POSE};
            XrSpaceLocation hand{XR_TYPE_SPACE_LOCATION};
            if(XR_SUCCEEDED(xrGetActionStatePose(session,&query,&pose)) && pose.isActive &&
               XR_SUCCEEDED(xrLocateSpace(aim,local,predicted,&hand)) && (hand.locationFlags&15)==15)
                pixel=panel.point(hand.pose);
        }
        env->CallVoidMethod(activity,input,sticks[0].x,sticks[0].y,sticks[1].x,sticks[1].y,mask&511,dt,pixel.x,pixel.y);
    }
    bool start(){
        JavaVM* vm=nullptr;
        env->GetJavaVM(&vm);
        PFN_xrInitializeLoaderKHR init{};
        CHECK(xrGetInstanceProcAddr(XR_NULL_HANDLE,"xrInitializeLoaderKHR",(PFN_xrVoidFunction*)&init));
        XrLoaderInitInfoAndroidKHR loader{XR_TYPE_LOADER_INIT_INFO_ANDROID_KHR};
        loader.applicationVM=vm; loader.applicationContext=activity;
        CHECK(init((XrLoaderInitInfoBaseHeaderKHR*)&loader));
        const char* extensions[]={XR_KHR_ANDROID_CREATE_INSTANCE_EXTENSION_NAME,XR_KHR_OPENGL_ES_ENABLE_EXTENSION_NAME,XR_KHR_ANDROID_SURFACE_SWAPCHAIN_EXTENSION_NAME,XR_FB_COMPOSITION_LAYER_IMAGE_LAYOUT_EXTENSION_NAME};
        XrInstanceCreateInfoAndroidKHR android{XR_TYPE_INSTANCE_CREATE_INFO_ANDROID_KHR};
        android.applicationVM=vm; android.applicationActivity=activity;
        XrInstanceCreateInfo ci{XR_TYPE_INSTANCE_CREATE_INFO,&android};
        strcpy(ci.applicationInfo.applicationName,"UT2004 Quest");
        ci.applicationInfo.apiVersion=XR_MAKE_VERSION(1,0,34);
        ci.enabledExtensionCount=4; ci.enabledExtensionNames=extensions;
        CHECK(xrCreateInstance(&ci,&instance));
        XrSystemGetInfo si{XR_TYPE_SYSTEM_GET_INFO}; si.formFactor=XR_FORM_FACTOR_HEAD_MOUNTED_DISPLAY;
        XrSystemId system;
        CHECK(xrGetSystem(instance,&si,&system));
        PFN_xrGetOpenGLESGraphicsRequirementsKHR req{};
        CHECK(xrGetInstanceProcAddr(instance,"xrGetOpenGLESGraphicsRequirementsKHR",(PFN_xrVoidFunction*)&req));
        XrGraphicsRequirementsOpenGLESKHR requirements{XR_TYPE_GRAPHICS_REQUIREMENTS_OPENGL_ES_KHR};
        CHECK(req(instance,system,&requirements));
        display=eglGetDisplay(EGL_DEFAULT_DISPLAY);
        if(!eglInitialize(display,nullptr,nullptr)) return false;
        EGLint attrs[]={EGL_SURFACE_TYPE,EGL_PBUFFER_BIT|EGL_WINDOW_BIT,EGL_RENDERABLE_TYPE,EGL_OPENGL_ES3_BIT,
            EGL_RED_SIZE,8,EGL_GREEN_SIZE,8,EGL_BLUE_SIZE,8,EGL_ALPHA_SIZE,8,EGL_NONE};
        EGLConfig config; EGLint count;
        if(!eglChooseConfig(display,attrs,&config,1,&count)||count<1) return false;
        EGLint contextAttrs[]={EGL_CONTEXT_CLIENT_VERSION,3,EGL_NONE};
        context=eglCreateContext(display,config,EGL_NO_CONTEXT,contextAttrs);
        EGLint dims[]={EGL_WIDTH,16,EGL_HEIGHT,16,EGL_NONE};
        pbuffer=eglCreatePbufferSurface(display,config,dims);
        if(!eglMakeCurrent(display,pbuffer,pbuffer,context))return false;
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
        PFN_xrCreateSwapchainAndroidSurfaceKHR makeSurface{};
        CHECK(xrGetInstanceProcAddr(instance,"xrCreateSwapchainAndroidSurfaceKHR",(PFN_xrVoidFunction*)&makeSurface));
        XrSwapchainCreateInfo swap{XR_TYPE_SWAPCHAIN_CREATE_INFO};
        swap.width=panel.pixelsX; swap.height=panel.pixelsY;
        jobject surface=nullptr;
        CHECK(makeSurface(session,&swap,&chain,&surface));
        jclass cls=env->GetObjectClass(activity);
        input=env->GetMethodID(cls,"controls","(FFFFIFFF)V");
        auto ready=env->GetMethodID(cls,"screenReady","(Landroid/view/Surface;)V");
        LOG("Surface ready 1920x1080");
        bool running=false,sent=false;
        XrSessionState state=XR_SESSION_STATE_UNKNOWN;
        XrTime last=0;
        while(!quit && !env->ExceptionCheck()){
            XrEventDataBuffer event{XR_TYPE_EVENT_DATA_BUFFER};
            while(xrPollEvent(instance,&event)==XR_SUCCESS){
                if(event.type==XR_TYPE_EVENT_DATA_SESSION_STATE_CHANGED){
                    state=((XrEventDataSessionStateChanged*)&event)->state;
                    LOG("Session state %d",state);
                    if(state==XR_SESSION_STATE_READY){
                        XrSessionBeginInfo begin{XR_TYPE_SESSION_BEGIN_INFO};
                        begin.primaryViewConfigurationType=XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO;
                        CHECK(xrBeginSession(session,&begin)); running=true; center=true;
                    } else if(state==XR_SESSION_STATE_STOPPING){
                        controls(false,0); CHECK(xrEndSession(session)); running=false;
                    } else if(state==XR_SESSION_STATE_LOSS_PENDING || state==XR_SESSION_STATE_EXITING) return true;
                } else if(event.type==XR_TYPE_EVENT_DATA_REFERENCE_SPACE_CHANGE_PENDING) center=true;
                event.type=XR_TYPE_EVENT_DATA_BUFFER; event.next=nullptr;
            }
            if(!running){usleep(10000);continue;}
            XrFrameState frame{XR_TYPE_FRAME_STATE};
            CHECK(xrWaitFrame(session,nullptr,&frame));
            CHECK(xrBeginFrame(session,nullptr));
            XrTime now=frame.predictedDisplayTime;
            float dt=last && now>last && now-last<50000000 ? float(now-last)*1e-9f : 0.01389f;
            last=now; predicted=now;
            if(!sent && (state==XR_SESSION_STATE_VISIBLE || state==XR_SESSION_STATE_FOCUSED)){
                env->CallVoidMethod(activity,ready,surface); sent=true;
            }
            if(sent) controls(state==XR_SESSION_STATE_FOCUSED,dt);
            // SDL renders GL content into the Android surface with a bottom-left origin.
            XrCompositionLayerImageLayoutFB layout{XR_TYPE_COMPOSITION_LAYER_IMAGE_LAYOUT_FB};
            layout.flags=XR_COMPOSITION_LAYER_IMAGE_LAYOUT_VERTICAL_FLIP_BIT_FB;
            XrCompositionLayerQuad quad{XR_TYPE_COMPOSITION_LAYER_QUAD,&layout};
            quad.space=local; quad.eyeVisibility=XR_EYE_VISIBILITY_BOTH; panel.pose(quad.pose);
            quad.size={panel.width,panel.height}; quad.subImage.swapchain=chain;
            quad.subImage.imageRect.extent={panel.pixelsX,panel.pixelsY};
            const auto* layer=(const XrCompositionLayerBaseHeader*)&quad;
            XrFrameEndInfo end{XR_TYPE_FRAME_END_INFO};
            end.displayTime=now; end.environmentBlendMode=XR_ENVIRONMENT_BLEND_MODE_OPAQUE;
            end.layerCount=frame.shouldRender && sent && !center ? 1:0; end.layers=&layer;
            CHECK(xrEndFrame(session,&end));
        }
        return true;
    }
};
extern "C" JNIEXPORT void JNICALL Java_com_ut2004_android_GameActivity_runScreen(JNIEnv* env,jobject activity){
    quit=false;
    Panel panel{env,activity};
    if(!panel.start()) LOG("OpenXR stopped with error (EGL %x)",eglGetError());
}
extern "C" JNIEXPORT void JNICALL Java_com_ut2004_android_GameActivity_stopScreen(JNIEnv*,jobject){quit=true;}
