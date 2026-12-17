#pragma once

#include "Widgets/SLeafWidget.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"

// MoviePlayer paints on its own Slate thread during blocking map travel.
// Use real time and Slate resources only, without referencing the outgoing world.
class SSoulLoadingScreen final : public SLeafWidget
{
public:
    SLATE_BEGIN_ARGS(SSoulLoadingScreen) {}
        SLATE_ARGUMENT(double, StartTime)
    SLATE_END_ARGS()

    void Construct(const FArguments& Args)
    {
        Start = Args._StartTime;
        ForceVolatile(true);
    }

    virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(1280,720); }

    virtual int32 OnPaint(const FPaintArgs&, const FGeometry& G, const FSlateRect&,
        FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle&, bool) const override
    {
#if WITH_EDITOR
        if (++Frames == 2)
            UE_LOG(LogTemp, Display, TEXT("TRANSITION animated on game thread=%d"), IsInGameThread());
#endif
        return Draw(G, Out, Layer, Start);
    }

    static int32 Draw(const FGeometry& G, FSlateWindowElementList& Out, int32 Layer, double StartTime)
    {
        const float Time = float(FPlatformTime::Seconds() - StartTime);
        const FVector2f Size(G.GetLocalSize());
        const float S = FMath::Min(Size.X/1280.f, Size.Y/720.f);
        if (S <= 0) return Layer;
        const FVector2f Center = Size*.5f - FVector2f(0,38*S);
        const auto* Brush = FCoreStyle::Get().GetBrush("WhiteBrush");
        auto Box = [&](float X, float Y, float W, float H, FLinearColor Color)
        {
            FSlateDrawElement::MakeBox(Out, Layer, G.ToPaintGeometry(FVector2f(W,H)*S,
                FSlateLayoutTransform(Center + FVector2f(X,Y)*S)), Brush, ESlateDrawEffect::None, Color);
        };
        const FLinearColor Night(.006f,.003f,.009f), Gold(1.f,.51f,.16f), Light(1.f,.85f,.58f);
        Box(-Size.X/S,-Size.Y/S,2*Size.X/S,2*Size.Y/S,Night);
        auto Disc = [&](float R, FLinearColor Color)
        {
            for (float Y=-R; Y<R; Y+=4)
            {
                float X = FMath::RoundToFloat(FMath::Sqrt(R*R-(Y+2)*(Y+2))/4)*4;
                Box(-X,Y,2*X,4,Color);
            }
        };
        const float Pulse = .5f+.5f*FMath::Sin(Time*3);
        for(int I=5; I>=1; --I)
            Disc(76+I*(12+Pulse*2), FLinearColor(.48f,.055f,.018f,.12f/I));
        for(int Side : {-1,1})
        {
            Box(Side<0?-390:120,0,270,2,FLinearColor(.42f,.16f,.05f));
            for(int I=0; I<3; ++I)
            {
                float X = Side*(160+I*16);
                Box(X-4,-1,8,4,Gold);
                Box(X-2,-3,4,8,Gold);
            }
        }
        Disc(80,Gold);
        Disc(76,Night);
        for(int I=0; I<48; ++I)
        {
            const float A=Time*2.4f-I*UE_TWO_PI/48;
            const float R=I<3?8:4;
            Box(100*FMath::Cos(A)-R/2,100*FMath::Sin(A)-R/2,R,R,
                I<3?Light:FLinearColor(1.f,.31f,.09f,1.f-I/50.f));
        }
        FSlateDrawElement::MakeText(Out, ++Layer, G.ToPaintGeometry(FVector2f(260,50),
            FSlateLayoutTransform(S,Center+FVector2f(-81,145)*S)), TEXT("ЗАГРУЗКА"),
            FCoreStyle::GetDefaultFontStyle("Bold",24), ESlateDrawEffect::None, Light);
        return Layer;
    }

private:
    double Start = 0;
#if WITH_EDITOR
    mutable int32 Frames = 0;
#endif
};
