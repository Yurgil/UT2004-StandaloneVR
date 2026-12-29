#pragma once

// Optional Touch keyboard in the same quad as the stock GUI. Keep the edit field
// focused and draw on the opposite half of the menu from the last cursor position.
static void drawProfileKeyboard(UViewport* vp,const MenuKeys& keys){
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
    // Scale the stock bitmap font uniformly so small captions remain legible in VR.
    auto label=[&](float x,float y,const char* text,float height,float width,FColor color){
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
    };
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
    if(keys.pointer.valid()){
        float x=keys.pointer.x, y=keys.pointer.y;
        rect(x-7,y-7,14,14,FColor(15,26,43));
        rect(x-4,y-4,8,8,FColor(255,255,255));
    }
}
