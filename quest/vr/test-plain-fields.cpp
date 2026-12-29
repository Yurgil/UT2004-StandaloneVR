#include <cassert>
#include <cstdio>
#include <cstring>
#include <vector>

// Mimic the exact-class checks and the runtime linked list, including
// nested value structs, unknown subclasses and arrays of object handles.
enum Kind { NUMBER, BYTE_VALUE, FLOAT_VALUE, FLAG, STRUCT_FIELD, TYPE,
            OBJECT, DELEGATE, ARRAY, EXTRA, DERIVED };
using BYTE=unsigned char;
struct UObject {
    bool pending;
    int cleared=0;
    bool IsPendingKill(){return pending;}
};
struct FArray {
    std::vector<UObject*> data;
    int Num()const{return static_cast<int>(data.size());}
    void* GetData(){return data.data();}
};
struct UProperty {
    Kind kind;
    UProperty* NextRef=nullptr;
    int ArrayDim=1;
    int ElementSize=sizeof(UObject*);
    mutable int visited=0;
    void CleanupDestroyed(BYTE* slot)const{
        assert(kind==OBJECT);
        ++visited;
        UObject* p;
        std::memcpy(&p,slot,sizeof(p));
        if(p && p->IsPendingKill()){
            ++p->cleared;
            p=nullptr;
            std::memcpy(slot,&p,sizeof(p));
        }
    }
    const Kind* GetClass()const;
};
static const Kind ids[]={NUMBER,BYTE_VALUE,FLOAT_VALUE,FLAG,STRUCT_FIELD,TYPE,
                         OBJECT,DELEGATE,ARRAY,EXTRA,DERIVED};
const Kind* UProperty::GetClass()const{return &ids[kind];}
struct UIntProperty {static const Kind* StaticClass(){return &ids[NUMBER];}};
struct UByteProperty {static const Kind* StaticClass(){return &ids[BYTE_VALUE];}};
struct UFloatProperty {static const Kind* StaticClass(){return &ids[FLOAT_VALUE];}};
struct UBoolProperty {static const Kind* StaticClass(){return &ids[FLAG];}};
struct UObjectProperty {static const Kind* StaticClass(){return &ids[OBJECT];}};
struct UArrayProperty {static const Kind* StaticClass(){return &ids[ARRAY];}};
struct UStruct {
    UProperty* RefLink=nullptr;
    Kind kind=TYPE;
    const Kind* GetClass()const{return &ids[kind];}
    static const Kind* StaticClass(){return &ids[TYPE];}
};
struct UStructProperty:UProperty {
    UStruct* Struct;
    UStructProperty(UStruct* def):UProperty{STRUCT_FIELD},Struct(def){}
    static const Kind* StaticClass(){return &ids[STRUCT_FIELD];}
};
#include "plain-fields.h"

static void references(){
    UProperty object{OBJECT},array{ARRAY},delegate{DELEGATE};
    UObject alive{false},dead{true};
    FArray links;
    assert(utEmptyField(&array,reinterpret_cast<BYTE*>(&links)));
    links.data={nullptr,&alive,&dead};
    assert(!utEmptyField(&array,reinterpret_cast<BYTE*>(&links)));
    BYTE packed[sizeof(UObject*)+1]{};
    BYTE* slot=packed+1;
    assert(utEmptyField(&object,slot));
    assert(!utEmptyField(&delegate,slot));
    object.ArrayDim=2;
    assert(!utEmptyField(&object,slot));
    object.ArrayDim=1;
    std::memcpy(slot,&links.data[2],sizeof(UObject*));
    assert(!utEmptyField(&object,slot));
    assert(!utCleanupObjectArray(&links,false,&object));
    for(int i=0;i<256;++i)
        links.data.push_back(i%19==18?nullptr:(i%11<8?&alive:&dead));
    auto expected=links.data;
    int count=0;
    for(auto& value:expected)if(value==&dead){value=nullptr;++count;}
    assert(!utCleanupObjectArray(&links,true,&object));
    assert(!utCleanupObjectArray(&links,false,&delegate));
    assert(!utCleanupObjectArray(&links,false,nullptr));
    ++object.ElementSize;
    assert(!utCleanupObjectArray(&links,false,&object));
    --object.ElementSize;
    object.ArrayDim=2;
    assert(!utCleanupObjectArray(&links,false,&object));
    object.ArrayDim=1;
    assert(object.visited==0);
    assert(utCleanupObjectArray(&links,false,&object));
    assert(links.data==expected && count==dead.cleared && alive.cleared==0);
    assert(object.visited>count && object.visited<links.Num()/2);
    alive.pending=true;
    int survivors=0;
    for(auto* p:expected)survivors+=p!=nullptr;
    assert(utCleanupObjectArray(&links,false,&object));
    assert(alive.cleared==survivors);
    for(auto* p:links.data)assert(!p);
}

int main(){
    references();
    assert(!utSkipArrayCleanup(65536,false,nullptr));
    for(Kind k:ids){
        if(k==STRUCT_FIELD)continue;
        UProperty p{k};
        assert(utSkipArrayCleanup(32,false,&p)==(k<=FLAG));
        assert(!utSkipArrayCleanup(65536,true,&p));
        assert(!utSkipArrayCleanup(31,false,&p));
    }
    UStruct vector;
    UStructProperty normal(&vector);
    UStruct pair{&normal};
    UStructProperty normals(&pair);
    assert(utEmptyField(&normal,nullptr));
    assert(!utEmptyField(&normals,nullptr));
    assert(utSkipArrayCleanup(65536,false,&normals));
    assert(!utSkipArrayCleanup(65536,true,&normals));
    UProperty object{OBJECT};
    normal.NextRef=&object;
    assert(!utSkipArrayCleanup(65536,false,&normals));
    normal.NextRef=nullptr;
    vector.RefLink=&object;
    assert(!utSkipArrayCleanup(65536,false,&normals));
    vector.RefLink=&normals;
    assert(!utSkipArrayCleanup(65536,false,&normals));
    vector.RefLink=nullptr;
    vector.kind=DERIVED;
    assert(!utSkipArrayCleanup(65536,false,&normals));
    normal.Struct=nullptr;
    assert(!utSkipArrayCleanup(65536,false,&normals));
    std::puts("Value arrays, repeated live and pending objects, packed fields and editor fallback passed");
}
