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
#include "Components/CapsuleComponent.h"
#include "GameFramework/DamageType.h"
#include "GameFramework/HUD.h"
#include "UObject/UnrealType.h"

namespace
{
struct FEnemyHealth
{
    UActorComponent* Component=nullptr;
    FNumericProperty* Current=nullptr;
    FNumericProperty* Max=nullptr;
    FNumericProperty* Legacy=nullptr;

    explicit FEnemyHealth(AActor* Enemy)
    {
        if(!Enemy)return;
        if(Enemy->ActorHasTag(TEXT("GateBoss")) || Enemy->ActorHasTag(TEXT("GateRaider")))
            Legacy=FindFProperty<FNumericProperty>(Enemy->GetClass(),TEXT("Health"));
        for(auto* Candidate:Enemy->GetComponents())
        {
            if(Candidate->GetClass()->GetFName()!=TEXT("BPC_Health_C"))continue;
            Component=Candidate;
            Current=FindFProperty<FNumericProperty>(Candidate->GetClass(),TEXT("CurrentHealth"));
            Max=FindFProperty<FNumericProperty>(Candidate->GetClass(),TEXT("MaxHealth"));
            break;
        }
    }

    bool IsValid() const { return Current && Max && Current->IsFloatingPoint() && Max->IsFloatingPoint(); }
    float Value() const { return Current->GetFloatingPointPropertyValue(Current->ContainerPtrToValuePtr<void>(Component)); }
    float Limit() const { return Max->GetFloatingPointPropertyValue(Max->ContainerPtrToValuePtr<void>(Component)); }
    void SetValue(float Health) const
    {
        Current->SetFloatingPointPropertyValue(Current->ContainerPtrToValuePtr<void>(Component),Health);
        // The inherited ground enemy also tracks health in its own damage graph.
        if(Legacy && Legacy->IsFloatingPoint())
            Legacy->SetFloatingPointPropertyValue(Legacy->ContainerPtrToValuePtr<void>(Component->GetOwner()),Health);
    }
    void SetLimit(float Health) const { Max->SetFloatingPointPropertyValue(Max->ContainerPtrToValuePtr<void>(Component),Health); }
};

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
            const int32 Sector=FCString::Atoi(*S);
            if(Sector<1 || Sector>2*StageCount)continue;
            const int32 Stage=(Sector-1)/2;
            if(Stage>=0 && Stage<StageCount)
            {
                Stages[Stage].Add(*It);
                ActivateStone(*It,false);
            }
        }
    }
    if(!Gate.IsValid())return;
    // The original map has a pair of pickups on each route. Keep three
    // distributed across the two faction islands.
    Fragments.Sort([](const auto& A,const auto& B)
    {
        const FVector PA=A->GetActorLocation(),PB=B->GetActorLocation();
        return PA.X==PB.X ? PA.Y<PB.Y : PA.X<PB.X;
    });
    if(Fragments.Num()==6)
        for(int32 Index:{4,3,1})
        {
            Fragments[Index]->Destroy();
            Fragments.RemoveAt(Index);
        }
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
        if(RaidRemaining()>0)return false;
        for(auto Ref:Stages[Installed])if(auto* Stone=Ref.Get())
        {
            ActivateStone(Stone,true);
            if(AngelHitFX)UNiagaraFunctionLibrary::SpawnSystemAtLocation(this,AngelHitFX,Stone->GetActorLocation());
        }
        Installed++;
        Carrying=false;
        StartRaid();
    }
    return true;
}

void AVisualPolishDirector::ReadFactionTrust(const AHUD* HUD,int32& Angel,int32& Demon)
{
    Angel=0;
    Demon=0;
    if(!HUD)return;
    for(const auto* Component:HUD->GetComponents())
    {
        if(Component->GetClass()->GetFName()!=TEXT("BPC_Reputation_C"))continue;
        const auto* AngelProperty=FindFProperty<FIntProperty>(Component->GetClass(),TEXT("AngelReputation"));
        const auto* DemonProperty=FindFProperty<FIntProperty>(Component->GetClass(),TEXT("DemonReputation"));
        if(AngelProperty)Angel=AngelProperty->GetPropertyValue_InContainer(Component);
        if(DemonProperty)Demon=DemonProperty->GetPropertyValue_InContainer(Component);
        return;
    }
}

bool AVisualPolishDirector::IsAngelBoss() const
{
    return bFinalBossAngel.Get(false);
}

ACharacter* AVisualPolishDirector::SpawnGateEnemy(const FVector& Point,TSubclassOf<ACharacter> EnemyClass,bool bFinalBoss)
{
    UClass* Class=EnemyClass.Get();
    if(!Class)return nullptr;
    const FVector Base=Point;
    const auto* DefaultCapsule=Class->GetDefaultObject<ACharacter>()->GetCapsuleComponent();
    const float Scale=bFinalBoss?1.8f:1.f;
    const float Flight=(EnemyClass==GateFlyingAngelClass || EnemyClass==HeraldAngel || EnemyClass==WingedDemon)?150.f:0.f;
    const FVector Aim=Gate.IsValid()?Gate->GetActorLocation():FVector(0,-2550,0);
    const FTransform Spawn(FRotator(0,(Aim-Base).Rotation().Yaw,0),
        Base+FVector(0,0,DefaultCapsule->GetUnscaledCapsuleHalfHeight()*Scale+6+Flight),FVector(Scale));
    auto* Enemy=GetWorld()->SpawnActorDeferred<ACharacter>(Class,Spawn,nullptr,nullptr,ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
    if(!Enemy)return nullptr;
    if(bFinalBoss)Enemy->Tags.AddUnique(TEXT("GateBoss"));
    UGameplayStatics::FinishSpawningActor(Enemy,Spawn);
    if(!Enemy->GetController())Enemy->SpawnDefaultController();
    const FEnemyHealth Health(Enemy);
    if(Health.IsValid() && bFinalBoss)
    {
        Health.SetLimit(450);
        Health.SetValue(450);
    }
    if(EnemyClass==GateFastDemonClass)
    {
        Enemy->GetCharacterMovement()->MaxWalkSpeed*=1.3f;
    }
    auto* Visual=Enemy->FindComponentByClass<UEnemyVisualComponent>();
    if(!Visual)
    {
        Visual=NewObject<UEnemyVisualComponent>(Enemy);
        const bool Angel=Enemy->ActorHasTag(TEXT("Angel"));
        Visual->Style=Angel?EEnemyVisualStyle::Angel:EEnemyVisualStyle::Demon;
        Visual->HitFX=Angel?AngelHitFX:DemonHitFX;
        Visual->DeathFX=Angel?AngelDeathFX:DemonDeathFX;
        Enemy->AddInstanceComponent(Visual);
        Visual->RegisterComponent();
    }
    Visual->BeginArrival();
    return Enemy;
}

void AVisualPolishDirector::StartRaid()
{
    const FVector Center=Gate->GetActorLocation();
    static const FVector Offsets[]={{-600,-900,0},{-170,-880,0},{415,-1040,0},{710,-970,0},{0,-1290,0}};
    const TSubclassOf<ACharacter> Classes[]={
        GateDemonClass,GateAngelClass,Installed>=2?GateFastDemonClass:GateAngelClass,
        Installed==3?GateFlyingAngelClass:GateAngelClass,WingedDemon};
    for(int32 Index=0;Index<Installed+2;++Index)
        QueueEnemy(FVector(Center.X,Center.Y,0)+Offsets[Index],Classes[Index],EArrival::Raid);
}

void AVisualPolishDirector::GateEnemyDestroyed(AActor* Actor)
{
    const FEnemyHealth Health(Actor);
    const bool Killed=Health.IsValid() && Health.Value()<=0.f;
    if(Actor->ActorHasTag(TEXT("GateBoss")))
    {
        bBossDefeated|=Killed;
        Boss.Reset();
        BossState={};
        NextBossAttempt=GetWorld()->GetTimeSeconds()+2.f;
        return;
    }
    if(Killed)
        if(const auto* PlayerKill=FindFProperty<FBoolProperty>(Health.Component->GetClass(),TEXT("PlayerKill"));
            PlayerKill && PlayerKill->GetPropertyValue_InContainer(Health.Component))
            ++DefeatedRaiders;
    Raiders.RemoveAll([Actor](const FGateEnemy& Entry){return Entry.Actor.Get(true)==Actor;});
}

float AVisualPolishDirector::BossHealthFraction() const
{
    const FEnemyHealth Health(Boss.Get());
    return Health.IsValid()?FMath::Clamp(Health.Value()/FMath::Max(1.f,Health.Limit()),0.f,1.f):0.f;
}

void AVisualPolishDirector::UpdateRepair(float Dt)
{
    const float Now=GetWorld()->GetTimeSeconds();
    Raiders.RemoveAll([](const FGateEnemy& Entry){return !Entry.Actor.IsValid();});
    if(Installed==StageCount && RaidRemaining()==0 && !BossPending && !bBossDefeated && !Boss.IsValid() && Now>=NextBossAttempt)
    {
        NextBossAttempt=Now+2.f;
        const FVector Center=Gate->GetActorLocation();
        if(!bFinalBossAngel.IsSet())
        {
            int32 Angels=0,Demons=0;
            const auto* PC=GetWorld()->GetFirstPlayerController();
            ReadFactionTrust(PC?PC->GetHUD():nullptr,Angels,Demons);
            bFinalBossAngel=Demons>Angels;
            UE_LOG(LogTemp,Display,TEXT("GATE trust angels=%d demons=%d angelBoss=%d"),Angels,Demons,IsAngelBoss());
        }
        QueueEnemy(FVector(Center.X+430,Center.Y-810,0),IsAngelBoss()?GateAngelClass:GateDemonClass,EArrival::Guardian);
    }
    auto Recover=[this,Now,Dt](FGateEnemy& Entry)
    {
        const FEnemyHealth Health(Entry.Actor.Get());
        if(!Health.IsValid() || Health.Value()<=0)return;
        const float Current=Health.Value();
        if(Current<Entry.PreviousHealth-.01f)Entry.RecoverAt=Now+4.f;
        if(Now>=Entry.RecoverAt && Current<Health.Limit())
            Health.SetValue(FMath::Min(Health.Limit(),Current+3.f*(2-EnemyRegenSuppression)*Dt));
        Entry.PreviousHealth=Health.Value();
    };
    for(auto& Entry:Raiders)Recover(Entry);
    if(Boss.IsValid())Recover(BossState);
    for(auto Ref:Fragments)if(auto* Part=Ref.Get())
        Part->AddActorWorldRotation(FRotator(0,70*Dt,0));
#if WITH_EDITOR
    if(!FParse::Param(FCommandLine::Get(),TEXT("RepairReview")))return;
    auto* PC=UGameplayStatics::GetPlayerController(this,0);
    auto* Hero=UGameplayStatics::GetPlayerCharacter(this,0);
    if(!Hero || !PC || !Shop.IsValid())return;
    Hero->SetCanBeDamaged(false);
    const bool bFactionReview=FParse::Param(FCommandLine::Get(),TEXT("FactionReview"));
    const bool bDemonFavor=FParse::Param(FCommandLine::Get(),TEXT("DemonFavor"));
    const bool bAngelFavor=FParse::Param(FCommandLine::Get(),TEXT("AngelFavor"));
    if(bFactionReview && ReviewStep==0 && PC->GetHUD())
        for(auto* Component:PC->GetHUD()->GetComponents())
            if(Component->GetClass()->GetFName()==TEXT("BPC_Reputation_C"))
            {
                if(auto* Rep=FindFProperty<FIntProperty>(Component->GetClass(),TEXT("DemonReputation")))
                    Rep->SetPropertyValue_InContainer(Component,bDemonFavor?100:0);
                if(auto* Rep=FindFProperty<FIntProperty>(Component->GetClass(),TEXT("AngelReputation")))
                    Rep->SetPropertyValue_InContainer(Component,bAngelFavor?100:0);
            }
    if(SmokeStage==1)
    {
        PC->InputKey(FInputKeyEventArgs(nullptr,INPUTDEVICEID_NONE,EKeys::F,IE_Released,FPlatformTime::Cycles64()));
        UE_LOG(LogTemp,Display,TEXT("REPAIR key carrying=%d installed=%d left=%d"),Carrying,Installed,Fragments.Num());
        SmokeStage=0;
    }
    if(BossPending || RaidRemaining()>Raiders.Num())return;
    SmokeElapsed+=Dt;
    if(SmokeElapsed<(bFactionReview && Installed==1 && !Raiders.IsEmpty()?4.0f:1.1f))return;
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
    if(!Raiders.IsEmpty() || Boss.IsValid())
    {
        const auto Targets=Raiders;
        if(bFactionReview && Installed==1)
        {
            bool bAngelHurt=false,bDemonHurt=false;
            for(const auto& Entry:Targets)
                if(auto* Enemy=Entry.Actor.Get())
                {
                    const FEnemyHealth Health(Enemy);
                    if(Health.IsValid() && Health.Value()<Health.Limit())
                    {
                        bAngelHurt|=Enemy->ActorHasTag(TEXT("Angel"));
                        bDemonHurt|=Enemy->ActorHasTag(TEXT("Demon"));
                    }
                }
            UE_LOG(LogTemp,Display,TEXT("FACTION mutual damage angels=%d demons=%d"),bAngelHurt,bDemonHurt);
            ensureAlways(bAngelHurt && bDemonHurt);
        }
        for(const auto& Entry:Targets)
            if(auto* Enemy=Entry.Actor.Get())UGameplayStatics::ApplyDamage(Enemy,10000.f,PC,Hero,UDamageType::StaticClass());
        if(bFactionReview && Installed==3 && PC->GetHUD())
            for(auto* Component:PC->GetHUD()->GetComponents())
                if(Component->GetClass()->GetFName()==TEXT("BPC_Reputation_C"))
                {
                    if(auto* Rep=FindFProperty<FIntProperty>(Component->GetClass(),TEXT("DemonReputation")))
                        Rep->SetPropertyValue_InContainer(Component,bDemonFavor?100:0);
                    if(auto* Rep=FindFProperty<FIntProperty>(Component->GetClass(),TEXT("AngelReputation")))
                        Rep->SetPropertyValue_InContainer(Component,bAngelFavor?100:0);
                }
        if(Boss.IsValid())
        {
            ensureAlways(!CanExitGate());
            if(bFactionReview)
                ensureAlways(Boss->ActorHasTag(bDemonFavor?TEXT("Angel"):TEXT("Demon")));
            UE_LOG(LogTemp,Display,TEXT("GATE locked with boss controller=%d scale=%.2f hp=%.2f"),
                Boss->GetController()!=nullptr,Boss->GetActorScale3D().X,BossHealthFraction());
            if(I==11 && SmokeStage==0){
                Move(Boss->GetActorLocation()+FVector(0,-490,15),90);
                if(bFactionReview)
                {
                    UGameplayStatics::ApplyDamage(Boss.Get(),120.f,PC,Hero,UDamageType::StaticClass());
                    const bool bSurvived=Boss.IsValid() && BossHealthFraction()>.5f && BossHealthFraction()<1.f;
                    UE_LOG(LogTemp,Display,TEXT("FACTION boss survived 120 damage=%d"),bSurvived);
                    ensureAlways(bSurvived);
                    Snap(bDemonFavor?TEXT("GateAngelBoss.png"):TEXT("GateDemonBoss.png"));
                }
                else Snap(TEXT("GateBoss.png"));
                SmokeStage=2;
                --ReviewStep;
                return;
            }
            UGameplayStatics::ApplyDamage(Boss.Get(),10000.f,PC,Hero,UDamageType::StaticClass());
        }
        --ReviewStep;
        return;
    }
    if(I>=5 && I<11)
    {
        const bool Return=Carrying;
        auto* Target=Objective(Hero->GetActorLocation());
        if(!Target){PC->ConsoleCommand(TEXT("quit"));return;}
        FVector P=Target->GetActorLocation()+FVector(0,-145,Return?-132:6);
        Move(P,90);
        if(bFactionReview)
        {
            const bool Interacted=InteractGate(Hero);
            ensureAlways(Interacted);
            UE_LOG(LogTemp,Display,TEXT("FACTION interaction=%d installed=%d carrying=%d"),Interacted,Installed,Carrying);
            if(!Interacted)PC->ConsoleCommand(TEXT("quit"));
            return;
        }
        PC->InputKey(FInputKeyEventArgs(nullptr,INPUTDEVICEID_NONE,EKeys::F,IE_Pressed,FPlatformTime::Cycles64()));
        SmokeStage=1;
        return;
    }
    if(I==11){Move(FVector(0,-1190,120),90);PC->SetControlRotation(FRotator(5,90,0));return;}
    if(I==12){Snap(TEXT("Restored.png"));return;}
    if(I==13){Move(FVector(110,150,160),-100);return;}
    if(I==14){Snap(TEXT("RestoredRear.png"));return;}
    const bool Complete=CanExitGate() && !Gate->IsHidden() && Fragments.IsEmpty();
    UE_LOG(LogTemp,Display,TEXT("REPAIR complete=%d raidsKilled=%d"),Complete,DefeatedRaiders);
    ensureAlways(Complete && DefeatedRaiders==12);
    if(!Complete || I>16){PC->ConsoleCommand(TEXT("quit"));return;}
    Move(Gate->GetActorLocation()+FVector(0,-170,-115),90);
    PC->InputKey(FInputKeyEventArgs(nullptr,INPUTDEVICEID_NONE,EKeys::F,IE_Pressed,FPlatformTime::Cycles64()));
#endif
}
