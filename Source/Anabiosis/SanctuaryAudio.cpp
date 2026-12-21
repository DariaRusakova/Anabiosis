#include "SanctuaryAudio.h"
#include "Components/AudioComponent.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundWave.h"
#include "Engine/World.h"

namespace
{
    bool bSilent=false; // Keep the player's choice across map travel.
    const FName Ambience[]={TEXT("Wind"),TEXT("Storm"),TEXT("Depth")};
    constexpr float Levels[]={.105f,.19f,.042f};
}

bool USanctuaryAudio::Muted(){return bSilent;}

void USanctuaryAudio::ToggleMute(UWorld* World)
{
    if(!World)return;
    bSilent=!bSilent;
    if(auto* Mix=World->GetSubsystem<USanctuaryAudio>())
    {
        for(int32 I=0;I<Mix->Beds.Num();++I)
            if(auto* Bed=Mix->Beds[I].Get())Bed->SetVolumeMultiplier(bSilent?0.f:Levels[I]);
        if(auto* Jet=Mix->Stream.Get())Jet->FadeOut(.05f,0);
        Mix->Stream.Reset();
    }
}

void USanctuaryAudio::OnWorldBeginPlay(UWorld& World)
{
    Super::OnWorldBeginPlay(World);
    if(World.GetNetMode()==NM_DedicatedServer)return;
    Review=FParse::Param(FCommandLine::Get(),TEXT("AudioReview"));
    const bool Title=World.GetMapName().EndsWith(TEXT("L_Main_menu"));
    for(const TCHAR* Key:{TEXT("Hover"),TEXT("Accept"),TEXT("Back"),TEXT("Rifle"),TEXT("Pistol"),
        TEXT("RifleReload"),TEXT("PistolReload"),TEXT("Flame"),TEXT("Water"),TEXT("AngelHit"),TEXT("DemonHit"),
        TEXT("AngelDeath"),TEXT("DemonDeath"),TEXT("Wind"),TEXT("Storm"),TEXT("Depth")})
    {
        if(Title && Clips.Num()==3)break;
        if(auto* Wave=LoadObject<USoundWave>(nullptr,*FString::Printf(TEXT("/Game/SanctuaryAudio/%s.%s"),Key,Key)))
            Clips.Add(FName(Key),Wave);
    }
    if(Review)UE_LOG(LogTemp,Display,TEXT("MIX loaded %d"),Clips.Num());
    if(Title)return;
    for(int32 I=0;I<3;++I)
    {
        auto* Bed=UGameplayStatics::CreateSound2D(&World,Clips.FindRef(Ambience[I]),bSilent?0.f:Levels[I]);
        Beds.Add(Bed);
        if(!Bed)continue;
        Bed->bIsUISound=false;
        Bed->FadeIn(2.f);
        if(Review)UE_LOG(LogTemp,Display,TEXT("MIX %s playing=%d"),*Ambience[I].ToString(),Bed->IsPlaying());
    }
}

void USanctuaryAudio::Play(UWorld* World,FName Name,float Gain,const FVector* Location)
{
    if(!World || bSilent || World->bIsTearingDown)return;
    auto* Mix=World->GetSubsystem<USanctuaryAudio>();
    USoundWave* Wave=Mix?Mix->Clips.FindRef(Name).Get():nullptr;
    if(!Wave)return;
    const double Now=World->GetTimeSeconds();
    if(Location)
    {
        auto* PC=World->GetFirstPlayerController();
        if(!PC)return;
        FVector Eye; FRotator Look;
        PC->GetPlayerViewPoint(Eye,Look);
        Gain*=FMath::GetMappedRangeValueClamped(FVector2D(170,2700),FVector2D(1,0),FVector::Distance(*Location,Eye));
        double& Next=Mix->NextAllowed.FindOrAdd(Name);
        if(Gain<.01f || Now<Next)return;
        Next=Now+.12;
    }
    const bool Jet=Name==TEXT("Flame") || Name==TEXT("Water");
    if(Jet)
    {
        Mix->StopAt=Now+.17;
        if(auto* Old=Mix->Stream.Get())
        {
            if(Name==Mix->ActiveStream && Old->IsPlaying())return;
            Old->FadeOut(.08f,0);
        }
    }
    const bool UI=Name==TEXT("Accept") || Name==TEXT("Back") || Name==TEXT("Hover");
    const float Pitch=UI || Jet?1.f:FMath::FRandRange(.96f,1.04f);
    auto* Voice=Location?UGameplayStatics::SpawnSoundAtLocation(World,Wave,*Location,FRotator::ZeroRotator,Gain,Pitch)
                        :UGameplayStatics::CreateSound2D(World,Wave,Gain,Pitch);
    if(!Voice)return;
    if(!Location)
    {
        Voice->bIsUISound=UI;
        if(Jet)
        {
            Mix->Stream=Voice;
            Mix->ActiveStream=Name;
            Voice->FadeIn(.025f);
        }
        else Voice->Play();
    }
    if(Mix->Review)UE_LOG(LogTemp,Display,TEXT("MIX %s playing=%d"),*Name.ToString(),Voice->IsPlaying());
}

void USanctuaryAudio::CheckMagazine(APawn* Player)
{
    if(!Magazine.IsValid() || Magazine->GetOwner()!=Player)
    {
        Magazine.Reset();
        Spent[0]=Spent[1]=-1;
        for(auto* Component:Player->GetComponents())
            if(Component && Component->GetClass()->GetFName()==TEXT("BPC_Magazines_C"))
            {
                Magazine=Component;
                break;
            }
    }
    auto* Mag=Magazine.Get();
    if(!Mag)return;
    for(int32 I=0;I<2;++I)
    {
        const auto* Field=FindFProperty<FIntProperty>(Mag->GetClass(),I?TEXT("PistolSpent"):TEXT("RifleSpent"));
        if(!Field)continue;
        int32 Value=Field->GetPropertyValue_InContainer(Mag);
        if(Value<Spent[I])Play(GetWorld(),I?TEXT("PistolReload"):TEXT("RifleReload"),.48f);
        Spent[I]=Value;
    }
}

void USanctuaryAudio::Tick(float DeltaTime)
{
    UWorld* World=GetWorld();
    if(Clips.IsEmpty())return;
    if(auto* PC=World->GetFirstPlayerController())
    {
        if(PC->WasInputKeyJustPressed(EKeys::F10))ToggleMute(World);
        if(APawn* Player=PC->GetPawn())CheckMagazine(Player);
    }
    if(Stream.IsValid() && World->GetTimeSeconds()>StopAt)
    {
        Stream->FadeOut(.11f,0);
        Stream.Reset();
        if(Review)UE_LOG(LogTemp,Display,TEXT("MIX stream stopped"));
    }
}
