#pragma once
#include "turn.h"

// The keyboard never moves while the pointer crosses it.
struct MenuKeys {
    bool visible, upper, atTop;
    int selected, typed;
    MenuPoint pointer;
    TurnPanel turn;
    static constexpr float col=MenuPanel::pixelsX*.084f,row=MenuPanel::pixelsY*.08f;
    static constexpr float left=(MenuPanel::pixelsX-col*10)*.5f;
    float top()const{return atTop?.35f*row:MenuPanel::pixelsY-5.3f*row;}
    int hit()const{
        float x=(pointer.x-left)/col,y=(pointer.y-top())/row;
        return x>=0 && y>=0 && x<10 && y<4?int(y)*10+int(x):-1;
    }
    static char label(int index,bool shift){
        const char* keys=shift?"1234567890QWERTYUIOPASDFGHJKL-ZXCVBNM.: "
                              :"1234567890qwertyuiopasdfghjkl-zxcvbnm._ ";
        return keys[index];
    }
};

struct MenuControls {
    enum { Trigger=1, Alt=2, A=4, B=8, WheelDown=16, Back=32, X=64, WheelUp=128, Y=256 };
    bool inMenu=false, keyboard=false, top=false;
    int previous=0, blocked=0;
    float lastY=0;
    TurnPanel panel;

    // Crossing an input boundary never converts a held click into a shot or a key.
    int filter(MenuKeys& keys,bool menu,bool focus,int buttons,MenuPoint pointer,bool options=false){
        keys={};
        panel.changed=false;
        panel.available=menu && options && !keyboard;
        if(!panel.available)panel.open=false;
        if(!focus){
            blocked|=previous|buttons;
            previous=0;
            keyboard=false;
            return 0;
        }
        if(menu!=inMenu){
            blocked|=previous;
            keyboard=false;
            inMenu=menu;
        }
        if(menu && !pointer.valid())
            blocked|=buttons&(Trigger|A|WheelDown|WheelUp|(keyboard?0:Alt));
        blocked&=buttons;
        int active=buttons & ~blocked;
        int pressed=active & ~previous;
        previous=buttons;
        if(!menu)return active;
        keys.pointer=pointer;
        // Capture the whole press including the release when closing the modal.
        panel.hover=panel.hit(pointer);
        if(panel.open || (panel.hover==TurnPanel::Open && (pressed&(A|Trigger)))){
            if(pressed&(B|Back))panel.open=false;
            else if(pressed&(A|Trigger))panel.select(panel.hover);
            panel.hover=panel.hit(pointer);
            keys.turn=panel;
            blocked|=buttons;
            return 0;
        }
        if((pressed&X) || (keyboard && (pressed&(B|Back)))){
            keyboard=!keyboard;
            top=lastY>=MenuPanel::pixelsY*.5f;
            blocked|=buttons;
            pressed=active=0;
        }
        if(!keyboard){
            keys.turn=panel;
            if(pointer.valid())lastY=pointer.y;
            if(active&A)active|=Trigger;
            if(active&B)active|=Back;
            return active&~(X|Y|A|B);
        }
        keys.visible=true;
        keys.atTop=top;
        keys.upper=(active&Alt)!=0;
        keys.selected=keys.hit();
        if(pressed&Y)keys.typed=8;
        else if((pressed&(A|Trigger)) && keys.selected>=0)
            keys.typed=MenuKeys::label(keys.selected,keys.upper);
        return 0;
    }
};
