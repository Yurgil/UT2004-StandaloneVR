#pragma once
#include <string.h>

// During play UStruct::CleanupDestroyed follows RefLink. A large array of
// vectors, normals or colours has no object slots to clear. The editor uses
// a different traversal. Unknown types, subclasses and deep or recursive
// layouts always keep the original virtual calls.
static bool utPlainField(const UProperty* field,int depthLeft=4){
    if(!field || depthLeft<=0)return false;
    const auto* type=field->GetClass();
    if(type==UStructProperty::StaticClass()){
        const auto* def=static_cast<const UStructProperty*>(field)->Struct;
        if(!def || def->GetClass()!=UStruct::StaticClass())return false;
        for(const auto* ref=def->RefLink;ref;ref=ref->NextRef)
            if(!utPlainField(ref,depthLeft-1))return false;
        return true;
    }
    return type==UIntProperty::StaticClass() || type==UByteProperty::StaticClass() ||
           type==UFloatProperty::StaticClass() || type==UBoolProperty::StaticClass();
}

static inline bool utSkipArrayCleanup(int count,bool editor,const UProperty* inner){
    return count>=32 && !editor && utPlainField(inner);
}

// Called only on the game's RefLink path. The pointer can be packed.
static inline UObject* utReadObject(const BYTE* slot){
    UObject* value;
    memcpy(&value,slot,sizeof(value));
    return value;
}

static inline bool utEmptyField(const UProperty* field,BYTE* slot){
    const auto* type=field->GetClass();
    if(field->ArrayDim==1){
        if(type==UObjectProperty::StaticClass())return !utReadObject(slot);
        if(type==UArrayProperty::StaticClass())return !((FArray*)slot)->Num();
    }
    if(type!=UStructProperty::StaticClass())return false;
    const auto* def=static_cast<const UStructProperty*>(field)->Struct;
    return def && !def->RefLink && def->GetClass()==UStruct::StaticClass();
}

// Terrain material arrays often contain thousands of adjacent references
// to the same object. Reuse validation only for the immediately preceding
// surviving pointer. A cleared reference never suppresses another cleanup.
static inline bool utCleanupObjectArray(FArray* values,bool editor,const UProperty* inner){
    if(editor || values->Num()<32 || !inner || inner->GetClass()!=UObjectProperty::StaticClass() ||
       inner->ArrayDim!=1 || inner->ElementSize!=sizeof(UObject*))return false;
    UObject* last=nullptr;
    for(int j=0;j<values->Num();++j){
        BYTE* slot=(BYTE*)values->GetData()+j*sizeof(UObject*);
        UObject* current=utReadObject(slot);
        if(!current){last=nullptr;continue;}
        if(current==last && !current->IsPendingKill())continue;
        inner->CleanupDestroyed(slot);
        last=utReadObject(slot);
    }
    return true;
}
