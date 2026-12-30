// Included in UnGUICore.cpp. Only the engine thread touches Unreal objects.
extern "C" void utShowEditor(int id,const unsigned short* text,int length,int flags,int caret);
extern "C" int utReadEditor(int id,unsigned short* text,int capacity);

static UGUIEditBox* utEditor;
static UGUIPage* utPage;
static unsigned utSerial;

static UGUIEditBox* utEditable(UGUIController* c){
    if(!c || !c->bActive || !c->ActivePage)return NULL;
    UGUIComponent* control=c->FocusedControl;
    for(int depth=0;control && depth<32;depth++){
        if(!control->bVisible || control->MenuState==MSAT_Disabled)return NULL;
        if(auto* box=Cast<UGUIEditBox>(control))return box->bReadOnly?NULL:box;
        auto* group=Cast<UGUIMultiComponent>(control);
        control=group?group->FocusedControl:NULL;
    }
    return NULL;
}

static void utClickEditor(UGUIController* c){
    auto* box=utEditable(c);
    if(!box || !box->PerformHitTest(c->MouseX,c->MouseY))return;
    unsigned short text[4096];
    int n=box->TextStr.Len();
    if(n>4096)return;
    for(int i=0;i<n;i++)text[i]=box->TextStr[i];
    utEditor=box;
    utPage=c->ActivePage;
    utShowEditor(++utSerial,text,n,(box->bMaskText?1:0)|(box->bIntOnly?2:0)|
        (box->bFloatOnly?4:0)|(box->bIncludeSign?8:0),box->bAllSelected?-1:box->CaretPos);
}

extern "C" void utSyncEditor(UViewport* viewport,bool fallback){
    if(!utEditor)return;
    auto* c=viewport?Cast<UGUIController>(viewport->GUIController):NULL;
    auto* box=utEditable(c);
    if(box!=utEditor || c->ActivePage!=utPage || fallback){
        utEditor=NULL;
        utShowEditor(0,NULL,0,0,0);
        return;
    }
    unsigned short text[4096];
    int n=utReadEditor(utSerial,text,4096);
    if(n==-2)utEditor=NULL;
    if(n<0)return;
    // Replay the changed suffix through the field's own script delegates.
    int common=0;
    while(common<n && common<box->TextStr.Len() && box->TextStr[common]==text[common])++common;
    box->bAllSelected=0;
    box->CaretPos=box->TextStr.Len();
    while(box->TextStr.Len()>common){
        int before=box->TextStr.Len();
        BYTE key=IK_Backspace,state=IST_Press;
        box->NativeKeyEvent(key,state,1.f);
        if(utEditable(c)!=box || c->ActivePage!=utPage)return;
        state=IST_Release;
        box->NativeKeyEvent(key,state,0.f);
        if(utEditable(c)!=box || c->ActivePage!=utPage || box->TextStr.Len()>=before)return;
    }
    for(int i=common;i<n;i++){
        unsigned short ch=text[i];
        if(ch<32 || ch==127 || (ch>=0xd800 && ch<=0xdfff))continue;
        // GUIEditBox rejects key codes below 32 before reading Unicode.
        BYTE key=ch<=255?ch:255;
        box->NativeKeyType(key,(TCHAR)ch);
        if(utEditable(c)!=box || c->ActivePage!=utPage)return;
    }
}
