#include "VisualPolish.h"
#include "SanctuaryAudio.h"
#include "ElementalWeapons/ElementalFirstPersonCharacter.h"
#include "ElementalWeapons/ElementalWeaponComponent.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SphereComponent.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "Components/DecalComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "EngineUtils.h"
#include "IslandArt.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "UObject/UnrealType.h"
#include "UObject/Stack.h"
#include "Engine/BlueprintGeneratedClass.h"

namespace
{
float ReadHealth(AActor* Actor)
{
 TArray<UObject*> Sources;
 TArray<UActorComponent*> Components; Actor->GetComponents(Components);
 for (UActorComponent* C:Components) Sources.Add(C);
 Sources.Add(Actor);
 for (UObject* Obj:Sources)
  for (TFieldIterator<FProperty> It(Obj->GetClass());It;++It)
  {
   FString Name=It->GetName().ToLower();
   if (!(Name==TEXT("health") || Name.StartsWith(TEXT("health_")) || Name.StartsWith(TEXT("currenthealth")) || Name.StartsWith(TEXT("current_health")))) continue;
   if (FNumericProperty* P=CastField<FNumericProperty>(*It))
   {
    const void* Value=P->ContainerPtrToValuePtr<void>(Obj);
    return P->IsFloatingPoint() ? P->GetFloatingPointPropertyValue(Value) : static_cast<float>(P->GetSignedIntPropertyValue(Value));
   }
  }
 return -1;
}
void Burst(UWorld* World,UNiagaraSystem* FX,FVector Location,FVector Normal=FVector::UpVector)
{
 if (!World || !FX || World->GetNetMode()==NM_DedicatedServer) return;
 if (UNiagaraComponent* C=UNiagaraFunctionLibrary::SpawnSystemAtLocation(World,FX,Location,Normal.Rotation()))
  C->SetAutoDestroy(true);
}
}
void UEnemyVisualComponent::BeginPlay()
{
 Super::BeginPlay();
 SetupVariant();
 if(Form==3 || Form==7)return;
 PreviousHealth=ReadHealth(GetOwner());
 GetOwner()->OnTakeAnyDamage.AddDynamic(this,&UEnemyVisualComponent::Damaged);
 GetOwner()->OnDestroyed.AddDynamic(this,&UEnemyVisualComponent::Destroyed);
}
void UEnemyVisualComponent::EndPlay(const EEndPlayReason::Type Reason)
{
 if(Reason==EEndPlayReason::Destroyed) PlayDeath();
 GetOwner()->OnTakeAnyDamage.RemoveDynamic(this,&UEnemyVisualComponent::Damaged);
 GetOwner()->OnDestroyed.RemoveDynamic(this,&UEnemyVisualComponent::Destroyed);
 Super::EndPlay(Reason);
}
void UEnemyVisualComponent::Damaged(AActor*,float Damage,const UDamageType*,AController*,AActor*)
{
 if(Damage>0) PlayHit(GetOwner()->GetActorLocation()+FVector(0,0,35));
}
void UEnemyVisualComponent::Destroyed(AActor*) {PlayDeath();}
void UEnemyVisualComponent::PlayHit(FVector Location)
{
 if(Dead || GetWorld()->GetTimeSeconds()-LastHitTime<.08f) return;
 ++HitCount; LastHitTime=GetWorld()->GetTimeSeconds(); Flash=.18f;
 const bool Holy=Style==EEnemyVisualStyle::Angel || Style==EEnemyVisualStyle::FlyingAngel;
 const FVector SoundPos=GetOwner()->GetActorLocation();
 USanctuaryAudio::Play(GetWorld(),Holy?TEXT("AngelHit"):TEXT("DemonHit"),.13f,&SoundPos);
 ShowImpact(Location);
}
void UEnemyVisualComponent::PlayDeath()
{
 if(Dead) return; Dead=true; ++DeathCount;
 const bool Holy=Style==EEnemyVisualStyle::Angel || Style==EEnemyVisualStyle::FlyingAngel;
 const FVector SoundPos=GetOwner()->GetActorLocation();
 USanctuaryAudio::Play(GetWorld(),Holy?TEXT("AngelDeath"):TEXT("DemonDeath"),.32f,&SoundPos);
 Burst(GetWorld(),DeathFX,GetOwner()->GetActorLocation()+FVector(0,0,25));
}
void UEnemyVisualComponent::TickComponent(float Dt,ELevelTick Type,FActorComponentTickFunction* Fn)
{
 Super::TickComponent(Dt,Type,Fn);
 const float Health=ReadHealth(GetOwner());
 if(Health>=0 && PreviousHealth>=0 && Health<PreviousHealth)
 {
  if(Health<=0) PlayDeath(); else PlayHit(GetOwner()->GetActorLocation()+FVector(0,0,35));
 }
 PreviousHealth=Health;
 Flash=FMath::Max(0.f,Flash-Dt);
 UpdateVariant(Dt);
}
AVisualPuddle::AVisualPuddle()
{
 Decal=CreateDefaultSubobject<UDecalComponent>(TEXT("WaterDecal")); RootComponent=Decal;
 Decal->DecalSize=FVector(36,82,82);
 InitialLifeSpan=5.f;
}
AVisualPolishDirector::AVisualPolishDirector()
{
 static ConstructorHelpers::FClassFinder<ACharacter> GateDemon(TEXT("/Game/VisualPolish/BP_EnemyDemonNormal"));
 GateDemonClass=GateDemon.Class;
 static ConstructorHelpers::FClassFinder<ACharacter> GateAngel(TEXT("/Game/VisualPolish/BP_EnemyAngelNormal"));
 static ConstructorHelpers::FClassFinder<ACharacter> FastDemon(TEXT("/Game/VisualPolish/BP_EnemyDemonFast"));
 static ConstructorHelpers::FClassFinder<ACharacter> FlyingAngel(TEXT("/Game/Enemy/BP_FlyingAngel"));
 GateAngelClass=GateAngel.Class;
 GateFastDemonClass=FastDemon.Class;
 GateFlyingAngelClass=FlyingAngel.Class;
 // Maps without placed VFX still need hard references for cooking and direct PIE.
 static ConstructorHelpers::FObjectFinder<UNiagaraSystem> Fire(TEXT("/Game/VisualPolish/NS_FlameStream.NS_FlameStream"));
 static ConstructorHelpers::FObjectFinder<UNiagaraSystem> Splash(TEXT("/Game/VisualPolish/NS_WaterSplash.NS_WaterSplash"));
 static ConstructorHelpers::FObjectFinder<UNiagaraSystem> Sparks(TEXT("/Game/VisualPolish/NS_DemonHit.NS_DemonHit"));
 static ConstructorHelpers::FObjectFinder<UMaterialInterface> Pool(TEXT("/Game/VisualPolish/M_WaterPuddle.M_WaterPuddle"));
 static ConstructorHelpers::FObjectFinder<UNiagaraSystem> Ground(TEXT("/Game/VisualPolish/NS_GroundFire.NS_GroundFire"));
 GroundFireFX=Ground.Object;
 FlameFX=Fire.Object; WaterFX=Splash.Object; DemonHitFX=Sparks.Object; PuddleMaterial=Pool.Object;
 static ConstructorHelpers::FObjectFinder<UMaterialInterface> Sky(TEXT("/Game/VisualPolish/M_IslandSky.M_IslandSky"));
 static ConstructorHelpers::FObjectFinder<UMaterialInterface> Sigil(TEXT("/Game/VisualPolish/M_DemonSigil.M_DemonSigil"));
 static ConstructorHelpers::FObjectFinder<UStaticMesh> Plane(TEXT("/Engine/BasicShapes/Plane.Plane"));
 static ConstructorHelpers::FClassFinder<ACharacter> Winged(TEXT("/Game/Enemy/BP_FlyingDemon"));
 static ConstructorHelpers::FObjectFinder<UMaterialInterface> Halo(TEXT("/Game/VisualPolish/M_AngelSigil"));
 static ConstructorHelpers::FObjectFinder<UMaterialInterface> Gold(TEXT("/Game/VisualPolish/M_SpellDawn"));
 static ConstructorHelpers::FObjectFinder<UMaterialInterface> Red(TEXT("/Game/VisualPolish/M_SpellCinder"));
 static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereMesh(TEXT("/Engine/BasicShapes/Sphere"));
 static ConstructorHelpers::FClassFinder<ACharacter> Herald(TEXT("/Game/VisualPolish/BP_EnemyAngelFlying"));
 static ConstructorHelpers::FObjectFinder<UStaticMesh> Stone(TEXT("/Game/VisualPolish/Eclipse/SM_Keystone"));
 LessonStone=Stone.Object;
 HeraldAngel=Herald.Class;
 WingedDemon=Winged.Class;
 AngelSigil=Halo.Object;
 SpellGold=Gold.Object;
 SpellRed=Red.Object;
 SpellShape=SphereMesh.Object;
 SkyMaterial=Sky.Object;SigilMaterial=Sigil.Object;SigilPlane=Plane.Object;
 PrimaryActorTick.bCanEverTick=true; PrimaryActorTick.TickInterval=0; // Movement, sigils and swept spell flight follow the render frame.
 RootComponent=CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}
AVisualPolishDirector* AVisualPolishDirector::ForEffects(UWorld* World)
{
 if(!World || !World->IsGameWorld())return nullptr;
 for(TActorIterator<AVisualPolishDirector> It(World);It;++It)return *It;

 // Share one transient instance between local players and across respawns.
 FActorSpawnParameters Params;
 Params.ObjectFlags|=RF_Transient;
 Params.bDeferConstruction=true;
 Params.OverrideLevel=World->PersistentLevel;
 auto* FX=World->SpawnActor<AVisualPolishDirector>(Params);
 if(FX)
 {
  FX->bEffectsOnly=true;
  FX->FinishSpawning(FTransform::Identity);
 }
 return FX;
}

void AVisualPolishDirector::BeginPlay()
{
 Super::BeginPlay();
 // A saved level can override constructor defaults with empty asset references.
 // BP_FirstPersonCharacter clears PuddleMaterial during its own BeginPlay.
 // Restore the native default once all placed actors have initialized.
 GetWorldTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this,[this]()
 {
  if(!PuddleMaterial)PuddleMaterial=GetDefault<AVisualPolishDirector>()->PuddleMaterial;
 }));
 if(!WaterFX)WaterFX=LoadObject<UNiagaraSystem>(nullptr,TEXT("/Game/VisualPolish/NS_WaterSplash.NS_WaterSplash"));
 if(!FlameFX)FlameFX=LoadObject<UNiagaraSystem>(nullptr,TEXT("/Game/VisualPolish/NS_FlameStream.NS_FlameStream"));
 if(!AngelHitFX)AngelHitFX=LoadObject<UNiagaraSystem>(nullptr,TEXT("/Game/VisualPolish/NS_AngelHit.NS_AngelHit"));
 if(!bEffectsOnly){SetupAtmosphere();SetupRepair();SetupAdventure();}
 for(TActorIterator<AActor> It(GetWorld());It;++It)
 {
  if(!It->IsA<AIslandAdvisor>() && It->GetClass()->GetFName()!=TEXT("BP_QuestDemon_C"))continue;
  auto* Figure=NewObject<UEnemyVisualComponent>(*It);
  It->AddInstanceComponent(Figure);
  Figure->RegisterComponent();
 }
 GameplaySpawnHandle=GetWorld()->AddOnActorSpawnedHandler(FOnActorSpawned::FDelegate::CreateWeakLambda(this,[this](AActor* Actor)
 {
  const FString Path=Actor->GetClass()->GetPathName();
  if(Path.StartsWith(TEXT("/Game/Enemy/BP_EnemyOrb")))
  {
   // Ranged combat is simulated by the director, including the flight and hit.
   Actor->SetActorHiddenInGame(true);
   Actor->SetActorEnableCollision(false);
   Actor->SetLifeSpan(.001f);
   return;
  }
  if(Path.StartsWith(TEXT("/Game/FirstPersonFire/BP_FloorFire")))
  {
   TWeakObjectPtr<AActor> Source=Actor;
   GetWorldTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this,[this,Source]()
   {RegisterGroundFire(Source.Get());}));
   return;
  }
  if(bEffectsOnly && Path.StartsWith(TEXT("/Game/FirstPersonFire/BP_FloorWater")))
   Actor->SetActorHiddenInGame(true);
  const bool Rifle=Path.EndsWith(TEXT("/BP_RifleRound.BP_RifleRound_C"));
  if(Rifle || Path.EndsWith(TEXT("/BP_PistolRound.BP_PistolRound_C")))
  {
   USanctuaryAudio::Play(GetWorld(),Rifle?TEXT("Rifle"):TEXT("Pistol"),Rifle?.45f:.62f);
   if(auto* Shooter=Cast<AElementalFirstPersonCharacter>(UGameplayStatics::GetPlayerCharacter(this,0)))
    Shooter->ElementalWeapons->RoundSpawned(Actor,Rifle);
   return;
  }
  if(!Path.StartsWith(TEXT("/Game/FirstPersonFire/BP_BulletFire")) && !Path.StartsWith(TEXT("/Game/FirstPersonFire/BP_BulletWater")))return;
  const bool Water=Path.Contains(TEXT("BP_BulletWater"));
  auto* Hero=Cast<AElementalFirstPersonCharacter>(UGameplayStatics::GetPlayerCharacter(this,0));
  TWeakObjectPtr<UElementalWeaponComponent> Gun=Hero?Hero->ElementalWeapons.Get():nullptr;
  // The magazine owns timing and ammo. Restore the second projectile of each
  // elemental pulse without recursively firing the gun or paying for two pulses.
  if(Gun.IsValid() && !Gun->SpawningPair && Gun->bGameplayFiring &&
     Gun->GunNumber==(Water?4:3) && Gun->GameplayMuzzle.IsValid())
  {
   TGuardValue<bool> PairGuard(Gun->SpawningPair,true);
   FActorSpawnParameters Params;
   Params.Owner=Actor->GetOwner();
   Params.Instigator=Actor->GetInstigator();
   Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
   GetWorld()->SpawnActor<AActor>(Actor->GetClass(),Gun->GameplayMuzzle->GetComponentLocation(),Gun->ShotAxis.Rotation(),Params);
  }
  if(Gun.IsValid() && !Gun->SpawningPair)USanctuaryAudio::Play(GetWorld(),Water?TEXT("Water"):TEXT("Flame"),Water?.32f:.22f);
  if(Gun.IsValid())Gun->LastEmission=GetWorld()->GetTimeSeconds();
  const FVector Axis=Gun.IsValid()?Gun->ShotAxis:FVector::ZeroVector;
  const TOptional<FVector> Muzzle=Gun.IsValid() && Gun->GameplayMuzzle.IsValid()
   ? TOptional<FVector>(Gun->GameplayMuzzle->GetComponentLocation()) : TOptional<FVector>();
  // Deferred Blueprint spawns have not constructed their SCS components yet.
  TWeakObjectPtr<AActor> Projectile=Actor;
  GetWorldTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this,[this,Projectile,Gun,Axis,Water,Muzzle]()
  {
   if(!Projectile.IsValid())return;
   ConfigureProjectile(Projectile.Get());
   auto* Sphere=Projectile->FindComponentByClass<USphereComponent>();
   auto* Move=Projectile->FindComponentByClass<UProjectileMovementComponent>();
   // Undo any first tick on the legacy scene root before the first swept move.
   if(Sphere && Muzzle.IsSet() && !Axis.IsNearlyZero())
    Sphere->SetWorldLocation(Muzzle.GetValue(),false,nullptr,ETeleportType::TeleportPhysics);
   if(Gun.IsValid() && Sphere && Move)Gun->LaunchParticle(Projectile.Get(),Sphere,Move,Water,Axis);
  }));
 }));
}
void AVisualPolishDirector::EndPlay(const EEndPlayReason::Type Reason)
{
 ReleaseFactionCombat();
 GetWorld()->RemoveOnActorSpawnedHandler(GameplaySpawnHandle);
 Super::EndPlay(Reason);
}
void AVisualPolishDirector::ConfigureProjectile(AActor* Actor)
{
 const FString Path=Actor->GetClass()->GetPathName();
 if(!Path.StartsWith(TEXT("/Game/FirstPersonFire/BP_BulletFire")) && !Path.StartsWith(TEXT("/Game/FirstPersonFire/BP_BulletWater")))return;
 USphereComponent* Sphere=Actor->FindComponentByClass<USphereComponent>();
 UProjectileMovementComponent* Movement=Actor->FindComponentByClass<UProjectileMovementComponent>();
 if(!Sphere || !Movement)return;
 // Legacy Blueprints use an empty scene root. Sweep the actual collider so
 // their existing Hit graphs, damage, exposure and ground effects execute.
 USceneComponent* OldRoot=Actor->GetRootComponent();
 if(OldRoot!=Sphere)
 {
  Sphere->DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform);
  Actor->SetRootComponent(Sphere);
  if(OldRoot)OldRoot->AttachToComponent(Sphere,FAttachmentTransformRules::KeepWorldTransform);
 }
 Sphere->SetNotifyRigidBodyCollision(true);
 if(ACharacter* Player=UGameplayStatics::GetPlayerCharacter(GetWorld(),0))Sphere->IgnoreActorWhenMoving(Player,true);
 Movement->SetUpdatedComponent(Sphere);
 Actor->SetActorHiddenInGame(true);
 TArray<UPrimitiveComponent*> Primitives;Actor->GetComponents(Primitives);
 for(UPrimitiveComponent* Primitive:Primitives)if(Primitive!=Sphere)Primitive->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}
#if WITH_EDITOR
// Run with -game -IslandCollisionCheck. Sample the actual pawn channel in a game world.
static void CheckIslandCollision(UWorld* World, ACharacter* Player)
{
 const auto* Capsule=Player->GetCapsuleComponent();
 const float HH=Capsule->GetScaledCapsuleHalfHeight();
 const float Radius=Capsule->GetScaledCapsuleRadius();
 const auto Shape=FCollisionShape::MakeCapsule(Radius,HH);
 FCollisionQueryParams Params(SCENE_QUERY_STAT(IslandCollision),false,Player);
 for(TActorIterator<APawn> It(World);It;++It) Params.AddIgnoredActor(*It);
 int32 Samples=0,Failures=0;
 UE_LOG(LogTemp,Display,TEXT("WALK capsule %.1f %.1f step %.1f"),Radius,HH,Player->GetCharacterMovement()->MaxStepHeight);
 for(TActorIterator<AIslandModuleBatch> It(World);It;++It)
 {
  auto* G=It->Geometry.Get();
  if(!G->GetStaticMesh())continue;
  const FString Name=G->GetStaticMesh()->GetName();
  const bool Stairs=Name==TEXT("SM_Tread");
  const bool Bridge=Name==TEXT("SM_Bridge");
  if(!Stairs && !Bridge && Name!=TEXT("SM_Course"))continue;
  const FBox Box=G->GetStaticMesh()->GetBoundingBox();
  for(int32 I=0;I<G->GetInstanceCount();I++)
  {
   FTransform Transform;
   G->GetInstanceTransform(I,Transform,true);
   const FVector Size=Box.GetSize();
   int32 Errors=0;
   FString Detail;
   const int Steps=Stairs?16:3;
   for(int Lane=-1;Lane<=1;Lane++)
   for(int J=0;J<Steps;J++)
   {
    const FVector Point=Transform.TransformPosition(Box.Min+Size*FVector(.5+Lane*(Stairs?.31:.39),(J+.5)/Steps,Stairs?double(J+1)/Steps:1.));
    const FVector Feet=Point+FVector(0,0,HH);
    FHitResult Hit;
    const bool Found=World->SweepSingleByChannel(Hit,Feet+FVector(0,0,48),Feet-FVector(0,0,145),FQuat::Identity,ECC_Pawn,Shape,Params);
    const double Diff=Found?Hit.Location.Z-Feet.Z:-999.;
    ++Samples;
    // The capsule rim can touch the next tread. Check each tread directly as well.
    FHitResult Surface;
    const FVector Up(0,0,8);
    const bool StepMissing=Stairs && !World->LineTraceSingleByChannel(Surface,Point+Up,Point-Up,ECC_Pawn,Params);
    if(!Found || Diff < -10 || (Stairs && (Hit.bStartPenetrating || Diff>Player->GetCharacterMovement()->MaxStepHeight || StepMissing)))
    {
     if(Errors++==0) Detail=FString::Printf(TEXT("%s diff %.1f hit %s"),*Point.ToString(),Diff,Hit.GetActor()?*Hit.GetActor()->GetActorNameOrLabel():TEXT("nothing"));
    }
   }
   Failures+=Errors;
   if(Errors) UE_LOG(LogTemp,Display,TEXT("WALK %s %d %s"),*Name,Errors,*Detail);
  }
 }
 // Check every blocking static component, including torch stands and rails.
 for(TActorIterator<AActor> It(World);It;++It)
 {
  auto* C=Cast<UStaticMeshComponent>(It->GetRootComponent());
  if(!C || !C->IsQueryCollisionEnabled() || C->GetCollisionResponseToChannel(ECC_Pawn)!=ECR_Block)continue;
  ++Samples;
  if(!C->IsPhysicsStateCreated())
  {
   ++Failures;
   UE_LOG(LogTemp,Display,TEXT("WALK missing physics %s"),*It->GetActorNameOrLabel());
  }
  if(!It->GetActorNameOrLabel().EndsWith(TEXT("_Half-1")) || C->Bounds.Origin.Z<0)continue;
  const FVector Middle=C->Bounds.Origin+FVector(C->Bounds.BoxExtent.X-2,0,HH+6-C->Bounds.BoxExtent.Z);
  FHitResult Hit;
  ++Samples;
  if(World->SweepSingleByChannel(Hit,Middle-FVector(0,110,0),Middle+FVector(0,110,0),FQuat::Identity,ECC_Pawn,Shape,Params))
  {
   ++Failures;
   UE_LOG(LogTemp,Display,TEXT("WALK blocked arch %s by %s"),*It->GetActorNameOrLabel(),*GetNameSafe(Hit.GetActor()));
  }
 }
 UE_LOG(LogTemp,Display,TEXT("WALK total %d failed %d"),Samples,Failures);
 Player->GetWorld()->GetFirstPlayerController()->ConsoleCommand(TEXT("quit"));
}
static void WalkIslandRoutes(UWorld* World, ACharacter* Player,float& Time,int32& Stage,float Dt)
{
 // Start each route on level ground, then use normal character input without jumping.
 struct FRoute { FVector Start, End; };
 TArray<FRoute> Routes;
 for(TActorIterator<AIslandModuleBatch> It(World);It;++It)
 {
  auto* G=It->Geometry.Get();
  if(!G->GetStaticMesh() || G->GetStaticMesh()->GetName()!=TEXT("SM_Tread"))continue;
  const FBox Box=G->GetStaticMesh()->GetBoundingBox();
  for(int32 I=0;I<G->GetInstanceCount();I++)
  {
   FTransform T;
   G->GetInstanceTransform(I,T,true);
   const FVector Dir=T.GetUnitAxis(EAxis::Y);
   const FVector A=T.TransformPosition(FVector(Box.GetCenter().X,Box.Min.Y,Box.Min.Z))-Dir*85;
   const FVector B=T.TransformPosition(FVector(Box.GetCenter().X,Box.Max.Y,Box.Max.Z))+Dir*65;
   Routes.Add({A,B});
   Routes.Add({B,A});
  }
 }
 for(double X:{-4250.,4250.})
 for(double Y:{-1350.,1350.})
 {
  Routes.Add({FVector(X-1930,Y,4),FVector(X+1930,Y,4)});
  Routes.Add({FVector(X+1930,Y,4),FVector(X-1930,Y,4)});
 }
 if(Stage>=Routes.Num()){CheckIslandCollision(World,Player);return;}
 const auto& R=Routes[Stage];
 const auto Dir=(R.End-R.Start).GetSafeNormal2D();
 if(Time==0)
 {
  Player->SetCanBeDamaged(false);
  Player->GetCharacterMovement()->StopMovementImmediately();
  Player->SetActorLocation(R.Start+FVector(0,0,102),false,nullptr,ETeleportType::TeleportPhysics);
 }
 Time+=Dt;
 const FVector Pos=Player->GetActorLocation();
 const bool Done=FVector::DotProduct(R.End-Pos,Dir)<=12 && FMath::Abs(Pos.Z-R.End.Z-96)<45;
 if(Done || Time>2+FVector::Dist2D(R.Start,R.End)/250 || Pos.Z< -200)
 {
  UE_LOG(LogTemp,Display,TEXT("ROUTE %d %s %s -> %s at %s"),Stage,Done?TEXT("PASS"):TEXT("FAIL"),*R.Start.ToString(),*R.End.ToString(),*Pos.ToString());
  Time=0;
  ++Stage;
 }
 else Player->AddMovementInput(Dir,1,true);
}
#endif

void AVisualPolishDirector::Tick(float Dt)
{
 Super::Tick(Dt);
 UpdateGroundFire();
 if(!bEffectsOnly)UpdateArrivals();
#if WITH_EDITOR
 if(FParse::Param(FCommandLine::Get(),TEXT("LessonReview")) && Gate.IsValid() && GetWorld()->GetTimeSeconds()>1)
 {
  UE_LOG(LogTemp,Display,TEXT("LESSON entered main"));
  if(auto* PC=GetWorld()->GetFirstPlayerController())PC->ConsoleCommand(TEXT("quit"));
 }
#endif
 if(bTraining)UpdateTutorial();
 if(Gate.IsValid())UpdateRepair(Dt);
 AdvanceSpells(Dt);
 UpdateFactionCombat(Dt);
#if WITH_EDITOR
 if(FParse::Param(FCommandLine::Get(),TEXT("ReloadReview")))
 {
  auto* PC=GetWorld()->GetFirstPlayerController();
  auto* Hero=Cast<AElementalFirstPersonCharacter>(UGameplayStatics::GetPlayerCharacter(this,0));
  if(!PC || !Hero)return;
  Hero->SetCanBeDamaged(false);
  auto* Gear=Hero->ElementalWeapons.Get();
  const int Slot=ReviewStep/12;
  if(Slot>=4){PC->ConsoleCommand(TEXT("quit"));return;}
  const FKey Keys[]={EKeys::One,EKeys::Two,EKeys::Three,EKeys::Four};
  auto Key=[PC](FKey K,EInputEvent Event){PC->InputKey(FInputKeyEventArgs(nullptr,INPUTDEVICEID_NONE,K,Event,FPlatformTime::Cycles64()));};
  const auto Log=[&](){
   const FName Fields[]={TEXT("RifleSpent"),TEXT("PistolSpent"),TEXT("FireSpent"),TEXT("WaterSpent")};
   for(auto* C:Hero->GetComponents())if(auto* P=FindFProperty<FIntProperty>(C->GetClass(),Fields[Slot]))
    UE_LOG(LogTemp,Display,TEXT("LOADTEST gun=%d step=%d spent=%d loading=%d firing=%d"),Gear->GunNumber,ReviewStep%12,P->GetPropertyValue_InContainer(C),Gear->IsReloading(),Gear->bGameplayFiring);
  };
  SmokeElapsed+=Dt;
  switch(ReviewStep%12){
   case 0:Key(Keys[Slot],IE_Pressed);++ReviewStep;break;
   case 1:Key(Keys[Slot],IE_Released);++ReviewStep;break;
   case 2:if(SmokeElapsed>.65){Key(EKeys::LeftMouseButton,IE_Pressed);++ReviewStep;}break;
   case 3:if(SmokeElapsed>1.1){Log();Key(EKeys::R,IE_Pressed);++ReviewStep;}break;
   case 4:Key(EKeys::R,IE_Released);Key(EKeys::LeftMouseButton,IE_Released);++ReviewStep;break;
   case 5:if(SmokeElapsed>1.35){Log();Key(EKeys::LeftMouseButton,IE_Pressed);++ReviewStep;}break;
   case 6:if(Gear->ReloadAlpha()>.45 || !Gear->IsReloading()){
    Log();FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/FString::Printf(TEXT("Reload%d.png"),Slot),true,false);
    ++ReviewStep;}break;
   case 7:if(SmokeElapsed>2.15){Log();Key(EKeys::LeftMouseButton,IE_Released);++ReviewStep;}break;
   case 8:if(SmokeElapsed>3.8){Log();Key(EKeys::LeftMouseButton,IE_Pressed);++ReviewStep;}break;
   case 9:if(SmokeElapsed>4.15){Log();Key(EKeys::LeftMouseButton,IE_Released);++ReviewStep;}break;
   case 10:++ReviewStep;break;
   case 11:SmokeElapsed=0;++ReviewStep;break;
  }
  return;
 }
 if(FParse::Param(FCommandLine::Get(),TEXT("ArmoryReview")))
 {
  auto* PC=UGameplayStatics::GetPlayerController(this,0);
  SetActorTickInterval(0);
  auto* Hero=Cast<AElementalFirstPersonCharacter>(UGameplayStatics::GetPlayerCharacter(this,0));
  if(!PC || !Hero)return;
  Hero->SetCanBeDamaged(false);
  auto* Gear=Hero->ElementalWeapons.Get();
  SmokeElapsed+=Dt;
  const int Slot=ReviewStep/5;
  if(Slot>=4){PC->ConsoleCommand(TEXT("quit"));return;}
  const FKey Keys[]={EKeys::One,EKeys::Two,EKeys::Three,EKeys::Four};
  auto Key=[PC](FKey K,EInputEvent Event){PC->InputKey(FInputKeyEventArgs(nullptr,INPUTDEVICEID_NONE,K,Event,FPlatformTime::Cycles64()));};
  switch(ReviewStep%5)
  {
  case 0:if(SmokeElapsed>.6){PC->SetControlRotation(FRotator(-28,65+Slot*43,0));Key(Keys[Slot],IE_Pressed);++ReviewStep;}break;
  case 1:Key(Keys[Slot],IE_Released);++ReviewStep;break;
  case 2:if(SmokeElapsed>1.3){Key(EKeys::LeftMouseButton,IE_Pressed);++ReviewStep;}break;
  case 3:if((Slot<2 && GetWorld()->GetTimeSeconds()-Gear->LastEmission<.05 && SmokeElapsed>1.30) || SmokeElapsed>2.0)
   {
    UE_LOG(LogTemp,Display,TEXT("ARMORY key=%d slot=%d firing=%d age=%.2f drops=%d"),Slot+1,Gear->GunNumber,Gear->bGameplayFiring,GetWorld()->GetTimeSeconds()-Gear->LastEmission,Gear->Drops.Num());
    FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/FString::Printf(TEXT("Gun%d.png"),Slot+1),true,false);
    ++ReviewStep;
   }break;
  case 4:if(SmokeElapsed>2.3)
   {
    Key(EKeys::LeftMouseButton,IE_Released);
    if(Slot<2 && FParse::Param(FCommandLine::Get(),TEXT("AudioReview")))
    {
     Key(EKeys::R,IE_Pressed);
     Key(EKeys::R,IE_Released);
    }
    ++ReviewStep; SmokeElapsed=0;
   }break;
  }
  return;
 }
 if(FParse::Param(FCommandLine::Get(),TEXT("GroundFireReview")))
 {
  auto* PC=UGameplayStatics::GetPlayerController(this,0);
  if(!PC || !PC->GetPawn())return;
  SmokeElapsed+=Dt;
  if(ReviewStep==0)
  {
   PC->GetPawn()->SetCanBeDamaged(false);
   PC->SetControlRotation(FRotator(-24,78,0));
   ++ReviewStep;
  }
  if(ReviewStep==1 && SmokeElapsed>1)
  {
   PC->InputKey(FInputKeyEventArgs(nullptr,INPUTDEVICEID_NONE,EKeys::LeftMouseButton,IE_Pressed,FPlatformTime::Cycles64()));
   ++ReviewStep;
  }
  if(ReviewStep==2 && SmokeElapsed>2.2)
  {
   PC->InputKey(FInputKeyEventArgs(nullptr,INPUTDEVICEID_NONE,EKeys::LeftMouseButton,IE_Released,FPlatformTime::Cycles64()));
   ++ReviewStep;
  }
  if(ReviewStep==3 && SmokeElapsed>3.1)
  {
   FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/TEXT("FireBed.png"),true,false);
   ++ReviewStep;
  }
  if(ReviewStep==4 && SmokeElapsed>4.3)
  {
   FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/TEXT("FireLate.png"),true,false);
   UE_LOG(LogTemp,Display,TEXT("BURN patches %d"),Burning.Num());
   ++ReviewStep;
  }
  if(SmokeElapsed>6)
  {
   UE_LOG(LogTemp,Display,TEXT("BURN expired patches=%d"),Burning.Num());
   PC->ConsoleCommand(TEXT("quit"));
  }
  return;
 }
 if(FParse::Param(FCommandLine::Get(),TEXT("SpellReview")))
 {
  auto* Hero=Cast<AElementalFirstPersonCharacter>(UGameplayStatics::GetPlayerCharacter(this,0));
  auto* PC=GetWorld()->GetFirstPlayerController();
  if(Hero && PC)
  {
   SmokeElapsed+=Dt;
   auto Shot=[](const TCHAR* Name){FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/Name,true,false);};
   if(!ReviewStep && SmokeElapsed>1)
   {
    Hero->SetActorLocation(FVector(0,-2360,101));
    PC->SetControlRotation(FRotator(-5,90,0));
    QueueEnemy(FVector(0,-1380,0),GateFlyingAngelClass,EArrival::Island);
    ++ReviewStep;
   }
   if(ReviewStep==1 && SmokeElapsed>2.5){Shot(TEXT("SummonRing.png"));++ReviewStep;}
   if(ReviewStep==2 && SmokeElapsed>3.42){Shot(TEXT("SummonRise.png"));++ReviewStep;}
   if(ReviewStep==3 && !Spells.IsEmpty()){Shot(TEXT("Bolt.png"));++ReviewStep;}
   if(ReviewStep==4 && Spells.IsEmpty())
   {
    UE_LOG(LogTemp,Display,TEXT("DODGE first hit hp=%.1f"),Hero->SoulHealth);
    ++ReviewStep;
   }
   if(ReviewStep==5 && !Spells.IsEmpty())
   {
    ReviewStep=6;
    SmokeStage=FMath::RoundToInt(Hero->SoulHealth);
   }
   if(ReviewStep==6 && Hero->GetActorLocation().X<370)Hero->AddMovementInput(FVector::ForwardVector,1,true);
   if((ReviewStep==6 && Spells.IsEmpty()) || SmokeElapsed>13)
   {
    UE_LOG(LogTemp,Display,TEXT("DODGE end step=%d before=%d after=%.1f"),ReviewStep,SmokeStage,Hero->SoulHealth);
    PC->ConsoleCommand(TEXT("quit"));
   }
  }
 }
 if(FParse::Param(FCommandLine::Get(),TEXT("OutpostReview")))
 {
  auto* Hero=UGameplayStatics::GetPlayerCharacter(this,0);
  auto* PC=GetWorld()->GetFirstPlayerController();
  if(!Hero || !PC)return;
  Hero->SetCanBeDamaged(false);
  UpdateAtmosphere();
  TickSigils();
  if(SmokeStage>=4){PC->ConsoleCommand(TEXT("quit"));return;}
  const int Side=SmokeStage<2?-1:1;
  const int Lane=SmokeStage%2?-1350:1350;
  if(SmokeElapsed==0)
  {
   Hero->GetCharacterMovement()->StopMovementImmediately();
   Hero->SetActorLocation(FVector(10750*Side,Lane,101));
   PC->SetControlRotation(FRotator(-6,Side<0?180:0,0));
   ReviewStep=0;
  }
  SmokeElapsed+=Dt;
  const auto At=Hero->GetActorLocation();
  if(At.X*Side>12100 && ReviewStep==0)
  {
   FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/FString::Printf(TEXT("Outpost%d.png"),SmokeStage),true,false);
   ReviewStep=1;
  }
  const bool Passed=At.X*Side>13750 && FMath::Abs(At.Z-96)<45;
  if(Passed || SmokeElapsed>9 || At.Z< -200)
  {
   UE_LOG(LogTemp,Display,TEXT("OUTPOST side=%d lane=%d pass=%d at %s"),Side,Lane,Passed,*At.ToString());
   SmokeElapsed=0;
   ++SmokeStage;
  }
  else Hero->AddMovementInput(FVector::ForwardVector*Side,1,true);
  return;
 }
 if(FParse::Param(FCommandLine::Get(),TEXT("IslandCollisionCheck")))
 {
  SetActorTickInterval(0.f);
  if(GetWorld()->GetTimeSeconds()<1.f)return;
  if(auto* Pawn=UGameplayStatics::GetPlayerCharacter(this,0))
  {
   if(FParse::Param(FCommandLine::Get(),TEXT("WalkRoutes"))) WalkIslandRoutes(GetWorld(),Pawn,SmokeElapsed,SmokeStage,Dt);
   else CheckIslandCollision(GetWorld(),Pawn);
  }
  return;
 }
 // Exercise the Blueprint hit graph in isolation, without splash or overlapping floor actors.
 if(FParse::Param(FCommandLine::Get(),TEXT("WaterDamageCheck")))
 {
  SmokeElapsed+=Dt;
  if(SmokeStage==0 && SmokeElapsed>1.f)
  {
   UClass* Water=LoadClass<AActor>(nullptr,TEXT("/Game/FirstPersonFire/BP_BulletWater.BP_BulletWater_C"));
   FActorSpawnParameters Params;
   Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
   for(const bool Demon:{true,false})
   {
    const auto* Path=Demon ? TEXT("/Game/Enemy/BP_EnemyDemon.BP_EnemyDemon_C") : TEXT("/Game/Enemy/BP_EnemyAngel.BP_EnemyAngel_C");
    UClass* TargetClass=LoadClass<ACharacter>(nullptr,Path);
    const FVector Location(Demon?0:600,-2200,2000);
    auto* Target=TargetClass?GetWorld()->SpawnActor<ACharacter>(TargetClass,Location,FRotator::ZeroRotator,Params):nullptr;
    auto* Source=Water?GetWorld()->SpawnActor<AActor>(Water,Location-FVector(0,140,0),FRotator::ZeroRotator,Params):nullptr;
    if(!Target || !Source){SmokePass=false;continue;}
    Target->GetCharacterMovement()->DisableMovement();
    SmokeEnemies.Add(Target);
    const float Before=ReadHealth(Target);
    const FVector Point=Location-FVector(0,40,0);
    const FHitResult Hit(Target,Target->GetCapsuleComponent(),Point,-FVector::RightVector);
    Source->NotifyHit(Source->FindComponentByClass<USphereComponent>(),Target,Target->GetCapsuleComponent(),true,
     Point,Hit.ImpactNormal,FVector::ZeroVector,Hit);
    const float Loss=Before-ReadHealth(Target);
    UE_LOG(LogTemp,Display,TEXT("WATER_CHECK demon=%d initial=%.1f direct=%.1f"),Demon,Before,Loss);
    SmokePass &= Before>0 && FMath::IsNearlyEqual(Loss,Demon?5.f:0.f);
    if(IsValid(Source))Source->Destroy();
    if(Demon){SmokeDamageTarget=Target;SmokeInitialHealth=ReadHealth(Target);}
   }
   SmokeStage=1;
   SmokeElapsed=0;
  }
  else if(SmokeStage==1 && SmokeElapsed>.35f)
  {
   const float Remaining=SmokeDamageTarget.IsValid()?ReadHealth(SmokeDamageTarget.Get()):-1.f;
   SmokePass &= Remaining>0 && Remaining<SmokeInitialHealth;
   UE_LOG(LogTemp,Display,TEXT("WATER_CHECK subsequent=%.1f result=%s"),Remaining,SmokePass?TEXT("PASS"):TEXT("FAIL"));
   SmokeStage=2;
   if(auto* PC=UGameplayStatics::GetPlayerController(this,0))PC->ConsoleCommand(TEXT("quit"));
  }
  return;
 }
 if(FParse::Param(FCommandLine::Get(),TEXT("WaterSurfaceReview")))
 {
  auto* PC=UGameplayStatics::GetPlayerController(this,0);
  if(!PC || !PC->GetPawn())return;
  SmokeElapsed+=Dt;
  if(ReviewStep==0 && SmokeElapsed>1)
  {
   PC->GetPawn()->SetActorLocation(FVector(-1150,490,105));
   PC->SetControlRotation(FRotator(0,90,0));
   WaterImpact(FVector(-1150,800,165),FVector(0,-1,0));
   ++ReviewStep;
  }
  if(ReviewStep==1 && SmokeElapsed>2)
  {
   FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/TEXT("WallWet.png"),true,false);
   ++ReviewStep;
  }
  if(ReviewStep==2 && SmokeElapsed>3)
  {
   PC->GetPawn()->SetActorLocation(FVector(-1550,-280,105));
   PC->SetControlRotation(FRotator(-10,90,0));
   WaterImpact(FVector(-1550,70,79),FVector(0,-.4,1).GetSafeNormal());
   ++ReviewStep;
  }
  if(ReviewStep==3 && SmokeElapsed>4)
  {
   FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/TEXT("SlopeWet.png"),true,false);
   ++ReviewStep;
  }
  if(SmokeElapsed>5)PC->ConsoleCommand(TEXT("quit"));
  return;
 }
 if(FParse::Param(FCommandLine::Get(),TEXT("ElementalFXReview")))
 {
  auto* PC=UGameplayStatics::GetPlayerController(this,0);
  auto* Pawn=Cast<AElementalFirstPersonCharacter>(UGameplayStatics::GetPlayerCharacter(this,0));
  if(PC && Pawn){
   SmokeElapsed+=Dt;
   if(FParse::Param(FCommandLine::Get(),TEXT("PuddleReview")))
   {
    if(SmokeElapsed<1.f || ReviewStep!=0)return;
    ++ReviewStep;
    // Two distinct floor hits, a repeat and a perpendicular face in one frame.
    FHitResult Contact;
    Contact.ImpactPoint=FVector(-35,-1910,0);
    Contact.ImpactNormal=FVector::UpVector;
    auto* Gun=Pawn->ElementalWeapons.Get();
    Gun->EmitSpray(Contact);
    Contact.ImpactPoint.X+=120;
    Gun->EmitSpray(Contact);
    Gun->EmitSpray(Contact);
    Contact.ImpactNormal=FVector::ForwardVector;
    Gun->EmitSpray(Contact);
    UE_LOG(LogTemp,Display,TEXT("PUDDLE_CHECK expected=3 actual=%d"),Puddles.Num());
    ensureAlways(Puddles.Num()==3);
    Contact.ImpactNormal=FVector::UpVector;
    Contact.ImpactPoint.Z+=30;
    Gun->EmitSpray(Contact);
    UE_LOG(LogTemp,Display,TEXT("PUDDLE_STEP expected=4 actual=%d"),Puddles.Num());
    ensureAlways(Puddles.Num()==4);
    PC->ConsoleCommand(TEXT("quit"));
    return;
   }
   auto Press=[PC](bool Down){
    PC->InputKey(FInputKeyEventArgs(nullptr,INPUTDEVICEID_NONE,EKeys::LeftMouseButton,
      Down?IE_Pressed:IE_Released,FPlatformTime::Cycles64()));
   };
   auto Capture=[this](const TCHAR* File){
    FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/File,true,false);
    int Live=0;
    for(auto P:Puddles)if(P.IsValid())++Live;
    UE_LOG(LogTemp,Display,TEXT("VFX_CHECK %s time=%.2f puddles=%d"),File,SmokeElapsed,Live);
   };
   switch(ReviewStep){
    case 0:
    {
     int Count=0;
     for(TActorIterator<AVisualPolishDirector> It(GetWorld());It;++It)++Count;
     UE_LOG(LogTemp,Display,TEXT("VFX_CHECK map=%s directors=%d effectsOnly=%d assets=%d"),
       *GetWorld()->GetMapName(),Count,bEffectsOnly,FlameFX && WaterFX && PuddleMaterial);
     Pawn->SetCanBeDamaged(false);PC->SetControlRotation(FRotator(-15,72,0));++ReviewStep;break;
    }
    case 1: if(SmokeElapsed>1){Press(true);++ReviewStep;}break;
    case 2: if(SmokeElapsed>1.8f){Capture(TEXT("FXFire.png"));++ReviewStep;}break;
    case 3: if(SmokeElapsed>2.1f){Press(false);PC->SetControlRotation(FRotator(-32,98,0));Pawn->ElementalWeapons->SelectWater();++ReviewStep;}break;
    case 4: if(SmokeElapsed>3){Press(true);++ReviewStep;}break;
    case 5: if(SmokeElapsed>3.8f){Capture(TEXT("FXSpray.png"));++ReviewStep;}break;
    case 6: if(SmokeElapsed>4.2f){Press(false);++ReviewStep;}break;
    case 7: if(SmokeElapsed>5){Capture(TEXT("FXPool.png"));++ReviewStep;}break;
    case 8: if(SmokeElapsed>9.7f){Capture(TEXT("FXDry.png"));++ReviewStep;}break;
    case 9: if(SmokeElapsed>10)PC->ConsoleCommand(TEXT("quit"));break;
   }
  }
 }
 if(FParse::Param(FCommandLine::Get(),TEXT("ViewReview")))ReviewViewModels();
 if(FParse::Param(FCommandLine::Get(),TEXT("CastReview")))ReviewCast();
 if(FParse::Param(FCommandLine::Get(),TEXT("EncounterReview")))ReviewEncounters();
 if(FParse::Param(FCommandLine::Get(),TEXT("IslandReview")))CaptureAtmosphere();
#endif
 if(!bEffectsOnly)
 {
  if(auto* Hero=Cast<AElementalFirstPersonCharacter>(UGameplayStatics::GetPlayerCharacter(this,0)))
   if(Hero->GetActorLocation().Z < -950.f)Hero->ReturnToHub();
  UpdateAtmosphere();
  TickSigils();
 }
#if !UE_BUILD_SHIPPING
 if(FParse::Param(FCommandLine::Get(),TEXT("VisualPolishSmokeTest")))RunSmokeTest(Dt);
#endif
 for(auto P:Puddles) if(P.IsValid())
 {
  UMaterialInstanceDynamic* M=Cast<UMaterialInstanceDynamic>(P->Decal->GetDecalMaterial());
  if(!M)M=P->Decal->CreateDynamicMaterialInstance();
  if(M)M->SetScalarParameterValue(TEXT("PuddleFade"),FMath::Clamp(P->GetLifeSpan(),0.f,1.f));
 }
 if(bEffectsOnly)return;
 ScanRemaining-=Dt;
 if(ScanRemaining>0) return; ScanRemaining=.25f;
 for(TActorIterator<AActor> It(GetWorld());It;++It)
 {
  const FString Path=It->GetClass()->GetPathName();
  if(Path.StartsWith(TEXT("/Game/FirstPersonFire/BP_wepon")))
  {It->SetActorHiddenInGame(true);It->SetActorEnableCollision(false);}
  if(Path.StartsWith(TEXT("/Game/FirstPersonFire/BP_FloorWater")) && !It->ActorHasTag(TEXT("VP_WaterHandled")))
  {
   It->Tags.Add(TEXT("VP_WaterHandled")); It->SetActorHiddenInGame(true);It->SetLifeSpan(5);
   // Legacy floor actors do not carry a hit normal. Recover the nearest
   // solid surface, including vertical faces, without hitting the effect itself.
   const FVector Origin=It->GetActorLocation();
   FCollisionQueryParams Query(SCENE_QUERY_STAT(WaterSurface),false,*It);
   Query.AddIgnoredActor(UGameplayStatics::GetPlayerPawn(this,0));
   FHitResult Best;
   double Nearest=36.;
   for(const FVector Axis:{FVector::UpVector,FVector::ForwardVector,FVector::RightVector})
   for(double Sign:{1.,-1.})
   {
    const FVector Offset=Axis*Sign*38.;
    FHitResult Hit;
    if(!GetWorld()->LineTraceSingleByChannel(Hit,Origin+Offset,Origin-Offset,ECC_Visibility,Query)
       || Hit.bStartPenetrating || Cast<APawn>(Hit.GetActor()))continue;
    const double Distance=FVector::Distance(Origin,Hit.ImpactPoint);
    if(Distance<Nearest){Nearest=Distance;Best=Hit;}
   }
   if(Best.bBlockingHit)WaterImpact(Best.ImpactPoint,Best.ImpactNormal);
  }
 }
 for(TActorIterator<ACharacter> It(GetWorld());It;++It)
 {
  ACharacter* C=*It;
  if(C->FindComponentByClass<UEnemyVisualComponent>()){
   if(C->GetActorLocation().Z < -950.f)C->Destroy();
   continue;
  }
  FString Name=C->GetClass()->GetPathName();
  const bool Archer=Name.EndsWith(TEXT("BP_FlyingAngel_C"));
  const bool Biter=Name.EndsWith(TEXT("BP_FlyingDemon_C"));
  const bool Angel=Archer || Name.Contains(TEXT("EnemyAngel")),Demon=Biter || Name.Contains(TEXT("EnemyDemon"));
  if(!Angel && !Demon)continue;
  UEnemyVisualComponent* Visual=NewObject<UEnemyVisualComponent>(C);
  const bool Special=C->ActorHasTag(TEXT("FlyingAngel")) || C->ActorHasTag(TEXT("FastDemon"));
  // Named child Blueprints and explicit tags take priority. Existing untyped spawns alternate cosmetic presets.
  const bool Variant=!Biter && (Special || Name.Contains(TEXT("Flying")) || Name.Contains(TEXT("Fast")) || (!Name.Contains(TEXT("Normal")) && (Angel ? AngelCount++ : DemonCount++)%2==1));
  Visual->Style=Angel ? (Variant ? EEnemyVisualStyle::FlyingAngel:EEnemyVisualStyle::Angel) : (Variant ? EEnemyVisualStyle::FastDemon:EEnemyVisualStyle::Demon);
  Visual->OverrideMaterials=Angel ? (Variant ? FlyingAngelMaterials:AngelMaterials) : (Variant ? FastDemonMaterials:DemonMaterials);
  Visual->HitFX=Angel ? AngelHitFX:DemonHitFX;
  Visual->DeathFX=Angel ? AngelDeathFX:DemonDeathFX;
  C->AddInstanceComponent(Visual); Visual->RegisterComponent();
 }
}
void AVisualPolishDirector::WeaponImpact(FVector Point,FVector Normal,bool Water)
{
 if(Water)WaterImpact(Point,Normal);
 if(GetWorld()->GetTimeSeconds()-LastImpact<.1f)return;
 LastImpact=GetWorld()->GetTimeSeconds();
 Burst(GetWorld(),Water ? WaterFX:DemonHitFX,Point+Normal*2.f,Normal);
}
void AVisualPolishDirector::WaterImpact(FVector Point,FVector Normal)
{
 if(!PuddleMaterial)PuddleMaterial=GetDefault<AVisualPolishDirector>()->PuddleMaterial;
 if(!PuddleMaterial || !Normal.Normalize())return;
 Puddles.RemoveAll([](auto P){return !P.IsValid();});
 // Re-wet the same patch without layering decals or cutting short their lifetime.
 for(auto P:Puddles)
 {
  const FVector PatchNormal=-P->GetActorForwardVector();
  if(FVector::DotProduct(PatchNormal,Normal)<=.88)continue;
  const FVector Delta=Point-(P->GetActorLocation()-PatchNormal*1.5);
  if(Delta.SizeSquared()>=FMath::Square(50.) || FMath::Abs(Delta.Dot(PatchNormal))>10.)continue;
  P->SetLifeSpan(5.f);
  return;
 }
 if(AVisualPuddle* P=GetWorld()->SpawnActor<AVisualPuddle>(Point+Normal*1.5f,(-Normal).Rotation()))
 {
  P->Decal->SetDecalMaterial(PuddleMaterial);
  if(auto* Material=P->Decal->CreateDynamicMaterialInstance())
  {
   Material->SetVectorParameterValue(TEXT("WaterNormal"),FLinearColor(Normal.X,Normal.Y,Normal.Z,0));
   Material->SetVectorParameterValue(TEXT("WaterCenter"),FLinearColor(Point.X,Point.Y,Point.Z,1));
  }
  P->Decal->SetSortOrder(5);
  // PuddleFade tracks the remaining lifespan, including renewed impacts.
  P->Decal->SetFadeScreenSize(0.001f);
  Puddles.Add(P);
 }
}



void AVisualPolishDirector::RunSmokeTest(float Dt)
{
#if !UE_BUILD_SHIPPING
 SmokeElapsed+=Dt;
 APlayerController* PC=UGameplayStatics::GetPlayerController(GetWorld(),0);
 AElementalFirstPersonCharacter* Player=PC ? Cast<AElementalFirstPersonCharacter>(PC->GetPawn()):nullptr;
 auto Check=[this](bool Passed,const TCHAR* Name){SmokePass&=Passed;UE_LOG(LogTemp,Display,TEXT("VP_TEST %s: %s"),Name,Passed?TEXT("PASS"):TEXT("FAIL"));};
 auto Health=[](ACharacter* C,float Value)
 {
  TArray<UActorComponent*> Comps;C->GetComponents(Comps);
  for(UActorComponent* Comp:Comps)
   if(FNumericProperty* P=FindFProperty<FNumericProperty>(Comp->GetClass(),TEXT("CurrentHealth")))
    if(P->IsFloatingPoint())P->SetFloatingPointPropertyValue(P->ContainerPtrToValuePtr<void>(Comp),Value);
 };
 if(SmokeStage==0 && SmokeElapsed>1 && Player)
 {
  Check(Player->ElementalWeapons->IsReady(),TEXT("Player loadout"));
  Check(Player->ElementalWeapons->BoundInput.IsValid(),TEXT("Local enhanced input bound"));
  Check(!PC->bShowMouseCursor,TEXT("Gameplay cursor hidden after UI setup"));
  UClass* GameplayPlayer=LoadClass<AActor>(nullptr,TEXT("/Game/FirstPerson/Blueprints/BP_FirstPersonCharacter.BP_FirstPersonCharacter_C"));
  Check(GameplayPlayer && Player->IsA(GameplayPlayer),TEXT("Original player class identity preserved"));
  bool HasHealth=false;TArray<UActorComponent*> PlayerComponents;Player->GetComponents(PlayerComponents);
  for(UActorComponent* C:PlayerComponents)HasHealth|=C->GetClass()->GetName().Contains(TEXT("BPC_Health")) || C->GetClass()->GetName().Contains(TEXT("AbilitySystem"));
  Check(HasHealth,TEXT("Current player gameplay components preserved"));
  SmokeSpawnHandle=GetWorld()->AddOnActorSpawnedHandler(FOnActorSpawned::FDelegate::CreateWeakLambda(this,[this](AActor* Actor)
  {
   const FString Path=Actor->GetClass()->GetPathName();
   if(Path.StartsWith(TEXT("/Game/FirstPersonFire/BP_BulletFire")))++SmokeFireShots;
   if(Path.StartsWith(TEXT("/Game/FirstPersonFire/BP_BulletWater")))++SmokeWaterShots;
   if((SmokeFireShots==1 && Path.Contains(TEXT("BP_BulletFire"))) || (SmokeWaterShots==1 && Path.Contains(TEXT("BP_BulletWater"))))
   {
    UE_LOG(LogTemp,Display,TEXT("VP_SHOT %s position=%s rotation=%s"),*Path,*Actor->GetActorLocation().ToString(),*Actor->GetActorRotation().ToString());
    if(SmokeDamageTarget.IsValid())UE_LOG(LogTemp,Display,TEXT("VP_TARGET position=%s collision=%d"),*SmokeDamageTarget->GetActorLocation().ToString(),static_cast<int32>(SmokeDamageTarget->GetCapsuleComponent()->GetCollisionEnabled()));
   }
  }));
  Player->SetCanBeDamaged(false);
  PC->ConsoleCommand(TEXT("r.MotionBlurQuality 0")); PC->ConsoleCommand(TEXT("r.DepthOfFieldQuality 0"));
  // Isolate the shooting checks above the ruin geometry: a target spawned
  // inside the central altar would be occluded by its static collision.
  Player->GetCharacterMovement()->DisableMovement();
  Player->SetActorLocation(FVector(0,-2200,1100));PC->SetControlRotation(FRotator(-3,90,0));
  const TCHAR* Names[]={TEXT("BP_EnemyDemonNormal"),TEXT("BP_EnemyDemonFast"),TEXT("BP_EnemyAngelNormal"),TEXT("BP_EnemyAngelFlying")};
  for(int32 I=0;I<4;++I)
  {
   const FString Path=FString::Printf(TEXT("/Game/VisualPolish/%s.%s_C"),Names[I],Names[I]);
   UClass* Class=LoadClass<ACharacter>(nullptr,*Path);
   FActorSpawnParameters Params;Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
   ACharacter* C=Class ? GetWorld()->SpawnActor<ACharacter>(Class,FVector(-600+I*400,-900,1100),FRotator(0,-90,0),Params):nullptr;
   Check(C!=nullptr,Names[I]);
   if(C){C->GetCharacterMovement()->DisableMovement();C->SetActorEnableCollision(false);SmokeEnemies.Add(C);}
  }
  FHitResult Ground;
  if(GetWorld()->LineTraceSingleByChannel(Ground,FVector(0,-2050,500),FVector(0,-2050,-500),ECC_Visibility,FCollisionQueryParams(SCENE_QUERY_STAT(VisualSmokeGround),true,Player)))
   WaterImpact(Ground.ImpactPoint,Ground.ImpactNormal);
  for(TActorIterator<AVisualPuddle> It(GetWorld());It;++It){SmokePuddle=*It;break;}
  Check(SmokePuddle.IsValid(),TEXT("Puddle spawned"));
  if(SmokePuddle.IsValid())Check(FMath::IsNearlyEqual(SmokePuddle->GetLifeSpan(),5.f,.15f),TEXT("Puddle five second lifetime"));
  SmokeStage=1;
 }
 if(SmokeStage==1 && SmokeElapsed>2)
 {
  for(int32 I=0;I<SmokeEnemies.Num();++I)if(ACharacter* C=SmokeEnemies[I].Get())
  {
   UEnemyVisualComponent* V=C->FindComponentByClass<UEnemyVisualComponent>();
   Check(V && static_cast<int32>(V->Style)==I,TEXT("Explicit enemy style"));
   Check(C->ActorHasTag(TEXT("Enemy")) && C->ActorHasTag(I<2?TEXT("Demon"):TEXT("Angel")),TEXT("Variant retains gameplay faction tags"));
   Health(C,50);
  }
  if(Player)
  {
   UClass* TargetClass=LoadClass<ACharacter>(nullptr,TEXT("/Game/Enemy/BP_EnemyAngel.BP_EnemyAngel_C"));
   FActorSpawnParameters Params;Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
   ACharacter* Target=GetWorld()->SpawnActor<ACharacter>(TargetClass,Player->GetActorLocation()+FVector(0,220,0),FRotator::ZeroRotator,Params);
   if(Target){Target->GetCharacterMovement()->DisableMovement();SmokeDamageTarget=Target;SmokeInitialHealth=ReadHealth(Target);}
   Check(Target!=nullptr,TEXT("Fire damage target spawned"));
   Player->ElementalWeapons->StartFire();
  }
  FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/TEXT("VisualPolish/flame-smoke.png"),false,false);
  SmokeStage=2;
 }
 if(SmokeStage==2 && SmokeElapsed>2.6f && SmokeElapsed<2.8f)
  FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/TEXT("VisualPolish/flame-active.png"),false,false);
 if(SmokeStage==2 && SmokeElapsed>3)
 {
  for(auto Ptr:SmokeEnemies)if(ACharacter* C=Ptr.Get())
  {
   UEnemyVisualComponent* V=C->FindComponentByClass<UEnemyVisualComponent>();
   Check(V && V->HitCount>0,TEXT("Health change triggers hit")); Health(C,0);
  }
  if(Player)
  {
   UNiagaraComponent* Stream=Player->ElementalWeapons->NiagaraStream;
   Check(Stream && Stream->IsActive(),TEXT("Niagara fire stream active"));
   Check(SmokeFireShots>1,TEXT("Held flame uses existing repeated projectile logic"));
   const float FireHealth=SmokeDamageTarget.IsValid()?ReadHealth(SmokeDamageTarget.Get()):0;
   UE_LOG(LogTemp,Display,TEXT("VP_COMBAT flame shots=%d health=%.1f -> %.1f"),SmokeFireShots,SmokeInitialHealth,FireHealth);
   Check(SmokeInitialHealth>0 && FireHealth<SmokeInitialHealth,TEXT("Flame damages enemy through existing gameplay"));
   if(SmokeDamageTarget.IsValid())SmokeDamageTarget->Destroy();
   SmokeDamageTarget.Reset();
   Player->ElementalWeapons->StopFire();
   if(FBoolProperty* Firing=FindFProperty<FBoolProperty>(Player->GetClass(),TEXT("blsFire")))Check(!Firing->GetPropertyValue_InContainer(Player),TEXT("Release clears original firing state"));
   Check(!Stream || !Stream->IsActive(),TEXT("Release stops flame immediately"));
   const FElementalArmTargets Targets=Player->ElementalWeapons->GetArmTargets();
   const USkeletalMeshComponent* Arms=Player->GetFirstPersonMesh();
   const float Right=FVector::Distance(Arms->GetSocketLocation(TEXT("hand_r")),Arms->GetComponentTransform().TransformPosition(Targets.RightHand));
   const float Left=FVector::Distance(Arms->GetSocketLocation(TEXT("hand_l")),Arms->GetComponentTransform().TransformPosition(Targets.LeftHand));
   UE_LOG(LogTemp,Display,TEXT("VP_GRIP right=%.2fcm left=%.2fcm"),Right,Left);
   Check(Targets.Valid && Right<15 && Left<15,TEXT("Hand IK reaches grips"));
   PC->InputKey(FInputKeyEventArgs(nullptr,INPUTDEVICEID_NONE,EKeys::Four,IE_Pressed,FPlatformTime::Cycles64()));
  }
  SmokeStage=3;
 }
 if(SmokeStage==3 && SmokeElapsed>4)
 {
  PC->InputKey(FInputKeyEventArgs(nullptr,INPUTDEVICEID_NONE,EKeys::Four,IE_Released,FPlatformTime::Cycles64()));
  Check(Player && Player->ElementalWeapons->Frame.WeaponIndex==1,TEXT("Enhanced input key selects water"));
  for(auto Ptr:SmokeEnemies)if(ACharacter* C=Ptr.Get())
  {
   UEnemyVisualComponent* V=C->FindComponentByClass<UEnemyVisualComponent>();
   Check(V && V->DeathCount==1,TEXT("Death particle emitted exactly once"));
   if(V){V->PlayDeath();Check(V->DeathCount==1,TEXT("Repeated death suppressed"));}
  }
  if(Player)
  {
   if(FBoolProperty* Water=FindFProperty<FBoolProperty>(Player->GetClass(),TEXT("WaterGun?")))Check(Water->GetPropertyValue_InContainer(Player),TEXT("Native selection updates original weapon state"));
   UClass* TargetClass=LoadClass<ACharacter>(nullptr,TEXT("/Game/Enemy/BP_EnemyDemon.BP_EnemyDemon_C"));
   FActorSpawnParameters Params;Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
   ACharacter* Target=GetWorld()->SpawnActor<ACharacter>(TargetClass,Player->GetActorLocation()+FVector(0,220,0),FRotator::ZeroRotator,Params);
   if(Target){Target->GetCharacterMovement()->DisableMovement();SmokeDamageTarget=Target;SmokeInitialHealth=ReadHealth(Target);}
   Check(Target!=nullptr,TEXT("Water damage target spawned"));
   Player->ElementalWeapons->StartFire();Player->ElementalWeapons->StartAim();
  }
  FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/TEXT("VisualPolish/smoke.png"),false,false);
  SmokeStage=4;
 }
 if(SmokeStage==4 && SmokeElapsed>5)
 {
  Check(SmokeWaterShots>1,TEXT("Held water uses existing repeated projectile logic"));
  const float WaterHealth=SmokeDamageTarget.IsValid()?ReadHealth(SmokeDamageTarget.Get()):0;
  UE_LOG(LogTemp,Display,TEXT("VP_COMBAT water shots=%d health=%.1f -> %.1f"),SmokeWaterShots,SmokeInitialHealth,WaterHealth);
  Check(SmokeInitialHealth>0 && WaterHealth<SmokeInitialHealth,TEXT("Water damages enemy through existing gameplay"));
  if(SmokeDamageTarget.IsValid())SmokeDamageTarget->Destroy();
  SmokeDamageTarget.Reset();
  if(Player){Player->ElementalWeapons->StopFire();Player->ElementalWeapons->StopAim();}
  SmokeStage=5;
 }
 if(SmokeStage==5 && SmokeElapsed>7)
 {
  Check(!SmokePuddle.IsValid(),TEXT("Puddle removed after five seconds"));
  FFileHelper::SaveStringToFile(SmokePass?TEXT("PASS"):TEXT("FAIL"),*(FPaths::ProjectSavedDir()/TEXT("VisualPolish/smoke-result.txt")));
  UE_LOG(LogTemp,Display,TEXT("VP_TEST RESULT: %s"),SmokePass?TEXT("PASS"):TEXT("FAIL"));
  SmokeStage=6;
  GetWorld()->RemoveOnActorSpawnedHandler(SmokeSpawnHandle);
  if(PC)PC->ConsoleCommand(TEXT("quit"));
 }
#endif
}

#if WITH_EDITOR
void AVisualPolishDirector::ReviewViewModels()
{
    auto* Player=Cast<AElementalFirstPersonCharacter>(UGameplayStatics::GetPlayerCharacter(this,0));
    auto* PC=UGameplayStatics::GetPlayerController(this,0);
    if(!PC || !Player || !Player->ElementalWeapons->IsReady())return;
    auto* Gear=Player->ElementalWeapons.Get();
    const int Step=ReviewStep++;
    const int Frame=Step%42;
    if(Step==0)
    {
        Player->SetCanBeDamaged(false);
        PC->SetControlRotation(FRotator(-4,75,0));
    }
    if(Frame==0)
    {
        if(Step==0)Gear->SelectFlame();else Gear->SelectWater();
    }
    if(Frame==15 || Frame==31)
        PC->InputKey(FInputKeyEventArgs(nullptr,INPUTDEVICEID_NONE,EKeys::RightMouseButton,
            Frame==15?IE_Pressed:IE_Released,FPlatformTime::Cycles64()));
    if(Frame==12 || Frame==25 || Frame==39)
    {
        const FElementalArmTargets Targets=Gear->GetArmTargets();
        auto* Arms=Player->GetFirstPersonMesh();
        double R=FVector::Distance(Arms->GetSocketLocation(TEXT("hand_r")),Arms->GetComponentTransform().TransformPosition(Targets.RightHand));
        double L=FVector::Distance(Arms->GetSocketLocation(TEXT("hand_l")),Arms->GetComponentTransform().TransformPosition(Targets.LeftHand));
        UE_LOG(LogTemp,Display,TEXT("VIEW %d %s alpha=%.3f hands=%.1f/%.1f"),Step,*Gear->WeaponMesh->GetStaticMesh()->GetName(),Gear->Frame.AimAlpha,R,L);
        FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/FString::Printf(TEXT("View%d.png"),Step),true,false);
    }
    if(Step==83)PC->ConsoleCommand(TEXT("quit"));
}
#endif
