#pragma once
#include <algorithm>
#include <cmath>

// Only completed, focused frames of the same type contribute an interval.
// Never mix loading from a panel, headset sleep or a new arena with a match.
struct FrameStats {
    static constexpr int capacity=720;
    float ms[capacity]{};
    double elapsed=0;
    int n=0, slow=0;
    struct Result {
        int count, slow;
        double fps, mean, p95, p99, worst, low, slowest60;
    };
    void add(double dt){
        if(n==capacity || !(dt>0))return;
        ms[n++]=float(dt);
        elapsed+=dt;
        slow+=dt>1000./60.;
    }
    bool ready()const{return elapsed>=5000. || n==capacity;}
    Result finish(){
        if(!n)return {};
        double window=0, longest=0;
        for(int i=0;i<n;++i){
            window+=ms[i];
            if(i>=60)window-=ms[i-60];
            longest=std::max(longest,window);
        }
        std::sort(ms,ms+n);
        int tail=(n+99)/100;
        double sum=0;
        for(int i=n-tail;i<n;++i)sum+=ms[i];
        Result r{n,slow,1000*n/elapsed,elapsed/n,ms[(95*n-1)/100],ms[(99*n-1)/100],
                 ms[n-1],1000*tail/sum,1000.*std::min(n,60)/longest};
        reset();
        return r;
    }
    void reset(){elapsed=0;n=slow=0;}
};

// Sampling windows split a continuous stream. Test the other 59 possible
// starts of a 60-frame span without joining across focus, map or mode changes.
struct FrameBoundary {
    bool valid=false;
    float tail[59]{};
    double join(const FrameStats& current,bool eligible){
        if(!eligible || current.n<59){valid=false;return 0;}
        double sum=0,longest=0;
        if(valid){
            for(float dt:tail)sum+=dt;
            for(int i=0;i<59;++i){
                sum+=current.ms[i];
                longest=std::max(longest,sum);
                sum-=tail[i];
            }
        }
        std::copy_n(current.ms+current.n-59,59,tail);
        valid=true;
        return longest>0?60000./longest:0;
    }
};
