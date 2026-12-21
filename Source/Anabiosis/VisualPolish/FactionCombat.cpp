#include "VisualPolish.h"
#include "AIController.h"
#include "BrainComponent.h"
#include "Components/CapsuleComponent.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/DamageType.h"
#include "Kismet/GameplayStatics.h"
#include "Navigation/PathFollowingComponent.h"
#include "UObject/UnrealType.h"

namespace
{
int32 CombatFaction(const ACharacter& Enemy)
{
    if(!Enemy.ActorHasTag(TEXT("Enemy")))return INDEX_NONE;
    if(Enemy.ActorHasTag(TEXT("Angel")))return 0;
    if(Enemy.ActorHasTag(TEXT("Demon")))return 1;
    return INDEX_NONE;
}

bool IsFlightEnemy(const ACharacter& Enemy)
{
    return Enemy.GetClass()->GetFName()==TEXT("BP_FlyingAngel_C") ||
        Enemy.GetClass()->GetFName()==TEXT("BP_FlyingDemon_C");
}

bool IsLiving(const ACharacter& Enemy)
{
    if(Enemy.IsActorBeingDestroyed() || Enemy.GetActorLocation().Z < -950.f)return false;
    for(const auto* Component:Enemy.GetComponents())
    {
        if(Component->GetClass()->GetFName()!=TEXT("BPC_Health_C"))continue;
        const auto* Dead=FindFProperty<FBoolProperty>(Component->GetClass(),TEXT("bIsDead"));
        return !Dead || !Dead->GetPropertyValue_InContainer(Component);
    }
    return false;
}

const FBoolProperty* IgnorePlayerProperty(const ACharacter& Enemy)
{
    return FindFProperty<FBoolProperty>(Enemy.GetClass(),TEXT("IgnoresPlayer"));
}
}

void AVisualPolishDirector::ReleaseFactionFighter(ACharacter& Fighter,const FFactionFight& Fight)
{
    if(const auto* Ignore=IgnorePlayerProperty(Fighter))
        Ignore->SetPropertyValue_InContainer(&Fighter,Fight.bIgnoredPlayer);
    Fighter.SetActorTickEnabled(Fight.bRestoreActorTick);
    if(auto* AI=Fight.Controller.Get())
    {
        AI->StopMovement();
        AI->ClearFocus(EAIFocusPriority::Gameplay);
        if(auto* Brain=AI->GetBrainComponent();Brain && Fight.bPausedBrain)
            Brain->ResumeLogic(TEXT("Faction opponent gone"));
    }
    if(auto* Refresh=Fighter.FindFunction(TEXT("RefreshDisposition")))
        Fighter.ProcessEvent(Refresh,nullptr);
}

void AVisualPolishDirector::ReleaseFactionCombat()
{
    for(const auto& Pair:FactionFights)
        if(auto* Fighter=Pair.Key.Get())ReleaseFactionFighter(*Fighter,Pair.Value);
    FactionFights.Reset();
}

void AVisualPolishDirector::UpdateFactionCombat(float Dt)
{
    if(!HasAuthority())return;
    const double Now=GetWorld()->GetTimeSeconds();
    auto* Player=UGameplayStatics::GetPlayerPawn(this,0);

    FactionScanRemaining-=Dt;
    if(FactionScanRemaining<=0.f)
    {
        FactionScanRemaining=.25f;
        TArray<ACharacter*> Enemies[2];
        for(TActorIterator<ACharacter> It(GetWorld());It;++It)
        {
            const int32 Side=CombatFaction(**It);
            if(Side!=INDEX_NONE && IsLiving(**It))Enemies[Side].Add(*It);
        }

        TSet<TWeakObjectPtr<ACharacter>> Engaged;
        for(int32 Side=0;Side<2;++Side)
        for(auto* Enemy:Enemies[Side])
        {
            auto* AI=Cast<AAIController>(Enemy->GetController());
            if(!AI)continue;
            const bool bBoss=Enemy==Boss.Get();
            const FVector Origin=Enemy->GetActorLocation();
            const auto* Ignore=IgnorePlayerProperty(*Enemy);
            auto* Existing=FactionFights.Find(Enemy);
            const bool bFriendly=Existing?Existing->bIgnoredPlayer:Ignore && Ignore->GetPropertyValue_InContainer(Enemy);
            const bool bRaider=Enemy->ActorHasTag(TEXT("GateRaider"));
            const double PlayerDistance=IsValid(Player)?FVector::DistSquared(Origin,Player->GetActorLocation()):DBL_MAX;
            const bool bPlayerNearby=PlayerDistance<FMath::Square(1000.);
            APawn* Target=nullptr;
            double Best=FMath::Square(1500.);
            for(auto* Opponent:Enemies[1-Side])
            {
                const double Distance=FVector::DistSquared(Origin,Opponent->GetActorLocation());
                if(Distance>=Best)continue;
                Target=Opponent;
                Best=Distance;
            }
            // Bosses prioritize a nearby player. Raid survivors stay hostile
            // even if the player has earned the trust of their faction.
            if((bBoss && (bPlayerNearby || !Target)) || (bRaider && !Target && bPlayerNearby))
                Target=Player;
            else if(!bBoss && Target && !bFriendly &&
                    PlayerDistance<FMath::Min(Best*.52,FMath::Square(250.)))
                Target=bRaider?Player:nullptr;
            if(!IsValid(Target))continue;

            if(Existing && Existing->Controller.Get()!=AI)
            {
                ReleaseFactionFighter(*Enemy,*Existing);
                FactionFights.Remove(Enemy);
                Existing=nullptr;
            }
            auto& Fight=Existing?*Existing:FactionFights.Add(Enemy);
            if(!Existing)
            {
                Fight.Controller=AI;
                Fight.bRestoreActorTick=Enemy->IsActorTickEnabled();
                Fight.bIgnoredPlayer=bFriendly;
                Enemy->SetActorTickEnabled(false);
                if(auto* Brain=AI->GetBrainComponent();Brain && Brain->IsRunning() && !Brain->IsPaused())
                {
                    Brain->PauseLogic(TEXT("Faction combat"));
                    Fight.bPausedBrain=true;
                }
            }
            if(Fight.Target.Get()!=Target)
            {
                Fight.Target=Target;
                Fight.StrikeAt=0;
                Fight.NextMove=0;
                AI->SetFocus(Target,EAIFocusPriority::Gameplay);
            }
            Engaged.Add(Enemy);
        }
        for(auto It=FactionFights.CreateIterator();It;++It)
        {
            if(Engaged.Contains(It.Key()))continue;
            if(auto* Enemy=It.Key().Get())ReleaseFactionFighter(*Enemy,It.Value());
            It.RemoveCurrent();
        }
    }

    for(auto& Pair:FactionFights)
    {
        auto* Enemy=Pair.Key.Get();
        auto& Fight=Pair.Value;
        auto* AI=Fight.Controller.Get();
        auto* Target=Fight.Target.Get();
        if(!Enemy || !AI || !Target || !IsLiving(*Enemy))continue;
        if(auto* TargetEnemy=Cast<ACharacter>(Target);Target!=Player && (!TargetEnemy || !IsLiving(*TargetEnemy)))continue;
        if(const auto* Ignore=IgnorePlayerProperty(*Enemy))
            Ignore->SetPropertyValue_InContainer(Enemy,true);

        const bool bAngel=CombatFaction(*Enemy)==0;
        const bool bFlying=IsFlightEnemy(*Enemy);
        const bool bBoss=Enemy==Boss.Get();
        const auto* TargetCharacter=Cast<ACharacter>(Target);
        const bool bTargetFlying=TargetCharacter && IsFlightEnemy(*TargetCharacter);
        const double Range=bFlying?790.:bAngel?650.:bTargetFlying?490.:bBoss?235.:170.;
        const FVector Delta=Target->GetActorLocation()-Enemy->GetActorLocation();
        const bool bCanHit=Delta.SizeSquared()<=FMath::Square(Range) && AI->LineOfSightTo(Target);
        if(bCanHit || Fight.StrikeAt>0)
        {
            if(AI->GetMoveStatus()!=EPathFollowingStatus::Idle)AI->StopMovement();
            if(Fight.StrikeAt>0 && Now>=Fight.StrikeAt)
            {
                Fight.StrikeAt=0;
                if(bCanHit)
                {
                    const float Damage=bBoss?24.f:bAngel?12.f:15.f;
                    UGameplayStatics::ApplyDamage(Target,Damage,AI,Enemy,UDamageType::StaticClass());
#if WITH_EDITOR
                    if(FParse::Param(FCommandLine::Get(),TEXT("FactionReview")))
                        UE_LOG(LogTemp,Display,TEXT("FACTION hit side=%s target=%s damage=%.0f"),
                            bAngel?TEXT("Angel"):TEXT("Demon"),Target==Player?TEXT("Player"):bAngel?TEXT("Demon"):TEXT("Angel"),Damage);
#endif
                }
            }
            else if(bCanHit && Fight.StrikeAt==0 && Now>=Fight.NextAttack)
            {
                Fight.StrikeAt=Now+.23;
                Fight.NextAttack=Now+(bBoss?1.30:1.05);
                if(auto* Visual=Enemy->FindComponentByClass<UEnemyVisualComponent>())Visual->PlayFactionStrike();
            }
        }
        else if(bFlying)
        {
            auto* Move=Enemy->GetCharacterMovement();
            if(Move->MovementMode!=MOVE_Flying)Move->SetMovementMode(MOVE_Flying);
            const FVector Desired=Delta+FVector(0,0,bTargetFlying?0:145);
            Enemy->AddMovementInput(Desired.GetSafeNormal(),1.f);
        }
        else if(Now>=Fight.NextMove)
        {
            AI->MoveToActor(Target,bAngel?420.f:65.f,true,true,true,nullptr,false);
            Fight.NextMove=Now+.65;
        }
        if(bFlying || bCanHit)
            Enemy->SetActorRotation(FMath::RInterpTo(Enemy->GetActorRotation(),FRotator(0,Delta.Rotation().Yaw,0),Dt,12.f));
    }
}