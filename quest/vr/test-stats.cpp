#include "stats.h"
#include <cassert>
#include <cstdio>
int main(){
    FrameStats s;
    assert(!s.ready() && s.finish().count==0);
    for(int i=0;i<360;i++)s.add(1000./72);
    auto a=s.finish();
    assert(a.count==360 && std::abs(a.fps-72)<.001 && a.slow==0);
    assert(std::abs(a.slowest60-72)<.001);
    for(int i=0;i<490;i++)s.add(10);
    for(int i=0;i<5;i++)s.add(20);
    for(int i=0;i<5;i++)s.add(40);
    assert(s.ready());
    auto b=s.finish();
    assert(b.count==500 && b.slow==10 && b.p95==10 && b.p99==20 &&
           b.worst==40 && b.low==25 && std::abs(b.fps-500000./5200)<.001);
    assert(b.slowest60==75);
    for(int i=0;i<100;i++)s.add(i==5 || i==64?40:10);
    assert(std::abs(s.finish().slowest60-60000./660)<.001);
    s.add(-1);s.add(0);s.add(16.66);s.add(16.67);
    assert(s.finish().slow==1);
    for(int i=0;i<1500;i++)s.add(4);
    assert(s.ready() && s.finish().count==FrameStats::capacity);
    FrameBoundary boundary;
    for(int i=0;i<360;++i)s.add(i>=330?20:10);
    assert(boundary.join(s,true)==0);
    assert(std::abs(s.finish().slowest60-60000./900)<.001);
    for(int i=0;i<360;++i)s.add(i<30?20:10);
    assert(std::abs(boundary.join(s,true)-50)<.001);
    assert(std::abs(s.finish().slowest60-60000./900)<.001);
    for(int i=0;i<300;++i)s.add(10);
    assert(boundary.join(s,false)==0 && boundary.join(s,true)==0);
    assert(boundary.join(s,true)==100);
    puts("Frame intervals, percentiles, 1% low and 60 FPS deadline passed");
}
