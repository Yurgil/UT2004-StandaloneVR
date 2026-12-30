#pragma once
// Freeze the sector order until release. Only compare saved identities with
// live inventory entries, never dereference an item left over from another tick.
struct UTLoadout {
    static constexpr int limit=24;
    APawn* owner=nullptr;
    UClass* types[limit]{};
    int count=0,selected=-1;
    bool blocked=false;

    UClass* update(APawn* pawn,WheelInput input,AWeapon** items){
        if(!input.held && !input.released){*this={};return nullptr;}
        if(!pawn || pawn->Health<=0 || !pawn->Weapon || (owner && owner!=pawn))blocked=true;
        if(blocked){
            count=0;
            if(input.released)*this={};
            return nullptr;
        }
        bool opening=!owner;
        if(opening && !input.held)return nullptr;
        owner=pawn;
        int guard=0;
        for(auto* inv=pawn->Inventory;inv && ++guard<=1000;inv=inv->Inventory){
            auto* w=Cast<AWeapon>(inv);
            if(!w || w->bDeleteMe)continue;
            int i=0;
            while(i<count && types[i]!=w->GetClass())++i;
            if(i==count){
                if(!opening || count==limit)continue;
                int key=256*w->InventoryGroup+w->GroupOffset;
                while(i>0 && key<256*items[i-1]->InventoryGroup+items[i-1]->GroupOffset){
                    types[i]=types[i-1];
                    items[i]=items[i-1];
                    --i;
                }
                types[i]=w->GetClass();
                ++count;
            }
            items[i]=w;
        }
        selected=input.sector(count);
        if(!input.released)return nullptr;
        auto* w=selected>=0?items[selected]:nullptr;
        auto* result=w && w!=pawn->Weapon?w->GetClass():nullptr;
        *this={};
        return result;
    }
};
