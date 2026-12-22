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
 void PlayFactionStrike(bool Casting=false);
 void CancelSpell();
 FVector CastingOrigin() const;
 void BeginArrival();
 float ArrivalAge=10.f;
protected:
 virtual void BeginPlay() override;
 virtual void EndPlay(const EEndPlayReason::Type Reason) override;
 virtual void TickComponent(float Dt,ELevelTick TickType,FActorComponentTickFunction* Fn) override;
private:
 void SetupVariant();
 void UpdateVariant(float Dt);
 void ShowImpact(FVector Location);
 UPROPERTY() TArray<TObjectPtr<UStaticMesh>> Forms;
 UPROPERTY(Transient) TArray<TObjectPtr<class UStaticMeshComponent>> Parts;
 FRotator Facing=FRotator::ZeroRotator;
 int32 Form=0;
 float Phase=0,Gait=0;
 UPROPERTY() TObjectPtr<UStaticMesh> Quad;
 UPROPERTY() TObjectPtr<UMaterialInterface> ImpactStar;
 UPROPERTY(Transient) TObjectPtr<class UStaticMeshComponent> Star;
 UPROPERTY(Transient) TObjectPtr<class UPointLightComponent> HitLight;
 float PreviousHealth=-1,Flash=0,LastHitTime=-10;
 double FactionStrikeAt=-10;
 bool bCasting=false;
 float CastBlend=0;
 UPROPERTY() TObjectPtr<UStaticMeshComponent> Charge;
 UPROPERTY() TObjectPtr<UMaterialInterface> CastGold;
 UPROPERTY() TObjectPtr<UMaterialInterface> CastRed;
 UPROPERTY() TObjectPtr<UStaticMesh> CastOrb;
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
 int32 Installed=0;
 bool Carrying=false;
 TWeakObjectPtr<AActor> Gate;
 TWeakObjectPtr<AActor> Shop;
 AActor* Objective(const FVector& Position) const;
 bool InteractGate(APawn* Player);
 static constexpr int32 StageCount=3;
 bool CanExitGate() const { return Installed==StageCount && bBossDefeated; }
 int32 RaidRemaining() const;
 bool IsTraining() const { return bTraining; }
 int32 TrainingStep=0;
 bool bTraining=false;
 bool BossPending=false;
 bool HasBoss() const { return Boss.IsValid(); }
 bool IsAngelBoss() const;
 static void ReadFactionTrust(const class AHUD* HUD,int32& Angel,int32& Demon);
 float BossHealthFraction() const;
 int32 DefeatedRaiders=0;
 int32 EnemyRegenSuppression=0;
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
 void SetupRepair();
 void UpdateRepair(float Dt);
 void StartRaid();
 ACharacter* SpawnGateEnemy(const FVector& Point,TSubclassOf<ACharacter> EnemyClass,bool bFinalBoss);
 void UpdateFactionCombat(float Dt);
 void ReleaseFactionCombat();
 UFUNCTION() void GateEnemyDestroyed(AActor* Actor);
 struct FGateEnemy
 {
  TWeakObjectPtr<ACharacter> Actor;
  float PreviousHealth=0;
  float RecoverAt=0;
 };
 TArray<FGateEnemy> Raiders;
 FGateEnemy BossState;
 TWeakObjectPtr<ACharacter> Boss;
 UPROPERTY() TSubclassOf<ACharacter> GateDemonClass;
 UPROPERTY() TSubclassOf<ACharacter> GateAngelClass;
 UPROPERTY() TSubclassOf<ACharacter> GateFastDemonClass;
 UPROPERTY() TSubclassOf<ACharacter> GateFlyingAngelClass;
 struct FFactionFight
 {
  TWeakObjectPtr<APawn> Target;
  TWeakObjectPtr<class AAIController> Controller;
  double NextMove=0, StrikeAt=0, NextAttack=0;
  bool bSpell=false;
  bool bRestoreActorTick=false, bPausedBrain=false, bIgnoredPlayer=false;
 };
 TMap<TWeakObjectPtr<ACharacter>,FFactionFight> FactionFights;
 void ReleaseFactionFighter(ACharacter& Fighter,const FFactionFight& Fight);
 float FactionScanRemaining=0;
 TOptional<bool> bFinalBossAngel;
 bool bBossDefeated=false;
 float NextBossAttempt=0;
 TArray<TWeakObjectPtr<AActor>> Fragments;
 TArray<TWeakObjectPtr<AActor>> Stages[StageCount];
 struct FGroundPatch
 {
  FVector Center;
  TArray<TWeakObjectPtr<AActor>> Sources;
  TWeakObjectPtr<UNiagaraComponent> Flame;
  TWeakObjectPtr<class UPointLightComponent> Glow;
 };
 TArray<FGroundPatch> Burning;
 UPROPERTY() TObjectPtr<UNiagaraSystem> GroundFireFX;
 void RegisterGroundFire(AActor* Source);
 void UpdateGroundFire();
 bool bEffectsOnly=false;
 void SetupAtmosphere();
 void UpdateAtmosphere();
 void SpawnSigil(FVector Point,bool Angel,bool BossSpawn);
 UPROPERTY() TObjectPtr<UMaterialInterface> AngelSigil;
 UPROPERTY() TSubclassOf<ACharacter> WingedDemon;
 UPROPERTY() TSubclassOf<ACharacter> HeraldAngel;
 UPROPERTY() TObjectPtr<UStaticMesh> LessonStone;
 UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> LessonPickup;
 UPROPERTY() TObjectPtr<class UStaticMesh> SpellShape;
 UPROPERTY() TObjectPtr<UMaterialInterface> SpellGold;
 UPROPERTY() TObjectPtr<UMaterialInterface> SpellRed;
 struct FSpell
 {
  TWeakObjectPtr<ACharacter> Source;
  TWeakObjectPtr<UStaticMeshComponent> Body;
  TWeakObjectPtr<UStaticMeshComponent> Tail;
  FVector Velocity;
  float Damage;
  double Expiry;
  bool Angel;
 };
 TArray<FSpell> Spells;
 void CastSpell(ACharacter* Source, APawn* Target,float Damage);
 void AdvanceSpells(float Dt);
 enum class EArrival : uint8 {Island,Raid,Guardian,Training};
 struct FArrival
 {
  TSubclassOf<ACharacter> Type;
  FVector Floor;
  double Time;
  EArrival Source;
  bool Angel;
 };
 TArray<FArrival> Pending;
 struct FIslandGroup
 {
  TArray<FVector> Sites;
  TArray<TWeakObjectPtr<ACharacter>> Members;
  double Next=0;
  int32 Last=INDEX_NONE;
 };
 FIslandGroup Islands[2];
 void QueueEnemy(FVector Point,TSubclassOf<ACharacter> Type,EArrival Source);
 void UpdateArrivals();
 void SetupAdventure();
 void UpdateTutorial();
 TWeakObjectPtr<ACharacter> PracticeTarget;
 int32 LessonReloadStart=0;
 bool bTrainingWon=false;
 UFUNCTION() void PracticeEnded(AActor* Actor);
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
 float ScanRemaining=0,LastImpact=-10;
 int32 DemonCount=0,AngelCount=0;
 TArray<TWeakObjectPtr<AVisualPuddle>> Puddles;
};
