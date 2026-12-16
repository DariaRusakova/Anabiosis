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
    int32 Protection[2]={};
    virtual float TakeDamage(float Amount, FDamageEvent const& Event, AController* Source, AActor* Causer) override;
private:
    FVector StartPosition;
    float GraceUntil=0;
protected:
    virtual void BeginPlay() override;
    virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
    virtual void UnPossessed() override;
};
