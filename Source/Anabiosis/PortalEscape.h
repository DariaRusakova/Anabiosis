#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameFramework/Actor.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "PortalEscape.generated.h"

class APortalObjective;
class APlayerController;
class APawn;
class UBoxComponent;
class UStaticMeshComponent;
class UTextRenderComponent;
class USoundBase;

UCLASS()
class UPortalEnemyLibrary : public UBlueprintFunctionLibrary
{
    GENERATED_BODY()
public:
    UFUNCTION(BlueprintPure, meta=(DefaultToSelf="Enemy", HidePin="Enemy"))
    static bool PortalIgnoresPlayer(bool ReputationIgnores, const AActor* Enemy);
    UFUNCTION(BlueprintCallable, Category="Combat", meta=(DefaultToSelf="HealthComponent", HidePin="HealthComponent"))
    static void InitializeEnemyHealth(UActorComponent* HealthComponent);
};

UENUM()
enum class EPortalPhase : uint8 { Collecting, Defending, Open, Finished, Defeated };
UENUM()
enum class EFragmentState : uint8 { World, Carried, Installed };

USTRUCT(BlueprintType)
struct FPortalEnemyGroup
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere) TSubclassOf<APawn> EnemyClass;
    UPROPERTY(EditAnywhere, meta=(ClampMin="1")) int32 Count = 1;
    UPROPERTY(EditAnywhere, meta=(ClampMin="0")) float DelaySeconds = 0;
    UPROPERTY(EditAnywhere) FName SpawnGroup;
};

USTRUCT(BlueprintType)
struct FPortalRaid
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, meta=(ClampMin="0")) float WarningSeconds = 3;
    UPROPERTY(EditAnywhere) TArray<FPortalEnemyGroup> Groups;
};

UCLASS()
class APortalFragment : public AActor
{
    GENERATED_BODY()
public:
    APortalFragment();
    UPROPERTY(EditAnywhere) FName FragmentId;
    UPROPERTY(EditAnywhere) FText DisplayName;
    UPROPERTY(EditAnywhere) TArray<TSubclassOf<APawn>> GuardClasses;
    UPROPERTY(EditAnywhere) TArray<FVector> GuardOffsets;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Mesh;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UBoxComponent> Interaction;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UTextRenderComponent> Symbol;
    EFragmentState State = EFragmentState::World;
    void ShowAtOrigin();
    void UpdateGuards();
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
private:
    TArray<TWeakObjectPtr<APawn>> Guards;
    TArray<FVector> GuardHomes;
    FTransform Origin;
};

UCLASS(ClassGroup=Gameplay, meta=(BlueprintSpawnableComponent))
class UPortalRaidComponent : public UActorComponent
{
    GENERATED_BODY()
public:
    UPortalRaidComponent();
    UPROPERTY(EditAnywhere, Category="Boss", meta=(ClampMin="1", ClampMax="2"))
    float BossScale = 1.6f;
    UPROPERTY(EditAnywhere, Category="Boss", meta=(ClampMin="1"))
    float BossHealthMultiplier = 8.f;
    UPROPERTY(EditAnywhere, Category="Boss", meta=(ClampMin="1"))
    float BossDamageMultiplier = 1.2f;
    UPROPERTY(EditAnywhere, Category="Boss", meta=(ClampMin="0"))
    int32 BossCoinDrop = 300;
    static float DamageMultiplier(const AActor* Causer);
    UPROPERTY(EditAnywhere) TArray<FPortalRaid> Raids;
    // Each point is a world-space position with a tag matching SpawnGroup.
    UPROPERTY(EditAnywhere) TArray<TObjectPtr<AActor>> SpawnPoints;
    bool Validate() const;
    void Start(int32 Index, float ExtraWarning = 0);
    void Cancel();
    int32 Remaining() const;
    FText Describe(const APawn* Player) const;
    bool CanRetry() const { return bRetry; }
protected:
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* Fn) override;
private:
    UFUNCTION() void OnEnemyDeath(AActor* Killer, AActor* DeadActor);
    UFUNCTION() void OnEnemyDestroyed(AActor* Actor);
    struct FEnemy
    {
        bool bBoss = false;
        FPortalEnemyGroup Group;
        TWeakObjectPtr<APawn> Pawn;
        FVector LastLocation = FVector::ZeroVector;
        float Due = 0;
        float LastMovement = 0;
        int32 Attempts = 0;
        bool bDead = false;
    };
    UPROPERTY() TSubclassOf<APawn> BossClass;
    APawn* Spawn(const FPortalEnemyGroup& Group, const APawn* Player, float Scale);
    TArray<FEnemy> Enemies;
    int32 RaidId = 0;
    int32 ActiveId = INDEX_NONE;
    float WarningUntil = 0;
    bool bRetry = false;
};

UCLASS()
class APortalObjective : public AActor
{
    GENERATED_BODY()
public:
    APortalObjective();
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Survival", meta=(ClampMin="1"))
    int32 MaxDeathsPerStage = 3;
    UPROPERTY(EditInstanceOnly) TArray<TObjectPtr<APortalFragment>> Fragments;
    UPROPERTY(EditAnywhere) TArray<FVector> SocketOffsets;
    UPROPERTY(EditAnywhere) TObjectPtr<USoundBase> OpenSound;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UBoxComponent> Exit;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UBoxComponent> Interaction;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Surface;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UPortalRaidComponent> Raid;
    static APortalObjective* Find(const UWorld* World);
    bool Interact(APlayerController* PC);
    FString Prompt(APlayerController* PC) const;
    FString Status(const APawn* Player) const;
    EPortalPhase GetPhase() const { return Phase; }
    bool HasEnded() const { return Phase == EPortalPhase::Finished || Phase == EPortalPhase::Defeated; }
    int32 DeathLimit() const { return FMath::Max(1, MaxDeathsPerStage); }
    int32 RemainingLives() const { return FMath::Max(0, DeathLimit() - DeathsSinceInstall); }
    bool ShouldShowLifeRefill() const;
    bool RegisterPlayerDeath(APawn* Player);
    bool TryPickup(APortalFragment* Fragment, APawn* Player);
    bool TryInstall(APawn* Player);
    void HandleRaidCleared();
    void HandleReturnToHub(APawn* Player);
    bool TryEscape(APawn* Player);
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
private:
    UFUNCTION() void EnterExit(UPrimitiveComponent* Component, AActor* Actor,
        UPrimitiveComponent* Other, int32 BodyIndex, bool bSweep, const FHitResult& Hit);
    AActor* LookTarget(APlayerController* PC) const;
    APortalFragment* Carried() const;
    int32 Installed() const;
    bool IsPlayer(const APawn* Pawn) const;
    EPortalPhase Phase = EPortalPhase::Collecting;
    bool bValid = false;
    int32 DeathsSinceInstall = 0;
    uint64 LastDeathFrame = MAX_uint64;
    double ShowLifeRefillUntil = 0;
    void RestartAfterDefeat();
#if WITH_EDITOR
    void RunDeathLimitSmoke(class AElementalFirstPersonCharacter& Player);
    double DeathSmokeNextStep = 0;
    bool bDeathSmokeFallStarted = false;
    float SmokeDeadline = 0;
    int32 SmokeStep = 0;
    int32 SmokeAttempt = 0;
    bool bSmokeOrdersVerified = false;
    bool bSmokeBossVerified = false;
#endif
};
