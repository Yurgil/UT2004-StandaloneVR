#pragma once
using jobject=void*;
using jobjectArray=void*;
using jstring=void*;
using jmethodID=void*;
using jclass=void*;
using jint=int;
struct JavaVM {
    int GetEnv(void**,int){return 0;}
};
struct JNIEnv {
    int mask=-1;
    bool stickInput=false;
    bool IsSameObject(jobject a,jobject b){return a==b;}
    void DeleteGlobalRef(jobject){}
    float CallFloatMethod(jobject,jmethodID,float a,float b,float c,float d,int m,float){
        mask=m;stickInput=a!=0 || b!=0 || c!=0 || d!=0;return 1;
    }
    void GetJavaVM(JavaVM**){}
    jobject NewGlobalRef(jobject obj){return obj;}
    jclass GetObjectClass(jobject obj){return obj;}
    jmethodID GetMethodID(jclass obj,const char*,const char*){return obj;}
};
#define JNIEXPORT
#define JNICALL
#define JNI_OK 0
#define JNI_VERSION_1_6 1
