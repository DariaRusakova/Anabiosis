#include "ElementalWeaponComponent.h"
#include "ElementalFirstPersonCharacter.h"
#include "VisualPolish/VisualPolish.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SphereComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "UObject/StructOnScope.h"

void UElementalWeaponComponent::RequestSlot(int32 Slot)
{
    StopFire();
    if(!Character)return;
    if(auto* Equip=Character->FindFunction(TEXT("EquipWeapon")))
    {
        FStructOnScope Args(Equip);
        if(auto* Number=FindFProperty<FIntProperty>(Equip,TEXT("NewSlot")))
        {
            Number->SetPropertyValue_InContainer(Args.GetStructMemory(),Slot);
            Character->ProcessEvent(Equip,Args.GetStructMemory());
        }
    }
}

void UElementalWeaponComponent::SyncWeapon()
{
    // EquipWeapon owns inventory, reload state and slot keys. Reuse the two
    // authored hand poses without treating firearms as elemental upgrades.
    auto* Prop=FindFProperty<FObjectProperty>(Character->GetClass(),TEXT("CurrentWeapon"));
    auto* Gun=Prop?Cast<AActor>(Prop->GetObjectPropertyValue_InContainer(Character)):nullptr;
    if(!IsValid(Gun))
    {
        if(ActiveGun.IsValid() || GunNumber)
        {
            StopFire();
            ActiveGun.Reset();
            GameplayMuzzle.Reset();
            GunNumber=0;
            WeaponMesh->SetVisibility(false);
        }
        return;
    }
    if(ActiveGun.Get()==Gun)return;
    const FString Name=Gun->GetClass()->GetName();
    const int32 Number=Name==TEXT("BP_Rifle_C")?1:Name==TEXT("BP_Pistol_C")?2:Name==TEXT("BP_weponFireGun_C")?3:Name==TEXT("BP_weponWaterGun_C")?4:0;
    if(!Number)return;
    bEquip=GunNumber && GunNumber!=Number;
    if(GunNumber)StopFire();
    // One paid pulse every 150 ms. Each pulse launches two independent particles.
    if(Number==3)
        if(auto* Interval=FindFProperty<FNumericProperty>(Gun->GetClass(),TEXT("FireInterval"));Interval && Interval->IsFloatingPoint())
            Interval->SetFloatingPointPropertyValue(Interval->ContainerPtrToValuePtr<void>(Gun),.15);
    GunNumber=Number;
    ActiveGun=Gun;
    Gun->SetActorHiddenInGame(true);
    Gun->SetActorEnableCollision(false);
    GameplayMuzzle.Reset();
    if(auto* Arrow=FindFProperty<FObjectProperty>(Gun->GetClass(),TEXT("ArrowFire")))
        GameplayMuzzle=Cast<USceneComponent>(Arrow->GetObjectPropertyValue_InContainer(Gun));
    QueuedWeapon=(Number-1)%2;
    LastEmission=-10;
    WeaponMesh->SetVisibility(true);
    WeaponMesh->SetHiddenInGame(false);
    if(!bEquip)ApplyWeapon();
#if WITH_EDITOR
    UE_LOG(LogTemp,Display,TEXT("ARMORY slot=%d %s muzzle=%d"),Number,*Name,GameplayMuzzle.IsValid());
#endif
}

void UElementalWeaponComponent::RoundSpawned(AActor* Round,bool Rifle)
{
    const int32 Id=Rifle?0:1;
    if(!WeaponRoot || GunNumber!=Id+1)return;
    const FVector Start=Rifle?FVector(61,0,2):FVector(32,0,5);
    FlashMesh->SetStaticMesh(FlashModels[Id]);
    FlashMesh->SetRelativeLocationAndRotation(Start,FRotator(0,0,FMath::FRandRange(0.f,360.f)));
    FlashMesh->SetVisibility(true);
    FlashLight->SetRelativeLocation(Start+FVector(5,0,0));
    FlashLight->SetLightColor(Rifle?FLinearColor(1,.22,.025):FLinearColor(.12,.6,1));
    LastEmission=GetWorld()->GetTimeSeconds();
#if WITH_EDITOR
    if(FParse::Param(FCommandLine::Get(),TEXT("ShotReview")))
        UE_LOG(LogTemp,Display,TEXT("ARMORY flash %d"),GunNumber);
#endif
    // Suppress the oversized legacy jacket until construction finishes.
    Round->SetActorHiddenInGame(true);
    Round->OnDestroyed.AddUniqueDynamic(this,&UElementalWeaponComponent::RoundEnded);
    TWeakObjectPtr<AActor> Bullet=Round;
    GetWorld()->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this,[this,Bullet,Id]()
    {
        if(!Bullet.IsValid() || !Bullet->GetRootComponent())return;
        if(auto* Jacket=Bullet->FindComponentByClass<UStaticMeshComponent>())
            Jacket->SetWorldScale3D(FVector(.35));
        Bullet->SetActorHiddenInGame(false);
        auto* Trail=NewObject<UStaticMeshComponent>(Bullet.Get());
        Trail->SetStaticMesh(TrailModels[Id]);
        Trail->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Trail->SetCanEverAffectNavigation(false);
        Trail->SetCastShadow(false);
        Trail->SetupAttachment(Bullet->GetRootComponent());
        Trail->SetUsingAbsoluteScale(true);
        Trail->RegisterComponent();
        if(auto* Movement=Bullet->FindComponentByClass<UProjectileMovementComponent>())
            Trail->SetWorldRotation(Movement->Velocity.Rotation());
    }));
}

void UElementalWeaponComponent::RoundEnded(AActor* Round)
{
    if(!VisualDirector.IsValid() || !Round || Round->GetGameTimeSinceCreation()>3)return;
    const auto* Sphere=Round->FindComponentByClass<USphereComponent>();
    const FVector End=Sphere?Sphere->GetComponentLocation():Round->GetActorLocation();
    const FVector Axis=Round->GetActorForwardVector();
    FCollisionQueryParams Params(SCENE_QUERY_STAT(RoundContact),true,Character);
    Params.AddIgnoredActor(Round);
    FHitResult Hit;
    // A blocking sweep can call BP DestroyActor before the movement component
    // commits its final transform. Recheck that last step at the round's speed.
    const auto* Movement=Round->FindComponentByClass<UProjectileMovementComponent>();
    const double Step=Movement?Movement->MaxSpeed*GetWorld()->GetDeltaSeconds():0;
    const double Radius=Sphere?Sphere->GetScaledSphereRadius():2;
    const FVector Begin=End-Axis*(Radius+3);
    const FVector Finish=End+Axis*(Step+Radius+3);
    if(!GetWorld()->LineTraceSingleByChannel(Hit,Begin,Finish,ECC_Visibility,Params)
        && !GetWorld()->SweepSingleByChannel(Hit,Begin,Finish,FQuat::Identity,ECC_Visibility,FCollisionShape::MakeSphere(Radius),Params))
    {
#if WITH_EDITOR
        if(FParse::Param(FCommandLine::Get(),TEXT("ShotReview")))
            UE_LOG(LogTemp,Display,TEXT("ARMORY no contact %s %s radius=%.1f"),*End.ToString(),*Axis.ToString(),Radius);
#endif
        return;
    }
    auto* FX=Round->GetClass()->GetName()==TEXT("BP_RifleRound_C")?VisualDirector->DemonHitFX.Get():VisualDirector->AngelHitFX.Get();
#if WITH_EDITOR
    if(FParse::Param(FCommandLine::Get(),TEXT("ShotReview")))
        UE_LOG(LogTemp,Display,TEXT("ARMORY impact %s fx=%d"),*Round->GetName(),FX!=nullptr);
#endif
    if(FX)UNiagaraFunctionLibrary::SpawnSystemAtLocation(GetWorld(),FX,Hit.ImpactPoint+Hit.ImpactNormal*2,Hit.ImpactNormal.Rotation());
}
