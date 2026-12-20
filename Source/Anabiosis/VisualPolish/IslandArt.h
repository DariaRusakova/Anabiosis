#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "IslandArt.generated.h"

// One batch per module and district. Existing collision and navigation stay on the level proxies.
UCLASS()
class ANABIOSIS_API AIslandModuleBatch : public AActor
{
    GENERATED_BODY()
public:
    AIslandModuleBatch();
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Island")
    TObjectPtr<class UInstancedStaticMeshComponent> Geometry;
};

// Visual child of BP_QuestAngel. The quest owner, interaction origin and rewards are unchanged.
UCLASS()
class ANABIOSIS_API AIslandAdvisor : public AActor
{
    GENERATED_BODY()
public:
    AIslandAdvisor();
    virtual void Tick(float DeltaTime) override;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Advisor")
    TObjectPtr<class UStaticMeshComponent> Robes;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Advisor")
    TObjectPtr<class UStaticMeshComponent> LeftWing;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Advisor")
    TObjectPtr<class UStaticMeshComponent> RightWing;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Advisor")
    TObjectPtr<class UStaticMeshComponent> Codex;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Advisor")
    TObjectPtr<class UStaticMeshComponent> Nimbus;
};
