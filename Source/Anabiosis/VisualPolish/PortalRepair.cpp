#include "VisualPolish.h"
#include "EngineUtils.h"
#include "Components/LightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "UnrealClient.h"
#include "InputKeyEventArgs.h"

namespace
{
void ActivateStone(AActor* Actor,bool Enabled)
{
    Actor->SetActorHiddenInGame(!Enabled);
    Actor->SetActorEnableCollision(Enabled && Actor->ActorHasTag(TEXT("PortalStone")));
    if(auto* Light=Actor->FindComponentByClass<ULightComponent>())Light->SetVisibility(Enabled);
}
}

void AVisualPolishDirector::SetupRepair()
{
    for(TActorIterator<AActor> It(GetWorld());It;++It)
    {
        if(It->ActorHasTag(TEXT("SoulShop")))Shop=*It;
        if(It->ActorHasTag(TEXT("RepairAnchor")))Gate=*It;
        if(It->ActorHasTag(TEXT("GateFragment")))Fragments.Add(*It);
        for(FName Tag:It->Tags)
        {
            FString S=Tag.ToString();
            if(!S.RemoveFromStart(TEXT("GateStage")))continue;
            const int32 Stage=FCString::Atoi(*S)-1;
            if(Stage>=0 && Stage<StageCount)
            {
                Stages[Stage].Add(*It);
                ActivateStone(*It,false);
            }
        }
    }
    if(!Gate.IsValid())return;
    UE_LOG(LogTemp,Display,TEXT("SANCTUARY pieces=%d shop=%d gate=%s"),Fragments.Num(),Shop.IsValid(),*Gate->GetActorLocation().ToString());
    for(auto Ref:Fragments)if(auto* Part=Ref.Get())
    {
        // Bind to actual terrain, including raised paving and the outer stairs.
        const FVector P=Part->GetActorLocation();
        FHitResult Hit;
        if(GetWorld()->LineTraceSingleByChannel(Hit,P+FVector(0,0,60),P-FVector(0,0,200),ECC_Visibility,FCollisionQueryParams(SCENE_QUERY_STAT(ShardFloor),false,Part)))
            Part->SetActorLocation(Hit.ImpactPoint+FVector(0,0,94));
    }
}

AActor* AVisualPolishDirector::Objective(const FVector& Position) const
{
    if(Carrying || Installed==StageCount)return Gate.Get();
    double Best=DBL_MAX;
    AActor* Nearest=nullptr;
    for(auto Ref:Fragments)if(auto* Item=Ref.Get())
    {
        const double D=FVector::DistSquared(Item->GetActorLocation(),Position);
        if(D<Best){Nearest=Item;Best=D;}
    }
    return Nearest;
}

bool AVisualPolishDirector::InteractGate(APawn* Player)
{
    if(!Player || !Gate.IsValid() || Installed>=StageCount || UGameplayStatics::IsGamePaused(this))return false;
    const FVector P=Player->GetActorLocation();
    AActor* Target=Objective(P);
    if(!Target || FVector::Dist(P,Target->GetActorLocation())>(Carrying?340.:215.))return false;
    if(!Carrying)
    {
        FHitResult Hit;
        FCollisionQueryParams Query(SCENE_QUERY_STAT(ShardSight),false,Player);
        Query.AddIgnoredActor(Target);
        if(GetWorld()->LineTraceSingleByChannel(Hit,Player->GetPawnViewLocation(),Target->GetActorLocation(),ECC_Visibility,Query))return false;
        Fragments.Remove(Target);
        if(AngelHitFX)UNiagaraFunctionLibrary::SpawnSystemAtLocation(this,AngelHitFX,Target->GetActorLocation());
        Target->Destroy();
        Carrying=true;
    }
    else
    {
        for(auto Ref:Stages[Installed])if(auto* Stone=Ref.Get())
        {
            ActivateStone(Stone,true);
            if(AngelHitFX)UNiagaraFunctionLibrary::SpawnSystemAtLocation(this,AngelHitFX,Stone->GetActorLocation());
        }
        Installed++;
        Carrying=false;
    }
    return true;
}

void AVisualPolishDirector::UpdateRepair(float Dt)
{
    for(auto Ref:Fragments)if(auto* Part=Ref.Get())
        Part->AddActorWorldRotation(FRotator(0,70*Dt,0));
#if WITH_EDITOR
    if(!FParse::Param(FCommandLine::Get(),TEXT("RepairReview")))return;
    auto* PC=UGameplayStatics::GetPlayerController(this,0);
    auto* Hero=UGameplayStatics::GetPlayerCharacter(this,0);
    if(!Hero || !PC || !Shop.IsValid())return;
    Hero->SetCanBeDamaged(false);
    if(SmokeStage==1)
    {
        PC->InputKey(FInputKeyEventArgs(nullptr,INPUTDEVICEID_NONE,EKeys::F,IE_Released,FPlatformTime::Cycles64()));
        UE_LOG(LogTemp,Display,TEXT("REPAIR key carrying=%d installed=%d left=%d"),Carrying,Installed,Fragments.Num());
        SmokeStage=0;
    }
    SmokeElapsed+=Dt;
    if(SmokeElapsed<1.1)return;
    SmokeElapsed=0;
    int I=ReviewStep++;
    auto Snap=[](const TCHAR* Name){FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/Name,true,false);};
    auto Move=[&](FVector P,float Yaw){
        Hero->GetCharacterMovement()->DisableMovement();
        Hero->SetActorLocation(P);
        PC->SetControlRotation(FRotator(-3,Yaw,0));
    };
    if(I==0){Snap(TEXT("Arrival.png"));return;}
    if(I==1){Move(Shop->GetActorLocation()+FVector(-320,-370,103),49);return;}
    if(I==2){Snap(TEXT("Bazaar.png"));return;}
    if(I==3 && Fragments.Num()){Move(Fragments[0]->GetActorLocation()+FVector(0,-400,20),90);return;}
    if(I==4){Snap(TEXT("Collect.png"));return;}
    if(I>=5 && I<17)
    {
        const bool Return=Carrying;
        auto* Target=Objective(Hero->GetActorLocation());
        if(!Target){PC->ConsoleCommand(TEXT("quit"));return;}
        FVector P=Target->GetActorLocation()+FVector(0,-145,Return?-132:6);
        Move(P,90);
        PC->InputKey(FInputKeyEventArgs(nullptr,INPUTDEVICEID_NONE,EKeys::F,IE_Pressed,FPlatformTime::Cycles64()));
        SmokeStage=1;
        return;
    }
    if(I==17){Move(FVector(0,-1190,120),90);PC->SetControlRotation(FRotator(5,90,0));return;}
    if(I==18){Snap(TEXT("Restored.png"));return;}
    if(I==19){Move(FVector(110,150,160),-100);return;}
    if(I==20){Snap(TEXT("RestoredRear.png"));return;}
    UE_LOG(LogTemp,Display,TEXT("REPAIR complete=%d"),Installed==StageCount && !Gate->IsHidden() && Fragments.IsEmpty());
    PC->ConsoleCommand(TEXT("quit"));
#endif
}
