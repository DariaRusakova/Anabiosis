#include "VisualPolish.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/DecalComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "Kismet/GameplayStatics.h"

void AVisualPolishDirector::UpdateGroundFire()
{
 if(!GroundFireFX)return;
 const auto* Camera=UGameplayStatics::GetPlayerCameraManager(this,0);
 if(!Camera)return;
 const FVector Eye=Camera->GetCameraLocation();
 const float Time=GetWorld()->GetTimeSeconds();
 // One visual per burning patch, even if several projectiles refreshed it.
 for(auto& Patch:Burning)Patch.Sources.RemoveAll([](const auto& Source){return !Source.IsValid();});
 // Reserve dynamic lights for nearby fires, independent of the number of damage actors.
 Burning.Sort([Eye](const FGroundPatch& A,const FGroundPatch& B)
 {return FVector::DistSquared(A.Center,Eye)>FVector::DistSquared(B.Center,Eye);});
 int32 Lights=0;
 for(int32 I=Burning.Num()-1;I>=0;--I)
 {
  auto& Patch=Burning[I];
  const double Distance=FVector::DistSquared(Patch.Center,Eye);
  if(Patch.Sources.IsEmpty() || Distance>FMath::Square(3700.))
  {
   if(Patch.Flame.IsValid())Patch.Flame->Deactivate();
   if(Patch.Glow.IsValid())Patch.Glow->DestroyComponent();
   if(Patch.Sources.IsEmpty())Burning.RemoveAtSwap(I);
   continue;
  }
  if(!Patch.Flame.IsValid() || !Patch.Flame->IsActive())
  {
   Patch.Flame=UNiagaraFunctionLibrary::SpawnSystemAtLocation(GetWorld(),GroundFireFX,Patch.Center+FVector(0,0,8),
    FRotator::ZeroRotator,FVector::OneVector,true,true,ENCPoolMethod::None,false);
  }
  if(Distance<FMath::Square(1250.) && Lights++<6)
  {
   if(!Patch.Glow.IsValid())
   {
    auto* Light=NewObject<UPointLightComponent>(this);
    Light->SetMobility(EComponentMobility::Movable);
    Light->SetCastShadows(false);
    Light->SetLightColor(FLinearColor(1,.21,.025));
    Light->SetAttenuationRadius(210);
    Light->SetWorldLocation(Patch.Center+FVector(0,0,47));
    Light->RegisterComponent();
    Patch.Glow=Light;
   }
   const float Phase=Time*12+Patch.Center.X*.03;
   // Direct test maps use auto exposure instead of the main level's fixed EV.
   const float Intensity=bEffectsOnly ? 680.f : 12000.f;
   Patch.Glow->SetIntensity(Intensity*(1.f+.18f*FMath::Sin(Phase)+.09f*FMath::Sin(Phase*1.73f)));
  }
  else if(Patch.Glow.IsValid())Patch.Glow->DestroyComponent();
 }
}

void AVisualPolishDirector::RegisterGroundFire(AActor* Source)
{
 if(!IsValid(Source))return;
 // Retire the damage volume too, even on maps without the Niagara asset.
 Source->SetLifeSpan(2.5f);
 if(!GroundFireFX)return;
 FVector Point=Source->GetActorLocation();
 TInlineComponentArray<UDecalComponent*> Decals(Source);
 for(auto* Decal:Decals)
 {
  Point=Decal->GetComponentLocation();
  Decal->SetVisibility(false);
 }
 TInlineComponentArray<UStaticMeshComponent*> Meshes(Source);
 for(auto* Mesh:Meshes)Mesh->SetVisibility(false);
 FCollisionQueryParams Query(SCENE_QUERY_STAT(FireFloor),false,Source);
 Query.AddIgnoredActor(UGameplayStatics::GetPlayerPawn(this,0));
 FHitResult Floor;
 if(GetWorld()->LineTraceSingleByChannel(Floor,Point+FVector(0,0,34),Point-FVector(0,0,95),ECC_Visibility,Query))
  Point=Floor.ImpactPoint;
#if WITH_EDITOR
 if(FParse::Param(FCommandLine::Get(),TEXT("GroundFireReview")))
  UE_LOG(LogTemp,Display,TEXT("BURN source %s surface %s lifetime %.2f"),*Source->GetActorLocation().ToString(),*Point.ToString(),Source->GetLifeSpan());
#endif
 for(auto& Patch:Burning)
 {
  if(FVector::DistSquared(Patch.Center,Point)<FMath::Square(62.))
  {
   Patch.Sources.AddUnique(Source);
   return;
  }
 }
 auto& Patch=Burning.AddDefaulted_GetRef();
 Patch.Center=Point;
 Patch.Sources.Add(Source);
}
