#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "GameFramework/Actor.h"
#include "SoulEconomy.generated.h"

class AElementalFirstPersonCharacter;

USTRUCT(BlueprintType)
struct FSoulShopTier
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, meta=(ClampMin="1")) int32 Price = 1;
    UPROPERTY(EditAnywhere, meta=(ClampMin="0")) float Value = 0;
};

USTRUCT(BlueprintType)
struct FSoulShopProduct
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere) TArray<FSoulShopTier> Tiers;
};

struct FSoulOffer
{
    int32 Level = 0;
    int32 Price = 0;
    float Current = 0;
    float Next = 0;
    FString Lock;
};

UCLASS()
class USoulEconomy : public UWorldSubsystem
{
    GENERATED_BODY()
public:
    int32 Balance() const { return Coins; }
    int64 Collected() const { return TotalCollected; }
    bool Deposit(int32 Amount);
    FSoulOffer GetOffer(const AElementalFirstPersonCharacter& Player, int32 Product, bool bQuestComplete) const;
    FString TryPurchase(AElementalFirstPersonCharacter& Player, int32 Product, bool bQuestComplete, bool bShopOpen, FVector Store);
    void Apply(AElementalFirstPersonCharacter& Player) const;
private:
    int32 Coins = 0;
    int64 TotalCollected = 0;
    int32 Levels[4] = {};
};

UCLASS()
class USoulLootLibrary : public UBlueprintFunctionLibrary
{
    GENERATED_BODY()
public:
    UFUNCTION(BlueprintCallable, Category="Economy")
    static void DropEnemyCoins(AActor* Enemy);
};
