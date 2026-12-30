// UI callbacks publish complete UTF-16 snapshots, including IME replacements.
// A late callback from a previous field must never edit the current one.
#include <mutex>
static std::mutex editorLock;
static int editorId,editorLength=-1;
static bool editorDone;
static jchar editorText[4096];

extern "C" JNIEXPORT void JNICALL Java_com_ut2004_android_GameActivity_editorChanged(
        JNIEnv* env,jclass,jint id,jstring value,jboolean done){
    std::lock_guard<std::mutex> lock(editorLock);
    if(id!=editorId)return;
    if(value){
        int n=env->GetStringLength(value);
        if(n<=4096){
            env->GetStringRegion(value,0,n,editorText);
            editorLength=n;
        }
    }
    editorDone=done;
}
extern "C" int utReadEditor(int id,jchar* text,int capacity){
    std::lock_guard<std::mutex> lock(editorLock);
    if(id!=editorId)return -2;
    if(editorLength<0)return editorDone?-2:-1;
    int n=std::min(capacity,editorLength);
    std::copy_n(editorText,n,text);
    editorLength=-1;
    return n;
}
extern "C" void utShowEditor(int id,const jchar* text,int length,int flags,int caret){
    {
        std::lock_guard<std::mutex> lock(editorLock);
        editorId=id;
        editorLength=-1;
        editorDone=false;
    }
    JNIEnv* env=nullptr;
    if(quit || !activity || vm->GetEnv((void**)&env,JNI_VERSION_1_6)!=JNI_OK)return;
    jclass cls=env->GetObjectClass(activity);
    auto method=env->GetMethodID(cls,"showEditor","(ILjava/lang/String;II)V");
    jstring value=text?env->NewString(text,length):nullptr;
    if(method)env->CallVoidMethod(activity,method,id,value,flags,caret);
    if(value)env->DeleteLocalRef(value);
    env->DeleteLocalRef(cls);
    if(env->ExceptionCheck()){
        env->ExceptionClear();
        LOG("Cannot request system keyboard");
    }
}
