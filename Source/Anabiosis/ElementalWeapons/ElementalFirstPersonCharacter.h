#pragma once

#include "CoreMinimal.h"
#include "AnabiosisCharacter.h"
#include "SoulEconomy.h"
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
    void HandlePlayerDeath();
    void StopForDefeat();
    UPROPERTY(EditDefaultsOnly, Category="Quests", meta=(ClampMin="1"))
    float SprintSpeed=1200.f;
    bool IsSprinting() const { return bSprinting; }
    void StopSprint();
    virtual void Tick(float DeltaSeconds) override;
    float SoulHealth=100.f;
    float MaxSoulHealth=100.f;
    UPROPERTY(EditDefaultsOnly, Category="Economy", meta=(ToolTip="Order: maximum health, regeneration, fire protection, water protection"))
    TArray<FSoulShopProduct> ShopProducts;
    void ApplyHealthUpgrades(float Maximum, float Regeneration);
    bool IsRegenerating() const;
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
    float PreSprintSpeed=0;
    bool bSprinting=false;
    float RegenerationRate=0;
    float RegenerateAfter=0;
    float LastRegenerationUpdate=0;
    FTimerHandle RegenerationTimer;
    void UpdateRegeneration();
    void SyncBlueprintHealth();
protected:
    virtual void BeginPlay() override;
    virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
    virtual void UnPossessed() override;
};
