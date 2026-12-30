#pragma once
#include "stats.h"
#include <ctime>
#include <vector>

static double clockMs(){
    timespec ts;
    clock_gettime(CLOCK_MONOTONIC,&ts);
    return ts.tv_sec*1000.+ts.tv_nsec*.000001;
}

struct XrPerformance {
    bool settings=false,metrics=false,threads=false;
    PFN_xrQueryPerformanceMetricsCounterMETA query=nullptr;
    XrPath cpu{},gpu{};
    struct Sum {double engine=0, wait=0, scene[2]{},transfer=0,end=0,swap=0;};
    Sum single{},total{};
    double previous=0, start=0, marker=0;
    int mode=0;
    const void* package=nullptr;
    char arena[96]="unknown";
    int ready=0,bots=-1,alive=0;
    int runningCount=0,aliveCount=0;
    int loaded=0,stored=0;
#ifdef UT_BENCHMARK
    double shaderMs=0,textureMs=0;
    int shaders=0,textures=0,qualified=0;
    int firing=0,health=0,kills=-1,deaths=-1;
    unsigned passes=0,primitives=0,indexHits=0,indexAttempts=0;
    FrameBoundary boundary;
    struct Window {
        int primary=0,alternate=0,minHealth=-1,overBudget=0,shaderStalls=0;
        int binary=0,compiled=0,longWait=0;
        unsigned maxPasses=0,indexHits=0,indexAttempts=0;
        double passes=0,primitives=0;
        double shaderTime=0,textureTime=0;
        FrameStats work;
    } window;
#endif
    FrameStats stats;
    void extensions(const char** names,uint32_t& count,bool& refresh){
        uint32_t n=0;
        if(XR_FAILED(xrEnumerateInstanceExtensionProperties(nullptr,0,&n,nullptr)))return;
        std::vector<XrExtensionProperties> props(n,{XR_TYPE_EXTENSION_PROPERTIES});
        if(XR_FAILED(xrEnumerateInstanceExtensionProperties(nullptr,n,&n,props.data())))return;
        for(const auto& p:props){
            if(!strcmp(p.extensionName,XR_FB_DISPLAY_REFRESH_RATE_EXTENSION_NAME))refresh=true;
            if(!strcmp(p.extensionName,XR_META_PERFORMANCE_METRICS_EXTENSION_NAME))metrics=true;
            if(!strcmp(p.extensionName,XR_EXT_PERFORMANCE_SETTINGS_EXTENSION_NAME))settings=true;
            if(!strcmp(p.extensionName,XR_KHR_ANDROID_THREAD_SETTINGS_EXTENSION_NAME))threads=true;
        }
        if(refresh)names[count++]=XR_FB_DISPLAY_REFRESH_RATE_EXTENSION_NAME;
        if(metrics)names[count++]=XR_META_PERFORMANCE_METRICS_EXTENSION_NAME;
        if(settings)names[count++]=XR_EXT_PERFORMANCE_SETTINGS_EXTENSION_NAME;
        if(threads)names[count++]=XR_KHR_ANDROID_THREAD_SETTINGS_EXTENSION_NAME;
    }
    void activate(XrInstance instance,XrSession session,unsigned options){
#ifdef __ANDROID__
        if(threads && (options&256)){
            PFN_xrSetAndroidApplicationThreadKHR hint=nullptr;
            if(XR_SUCCEEDED(xrGetInstanceProcAddr(instance,"xrSetAndroidApplicationThreadKHR",
                    reinterpret_cast<PFN_xrVoidFunction*>(&hint))) && hint){
                auto result=hint(session,XR_ANDROID_THREAD_TYPE_RENDERER_MAIN_KHR,gettid());
                LOG("XR main renderer thread hint %d",int(result));
            }
        }
#endif
        if(settings && (options&16)){
            PFN_xrPerfSettingsSetPerformanceLevelEXT set=nullptr;
            if(XR_SUCCEEDED(xrGetInstanceProcAddr(instance,"xrPerfSettingsSetPerformanceLevelEXT",
                    reinterpret_cast<PFN_xrVoidFunction*>(&set))) && set){
                auto c=set(session,XR_PERF_SETTINGS_DOMAIN_CPU_EXT,XR_PERF_SETTINGS_LEVEL_SUSTAINED_HIGH_EXT);
                auto g=set(session,XR_PERF_SETTINGS_DOMAIN_GPU_EXT,XR_PERF_SETTINGS_LEVEL_SUSTAINED_HIGH_EXT);
                LOG("XR sustainable levels cpu=%d gpu=%d",int(c),int(g));
            }
        }
        if(!metrics)return;
        PFN_xrSetPerformanceMetricsStateMETA enable=nullptr;
        PFN_xrEnumeratePerformanceMetricsCounterPathsMETA enumerate=nullptr;
        xrGetInstanceProcAddr(instance,"xrSetPerformanceMetricsStateMETA",reinterpret_cast<PFN_xrVoidFunction*>(&enable));
        xrGetInstanceProcAddr(instance,"xrQueryPerformanceMetricsCounterMETA",reinterpret_cast<PFN_xrVoidFunction*>(&query));
        xrGetInstanceProcAddr(instance,"xrEnumeratePerformanceMetricsCounterPathsMETA",reinterpret_cast<PFN_xrVoidFunction*>(&enumerate));
        if(!enable || !query || !enumerate)return;
        XrPerformanceMetricsStateMETA config{XR_TYPE_PERFORMANCE_METRICS_STATE_META};
        config.enabled=XR_TRUE;
        uint32_t n=0;
        if(XR_FAILED(enable(session,&config)) || XR_FAILED(enumerate(instance,0,&n,nullptr)))return;
        std::vector<XrPath> paths(n);
        if(XR_FAILED(enumerate(instance,n,&n,paths.data())))return;
        for(auto path:paths){
            char name[XR_MAX_PATH_LENGTH]={};
            uint32_t len=0;
            if(XR_FAILED(xrPathToString(instance,path,sizeof(name),&len,name)))continue;
            if(!strstr(name,"/app/"))continue;
            if(strstr(name,"cpu_frametime"))cpu=path;
            if(strstr(name,"gpu_frametime"))gpu=path;
        }
        LOG("XR frame counters cpu=%d gpu=%d",cpu!=0,gpu!=0);
    }
    float sample(XrSession session,XrPath path)const{
        XrPerformanceMetricsCounterMETA counter{XR_TYPE_PERFORMANCE_METRICS_COUNTER_META};
        if(path && query && XR_SUCCEEDED(query(session,path,&counter)) &&
           counter.counterUnit==XR_PERFORMANCE_METRICS_COUNTER_UNIT_MILLISECONDS_META &&
           (counter.counterFlags&XR_PERFORMANCE_METRICS_COUNTER_FLOAT_VALUE_VALID_BIT_META))return counter.floatValue;
        return -1;
    }
    void beforeWait(){
        start=clockMs();
        single.engine=previous?start-previous:0;
    }
    void afterWait(){single.wait=clockMs()-start;}
    void finish(XrSession session,int eyes,bool focused,double period){
        double now=clockMs();
        if(!focused || eyes!=mode || !eyes || !previous){
            stats.reset();
#ifdef UT_BENCHMARK
            window={};
            boundary.valid=false;
#endif
            runningCount=aliveCount=0;
            total={};
        }else{
            stats.add(now-previous);
#ifdef UT_BENCHMARK
            // No synthetic button counts here. Sample both native weapon
            // fire modes and the living pawn after the engine has ticked.
            window.primary+=firing&1;
            window.alternate+=(firing>>1)&1;
            window.maxPasses=std::max(window.maxPasses,passes);
            window.passes+=passes;
            window.primitives+=primitives;
            window.indexHits+=indexHits;
            window.indexAttempts+=indexAttempts;
            if(health>0 && (window.minHealth<0 || health<window.minHealth))window.minHealth=health;
            double work=now-previous-single.wait;
            window.work.add(work);
            window.overBudget+=work>1000./60.;
            window.longWait+=single.wait>1000./60.;
            window.shaderStalls+=work>1000./60. && shaderMs>2;
            window.shaderTime+=shaderMs;
            window.textureTime+=textureMs;
            if(eyes==2 && (now-previous>24. || work>1000./60.))
                LOG("Long frame %.2f engine=%.2f wait=%.2f scene=%.2f transfer=%.2f end=%.2f shaders=%d/%.2f textures=%d/%.2f passes=%u work=%.4f",
                    now-previous,single.engine,single.wait,single.scene[0]+single.scene[1],
                    single.transfer,now-marker,shaders,shaderMs,textures,textureMs,passes,work);
#endif
            runningCount+=ready;
            aliveCount+=alive;
            total.engine+=single.engine;
            total.wait+=single.wait;
            for(int e=0;e<eyes;e++)total.scene[e]+=single.scene[e];
            total.transfer+=single.transfer;
            total.end+=now-marker;
            total.swap+=single.swap;
            if(stats.ready()){
#ifdef UT_BENCHMARK
                // finish() will sort the current intervals for percentiles.
                const double joined=boundary.join(stats,eyes==2 && runningCount==stats.n && aliveCount>0);
#endif
                const auto r=stats.finish();
                double n=r.count;
                LOG("Perf eyes=%d n=%d fps=%.2f avg=%.2f p95=%.2f p99=%.4f worst=%.2f low1=%.2f slow=%d period=%.2f engine=%.2f swap=%.2f wait=%.2f left=%.2f right=%.2f transfer=%.2f end=%.2f cpu=%.2f gpu=%.2f slowest60=%.4f",
                    eyes,r.count,r.fps,r.mean,r.p95,r.p99,r.worst,r.low,r.slow,period,
                    total.engine/n,total.swap/n,total.wait/n,total.scene[0]/n,total.scene[1]/n,
                    total.transfer/n,total.end/n,sample(session,cpu),sample(session,gpu),r.slowest60);
                if(loaded || stored)LOG("GL programs loaded=%d stored=%d",loaded,stored);
#ifdef UT_BENCHMARK
                if(eyes==2){
                    auto work=window.work.finish();
                    LOG("Match arena=%s ready=%d bots=%d alive=%d n=%d primary=%d alternate=%d hpMin=%d kills=%d deaths=%d work95=%.2f work99=%.4f overBudget=%d shaderStalls=%d shaderMs=%.2f textureMs=%.2f passes=%.1f maxPasses=%u primitives=%.1f indexHits=%u indexAttempts=%u joined60=%.4f binaries=%d saved=%d workMax=%.4f longWait=%d",
                        arena,runningCount,bots,aliveCount,r.count,window.primary,window.alternate,
                        window.minHealth,kills,deaths,work.p95,work.p99,window.overBudget,
                        window.shaderStalls,window.shaderTime,window.textureTime,
                        window.passes/n,window.maxPasses,window.primitives/n,window.indexHits,window.indexAttempts,
                        joined,window.binary,window.compiled,work.worst,window.longWait);
                }
                window={};
                if(eyes==2 && runningCount==r.count && aliveCount>0)++qualified;
#else
                if(eyes==2)LOG("Match arena=%s ready=%d bots=%d alive=%d n=%d",arena,
                    runningCount,bots,aliveCount,r.count);
#endif
                runningCount=aliveCount=0;
                total={};
            }
        }
        single={};
#ifdef UT_BENCHMARK
        shaders=textures=0; shaderMs=textureMs=0;
#endif
        mode=focused?eyes:0;
        previous=focused && eyes?now:0;
    }
};
