#pragma once
// Display changes are asynchronous. A successful request alone must not raise
// the game limit, change the active button or overwrite a saved preference.
struct QuestRefresh {
    bool enabled=false;
    PFN_xrGetDisplayRefreshRateFB get=nullptr;
    PFN_xrRequestDisplayRefreshRateFB request=nullptr;
    float rates[3]{};
    XrTime deadline=0;
    void observe(TurnPanel& p,float rate){
        if(!(rate>=1 && rate<=1000))return;
        int hz=int(rate+.5f);
        if(hz!=p.activeHz)LOG("Display refresh %d Hz",hz);
        p.activeHz=hz;
    }
    void activate(XrInstance instance,XrSession session,TurnPanel& p){
        p.supported=p.activeHz=p.pendingHz=p.requestHz=0;
        p.refused=false;
        if(!enabled)return;
        PFN_xrEnumerateDisplayRefreshRatesFB list=nullptr;
        if(XR_FAILED(xrGetInstanceProcAddr(instance,"xrEnumerateDisplayRefreshRatesFB",
                     reinterpret_cast<PFN_xrVoidFunction*>(&list))) ||
           XR_FAILED(xrGetInstanceProcAddr(instance,"xrGetDisplayRefreshRateFB",
                     reinterpret_cast<PFN_xrVoidFunction*>(&get))) ||
           XR_FAILED(xrGetInstanceProcAddr(instance,"xrRequestDisplayRefreshRateFB",
                     reinterpret_cast<PFN_xrVoidFunction*>(&request))) || !list || !get || !request)return;
        uint32_t n=0;
        float current=0;
        if(XR_FAILED(get(session,&current)))return;
        observe(p,current);
        if(XR_FAILED(list(session,0,&n,nullptr)) || !n)return;
        std::vector<float> values(n);
        if(XR_FAILED(list(session,n,&n,values.data())))return;
        for(float value:values)for(int i=0;i<3;i++){
            int hz=TurnSettings::rates[i];
            if(std::fabs(value-hz)>.1f)continue;
            rates[i]=value;
            p.supported|=1<<i;
            if(hz==p.settings.hz && hz!=p.activeHz)p.requestHz=hz;
        }
        LOG("Supported 72/90/120 mask=%d, preferred %d Hz",p.supported,p.settings.hz);
    }
    void update(XrSession session,TurnPanel& p,XrTime now){
        if(p.requestHz && !p.pendingHz){
            int hz=p.requestHz;
            p.requestHz=0;
            p.refused=true;
            for(int i=0;i<3;i++){
                if(!(p.supported&(1<<i)) || TurnSettings::rates[i]!=hz)continue;
                auto result=request(session,rates[i]);
                LOG("Request %d Hz result=%d",hz,int(result));
                if(XR_SUCCEEDED(result)){
                    p.pendingHz=hz;
                    deadline=now+3000000000LL;
                    p.refused=false;
                }
                break;
            }
        }
        if(!p.pendingHz)return;
        float current=0;
        if(XR_SUCCEEDED(get(session,&current)))observe(p,current);
        if(p.activeHz==p.pendingHz){
            p.settings.hz=p.activeHz;
            p.changed=true;
            p.pendingHz=0;
        }else if(now>=deadline){
            LOG("Refresh %d Hz unconfirmed, still at %d",p.pendingHz,p.activeHz);
            p.pendingHz=0;
            p.refused=true;
        }
    }
};
