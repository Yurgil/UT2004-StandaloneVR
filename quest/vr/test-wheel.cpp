#include "wheel.h"
#include <cassert>
#include <cstdio>
#include <cmath>

struct UClass{};
struct AInventory { AInventory* Inventory=nullptr; virtual ~AInventory()=default; };
struct AWeapon:AInventory {
    int InventoryGroup,GroupOffset;
    bool bDeleteMe=false;
    UClass type;
    UClass* GetClass(){return &type;}
    AWeapon(int group,int offset):InventoryGroup(group),GroupOffset(offset){}
};
struct APawn {int Health; AWeapon* Weapon; AInventory* Inventory;};
template<class T> T* Cast(AInventory* i){return dynamic_cast<T*>(i);}
#include "loadout.h"

int main(){
    for(int n=1;n<=UTLoadout::limit;n++){
        for(int i=0;i<n;i++){
            float a=6.28318530718f*i/n;
            WheelInput stick{true,false,std::sin(a),std::cos(a)};
            assert(stick.sector(n)==i);
        }
        WheelInput center{true,false,.2f,.2f};
        assert(center.sector(n)==-1);
    }
    AInventory pickup;
    AWeapon shield(1,0),flak(7,0),grenades(7,1),rocket(8,0),extra(3,0);
    APawn pawn{100,&shield,&rocket};
    rocket.Inventory=&pickup;pickup.Inventory=&grenades;
    grenades.Inventory=&flak;flak.Inventory=&shield;
    UTLoadout wheel;
    AWeapon* items[UTLoadout::limit]{};
    auto frame=[&](bool held,float x,float y){
        for(auto& w:items)w=nullptr;
        return wheel.update(&pawn,{held,!held,x,y},items);
    };
    assert(!frame(true,1,0) && wheel.count==4 && wheel.selected==1);
    assert(items[0]==&shield && items[1]==&flak && items[2]==&grenades && items[3]==&rocket);
    // A pickup during selection must not rotate the wheel under the thumb.
    extra.Inventory=pawn.Inventory;pawn.Inventory=&extra;
    assert(!frame(true,1,0) && wheel.count==4 && items[1]==&flak);
    assert(frame(false,1,0)==&flak.type && !wheel.count);
    pawn.Inventory=&rocket;
    assert(!frame(true,0,-1) && frame(false,0,-1)==&grenades.type);
    assert(!frame(true,-1,0) && !frame(false,0,0));
    assert(!frame(true,0,1) && !frame(false,0,1));
    assert(!frame(true,-1,0));rocket.bDeleteMe=true;
    assert(!frame(false,-1,0));
    assert(!frame(true,1,0));pawn.Health=0;
    assert(!frame(true,1,0) && !wheel.count);
    pawn.Health=100;
    assert(!frame(false,1,0));
    assert(!frame(true,1,0) && wheel.count==3);
    puts("Wheel: 300 sector centers, same-group weapons, pickup, removal, cancel and death passed");
}
