#pragma once

// Scale a stock bitmap font uniformly, for both ASCII buttons and localized item names.
template<class Char>
static void utCaption(FCanvasUtil& draw,UFont* font,float x,float y,const Char* text,
                      float height,float width,FColor color){
    if(!font || !text)return;
    float tw=0,th=1;
    for(auto t=text;*t;t++){
        int i=font->RemapChar(*t);
        if(i>=0 && i<font->Characters.Num()){
            auto& c=font->Characters(i);
            tw+=c.USize+1;
            th=Max(th,float(c.VSize));
        }
    }
    float scale=Min(height/th,width/Max(tw,1.f));
    x-=tw*scale*.5f;
    y-=th*scale*.5f;
    for(auto t=text;*t;t++){
        int i=font->RemapChar(*t);
        if(i<0 || i>=font->Characters.Num())continue;
        auto& c=font->Characters(i);
        if(c.TextureIndex<font->Textures.Num() && font->Textures(c.TextureIndex))
            draw.DrawTile(x,y,x+c.USize*scale,y+c.VSize*scale,c.StartU,c.StartV,
                          c.StartU+c.USize,c.StartV+c.VSize,0,font->Textures(c.TextureIndex),color);
        x+=(c.USize+1)*scale;
    }
}

// Optional Touch keyboard in the same quad as the stock GUI. Keep the edit field
// focused and draw on the opposite half of the menu from the last cursor position.
static void drawMenuOverlay(UViewport* vp,const MenuKeys& keys){
    UFont* font=vp->Canvas->MedFont;
    if(!font)return;
    FCanvasUtil draw(&vp->RenderTarget,vp->RI);
    static FSolidColorTexture white(FColor(255,255,255,255));
    DECLARE_STATIC_UOBJECT(UProxyBitmapMaterial,KeyMaterial,{KeyMaterial->SetTextureInterface(&white);});
    const float w=vp->SizeX;
    const float col=keys.col, row=keys.row, left=keys.left;
    const float top=keys.top();
    auto rect=[&](float x,float y,float width,float height,FColor color){
        draw.DrawTile(x,y,x+width,y+height,0,0,1,1,0,KeyMaterial,color);
    };
    auto label=[&](float x,float y,const char* text,float height,float width,FColor color){
        utCaption(draw,font,x,y,text,height,width,color);
    };
    const auto& panel=keys.turn;
    if(panel.available){
        const FColor navy(10,24,45),blue(33,65,99),gold(255,189,66),whiteText(240,248,255);
        auto button=[&](int id,const char* caption,bool selected=false,bool enabled=true){
            auto r=panel.rect(id);
            bool hover=panel.hover==id;
            rect(r.x,r.y,r.w,r.h,hover?gold:selected?FColor(37,116,156):blue);
            if(selected || id==TurnPanel::Open)rect(r.x,r.y+r.h-6,r.w,6,gold);
            label(r.x+r.w*.5f,r.y+r.h*.48f,caption,36,r.w-28,enabled?(hover?navy:whiteText):FColor(120,139,155));
        };
        if(!panel.open){
            button(TurnPanel::Open,"VR Options");
            if(panel.hover!=TurnPanel::Open)return;
        }else{
            rect(0,0,w,vp->SizeY,FColor(4,9,19,180));
            rect(400,78,1120,924,navy);
            rect(400,78,1120,8,gold);
            label(960,142,"VR Options",52,920,whiteText);
            label(960,205,"On-foot turning",30,920,FColor(170,208,233));
            bool smooth=panel.settings.smooth;
            button(TurnPanel::Snap,"Snap",!smooth);
            button(TurnPanel::Smooth,"Smooth",smooth);
            label(960,390,smooth?"Speed (degrees per second)":"Angle (degrees)",32,920,whiteText);
            for(int i=0;i<panel.choices();i++){
                char number[8];
                snprintf(number,sizeof(number),"%d",panel.value(i));
                button(TurnPanel::Choice+i,number,panel.value(i)==
                    (smooth?panel.settings.speed:panel.settings.angle));
            }
            label(960,583,"Display refresh rate",32,920,whiteText);
            for(int i=0;i<3;i++){
                int hz=panel.settings.rates[i];
                char caption[12];
                snprintf(caption,sizeof(caption),"%d Hz",hz);
                button(TurnPanel::Rate+i,caption,hz==panel.activeHz,panel.supported&(1<<i));
            }
            char status[80];
            if(panel.pendingHz)snprintf(status,sizeof(status),"Requesting %d Hz...",panel.pendingHz);
            else if(!panel.supported)snprintf(status,sizeof(status),"System refresh rate / %d FPS cap",panel.limit());
            else snprintf(status,sizeof(status),"%s%d Hz active / %d FPS cap",
                panel.refused?"Unavailable. ":"",panel.activeHz,panel.limit());
            label(960,790,status,30,950,panel.refused?gold:FColor(170,208,233));
            button(TurnPanel::Done,"Done");
        }
    }else if(keys.visible){
        rect(left-.1f*col,top-.1f*row,10.2f*col,4.95f*row,FColor(8,16,32));
        for(int i=0;i<40;i++)
            rect(left+(i%10)*col+3,top+(i/10)*row+3,col-6,row-6,
                 i==keys.selected?FColor(250,185,58):FColor(32,61,97));
        for(int i=0;i<40;i++){
            char key[2]={MenuKeys::label(i,keys.upper),0};
            label(left+(i%10+.5f)*col,top+(i/10+.5f)*row,key[0]==' '?"SPC":key,
                  row*.51f,col*.8f,i==keys.selected?FColor(14,24,40):FColor(255,255,255));
        }
        label(w*.5f,top+4.38f*row,"A / RT  Type     LT  Shift     Y  Delete     X / B  Close",
              row*.34f,col*9.6f,FColor(203,225,255));
    }
    if(keys.pointer.valid()){
        float x=keys.pointer.x, y=keys.pointer.y;
        rect(x-7,y-7,14,14,FColor(15,26,43));
        rect(x-4,y-4,8,8,FColor(255,255,255));
    }
}
