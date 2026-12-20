#include "SoulQuests.h"
#include "SoulEconomy.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "UObject/StructOnScope.h"
#include "UObject/UnrealType.h"

void USoulQuests::Notify(const FString& Message)
{
    LastMessage=Message;
    Until=GetWorld()->GetTimeSeconds()+4;
}

FString USoulQuests::Notification() const
{
    return GetWorld()->GetTimeSeconds()<Until ? LastMessage : FString();
}

void USoulQuests::Accept()
{
    if(bAccepted)return;
    bAccepted=true;
    Notify(TEXT("Поручения приняты"));
    if(bRaid)OnRaid();
    if(bFragment)Notify(TEXT("Спринт открыт · удерживай Shift"));
}

void USoulQuests::OnFragment()
{
    if(bFragment)return;
    bFragment=true;
    if(bAccepted)Notify(TEXT("Спринт открыт · удерживай Shift"));
}

void USoulQuests::OnRaid()
{
    bRaid=true;
    if(!bAccepted || bPaid)return;
    bPaid=GetWorld()->GetSubsystem<USoulEconomy>()->Deposit(RaidReward);
    if(bPaid)Notify(FString::Printf(TEXT("Защитник кольца · +%d монет"),RaidReward));
}

bool USoulQuests::AwardTrust(int32 Side)
{
    auto* PC=UGameplayStatics::GetPlayerController(this,0);
    auto* HUD=PC?PC->GetHUD():nullptr;
    if(!HUD)return false;
    for(auto* Component:HUD->GetComponents())
    {
        if(Component->GetClass()->GetName()!=TEXT("BPC_Reputation_C"))continue;
        auto* Fn=Component->FindFunction(Side==0?TEXT("AwardAngel"):TEXT("AwardDemon"));
        if(!Fn)return false;
        auto* Amount=FindFProperty<FIntProperty>(Fn,TEXT("Amount"));
        if(!Amount)return false;
        FStructOnScope Args(Fn);
        Amount->SetPropertyValue_InContainer(Args.GetStructMemory(),TrustReward);
        Component->ProcessEvent(Fn,Args.GetStructMemory());
        return true;
    }
    return false;
}

void USoulQuests::OnKill(const AActor& Enemy)
{
    if(!bAccepted)return;
    for(auto* Class=Enemy.GetClass();Class;Class=Class->GetSuperClass())
    {
        const FName Name=Class->GetFName();
        const int32 Side=(Name==TEXT("BP_EnemyDemon_C") || Name==TEXT("BP_FlyingDemon_C"))?0:
            (Name==TEXT("BP_EnemyAngel_C") || Name==TEXT("BP_FlyingAngel_C"))?1:-1;
        if(Side<0)continue;
        if(Rewards[Side])return;
        const int32 Goal=Side==0?DemonGoal:AngelGoal;
        Counts[Side]=FMath::Min(Goal,Counts[Side]+1);
        if(Counts[Side]==Goal && AwardTrust(Side))
        {
            Rewards[Side]=true;
            Notify(FString::Printf(TEXT("Репутация %s · +%d"),Side==0?TEXT("ангелов"):TEXT("демонов"),TrustReward));
        }
        return;
    }
}
