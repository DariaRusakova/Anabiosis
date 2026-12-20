#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "SoulQuests.generated.h"

UCLASS()
class USoulQuests : public UWorldSubsystem
{
    GENERATED_BODY()
public:
    static constexpr int32 DemonGoal = 5, AngelGoal = 4, TrustReward = 450, RaidReward = 150;
    void Accept();
    void OnFragment();
    void OnRaid();
    void OnKill(const AActor& Enemy);
    bool Accepted() const { return bAccepted; }
    bool SprintUnlocked() const { return bAccepted && bFragment; }
    bool RaidPaid() const { return bPaid; }
    int32 Kills(int32 Side) const { return Counts[Side]; }
    bool Awarded(int32 Side) const { return Rewards[Side]; }
    FString Notification() const;
private:
    void Notify(const FString& Message);
    bool AwardTrust(int32 Side);
    bool bAccepted=false, bFragment=false, bRaid=false, bPaid=false;
    int32 Counts[2]={};
    bool Rewards[2]={};
    FString LastMessage;
    double Until=0;
};
