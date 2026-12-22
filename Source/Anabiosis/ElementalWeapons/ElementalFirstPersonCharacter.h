#pragma once

#include "CoreMinimal.h"
#include "AnabiosisCharacter.h"
#include "ElementalFirstPersonCharacter.generated.h"

class UElementalWeaponComponent;
class UElementalWeaponDefinition;

UCLASS()
class ANABIOSIS_API AElementalFirstPersonCharacter : public AAnabiosisCharacter
{
    GENERATED_BODY()
public:
    AElementalFirstPersonCharacter();
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Elemental Weapons")
    TArray<TObjectPtr<UElementalWeaponDefinition>> WeaponLoadout;
    // Retained for old Blueprint serialization; hand initialization no longer uses it.
    UPROPERTY(meta=(DeprecatedProperty, DeprecationMessage="Hand IK no longer requires a VisualPolishDirector."))
    bool bRequireVisualDirector = false;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Elemental Weapons")
    TObjectPtr<UElementalWeaponComponent> ElementalWeapons;
    void ReturnToHub();
    float SoulHealth=100.f;
    float SoulMaxHealth=100.f;
    float SprintSeconds=0.f;
    bool IsSprinting() const { return bSprinting; }
    int32 TrustDelta=0;
    bool bTraining=false;
    int32 Protection[2]={};
    virtual float TakeDamage(float Amount, FDamageEvent const& Event, AController* Source, AActor* Causer) override;
private:
    void EquipPilgrim();
    UPROPERTY() TObjectPtr<class UStaticMesh> Belt;
    UPROPERTY() TObjectPtr<class USkeletalMesh> Pilgrim;
    UPROPERTY() TObjectPtr<class UStaticMesh> Mask;
    UPROPERTY() TObjectPtr<class UStaticMesh> Mantle;
    UPROPERTY() TObjectPtr<class UStaticMesh> Cuff;
    UPROPERTY() TObjectPtr<class UMaterialInterface> Cloth;
    FVector StartPosition;
    float GraceUntil=0;
    float WalkSpeedBeforeSprint=0.f;
    bool bSprinting=false;
protected:
    virtual void BeginPlay() override;
    virtual void Tick(float Dt) override;
    virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
    virtual void UnPossessed() override;
};
