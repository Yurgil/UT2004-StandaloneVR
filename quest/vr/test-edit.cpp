#include <cassert>
#include <string>
#include <algorithm>
#include <cstdio>

using BYTE=unsigned char;
using TCHAR=char16_t;
enum {MSAT_Disabled=1, IK_Backspace=8, IST_Press=1, IST_Release=3};
template<class T,class U> T* Cast(U* obj){return dynamic_cast<T*>(obj);}
struct UGUIComponent {
    bool bVisible=true;
    int MenuState=0;
    virtual ~UGUIComponent()=default;
};
struct UGUIMultiComponent:UGUIComponent {UGUIComponent* FocusedControl=nullptr;};
struct UGUIPage {};
struct UGUIController:UGUIMultiComponent {
    bool bActive=true;
    int MouseX=0,MouseY=0;
    UGUIPage* ActivePage=nullptr;
};
struct UViewport {UGUIController* GUIController;};
struct UGUIEditBox:UGUIComponent {
    struct : std::u16string {int Len()const{return size();}} TextStr;
    bool bReadOnly=false,bMaskText=false,bIntOnly=false,bFloatOnly=false,bIncludeSign=false,bAllSelected=true;
    int CaretPos=0;
    bool PerformHitTest(int x,int){return x==0;}
    void NativeKeyEvent(BYTE key,BYTE state,float){
        assert(key==8);
        if(state==IST_Press)TextStr.erase(--CaretPos,1);
    }
    void NativeKeyType(BYTE key,TCHAR ch){
        assert(key>=32);
        if(!bIntOnly || (ch>='0' && ch<='9'))TextStr.insert(CaretPos++,1,ch);
    }
};
#include "edit.h"
static int active,mode,cursor;
static std::u16string update;
extern "C" void utShowEditor(int id,const unsigned short*,int,int flags,int caret){
    active=id;mode=flags;cursor=caret;
}
extern "C" int utReadEditor(int id,unsigned short* text,int capacity){
    assert(active==id && int(update.size())<=capacity);
    std::copy(update.begin(),update.end(),text);
    return update.size();
}
int main(){
    UGUIController c;
    UViewport v{&c};
    UGUIPage page;
    UGUIMultiComponent group;
    UGUIEditBox name,bet;
    c.ActivePage=&page;c.FocusedControl=&group;group.FocusedControl=&name;
    name.TextStr.assign(u"Player");
    name.bReadOnly=true;utClickEditor(&c);assert(!active);
    name.bReadOnly=false;c.MouseX=1;utClickEditor(&c);assert(!active);
    c.MouseX=0;utClickEditor(&c);assert(active && cursor==-1);
    update=u"Тест";utSyncEditor(&v,false);assert(name.TextStr==update);
    update=u"Те";utSyncEditor(&v,false);assert(name.TextStr==update);
    group.FocusedControl=&bet;update=u"late";utSyncEditor(&v,false);
    assert(!active && bet.TextStr.empty());
    bet.bIntOnly=true;utClickEditor(&c);assert(active && mode==2);
    update=u"20x0";utSyncEditor(&v,false);assert(bet.TextStr==u"200");
    update.clear();utSyncEditor(&v,false);assert(bet.TextStr.empty());
    utSyncEditor(&v,true);assert(!active);
    utClickEditor(&c);utSyncEditor(nullptr,false);assert(!active);
    puts("Editor click, Unicode, deletion, focus, numeric filter and fallback passed");
}
