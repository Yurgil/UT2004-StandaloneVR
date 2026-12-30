#pragma once
// Use the same two-metre stereo plane as the rest of the HUD. Compensate
// for its non-square canvas scale so the angles match the stick in each eye.
static void drawWeaponWheel(UViewport* vp,const UTLoadout& wheel,AWeapon** items){
    FCanvasUtil draw(&vp->RenderTarget,vp->RI);
    float cx=vp->SizeX*.5f,cy=vp->SizeY*.5f;
    draw.CanvasToScreen=draw.CanvasToScreen*FScaleMatrix(FVector(1,cy*.59f/(cx*.47f),1));
    UFont* font=vp->Canvas->MedFont;
    static FSolidColorTexture white(FColor(255,255,255));
    DECLARE_STATIC_UOBJECT(UProxyBitmapMaterial,WheelTexture,{WheelTexture->SetTextureInterface(&white);});
    DECLARE_STATIC_UOBJECT(UFinalBlend,WheelFill,{
        WheelFill->Material=WheelTexture;
        WheelFill->FrameBufferBlending=FB_AlphaBlend;
        WheelFill->ZWrite=WheelFill->ZTest=0;
    });
    const FColor gold(255,191,57),cyan(75,213,248),light(240,247,255),dark(9,19,35);
    const float step=2.f*PI/wheel.count;
    auto arc=[&](float start,float end,float inner,float outer,FColor color){
        draw.BeginPrimitive(PT_TriangleList,WheelFill);
        int n=Max(2,appCeil((end-start)*16.f));
        auto vertex=[&](float a,float radius){
            return FCanvasVertex(FVector(cx+appSin(a)*radius,cy-appCos(a)*radius,0),color.RenderColor(),0,0);
        };
        auto a=vertex(start,inner),b=vertex(start,outer);
        for(int j=1;j<=n;j++){
            float angle=start+(end-start)*j/n;
            auto c=vertex(angle,outer),d=vertex(angle,inner);
            draw.Vertices.AddItem(a);draw.Vertices.AddItem(b);draw.Vertices.AddItem(c);
            draw.Vertices.AddItem(a);draw.Vertices.AddItem(c);draw.Vertices.AddItem(d);
            draw.NumPrimitives+=2;
            a=d;b=c;
        }
    };
    arc(0,2.f*PI,0,244,FColor(7,16,31,231));
    for(int i=0;i<wheel.count;i++){
        float start=(i-.5f)*step+.012f,end=(i+.5f)*step-.012f;
        bool hover=i==wheel.selected && items[i], equipped=items[i]==wheel.owner->Weapon;
        arc(start,end,256,490,hover?gold:equipped?FColor(22,92,129,236):FColor(17,36,58,218));
        arc(start,end,490,hover?512:498,hover?gold:equipped?cyan:FColor(65,97,125));
    }
    DECLARE_STATIC_UOBJECT(UFinalBlend,WheelIcon,{
        WheelIcon->FrameBufferBlending=FB_AlphaBlend;
        WheelIcon->ZWrite=WheelIcon->ZTest=0;
    });
    float width=Min(172.f,1800.f/wheel.count);
    for(int i=0;i<wheel.count;i++){
        auto* w=items[i];
        if(!w)continue;
        auto uv=w->IconCoords;
        float x=cx+appSin(step*i)*372,y=cy-appCos(step*i)*372;
        FColor tint=i==wheel.selected?dark:light;
        if(w->IconMaterial && uv.X2!=uv.X1 && uv.Y2!=uv.Y1){
            if(WheelIcon->Material!=w->IconMaterial){
                draw.Flush();
                WheelIcon->Material=w->IconMaterial;
            }
            float dx=Abs(uv.X2-uv.X1),dy=Abs(uv.Y2-uv.Y1);
            float half=.5f*Min(width/dx,Min(width,116.f)/dy);
            draw.DrawTile(x-dx*half,y-dy*half,x+dx*half,y+dy*half,
                          uv.X1,uv.Y1,uv.X2,uv.Y2,0,WheelIcon,tint);
        }else utCaption(draw,font,x,y,*w->ItemName,32,width,tint);
    }
    draw.Flush();
    WheelIcon->Material=nullptr;
    auto* choice=wheel.selected>=0?items[wheel.selected]:nullptr;
    utCaption(draw,font,cx,cy-76,choice?"RELEASE GRIP":"RIGHT STICK",26,310,choice?gold:cyan);
    utCaption(draw,font,cx,cy,choice?*choice->ItemName:TEXT("Weapons"),48,444,light);
    utCaption(draw,font,cx,cy+76,"Center to cancel",25,340,FColor(176,205,225));
    draw.Flush();
}
