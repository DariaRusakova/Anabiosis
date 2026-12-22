#include "VisualPolish.h"
#include "ElementalWeapons/ElementalFirstPersonCharacter.h"
#include "ElementalWeapons/ElementalWeaponComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "EngineUtils.h"
#include "Components/StaticMeshComponent.h"
#include "Kismet/GameplayStatics.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "InputKeyEventArgs.h"
#include "UnrealClient.h"

int32 AVisualPolishDirector::RaidRemaining() const
{
    int32 Count=Raiders.Num();
    for(const auto& Spawn:Pending)if(Spawn.Source==EArrival::Raid)++Count;
    return Count;
}

void AVisualPolishDirector::SetupAdventure()
{
    bTraining=GetWorld()->GetMapName().EndsWith(TEXT("L_Tutorial"));
    for(TActorIterator<AActor> It(GetWorld());It;++It)
    {
        if(It->ActorHasTag(TEXT("AngelNest")))Islands[0].Sites.Add(It->GetActorLocation());
        if(It->ActorHasTag(TEXT("DemonNest")))Islands[1].Sites.Add(It->GetActorLocation());
    }
    UE_LOG(LogTemp,Display,TEXT("ADVENTURE training=%d nests=%d/%d"),bTraining,Islands[0].Sites.Num(),Islands[1].Sites.Num());
}

void AVisualPolishDirector::QueueEnemy(FVector Point,TSubclassOf<ACharacter> Type,EArrival Source)
{
    if(!Type)return;
    const bool Angel=Type==GateAngelClass || Type==GateFlyingAngelClass || Type==HeraldAngel;
    FHitResult Ground;
    const FVector Top=Point+FVector(0,0,110);
    FCollisionQueryParams Check(SCENE_QUERY_STAT(SummonFloor),false);
    const bool Found=GetWorld()->LineTraceSingleByObjectType(Ground,Top,Point-FVector(0,0,450),
        FCollisionObjectQueryParams(ECC_WorldStatic),Check);
    if(Source==EArrival::Island && (!Found || Ground.ImpactNormal.Z<.83))return;
    const FVector Floor=Found?Ground.ImpactPoint:Point;
    if(Source==EArrival::Island)
    {
        if(GetWorld()->OverlapBlockingTestByChannel(Floor+FVector(0,0,110),FQuat::Identity,ECC_Pawn,
            FCollisionShape::MakeCapsule(53,94),Check))return;
        for(const auto& Entry:Pending)
            if(FVector::DistSquared(Entry.Floor,Floor)<FMath::Square(275.))return;
    }
    SpawnSigil(Floor,Angel,Source==EArrival::Guardian);
    BossPending|=Source==EArrival::Guardian;
    Pending.Add({Type,Floor,GetWorld()->GetTimeSeconds()+2.,Source,Angel});
    UE_LOG(LogTemp,Display,TEXT("SUMMON warn %s %s"),*Type->GetName(),*Floor.ToString());
}

void AVisualPolishDirector::UpdateArrivals()
{
    const double Now=GetWorld()->GetTimeSeconds();
    const auto* Player=UGameplayStatics::GetPlayerPawn(this,0);
    for(int Side=0;Side<2;++Side)
    {
        auto& Group=Islands[Side];
        if(!Player || Group.Sites.IsEmpty() || Now<Group.Next)continue;
        Group.Members.RemoveAll([](auto Ref){return !Ref.IsValid();});
        Group.Next=Now+1;
        const FVector Hero=Player->GetActorLocation();
        if(Group.Members.Num()>=6 || (Side?Hero.X:-Hero.X)<3400)continue;
        TArray<int32> Choices;
        for(int32 Index=0;Index<Group.Sites.Num();++Index)
        {
            const double Range=FVector::Dist2D(Group.Sites[Index],Hero);
            if(Index!=Group.Last && Range>570 && Range<3600)Choices.Add(Index);
        }
        while(!Choices.IsEmpty())
        {
            const int32 Pick=FMath::RandHelper(Choices.Num());
            const int32 Index=Choices[Pick];
            Choices.RemoveAtSwap(Pick);
            const FVector Site=Group.Sites[Index]+FVector(FMath::RandRange(-110,110),FMath::RandRange(-110,110),0);
            const int32 Count=Pending.Num();
            const int32 Roll=FMath::RandHelper(6);
            const auto Type=Side==0?(Roll<2?GateFlyingAngelClass:Roll<4?HeraldAngel:GateAngelClass):
                (Roll<2?WingedDemon:Roll<4?GateFastDemonClass:GateDemonClass);
            QueueEnemy(Site,Type,EArrival::Island);
            if(Pending.Num()==Count)continue;
            Group.Last=Index;
            Group.Next=Now+FMath::FRandRange(3.4f,6.4f);
            break;
        }
    }
    for(int32 I=Pending.Num()-1;I>=0;--I)
    {
        const auto Request=Pending[I];
        if(Now<Request.Time)continue;
        Pending.RemoveAtSwap(I);
        const bool Guardian=Request.Source==EArrival::Guardian;
        if(Guardian)BossPending=false;
        auto* Enemy=SpawnGateEnemy(Request.Floor,Request.Type,Guardian);
        if(!Enemy)
        {
            QueueEnemy(Request.Floor,Request.Type,Request.Source);
            continue;
        }
        UE_LOG(LogTemp,Display,TEXT("SUMMON live %s wait=%.2f"),*Enemy->GetName(),Now-Request.Time+2.);
        if(auto* FX=Request.Angel?AngelHitFX.Get():DemonHitFX.Get())
            UNiagaraFunctionLibrary::SpawnSystemAtLocation(this,FX,Enemy->GetActorLocation());
        switch(Request.Source)
        {
        case EArrival::Guardian:
            Boss=Enemy;
            BossState={Boss,450,float(Now+4)};
            Enemy->OnDestroyed.AddDynamic(this,&AVisualPolishDirector::GateEnemyDestroyed);
            break;
        case EArrival::Raid:
            Enemy->Tags.AddUnique(TEXT("GateRaider"));
            Raiders.Add({Enemy,100,float(Now+4)});
            Enemy->OnDestroyed.AddDynamic(this,&AVisualPolishDirector::GateEnemyDestroyed);
            break;
        case EArrival::Training:
            PracticeTarget=Enemy;
            Enemy->GetCharacterMovement()->DisableMovement();
            Enemy->OnDestroyed.AddDynamic(this,&AVisualPolishDirector::PracticeEnded);
            break;
        case EArrival::Island:
            Islands[Request.Angel?0:1].Members.Add(Enemy);
            break;
        }
    }
}

void AVisualPolishDirector::PracticeEnded(AActor*)
{
    bTrainingWon=true;
}

void AVisualPolishDirector::UpdateTutorial()
{
    auto* Hero=Cast<AElementalFirstPersonCharacter>(UGameplayStatics::GetPlayerCharacter(this,0));
    auto* PC=GetWorld()->GetFirstPlayerController();
    if(!Hero || !PC || !Hero->ElementalWeapons)return;
    auto* Gear=Hero->ElementalWeapons.Get();
    const float Y=Hero->GetActorLocation().Y;
    const FVector Drop(0,1700,102);
    const FVector Arch(0,2740,110);
    const bool Interact=PC->WasInputKeyJustPressed(EKeys::F) && !PC->bShowMouseCursor && !UGameplayStatics::IsGamePaused(this);
    const bool AtDrop=FVector::Dist(Hero->GetActorLocation(),Drop)<215;
    const bool AtArch=FVector::Dist(Hero->GetActorLocation(),Arch)<340;
    Hero->SetCanBeDamaged(false);
    switch(TrainingStep)
    {
    case 0: if(Y>-1630)++TrainingStep;break;
    case 1: if(Hero->SprintSeconds>=2)++TrainingStep;break;
    case 2:
        if(Gear->CurrentGun()==4)
        {
            LessonReloadStart=Gear->CompletedReloads;
            QueueEnemy(FVector(0,1700,0),GateDemonClass,EArrival::Training);
            ++TrainingStep;
        }
        break;
    case 3: if(bTrainingWon)++TrainingStep;break;
    case 4:
        if(Gear->CompletedReloads>LessonReloadStart)++TrainingStep;
        break;
    case 5:
        if(!LessonPickup)
        {
            LessonPickup=NewObject<UStaticMeshComponent>(this);
            LessonPickup->SetStaticMesh(LessonStone);
            LessonPickup->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            LessonPickup->SetCanEverAffectNavigation(false);
            LessonPickup->SetWorldLocation(Drop);
            LessonPickup->RegisterComponent();
        }
        LessonPickup->SetWorldRotation(FRotator(0,GetWorld()->GetTimeSeconds()*70,0));
        if(Interact && AtDrop)
        {
            LessonPickup->SetVisibility(false);
            if(AngelHitFX)UNiagaraFunctionLibrary::SpawnSystemAtLocation(this,AngelHitFX,Drop);
            Carrying=true;
            ++TrainingStep;
        }
        break;
    case 6:
        if(Interact && AtArch)
        {
            Carrying=false;
            LessonPickup->SetWorldLocationAndRotation(Arch+FVector(0,0,228),FRotator(0,-90,0));
            LessonPickup->SetVisibility(true);
            if(AngelHitFX)UNiagaraFunctionLibrary::SpawnSystemAtLocation(this,AngelHitFX,LessonPickup->GetComponentLocation());
            SpawnSigil(Arch-FVector(0,0,110),true,false);
            ++TrainingStep;
        }
        break;
    case 7:
        if(Interact)UGameplayStatics::OpenLevel(this,TEXT("/Game/Maps/L_VisualPolish"));
        break;
    }
#if WITH_EDITOR
    if(FParse::Param(FCommandLine::Get(),TEXT("LessonReview")))
    {
        if(GetWorld()->GetTimeSeconds()<1.f)return;
        auto Key=[PC](FKey K,bool Down){PC->InputKey(FInputKeyEventArgs(nullptr,INPUTDEVICEID_NONE,K,Down?IE_Pressed:IE_Released,FPlatformTime::Cycles64()));};
        if(ReviewStep!=TrainingStep+1)
        {
            if(TrainingStep>=6)Key(EKeys::F,false);
            SmokeStage=0;
            ReviewStep=TrainingStep+1;
            UE_LOG(LogTemp,Display,TEXT("LESSON step=%d Y=%.1f"),TrainingStep,Y);
            FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/FString::Printf(TEXT("Lesson%d.png"),TrainingStep),true,false);
            if(TrainingStep==1)Key(EKeys::LeftShift,true);
            if(TrainingStep==2){Key(EKeys::LeftShift,false);Key(EKeys::Four,true);}
            if(TrainingStep==3)Key(EKeys::Four,false);
            if(TrainingStep==4){Key(EKeys::LeftMouseButton,false);Key(EKeys::R,true);}
            if(TrainingStep==5)Key(EKeys::R,false);
        }
        if(TrainingStep<=1 || (TrainingStep<=3 && Y<950) || (TrainingStep==5 && !AtDrop) || (TrainingStep==6 && !AtArch))
            Hero->AddMovementInput(FVector::RightVector,1,true);
        if(TrainingStep==3 && PracticeTarget.IsValid() && Y>900)
        {
            PC->SetControlRotation((PracticeTarget->GetActorLocation()+FVector(0,0,35)-Hero->GetPawnViewLocation()).Rotation());
            if(!PC->IsInputKeyDown(EKeys::LeftMouseButton))Key(EKeys::LeftMouseButton,true);
        }
        if((TrainingStep==5 && AtDrop) || (TrainingStep==6 && AtArch) || TrainingStep==7)
            if(++SmokeStage==8)Key(EKeys::F,true);
        if(GFrameCounter%90==0)UE_LOG(LogTemp,Display,TEXT("LESSON at %s step=%d sprint=%.2f"),*Hero->GetActorLocation().ToString(),TrainingStep,Hero->SprintSeconds);
        if(GetWorld()->GetTimeSeconds()>32)PC->ConsoleCommand(TEXT("quit"));
    }
#endif
}
