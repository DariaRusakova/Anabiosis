#pragma once
#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "SanctuaryAudio.generated.h"

class USoundWave;
class UAudioComponent;

UCLASS()
class USanctuaryAudio : public UTickableWorldSubsystem
{
    GENERATED_BODY()
public:
    virtual void OnWorldBeginPlay(UWorld& World) override;
    virtual void Tick(float DeltaTime) override;
    virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(USanctuaryAudio,STATGROUP_Tickables); }
    static void Play(UWorld* World,FName Name,float Gain,const FVector* Location=nullptr);
    static void ToggleMute(UWorld* World);
    static bool Muted();
private:
    void CheckMagazine(APawn* Player);
    UPROPERTY() TMap<FName,TObjectPtr<USoundWave>> Clips;
    TWeakObjectPtr<UAudioComponent> Stream;
    TWeakObjectPtr<UActorComponent> Magazine;
    TArray<TWeakObjectPtr<UAudioComponent>> Beds;
    TMap<FName,double> NextAllowed;
    int32 Spent[2]={-1,-1};
    FName ActiveStream;
    double StopAt=0;
    bool Review=false;
};
