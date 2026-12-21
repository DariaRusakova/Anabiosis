#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Components/ActorComponent.h"
#include "VisualPolish.generated.h"
class UNiagaraSystem;
class UNiagaraComponent;
class UMaterialInterface;
class UMaterialInstanceDynamic;
class USkeletalMeshComponent;
class UDecalComponent;
class ACharacter;
UENUM(BlueprintType)
enum class EEnemyVisualStyle : uint8 { Demon, FastDemon, Angel, FlyingAngel };

/** Cosmetic observer: does not apply damage or replace AI. */
UCLASS(ClassGroup=(Visual), meta=(BlueprintSpawnableComponent))
class ANABIOSIS_API UEnemyVisualComponent : public UActorComponent
{
 GENERATED_BODY()
public:
 UEnemyVisualComponent();
 UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Visual") EEnemyVisualStyle Style=EEnemyVisualStyle::Demon;
 UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Visual") TObjectPtr<UNiagaraSystem> HitFX;
 UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Visual") TObjectPtr<UNiagaraSystem> DeathFX;
 UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Visual") TArray<TObjectPtr<UMaterialInterface>> OverrideMaterials;
 UPROPERTY(VisibleInstanceOnly,Category="Diagnostics") int32 HitCount=0;
 UPROPERTY(VisibleInstanceOnly,Category="Diagnostics") int32 DeathCount=0;
 UFUNCTION(BlueprintCallable, Category="Visual") void PlayHit(FVector Location);
 UFUNCTION(BlueprintCallable, Category="Visual") void PlayDeath();
protected:
 virtual void BeginPlay() override;
 virtual void EndPlay(const EEndPlayReason::Type Reason) override;
 virtual void TickComponent(float Dt,ELevelTick TickType,FActorComponentTickFunction* Fn) override;
private:
 void SetupVariant();
 void UpdateVariant(float Dt);
 void ShowImpact(FVector Location);
 UPROPERTY() TObjectPtr<class USkeletalMesh> Knight;
 UPROPERTY() TObjectPtr<class UAnimSequence> Hover;
 UPROPERTY() TObjectPtr<class UAnimSequence> Fly;
 UPROPERTY() TObjectPtr<class UAnimSequence> Flinch;
 UPROPERTY() TObjectPtr<UStaticMesh> Dawn;
 UPROPERTY(Transient) TObjectPtr<class UStaticMeshComponent> Shield;
 UPROPERTY() TObjectPtr<UStaticMesh> Vigil;
 UPROPERTY() TObjectPtr<UStaticMesh> Gorget;
 UPROPERTY() TObjectPtr<UStaticMesh> Archon;
 UPROPERTY() TObjectPtr<UStaticMesh> ArchonWings;
 UPROPERTY() TObjectPtr<UStaticMesh> Maw;
 UPROPERTY() TObjectPtr<UStaticMesh> Scutes;
 UPROPERTY() TObjectPtr<UStaticMesh> Ram;
 UPROPERTY() TObjectPtr<UStaticMesh> Basalt;
 UPROPERTY() TObjectPtr<class UAnimSequence> Stand;
 UPROPERTY() TObjectPtr<class UAnimSequence> Jog;
 UPROPERTY() TObjectPtr<class UAnimSequence> Stagger;
 UPROPERTY() TObjectPtr<UStaticMesh> Crest;
 UPROPERTY() TObjectPtr<UStaticMesh> Mantle;
 UPROPERTY() TObjectPtr<UStaticMesh> Halo;
 UPROPERTY() TObjectPtr<UStaticMesh> Aegis;
 UPROPERTY(Transient) TObjectPtr<class UStaticMeshComponent> Shoulders;
 class UStaticMeshComponent* Ornament(UStaticMesh* Model,FName Bone);
 UPROPERTY() TObjectPtr<UStaticMesh> Quad;
 UPROPERTY() TObjectPtr<UMaterialInterface> ImpactStar;
 UPROPERTY(Transient) TObjectPtr<class UStaticMeshComponent> Star;
 UPROPERTY() TObjectPtr<class UAnimSequence> Scuttle;
 UPROPERTY() TObjectPtr<class UAnimSequence> Stalk;
 UPROPERTY() TObjectPtr<UMaterialInterface> Relic;
 UPROPERTY(Transient) TObjectPtr<class UPointLightComponent> HitLight;
 UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> Accent;
 UPROPERTY(Transient) TObjectPtr<class UStaticMeshComponent> Crown;
 FLinearColor Glow;
 float Phase=0,ReactUntil=0;
 bool Moving=false,IsKnight=false;
 UPROPERTY(Transient) TObjectPtr<USkeletalMeshComponent> Mesh;
 UPROPERTY(Transient) TArray<TObjectPtr<UMaterialInstanceDynamic>> Materials;
 FVector BaseLocation=FVector::ZeroVector;
 float PreviousHealth=-1,Flash=0,LastHitTime=-10;
 bool Dead=false;
 UFUNCTION() void Damaged(AActor* Actor,float Damage,const UDamageType* Type,AController* Instigator,AActor* Causer);
 UFUNCTION() void Destroyed(AActor* Actor);
};

UCLASS()
class ANABIOSIS_API AVisualPuddle : public AActor
{
 GENERATED_BODY()
public:
 AVisualPuddle();
 UPROPERTY(VisibleAnywhere,BlueprintReadOnly) TObjectPtr<UDecalComponent> Decal;
};

/** Opt-in map director. Registers newly spawned enemies and bounds ground effects. */
UCLASS()
class ANABIOSIS_API AVisualPolishDirector : public AActor
{
 GENERATED_BODY()
public:
 AVisualPolishDirector();
 static AVisualPolishDirector* ForEffects(UWorld* World);
 UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Effects") TObjectPtr<UNiagaraSystem> FlameFX;
 UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Effects") TObjectPtr<UNiagaraSystem> WaterFX;
 UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Effects") TObjectPtr<UNiagaraSystem> DemonHitFX;
 UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Effects") TObjectPtr<UNiagaraSystem> AngelHitFX;
 UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Effects") TObjectPtr<UNiagaraSystem> DemonDeathFX;
 UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Effects") TObjectPtr<UNiagaraSystem> AngelDeathFX;
 UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Effects") TObjectPtr<UMaterialInterface> PuddleMaterial;
 UPROPERTY(EditAnywhere,Category="Enemies") TArray<TObjectPtr<UMaterialInterface>> DemonMaterials;
 UPROPERTY(EditAnywhere,Category="Enemies") TArray<TObjectPtr<UMaterialInterface>> FastDemonMaterials;
 UPROPERTY(EditAnywhere,Category="Enemies") TArray<TObjectPtr<UMaterialInterface>> AngelMaterials;
 UPROPERTY(EditAnywhere,Category="Enemies") TArray<TObjectPtr<UMaterialInterface>> FlyingAngelMaterials;
 UFUNCTION(BlueprintCallable,Category="Effects") void WaterImpact(FVector Point,FVector Normal);
 UFUNCTION(BlueprintCallable,Category="Effects") void WeaponImpact(FVector Point,FVector Normal,bool Water);
protected:
 virtual void BeginPlay() override;
 virtual void EndPlay(const EEndPlayReason::Type Reason) override;
 virtual void Tick(float Dt) override;
private:
 struct FGroundPatch
 {
  FVector Center;
  TArray<TWeakObjectPtr<AActor>> Sources;
  TWeakObjectPtr<UNiagaraComponent> Flame;
  TWeakObjectPtr<class UPointLightComponent> Glow;
 };
 TArray<FGroundPatch> Burning;
 TWeakObjectPtr<UStaticMeshComponent> KeeperVisual;
 UPROPERTY() TObjectPtr<UStaticMesh> KeeperModel;
 UPROPERTY() TObjectPtr<UNiagaraSystem> GroundFireFX;
 void RegisterGroundFire(AActor* Source);
 void UpdateGroundFire();
 bool bEffectsOnly=false;
 void SetupAtmosphere();
 void UpdateAtmosphere();
 void SpawnSigil(ACharacter* Demon);
 void TickSigils();
 UPROPERTY() TObjectPtr<UMaterialInterface> SkyMaterial;
 UPROPERTY() TObjectPtr<UMaterialInterface> SigilMaterial;
 UPROPERTY() TObjectPtr<UStaticMesh> SigilPlane;
 UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> SkyInstance;
 UPROPERTY(Transient) TObjectPtr<class UExponentialHeightFogComponent> FogLayer;
 UPROPERTY(Transient) TObjectPtr<class ULightComponent> SunLight;
 TMap<TWeakObjectPtr<class UStaticMeshComponent>,float> Sigils;
 float LastRealm=-5;
#if WITH_EDITOR
 void CaptureAtmosphere();
 void ReviewEncounters();
 void ReviewCast();
 TWeakObjectPtr<AActor> CastTarget;
 void ReviewViewModels();
 int32 ReviewStep=0;
#endif
 void ConfigureProjectile(AActor* Actor);
 FDelegateHandle GameplaySpawnHandle;
 void RunSmokeTest(float Dt);
 float SmokeElapsed=0; int32 SmokeStage=0; bool SmokePass=true;
 TArray<TWeakObjectPtr<ACharacter>> SmokeEnemies;
 TWeakObjectPtr<AVisualPuddle> SmokePuddle;
 TWeakObjectPtr<ACharacter> SmokeDamageTarget;
 float SmokeInitialHealth=0;
 int32 SmokeFireShots=0,SmokeWaterShots=0;
 FDelegateHandle SmokeSpawnHandle;
 float ScanRemaining=0,LastWater=-10,LastImpact=-10;
 int32 DemonCount=0,AngelCount=0;
 TArray<TWeakObjectPtr<AVisualPuddle>> Puddles;
};
