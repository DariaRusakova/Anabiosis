#include "VisualPolish.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/DamageType.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "Materials/MaterialInterface.h"

void AVisualPolishDirector::CastSpell(ACharacter* Source,APawn* Target,float Damage)
{
    auto* Visual=Source->FindComponentByClass<UEnemyVisualComponent>();
    const bool Angel=Source->ActorHasTag(TEXT("Angel"));
    const FVector Start=Visual?Visual->CastingOrigin():Source->GetActorLocation()+FVector(0,0,40);
    const FVector Aim=Target->GetActorLocation()+FVector(0,0,18);
    const FVector Direction=(Aim-Start).GetSafeNormal();
    const float Speed=Angel?1040.f:850.f;
    auto Make=[&](FVector Scale)
    {
        auto* Part=NewObject<UStaticMeshComponent>(this);
        Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Part->SetCanEverAffectNavigation(false);
        Part->SetReceivesDecals(false);
        Part->SetCastShadow(false);
        Part->SetStaticMesh(SpellShape);
        Part->SetMaterial(0,Angel?SpellGold.Get():SpellRed.Get());
        Part->SetWorldTransform(FTransform(Direction.Rotation(),Start,Scale));
        Part->RegisterComponent();
        return Part;
    };
    auto* Body=Make(Angel?FVector(.42,.15,.15):FVector(.31));
    auto* Tail=Make(FVector(.87,.065,.065));
    Spells.Add({Source,Body,Tail,Direction*Speed,Damage,GetWorld()->GetTimeSeconds()+2.65,Angel});
}

void AVisualPolishDirector::AdvanceSpells(float Dt)
{
    for(int32 I=Spells.Num()-1;I>=0;--I)
    {
        auto& Spell=Spells[I];
        auto* Body=Spell.Body.Get();
        auto* Tail=Spell.Tail.Get();
        const double Now=GetWorld()->GetTimeSeconds();
        if(Body && Tail && Now<Spell.Expiry)
        {
            const FVector Start=Body->GetComponentLocation();
            const FVector Step=Spell.Velocity*Dt;
            FCollisionQueryParams Check(SCENE_QUERY_STAT(EnemySpell),false,Spell.Source.Get());
            FHitResult Hit;
            if(!GetWorld()->SweepSingleByChannel(Hit,Start,Start+Step,FQuat::Identity,ECC_Pawn,
                FCollisionShape::MakeSphere(Spell.Angel?8.f:13.f),Check))
            {
                Body->SetWorldLocation(Start+Step);
                const FVector Dir=Spell.Velocity.GetSafeNormal();
                Tail->SetWorldLocation(Start+Step-Dir*46);
                Tail->SetWorldScale3D(FVector(.94,.07,.07)*(1+.16*FMath::Sin(Now*33)));
                continue;
            }
            auto* Victim=Cast<APawn>(Hit.GetActor());
            const bool Opponent=Victim && Victim->ActorHasTag(TEXT("Enemy")) &&
                Victim->ActorHasTag(Spell.Angel?TEXT("Demon"):TEXT("Angel"));
            if(Victim && (Victim->IsPlayerControlled() || Opponent))
            {
                auto* Source=Spell.Source.Get();
                UGameplayStatics::ApplyDamage(Victim,Spell.Damage,Source?Source->GetController():nullptr,Source,UDamageType::StaticClass());
            }
            if(auto* FX=Spell.Angel?AngelHitFX.Get():DemonHitFX.Get())
                UNiagaraFunctionLibrary::SpawnSystemAtLocation(this,FX,Hit.ImpactPoint,Hit.ImpactNormal.Rotation());
#if WITH_EDITOR
            if(FParse::Param(FCommandLine::Get(),TEXT("FactionReview")))
                UE_LOG(LogTemp,Display,TEXT("SPELL angel=%d impact=%s"),Spell.Angel,*GetNameSafe(Hit.GetActor()));
#endif
        }
        if(Body)Body->DestroyComponent();
        if(Tail)Tail->DestroyComponent();
        Spells.RemoveAtSwap(I);
    }
}
