#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "WeaponMotionState.h"
#include "ElementalWeaponComponent.generated.h"

class AElementalFirstPersonCharacter;
class UElementalWeaponDefinition;
class UEnhancedInputComponent;
class UEnhancedInputLocalPlayerSubsystem;
class UInputAction;
class UInputMappingContext;
class USceneComponent;
class UStaticMeshComponent;
class UAnimSequence;
class UStaticMesh;
class UNiagaraComponent;
class AVisualPolishDirector;

struct FElementalArmTargets
{
    UAnimSequence* Pose = nullptr;
    FVector RightHand = FVector::ZeroVector, LeftHand = FVector::ZeroVector;
    FVector RightElbow = FVector::ZeroVector, LeftElbow = FVector::ZeroVector;
    FRotator WristRotation = FRotator::ZeroRotator;
    bool Valid = false;
};

UCLASS(ClassGroup=(Weapons), meta=(BlueprintSpawnableComponent))
class ANABIOSIS_API UElementalWeaponComponent : public UActorComponent
{
    GENERATED_BODY()
public:
    UElementalWeaponComponent();
    void BindInputs(UInputComponent* Input);
    void ReleaseInput();
    bool IsReady() const;
    int32 CurrentGun() const { return GunNumber; }
    int32 EquippedSlot() const { return Frame.WeaponIndex; }
    int32 CompletedReloads=0;
    bool IsReloading() const { return ReloadDuration>0; }
    float ReloadAlpha() const { return IsReloading()?ReloadTime/ReloadDuration:0.f; }
    void CancelForMenu() { StopFire(); StopAim(); }
    FElementalArmTargets GetArmTargets() const;
protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* TickFunction) override;
private:
    friend class AVisualPolishDirector;
    UPROPERTY(Transient) TObjectPtr<AElementalFirstPersonCharacter> Character;
    UPROPERTY(Transient) TObjectPtr<USceneComponent> WeaponRoot;
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> WeaponMesh;
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> StreamMesh;
    UPROPERTY(Transient) TObjectPtr<UNiagaraComponent> NiagaraStream;
    UPROPERTY(Transient) TObjectPtr<UNiagaraComponent> FlameHeart;
    UPROPERTY() TObjectPtr<class UNiagaraSystem> HeartSystem;
    void StopPlume();
    TWeakObjectPtr<AVisualPolishDirector> VisualDirector;
    UPROPERTY() TObjectPtr<UStaticMesh> StreamShape;
    UPROPERTY(Transient) TObjectPtr<UInputMappingContext> Mapping;
    UPROPERTY(Transient) TObjectPtr<UInputAction> FireAction;
    UPROPERTY(Transient) TObjectPtr<UInputAction> AimAction;

    TWeakObjectPtr<UEnhancedInputLocalPlayerSubsystem> InputSubsystem;
    TWeakObjectPtr<UEnhancedInputComponent> BoundInput;
    TArray<uint32> BindingHandles;
    AnabiosisWeapons::MotionState Motion;
    AnabiosisWeapons::MotionFrame Frame;
    FRotator PreviousLook = FRotator::ZeroRotator;
    float HipFOV = 75;
    bool bGameplayFiring=false, bGameplaySelectionReady=false;
    TWeakObjectPtr<USceneComponent> GameplayMuzzle;
    void SetGameplayFiring(bool Firing);

    UPROPERTY(Transient) TObjectPtr<UInputAction> ReloadAction;
    TWeakObjectPtr<UActorComponent> Magazine;
    TWeakObjectPtr<AActor> ReloadGun;
    float ReloadTime=0, ReloadDuration=0;
    void StartReload();
    void TickReload(float Dt);
    bool SpawningPair=false;
    bool bTrigger = false, bAiming = false, bHaveLook = false;
    int32 QueuedWeapon = -1;
    bool bEquip=false;
    float SprintBlend=0, VerticalLag=0;
    void StartFire();
    void StopFire();
    void StartAim();
    void StopAim();
    void SelectFlame();
    void SelectWater();
    void ApplyWeapon();
    void UpdateStream();
    struct FWaterDrop
    {
        TWeakObjectPtr<class USphereComponent> Sphere;
        TWeakObjectPtr<class UProjectileMovementComponent> Movement;
        FVector Origin;
        float Phase;
        FVector Previous;
        FVector Direction;
    };
    TArray<FWaterDrop> Drops;
    UPROPERTY(Transient) TObjectPtr<class UInstancedStaticMeshComponent> WaterInstances;
    float LastSpray=-1.f;
    struct FFlameShot
    {
        TWeakObjectPtr<UProjectileMovementComponent> Movement;
        FVector Origin;
        float Range;
    };
    TArray<FFlameShot> FlameShots;
    UPROPERTY() TObjectPtr<UStaticMesh> Guns[2];
    UPROPERTY() TObjectPtr<UStaticMesh> FlashModels[2];
    UPROPERTY() TObjectPtr<UStaticMesh> TrailModels[2];
    UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> FlashMesh;
    UPROPERTY(Transient) TObjectPtr<class UPointLightComponent> FlashLight;
    TWeakObjectPtr<AActor> ActiveGun;
    int32 GunNumber=0;
    double LastEmission=-10;
    void RequestSlot(int32 Slot);
    void SyncWeapon();
    void RoundSpawned(AActor* Round,bool Rifle);
    UFUNCTION() void RoundEnded(AActor* Round);
    void LimitFlameTravel(float Dt);
    FVector ShotAxis=FVector::ZeroVector;
    void LaunchParticle(AActor* Shot,USphereComponent* Sphere,UProjectileMovementComponent* Movement,bool Water,FVector Axis);
    void UpdateWaterParticles();
    UFUNCTION() void WaterParticleEnded(AActor* Shot);
    void EmitSpray(const FHitResult& Hit);
    UFUNCTION() void ParticleHit(UPrimitiveComponent* Self,AActor* Other,UPrimitiveComponent* Surface,FVector Impulse,const FHitResult& Hit);
    UElementalWeaponDefinition* Definition() const;
};
