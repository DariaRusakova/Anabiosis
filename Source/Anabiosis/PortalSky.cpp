#include "PortalSky.h"
#include "Engine/Texture2D.h"

// Paint the title screen once on a fixed pixel grid, independent of viewport DPI.
UTexture2D* MakePortalSky()
{
    constexpr int W=480,H=240;
    TArray<FColor> Pixels;
    Pixels.SetNumUninitialized(W*H);
    FRandomStream Rand(73054);
    auto RGB=[](uint32 c){return FColor(c>>16,c>>8,c);};
    auto Put=[&](int x,int y,uint32 c){
        if(x>=0 && y>=0 && x<W && y<H) Pixels[y*W+x]=RGB(c);
    };
    auto Fill=[&](int x,int y,int w,int h,uint32 c){
        for(int j=y;j<y+h;++j)for(int i=x;i<x+w;++i)Put(i,j,c);
    };
    const uint32 Sky[]={0x160f20,0x21142a,0x2b182f,0x371b34,0x482038,0x60263c,0x782d40,0x953747,0xb94b4b,0xd4624d,0xef895a,0xffb66d};
    for(int y=0;y<H;++y)for(int x=0;x<W;++x){
        float d=FMath::Sqrt(float((x-240)*(x-240)+(y-80)*(y-80)));
        const float g=y*.054f+FMath::Max(0.f,1.f-d/150)*3.7f+((x+y)%2?.13f:0);
        Put(x,y,Sky[FMath::Clamp(int(g),0,11)]);
    }
    for(int i=0;i<220;i++){
        int x=Rand.RandRange(0,W-1),y=Rand.RandRange(0,110);
        if(i%17==0){Fill(x-1,y,3,1,0xce7662);Fill(x,y-2,1,5,0xce7662);}
        Put(x,y,i%4?0xb86a61:0xffdfa3);
    }
    // Broken rings of light around an eclipsed sun.
    for(int y=4;y<157;y++)for(int x=164;x<317;x++){
        float d=FMath::Sqrt(float((x-240)*(x-240)+(y-80)*(y-80)));
        if(d<52)Put(x,y,d<48?0x251424:0x532033);
        else if(d<54)Put(x,y,0xffe0a0);
        else if(d<57+Rand.FRand()*2)Put(x,y,0xff9652);
        else if(d<62+Rand.FRand()*4)Put(x,y,0xc84238);
        else if(d>=69 && d<69.8f)Put(x,y,0xe99b60);
    }
    for(int i=0;i<100;i++){
        int x=Rand.RandRange(0,W),y=Rand.RandRange(75,166);
        if(FMath::Abs(x-240)<70)continue;
        int len=Rand.RandRange(6,65);
        Fill(x-len/2,y,len,1,Sky[FMath::Clamp(y/20,0,8)]);
        Fill(x-len/4,y-1,len/2,1,Sky[FMath::Clamp(y/20,0,8)]);
    }
    // Layers of rock and distant towers.
    for(int k=0;k<3;++k){
        uint32 c=k==0?0x993948:k==1?0x67293e:0x431d34;
        float drift=0;
        for(int x=0;x<W;x++){
            drift=drift*.96f+Rand.FRandRange(-2,2);
            int y=161+k*17+drift+10*FMath::Sin(.051*x+3*k)-FMath::Abs(x-240)*.08;
            Fill(x,y,1,H-y,c);
            if(Rand.FRand()<.053f){
                int h=Rand.RandRange(6,35);
                Fill(x,y-h,6,h+7,c);Fill(x-1,y-h,8,2,c);
                if(x%3)for(int r=0;r<4;r++)Fill(x+r,y-h-3*r,7-2*r,4,c);
            }
        }
    }
    // Ruined arcades on either side of the chasm.
    for(int side:{-1,1}){
        auto Stone=[&](int u,int y,int w,int h,uint32 c){Fill(240+(side<0?-u-w:u),y,w,h,c);};
        for(int i=0;i<5;i++){
            int u=107+i*33, floor=193-i*6, top=110-i*17+(side==1?7:0);
            const uint32 rock=0x201225;
            Stone(u,floor,55,H-floor,rock);
            Stone(u,top,12,floor-top,rock);
            Stone(u,top,2,floor-top,0x753044);
            Stone(u+3,top,2,floor-top,0x3c1d32);
            for(int j=top+9;j<floor;j+=12)Stone(u,j,12,1,0x140e1b);
            for(int t:{top,floor-6}){
                Stone(u-3,t,18,6,rock);Stone(u-3,t,18,1,0xad5047);Stone(u-1,t+3,14,1,0x552138);
            }
            if(i!=1){
                Stone(u-4,top-6,49,7,rock);Stone(u-4,top-6,49,1,0xc7614c);
                for(int r=0;r<10;r++){
                    int b=10-FMath::RoundToInt(FMath::Sqrt(float(100-(10-r)*(10-r))));
                    Stone(u+12,top+r,b,1,rock);Stone(u+33-b,top+r,b,1,rock);
                }
            }
            if(i%2==0){
                Stone(u+4,top-16,4,10,rock);
                for(int j=0;j<8;j++)Stone(u+3+j/3,top-17-j,6-j/2,1,j>4?0xffbe68:0xe05940);
            }
        }
        for(int x=0;x<240;x++){
            int y=227-x/6+Rand.RandRange(-2,2);
            Stone(x,y,1,H-y,0x110d19);
        }
    }
    auto* Texture=UTexture2D::CreateTransient(W,H,PF_B8G8R8A8,NAME_None,
        TConstArrayView64<uint8>(reinterpret_cast<const uint8*>(Pixels.GetData()),Pixels.Num()*sizeof(FColor)));
    Texture->Filter=TF_Nearest;
    Texture->AddressX=TA_Clamp;
    Texture->AddressY=TA_Clamp;
    Texture->UpdateResource();
    return Texture;
}
