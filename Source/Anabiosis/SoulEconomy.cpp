#include "SoulEconomy.h"
#include "SoulQuests.h"
#include "ElementalWeapons/ElementalFirstPersonCharacter.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundWaveProcedural.h"
#include "UObject/UnrealType.h"

bool USoulEconomy::Deposit(int32 Amount)
{
    if (Amount <= 0 || Amount > MAX_int32 - Coins) return false;
    Coins += Amount;
    TotalCollected += Amount;
    return true;
}

FSoulOffer USoulEconomy::GetOffer(const AElementalFirstPersonCharacter& Player, int32 Product, bool bQuestComplete) const
{
    FSoulOffer Offer;
    if (Product < 0 || Product >= 4 || !Player.ShopProducts.IsValidIndex(Product))
    {
        Offer.Lock = TEXT("Товар недоступен");
        return Offer;
    }
    const auto& Tiers = Player.ShopProducts[Product].Tiers;
    Offer.Level = Levels[Product];
    Offer.Current = Tiers.IsValidIndex(Offer.Level-1) ? Tiers[Offer.Level-1].Value : (Product == 0 ? 100.f : 0.f);
    if (!Tiers.IsValidIndex(Offer.Level))
    {
        Offer.Lock = TEXT("Максимальный уровень");
        return Offer;
    }
    Offer.Price = Tiers[Offer.Level].Price;
    Offer.Next = Tiers[Offer.Level].Value;
    if (Offer.Price <= 0 || !FMath::IsFinite(Offer.Next) || Offer.Next < Offer.Current ||
        (Product >= 2 && Offer.Next > 100))
        Offer.Lock = TEXT("Товар недоступен");
    else if (Product >= 2 && !bQuestComplete)
        Offer.Lock = TEXT("Завершите задание");
    else if (Coins < Offer.Price)
        Offer.Lock = FString::Printf(TEXT("Не хватает %d мон."), Offer.Price - Coins);
    return Offer;
}

FString USoulEconomy::TryPurchase(AElementalFirstPersonCharacter& Player, int32 Product, bool bQuestComplete, bool bShopOpen, FVector Store)
{
    if (!bShopOpen || !Player.CanBeDamaged() || Player.GetWorld() != GetWorld() ||
        UGameplayStatics::GetPlayerPawn(this,0) != &Player || FVector::DistSquared(Player.GetActorLocation(), Store) > FMath::Square(450.0))
        return TEXT("Магазин недоступен");
    const FSoulOffer Offer = GetOffer(Player, Product, bQuestComplete);
    if (!Offer.Lock.IsEmpty()) return Offer.Lock;
    Coins -= Offer.Price;
    ++Levels[Product];
    Apply(Player);
    return {};
}

void USoulEconomy::Apply(AElementalFirstPersonCharacter& Player) const
{
    Player.ApplyHealthUpgrades(GetOffer(Player,0,true).Current, GetOffer(Player,1,true).Current);
    for (int32 Slot = 0; Slot < 2; ++Slot)
        Player.Protection[Slot] = FMath::RoundToInt(GetOffer(Player,Slot+2,true).Current);
}

static void PlayCoinChime(UWorld* World)
{
    auto* Chime = NewObject<USoundWaveProcedural>(GetTransientPackage());
    Chime->SetSampleRate(24000);
    Chime->NumChannels = 1;
    Chime->Duration = .18f;
    TArray<int16> Samples;
    Samples.SetNumUninitialized(4320);
    for (int32 Index = 0; Index < Samples.Num(); ++Index)
    {
        const float Time = Index / 24000.f;
        const float Envelope = FMath::Min(Time * 160.f, 1.f) * FMath::Square(1.f - Index / float(Samples.Num()));
        Samples[Index] = int16(4300.f * Envelope * (FMath::Sin(2 * PI * 1320.f * Time) + .5f * FMath::Sin(2 * PI * 1980.f * Time)));
    }
    Chime->QueueAudio(reinterpret_cast<const uint8*>(Samples.GetData()),Samples.Num()*sizeof(int16));
    UGameplayStatics::PlaySound2D(World,Chime);
}

void USoulLootLibrary::DropEnemyCoins(AActor* Enemy)
{
    static const FName Dropped(TEXT("SoulLootDropped"));
    if (!IsValid(Enemy) || Enemy->ActorHasTag(Dropped)) return;
    const auto* Field = FindFProperty<FIntProperty>(Enemy->GetClass(),TEXT("CoinDrop"));
    if (!Enemy->IsA<APawn>() || Cast<APawn>(Enemy)->IsPlayerControlled()) return;
    if (!Field) return;
    const int32 Amount = Field->GetPropertyValue_InContainer(Enemy);
    auto* World = Enemy->GetWorld();
    if (!World) return;
    Enemy->Tags.AddUnique(Dropped);
    World->GetSubsystem<USoulQuests>()->OnKill(*Enemy);
    if (Amount <= 0) return;
    auto* Economy = World ? World->GetSubsystem<USoulEconomy>() : nullptr;
    if (!Economy || !Economy->Deposit(Amount)) return;
    PlayCoinChime(World);
}
