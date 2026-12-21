#include "ElementalWeaponDefinition.h"
#include "Materials/MaterialInterface.h"
#include "ElementalWeaponComponent.h"
#include "ElementalFirstPersonCharacter.h"
#include "VisualPolish/VisualPolish.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SphereComponent.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "Engine/World.h"

void UElementalWeaponComponent::LimitFlameTravel(float Dt)
{
 // Run before projectile physics. Clamp the final sweep even on a long frame.
 if(Dt<=0)return;
 for(int32 I=FlameShots.Num()-1;I>=0;--I)
 {
  const auto& Shot=FlameShots[I];
  auto* Move=Shot.Movement.Get();
  if(!Move || !Move->UpdatedComponent || !Move->IsActive())
  {
   FlameShots.RemoveAtSwap(I);
   continue;
  }
  const double Left=Shot.Range-FVector::Distance(Shot.Origin,Move->UpdatedComponent->GetComponentLocation());
  if(Left<=.1)
  {
#if WITH_EDITOR
   if(FParse::Param(FCommandLine::Get(),TEXT("ShotReview")))
    UE_LOG(LogTemp,Display,TEXT("JET expired travel=%.2f cm"),Shot.Range-Left);
#endif
   Move->GetOwner()->Destroy();
   FlameShots.RemoveAtSwap(I);
  }
  else Move->Velocity=Move->Velocity.GetClampedToMaxSize(Left/Dt);
 }
}

void UElementalWeaponComponent::LaunchParticle(AActor* Shot, USphereComponent* Sphere,
 UProjectileMovementComponent* Movement,bool Water,FVector Axis)
{
 const float Speed=Movement->InitialSpeed>0 ? Movement->InitialSpeed : Movement->Velocity.Size();
 if(Speed<1 || Axis.IsNearlyZero())return;
 // Replace the old rectangular spread, rather than adding a second random rotation.
 const FVector Direction=FMath::VRandCone(Axis,FMath::DegreesToRadians(Water?.75f:50.f));
 Movement->Velocity=Direction*Speed;
 Movement->UpdateComponentVelocity();
 Sphere->OnComponentHit.AddUniqueDynamic(this,&UElementalWeaponComponent::ParticleHit);
 if(Water)
 {
  Shot->Tags.AddUnique(TEXT("WaterStreamParticle"));
  Drops.Add({Sphere,Movement,Sphere->GetComponentLocation(),FMath::FRandRange(0.f,6.283f),Sphere->GetComponentLocation(),Direction});
  Shot->OnDestroyed.AddUniqueDynamic(this,&UElementalWeaponComponent::WaterParticleEnded);
 }
 else
 {
  const float Range=Character->WeaponLoadout[0]->StreamRange;
  Movement->AddTickPrerequisiteComponent(this);
  FlameShots.Add({Movement,Sphere->GetComponentLocation(),Range});
  Shot->SetLifeSpan(Range/Speed+.1f);
 }
#if WITH_EDITOR
 if(FParse::Param(FCommandLine::Get(),TEXT("ShotReview")))
  UE_LOG(LogTemp,Display,TEXT("JET water=%d angle=%.2f speed=%.1f"),Water,FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(Axis.Dot(Direction),-1.,1.))),Speed);
#endif
}

void UElementalWeaponComponent::ParticleHit(UPrimitiveComponent* Self,AActor* Other,UPrimitiveComponent* Surface,
 FVector Impulse,const FHitResult& Hit)
{
 if(!VisualDirector.IsValid() || !Self || !Self->GetOwner() || Other==Character)return;
 const bool Water=Self->GetOwner()->ActorHasTag(TEXT("WaterStreamParticle"));
 if(!Water)
 {
  VisualDirector->WeaponImpact(Hit.ImpactPoint,Hit.ImpactNormal,false);
  return;
 }
 Self->GetOwner()->OnDestroyed.RemoveDynamic(this,&UElementalWeaponComponent::WaterParticleEnded);
 EmitSpray(Hit);
}

void UElementalWeaponComponent::WaterParticleEnded(AActor* Shot)
{
 // Blueprint can destroy the projectile in NotifyHit before OnComponentHit is broadcast.
 // Verify its final segment, never emit on a plain lifetime expiry in open space.
 for(const auto& Drop:Drops)
 {
  // OnDestroyed may run after the actor and collider have been marked for destruction.
  const USphereComponent* Sphere=Drop.Sphere.Get(true);
  if(!Sphere || Sphere->GetOwner()!=Shot)continue;
  FCollisionQueryParams Params(SCENE_QUERY_STAT(WaterParticleContact),false,Character);
  Params.AddIgnoredActor(Shot);
  FHitResult Impact;
  const FVector End=Sphere->GetComponentLocation();
  const float Radius=Sphere->GetScaledSphereRadius();
  // The movement sweep can stop just shy of contact. A line through the
  // collider also handles Blueprint contacts routed through overlap.
  const FVector Start=Drop.Previous-Drop.Direction*3;
  const auto Shape=FCollisionShape::MakeSphere(FMath::Max(Radius-.5f,.1f));
  const FCollisionResponseParams Responses(Sphere->GetCollisionResponseToChannels());
  const bool Swept=GetWorld()->SweepSingleByChannel(Impact,Start,End+Drop.Direction*2,
     FQuat::Identity,Sphere->GetCollisionObjectType(),Shape,Params,Responses)
     && !Impact.bStartPenetrating;
  Params.bTraceComplex=true;
  if(Swept || (GetWorld()->LineTraceSingleByChannel(Impact,Start,
     End+Drop.Direction*(Radius+5),ECC_Visibility,Params) && !Impact.bStartPenetrating))
  {
#if WITH_EDITOR
   if(FParse::Param(FCommandLine::Get(),TEXT("ShotReview")))
    UE_LOG(LogTemp,Display,TEXT("JET recovered water contact %s"),*Impact.ImpactPoint.ToString());
#endif
   EmitSpray(Impact);
  }
  break;
 }
}

void UElementalWeaponComponent::EmitSpray(const FHitResult& Hit)
{
 if(!VisualDirector.IsValid())return;
 // A colliding parent emits a short-lived spray along the actual surface normal.
 // Children are cosmetic. The projectile Blueprint alone applies damage.
 const FVector N=Hit.ImpactNormal.GetSafeNormal();
 // Throttle Niagara bursts only. Paired drops can land on different surfaces.
 if(!Cast<APawn>(Hit.GetActor()))VisualDirector->WaterImpact(Hit.ImpactPoint,N);
 const float Now=GetWorld()->GetTimeSeconds();
 if(Now-LastSpray<.065f)return;
 LastSpray=Now;
 if(VisualDirector->WaterFX)
  UNiagaraFunctionLibrary::SpawnSystemAtLocation(GetWorld(),VisualDirector->WaterFX,
   Hit.ImpactPoint+N*2,FRotationMatrix::MakeFromZ(N).Rotator());
#if WITH_EDITOR
 if(FParse::Param(FCommandLine::Get(),TEXT("ShotReview")))
  UE_LOG(LogTemp,Display,TEXT("JET splash %s"),*Hit.ImpactPoint.ToString());
#endif
}

void UElementalWeaponComponent::UpdateWaterParticles()
{
 if(Drops.IsEmpty() && (!WaterInstances || !WaterInstances->GetInstanceCount()))return;
 if(!WaterInstances)
 {
  WaterInstances=NewObject<UInstancedStaticMeshComponent>(Character,TEXT("WaterParticles"));
  Character->AddInstanceComponent(WaterInstances);
  WaterInstances->SetStaticMesh(StreamShape);
  WaterInstances->SetMaterial(0,Character->WeaponLoadout[1]->StreamMaterial);
  WaterInstances->SetCollisionEnabled(ECollisionEnabled::NoCollision);
  WaterInstances->SetCanEverAffectNavigation(false);
  WaterInstances->SetCastShadow(false);
  WaterInstances->SetReceivesDecals(false);
  WaterInstances->RegisterComponent();
 }
 // Sample the moving gameplay colliders, including their gravity and travel time.
 // Short overlapping heads leave a trail that keeps moving after trigger release.
 TArray<FTransform> Transforms;
 Transforms.Reserve(Drops.Num()*3);
 Drops.RemoveAll([](const FWaterDrop& D){return !D.Sphere.IsValid() || !D.Movement.IsValid();});
 for(FWaterDrop& Drop:Drops)
 {
  // Keep the last live segment until Blueprint destroys a stopped drop.
  if(!Drop.Movement->IsActive() || !Drop.Movement->UpdatedComponent)continue;
  const FVector Pos=Drop.Sphere->GetComponentLocation();
  const FVector V=Drop.Movement->Velocity;
  Drop.Previous=Pos;
  if(!V.IsNearlyZero())Drop.Direction=V.GetSafeNormal();
  const float Distance=FVector::Distance(Pos,Drop.Origin);
  const float Length=FMath::Min(Distance,FMath::Clamp(float(V.Size())*.075f,16.f,82.f));
  if(Length<.5f)continue;
  const FVector Dir=V.GetSafeNormal();
  const FQuat R=FRotationMatrix::MakeFromZ(Dir).ToQuat();
  const float Width=3.6f+.45f*FMath::Sin(Drop.Phase);
  Transforms.Emplace(R,Pos-Dir*Length*.5,FVector(Width,Width,Length)*.01);
  for(int I=0;I<2;I++)
  {
   const double Angle=Drop.Phase+I*2.7;
   const FVector Side=R.RotateVector(FVector(FMath::Cos(Angle),FMath::Sin(Angle),0));
   Transforms.Emplace(R,Pos-Dir*Length*(I?.7:.28)+Side*(1.4+FMath::Min(Distance*.013,7.)),
    FVector(.008,.008,.043));
  }
 }
 if(WaterInstances->GetInstanceCount()!=Transforms.Num())
 {
  WaterInstances->ClearInstances();
  if(Transforms.Num())WaterInstances->AddInstances(Transforms,false,true,false);
 }
 else if(Transforms.Num())WaterInstances->BatchUpdateInstancesTransforms(0,Transforms,true,true,true);
}
