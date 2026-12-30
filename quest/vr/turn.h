#pragma once
#include "panel.h"

struct TurnSettings {
    bool smooth=false;
    int angle=30, speed=90, hz=72;
    static constexpr int angles[]={30,45,60};
    static constexpr int speeds[]={45,90,135,180,240};

    static constexpr int rates[]={72,90,120};
    void load(bool continuous,int degrees,int rate,int refresh=72){
        *this={};
        smooth=continuous;
        for(int n:angles)if(n==degrees)angle=n;
        for(int n:speeds)if(n==rate)speed=n;
        for(int n:rates)if(n==refresh)hz=n;
    }
};

// Both the renderer and the Touch ray use the 1920 x 1080 menu coordinates.
struct TurnPanel {
    enum Button { Miss=-1, Open, Snap, Smooth, Done, Rate, Choice=Rate+3 };
    struct Rect {
        int x,y,w,h;
        bool contains(MenuPoint p)const{
            return p.x>=x && p.x<x+w && p.y>=y && p.y<y+h;
        }
    };
    bool available=false, open=false, changed=false;
    int hover=Miss;
    int supported=0,activeHz=0,requestHz=0,pendingHz=0;
    bool refused=false;
    int limit()const{
        int desired=pendingHz?pendingHz:settings.hz;
        if(!activeHz)return 72;
        return activeHz<desired?activeHz:desired;
    }
    TurnSettings settings;
    int choices()const{return settings.smooth?5:3;}
    int value(int i)const{return settings.smooth?settings.speeds[i]:settings.angles[i];}
    Rect rect(int button)const{
        switch(button){
            case Open:return {1600,26,286,76};
            case Snap:return {486,246,460,92};
            case Smooth:return {974,246,460,92};
            case Done:return {770,858,380,86};
            default:{
                if(button>=Rate && button<Choice)return {486+(button-Rate)*320,632,308,92};
                int width=960/choices();
                return {486+(button-Choice)*width,440,width-12,92};
            }
        }
    }
    int hit(MenuPoint p)const{
        if(!available || !p.valid())return Miss;
        if(!open)return rect(Open).contains(p)?Open:Miss;
        for(int i=Snap;i<Choice+choices();i++){
            if(i>=Rate && i<Choice && (pendingHz || !(supported&(1<<(i-Rate)))))continue;
            if(rect(i).contains(p))return i;
        }
        return Miss;
    }
    void select(int button){
        if(button==Open)open=true;
        else if(button==Done)open=false;
        else if(button==Snap || button==Smooth){
            changed=settings.smooth!=(button==Smooth);
            settings.smooth=button==Smooth;
        }else if(button>=Rate && button<Choice){
            requestHz=settings.rates[button-Rate];
        }else if(button>=Choice && button<Choice+choices()){
            int& current=settings.smooth?settings.speed:settings.angle;
            changed=current!=value(button-Choice);
            current=value(button-Choice);
        }
    }
};
