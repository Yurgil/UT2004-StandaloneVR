#pragma once

// UnrealScript queues a particle from UpdateTracer. The emitter may not spawn
// it until another shot has already updated the attachment or the hand moved.
template<class Vector>
struct TracerShots {
    struct Shot {Vector start,end;};
    Shot last,queued[8];
    const void* weapon=nullptr;
    const void* emitter=nullptr;
    float time=0;
    int count=0;
    void record(const void* gun,float now,Vector start,Vector end){
        weapon=gun;time=now;last={start,end};
    }
    void enqueue(const void* source,int offset,const void* gun,float now,Vector muzzle,Vector forward){
        if(!offset || source!=emitter){count=0;emitter=source;}
        if(offset!=count || count>=8)return;
        // Remote effects can arrive without a local trace. Do not steer them
        // toward an old replicated impact left behind by a previous burst.
        queued[count++]=weapon && weapon==gun && now==time ? last : Shot{muzzle,muzzle+forward*10000.f};
        weapon=nullptr;
    }
    template<class Particle>
    bool apply(const void* source,int index,Particle& p)const{
        if(source!=emitter || index>=count)return false;
        const auto& shot=queued[index];
        auto path=shot.end-shot.start;
        float speed=p.Velocity.Size(),distance=path.Size();
        if(speed<=0 || distance<=.001f)return false;
        p.StartLocation=p.OldLocation=p.Location=shot.start;
        p.Velocity=path*(speed/distance);
        if(p.MaxLifetime>distance/speed)p.MaxLifetime=distance/speed;
        return true;
    }
};
