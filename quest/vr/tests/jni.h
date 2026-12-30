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
    int savedAngle=0,savedSpeed=0,savedSmooth=0,savedHz=0;
    void CallVoidMethod(jobject,jmethodID,int smooth,int angle,int speed,int hz){
        savedHz=hz;
        savedAngle=angle;savedSpeed=speed;savedSmooth=smooth;
    }
    void CallVoidMethod(jobject,jmethodID,float a,float b,int m){
        mask=m;stickInput=a!=0 || b!=0;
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
