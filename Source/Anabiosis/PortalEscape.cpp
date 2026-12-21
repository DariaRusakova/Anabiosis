#include "PortalEscape.h"
#include "SoulQuests.h"
#include "AIController.h"
#include "ElementalWeapons/ElementalFirstPersonCharacter.h"
#include "ElementalWeapons/ElementalWeaponComponent.h"
#include "SoulEconomy.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "NavigationSystem.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"
#include "UObject/UnrealType.h"
#if WITH_EDITOR
#include "GameFramework/HUD.h"
#include "UnrealClient.h"
#endif

namespace
{
const FName BossTag(TEXT("PortalBoss"));
const FName RaiderTag(TEXT("PortalRaider"));

UActorComponent* Health(APawn* Pawn)
{
    if (!IsValid(Pawn)) return nullptr;
    for (auto* Component : Pawn->GetComponents())
        if (Component->GetClass()->GetName() == TEXT("BPC_Health_C")) return Component;
    return nullptr;
}

bool Dead(APawn* Pawn)
{
    auto* Component = Health(Pawn);
    const auto* Flag = Component ? FindFProperty<FBoolProperty>(Component->GetClass(), TEXT("bIsDead")) : nullptr;
    return Flag && Flag->GetPropertyValue_InContainer(Component);
}

APawn* SpawnEnemy(UWorld* World, TSubclassOf<APawn> Class, FVector Point, bool Raider, float Scale = 1.f)
{
    const FTransform Transform(FRotator::ZeroRotator, Point, FVector(Scale));
    auto* Enemy = World->SpawnActorDeferred<APawn>(Class, Transform, nullptr, nullptr,
        ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButDontSpawnIfColliding);
    if (!Enemy) return nullptr;
    if (Raider) Enemy->Tags.AddUnique(RaiderTag);
    Enemy->FinishSpawning(Transform);
    if (!IsValid(Enemy)) return nullptr;
    if (!Enemy->GetController()) Enemy->SpawnDefaultController();
    if (auto* AI = Cast<AAIController>(Enemy->GetController()); AI && Health(Enemy))
    {
        if (Raider)
            if (auto* Blackboard = AI->GetBlackboardComponent())
                Blackboard->SetValueAsBool(TEXT("HasSeenPlayer"), true);
        return Enemy;
    }
    Enemy->Destroy();
    return nullptr;
}

APawn* SpawnOnFloor(UWorld* World, TSubclassOf<APawn> Class, const FVector& Point, bool Raider, float Scale = 1.f)
{
    const auto* Character = Cast<ACharacter>(Class->GetDefaultObject());
    const float Height = Character ? Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 96;
    static const FVector Offsets[] = {
        FVector::ZeroVector, FVector(-155,0,0), FVector(155,0,0), FVector(0,-155,0),
        FVector(0,155,0), FVector(-240,-160,0), FVector(240,-160,0),
    };
    for (const FVector& Offset : Offsets)
    {
        const FVector Candidate = Point + Offset;
        FHitResult Floor;
        FCollisionQueryParams Query(SCENE_QUERY_STAT(PortalSpawnFloor), true);
        if (!World->LineTraceSingleByChannel(Floor, Candidate + FVector(0,0,95),
            Candidate - FVector(0,0,380), ECC_Visibility, Query) || Floor.ImpactNormal.Z < .65f) continue;
        if (Floor.GetActor() && Floor.GetActor()->IsA<APawn>()) continue;
        if (auto* Enemy = SpawnEnemy(World, Class, Floor.ImpactPoint + FVector(0,0,Height*Scale+10), Raider, Scale)) return Enemy;
    }
    return nullptr;
}

FString Direction(const APawn* Pawn, FVector Target)
{
    if (!Pawn) return FString();
    float Angle = FMath::FindDeltaAngleDegrees(Pawn->GetControlRotation().Yaw,
        (Target - Pawn->GetActorLocation()).Rotation().Yaw);
    if (FMath::Abs(Angle) > 135) return TEXT("позади");
    if (Angle > 45) return TEXT("справа");
    if (Angle < -45) return TEXT("слева");
    return TEXT("впереди");
}
}

bool UPortalEnemyLibrary::PortalIgnoresPlayer(bool ReputationIgnores, const AActor* Enemy)
{
    return ReputationIgnores && (!Enemy || !Enemy->ActorHasTag(RaiderTag));
}

void UPortalEnemyLibrary::InitializeEnemyHealth(UActorComponent* HealthComponent)
{
    auto* Enemy = HealthComponent ? Cast<APawn>(HealthComponent->GetOwner()) : nullptr;
    if (!Enemy || Enemy->IsPlayerControlled() || !FindFProperty<FIntProperty>(Enemy->GetClass(), TEXT("CoinDrop"))) return;
    const auto* Health = FindFProperty<FNumericProperty>(Enemy->GetClass(), TEXT("Health"));
    auto* Maximum = FindFProperty<FNumericProperty>(HealthComponent->GetClass(), TEXT("MaxHealth"));
    if (!Health || !Maximum || !Health->IsFloatingPoint() || !Maximum->IsFloatingPoint()) return;
    const double Value = Health->GetFloatingPointPropertyValue(Health->ContainerPtrToValuePtr<void>(Enemy));
    Maximum->SetFloatingPointPropertyValue(Maximum->ContainerPtrToValuePtr<void>(HealthComponent), FMath::Max(1.0, Value));
}

APortalFragment::APortalFragment()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.TickInterval = .5f;
    Interaction = CreateDefaultSubobject<UBoxComponent>(TEXT("Interaction"));
    SetRootComponent(Interaction);
    Interaction->SetBoxExtent(FVector(36,36,54));
    Interaction->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Interaction->SetCollisionResponseToAllChannels(ECR_Ignore);
    Interaction->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
    Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("FragmentMesh"));
    Mesh->SetupAttachment(Interaction);
    Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Crystal(TEXT("/Engine/BasicShapes/Cone"));
    Mesh->SetStaticMesh(Crystal.Object);
    Mesh->SetRelativeScale3D(FVector(.35,.35,.85));
    Symbol = CreateDefaultSubobject<UTextRenderComponent>(TEXT("Symbol"));
    Symbol->SetupAttachment(Interaction);
    Symbol->SetHorizontalAlignment(EHTA_Center);
    Symbol->SetWorldSize(34);
    Symbol->SetRelativeLocation(FVector(0,0,90));
}

void APortalFragment::BeginPlay()
{
    Super::BeginPlay();
    Origin = GetActorTransform();
    // The HUD draws the localized name with the same Cyrillic font as the prompts.
    Symbol->SetVisibility(false);
    UpdateGuards();
}

void APortalFragment::ShowAtOrigin()
{
    SetActorTransform(Origin);
    SetActorHiddenInGame(false);
    SetActorEnableCollision(true);
    UpdateGuards();
}

void APortalFragment::UpdateGuards()
{
    Guards.SetNum(GuardClasses.Num());
    GuardHomes.SetNum(GuardClasses.Num());
    for (int32 Index = 0; Index < Guards.Num(); ++Index)
    {
        if (Guards[Index].IsValid() && !Dead(Guards[Index].Get())) continue;
        if (!GuardOffsets.IsValidIndex(Index) || !GuardClasses[Index]) continue;
        Guards[Index] = SpawnOnFloor(GetWorld(), GuardClasses[Index], Origin.TransformPosition(GuardOffsets[Index]), false);
        if (auto* Guard = Guards[Index].Get()) GuardHomes[Index] = Guard->GetActorLocation();
        else UE_LOG(LogTemp, Warning, TEXT("%s could not place guard %d"), *GetName(), Index);
    }
}

void APortalFragment::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (State != EFragmentState::World) return;
    for (int32 Index = 0; Index < Guards.Num(); ++Index)
        if (auto* Guard = Guards[Index].Get(); Guard && !Dead(Guard) && GuardOffsets.IsValidIndex(Index)
            && FVector::Dist2D(Guard->GetActorLocation(), Origin.GetLocation()) > 950)
        {
            if (auto* AI = Cast<AAIController>(Guard->GetController()))
            {
                AI->StopMovement();
                AI->ClearFocus(EAIFocusPriority::Gameplay);
                if (auto* Blackboard = AI->GetBlackboardComponent())
                    Blackboard->SetValueAsBool(TEXT("HasSeenPlayer"), false);
            }
            Guard->TeleportTo(GuardHomes[Index], Guard->GetActorRotation());
        }
}

UPortalRaidComponent::UPortalRaidComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.TickInterval = .2f;
    static ConstructorHelpers::FClassFinder<APawn> Demon(TEXT("/Game/VisualPolish/BP_EnemyDemonNormal"));
    BossClass = Demon.Class;
}

float UPortalRaidComponent::DamageMultiplier(const AActor* Causer)
{
    if (IsValid(Causer) && Causer->ActorHasTag(BossTag))
        if (auto* Portal = Cast<APortalObjective>(Causer->GetOwner()))
            return Portal->Raid->BossDamageMultiplier;
    return 1.f;
}

bool UPortalRaidComponent::Validate() const
{
    if (!BossClass || Raids.Num() != 3 || !SpawnPoints.ContainsByPredicate([](const AActor* Point)
        { return IsValid(Point) && Point->ActorHasTag(TEXT("South")); })) return false;
    for (const auto& Raid : Raids)
    {
        if (Raid.Groups.IsEmpty() || Raid.WarningSeconds < 0) return false;
        for (const auto& Group : Raid.Groups)
        {
            if (!Group.EnemyClass || Group.Count < 1 || Group.DelaySeconds < 0 ||
                !SpawnPoints.ContainsByPredicate([&](const AActor* Point)
                { return IsValid(Point) && Point->ActorHasTag(Group.SpawnGroup); })) return false;
        }
    }
    return true;
}

void UPortalRaidComponent::Start(int32 Index, float ExtraWarning)
{
    Cancel();
    const auto& Raid = Raids[Index];
    ActiveId = ++RaidId;
    WarningUntil = GetWorld()->GetTimeSeconds() + Raid.WarningSeconds + ExtraWarning;
    if (Index == Raids.Num() - 1)
    {
        auto& Boss = Enemies.AddDefaulted_GetRef();
        Boss.bBoss = true;
        Boss.Group.EnemyClass = BossClass;
        Boss.Group.SpawnGroup = TEXT("South");
        Boss.Due = WarningUntil;
    }
    for (const auto& Group : Raid.Groups)
        for (int32 Number = 0; Number < Group.Count; ++Number)
        {
            auto& Enemy = Enemies.AddDefaulted_GetRef();
            Enemy.Group = Group;
            Enemy.Due = WarningUntil + Group.DelaySeconds;
        }
}

void UPortalRaidComponent::Cancel()
{
    ActiveId = INDEX_NONE;
    ++RaidId;
    bRetry = false;
    for (auto& Enemy : Enemies)
        if (auto* Pawn = Enemy.Pawn.Get())
        {
            if (auto* Component = Health(Pawn))
                if (const auto* Property = FindFProperty<FMulticastDelegateProperty>(Component->GetClass(), TEXT("OnDeath")))
                {
                    FScriptDelegate Delegate;
                    Delegate.BindUFunction(this, GET_FUNCTION_NAME_CHECKED(UPortalRaidComponent, OnEnemyDeath));
                    Property->RemoveDelegate(Delegate, Component);
                }
            Pawn->OnDestroyed.RemoveDynamic(this, &UPortalRaidComponent::OnEnemyDestroyed);
            Pawn->Destroy();
        }
    Enemies.Reset();
}

void UPortalRaidComponent::EndPlay(const EEndPlayReason::Type Reason)
{
    Cancel();
    Super::EndPlay(Reason);
}

int32 UPortalRaidComponent::Remaining() const
{
    return Enemies.FilterByPredicate([](const FEnemy& Enemy) { return !Enemy.bDead; }).Num();
}

void UPortalRaidComponent::OnEnemyDeath(AActor*, AActor* DeadActor)
{
    if (ActiveId == INDEX_NONE || !DeadActor) return;
    const TWeakObjectPtr<AActor> Identity(DeadActor);
    for (auto& Enemy : Enemies)
        if (Enemy.Pawn.HasSameIndexAndSerialNumber(Identity)) { Enemy.bDead = true; return; }
}

void UPortalRaidComponent::OnEnemyDestroyed(AActor* Actor)
{
    const auto* Pawn = Cast<APawn>(Actor);
    if (ActiveId == INDEX_NONE || !Pawn) return;
    for (auto* Component : Pawn->GetComponents())
    {
        if (!Component || Component->GetClass()->GetName() != TEXT("BPC_Health_C")) continue;
        if (const auto* Flag = FindFProperty<FBoolProperty>(Component->GetClass(), TEXT("bIsDead"));
            Flag && Flag->GetPropertyValue_InContainer(Component))
            OnEnemyDeath(nullptr, Actor);
        return;
    }
}

FText UPortalRaidComponent::Describe(const APawn* Player) const
{
    if (bRetry) return FText::FromString(TEXT("Подойди к кольцу, чтобы повторить рейд"));
    FString Bearing;
    for (const auto& Enemy : Enemies)
    {
        if (Enemy.bDead) continue;
        if (auto* Pawn = Enemy.Pawn.Get()) Bearing = Direction(Player, Pawn->GetActorLocation());
        else for (const auto& Point : SpawnPoints)
            if (Point && Point->ActorHasTag(Enemy.Group.SpawnGroup))
            { Bearing = Direction(Player, Point->GetActorLocation()); break; }
        if (!Bearing.IsEmpty()) break;
    }
    if (!Enemies.IsEmpty() && Enemies[0].bBoss && !Enemies[0].bDead)
        return FText::FromString(FString::Printf(TEXT("Босс · %s · осталось %d"), *Bearing, Remaining()));
    const TCHAR* Label = GetWorld()->GetTimeSeconds() < WarningUntil
        ? TEXT("Приближается рейд") : TEXT("Отрази рейд");
    return FText::FromString(FString::Printf(TEXT("%s · %s · осталось %d"), Label, *Bearing, Remaining()));
}

APawn* UPortalRaidComponent::Spawn(const FPortalEnemyGroup& Group, const APawn* Player, float Scale)
{
    auto* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
    const bool bSmoke = FParse::Param(FCommandLine::Get(), TEXT("PortalEscapeSmoke"));
    for (int32 Pass = 0; Pass < 2; ++Pass)
    {
        for (const auto& Point : SpawnPoints)
        {
            if (!Point || !Point->ActorHasTag(Group.SpawnGroup)) continue;
            FVector Position = Point->GetActorLocation();
            if (Pass == 1 && bSmoke)
                UE_LOG(LogTemp, Display, TEXT("PORTAL_SPAWN %s %s player %s"), *Point->GetName(),
                    *Position.ToString(), *Player->GetActorLocation().ToString());
            if (FVector::Dist2D(Position, Player->GetActorLocation()) < 540) continue;
            FNavLocation Ground;
            if (Pass == 0)
            {
                if (!Nav || !Nav->ProjectPointToNavigation(Position, Ground, FVector(250,250,330))) continue;
                Position = Ground.Location + FVector(0,0,105);
            }
            if (Pass == 1)
            {
                const auto* Character = Cast<ACharacter>(Group.EnemyClass->GetDefaultObject());
                const float HalfHeight = Character ? Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 96;
                Position.Z += FMath::Max(0.f, HalfHeight * Scale + 15.f - 108.f);
                if (auto* Pawn = SpawnEnemy(GetWorld(), Group.EnemyClass, Position, true, Scale)) return Pawn;
            }
            if (auto* Pawn = SpawnOnFloor(GetWorld(), Group.EnemyClass, Position, true, Scale)) return Pawn;
            if (Pass == 1)
                UE_LOG(LogTemp, Verbose, TEXT("Raid point %s at %s is blocked for %s"),
                    *Point->GetName(), *Position.ToString(), *GetNameSafe(Group.EnemyClass.Get()));
        }
    }
    return nullptr;
}

void UPortalRaidComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* Fn)
{
    Super::TickComponent(DeltaTime, TickType, Fn);
    if (ActiveId == INDEX_NONE) return;
    auto* Player = UGameplayStatics::GetPlayerPawn(this, 0);
    if (!Player) return;
    const float Now = GetWorld()->GetTimeSeconds();
    bool Failed = false;
    for (auto& Enemy : Enemies)
    {
        if (Enemy.bDead) continue;
        if (auto* Pawn = Enemy.Pawn.Get())
        {
            if (Dead(Pawn)) { Enemy.bDead = true; continue; }
            if (FVector::DistSquared2D(Pawn->GetActorLocation(), Enemy.LastLocation) > FMath::Square(85.f))
            {
                Enemy.LastMovement = Now;
                Enemy.LastLocation = Pawn->GetActorLocation();
            }
            if (Now - Enemy.LastMovement < 18 || FVector::Dist2D(Pawn->GetActorLocation(), Player->GetActorLocation()) < 900)
                continue;
            Pawn->Destroy();
            Enemy.Pawn.Reset();
        }
        if (Now < Enemy.Due) continue;
        if (Enemy.Attempts >= 4)
        {
            UE_LOG(LogTemp, Warning, TEXT("Raid exhausted spawn attempts for %s in group %s"),
                *GetNameSafe(Enemy.Group.EnemyClass.Get()), *Enemy.Group.SpawnGroup.ToString());
            Failed = true;
            break;
        }
        ++Enemy.Attempts;
        Enemy.Pawn = Spawn(Enemy.Group, Player, Enemy.bBoss ? BossScale : 1.f);
        Enemy.Due = Now + 1;
        if (auto* Pawn = Enemy.Pawn.Get())
        {
            Enemy.LastLocation = Pawn->GetActorLocation();
            Enemy.LastMovement = Now;
            if (Enemy.bBoss)
            {
                auto* HP = Health(Pawn);
                auto* Max = FindFProperty<FNumericProperty>(HP->GetClass(), TEXT("MaxHealth"));
                auto* Current = FindFProperty<FNumericProperty>(HP->GetClass(), TEXT("CurrentHealth"));
                if (!Max || !Current || !Max->IsFloatingPoint() || !Current->IsFloatingPoint())
                {
                    UE_LOG(LogTemp, Error, TEXT("Portal boss requires numeric BPC_Health properties"));
                    Pawn->Destroy();
                    Failed = true;
                    break;
                }
                void* Value = Max->ContainerPtrToValuePtr<void>(HP);
                const double Base = Max->GetFloatingPointPropertyValue(Value);
                Max->SetFloatingPointPropertyValue(Value, Base * BossHealthMultiplier);
                Current->SetFloatingPointPropertyValue(Current->ContainerPtrToValuePtr<void>(HP), Base * BossHealthMultiplier);
                Pawn->Tags.AddUnique(BossTag);
                if (auto* CoinDrop = FindFProperty<FIntProperty>(Pawn->GetClass(), TEXT("CoinDrop")))
                    CoinDrop->SetPropertyValue_InContainer(Pawn, BossCoinDrop);
                Pawn->SetOwner(GetOwner());
                UE_LOG(LogTemp, Display, TEXT("Portal boss %s HP %.0f -> %.0f scale %.2f position %s"),
                    *Pawn->GetName(), Base, Base * BossHealthMultiplier, Pawn->GetActorScale3D().Z, *Pawn->GetActorLocation().ToString());
            }
            Pawn->OnDestroyed.AddUniqueDynamic(this, &UPortalRaidComponent::OnEnemyDestroyed);
            auto* Component = Health(Pawn);
            if (const auto* Property = FindFProperty<FMulticastDelegateProperty>(Component->GetClass(), TEXT("OnDeath")))
            {
                FScriptDelegate Delegate;
                Delegate.BindUFunction(this, GET_FUNCTION_NAME_CHECKED(UPortalRaidComponent, OnEnemyDeath));
                Property->AddDelegate(Delegate, Component);
            }
        }
    }
    if (Failed)
    {
        UE_LOG(LogTemp, Warning, TEXT("%s raid %d could not place or recover an enemy"), *GetOwner()->GetName(), ActiveId);
        Cancel();
        bRetry = true;
    }
    else if (Remaining() == 0)
    {
        ActiveId = INDEX_NONE;
        CastChecked<APortalObjective>(GetOwner())->HandleRaidCleared();
    }
}

APortalObjective::APortalObjective()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bStartWithTickEnabled = false;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("PortalRoot")));
    Interaction = CreateDefaultSubobject<UBoxComponent>(TEXT("Interaction"));
    Interaction->SetupAttachment(GetRootComponent());
    Interaction->SetBoxExtent(FVector(155,38,160));
    Interaction->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Interaction->SetCollisionResponseToAllChannels(ECR_Ignore);
    Interaction->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
    Exit = CreateDefaultSubobject<UBoxComponent>(TEXT("Exit"));
    Exit->SetupAttachment(GetRootComponent());
    Exit->SetBoxExtent(FVector(92,22,118));
    Exit->SetCollisionProfileName(TEXT("OverlapAllDynamic"));
    Surface = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Surface"));
    Surface->SetupAttachment(GetRootComponent());
    Surface->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Disc(TEXT("/Engine/BasicShapes/Cylinder"));
    Surface->SetStaticMesh(Disc.Object);
    Surface->SetRelativeRotation(FRotator(0,0,90));
    Surface->SetRelativeScale3D(FVector(2.5,2.5,.04));
    Surface->SetVisibility(false);
    Raid = CreateDefaultSubobject<UPortalRaidComponent>(TEXT("Raid"));
    SocketOffsets = { FVector(-128,0,66), FVector(0,0,139), FVector(128,0,66) };
}

void APortalObjective::BeginPlay()
{
    Super::BeginPlay();
    TSet<FName> Ids;
    for (const auto& Fragment : Fragments)
        if (Fragment && !Fragment->FragmentId.IsNone()) Ids.Add(Fragment->FragmentId);
    bValid = Fragments.Num() == 3 && Ids.Num() == 3 && SocketOffsets.Num() == 3 && Raid->Validate();
    for (const auto& Fragment : Fragments)
        if (!Fragment || Fragment->GuardClasses.IsEmpty() || Fragment->GuardClasses.Num() != Fragment->GuardOffsets.Num() ||
            Fragment->GuardClasses.ContainsByPredicate([](TSubclassOf<APawn> Class){ return !Class; }))
            bValid = false;
    if (!bValid) UE_LOG(LogTemp, Error, TEXT("%s has invalid portal configuration"), *GetName());
    Exit->OnComponentBeginOverlap.AddDynamic(this, &APortalObjective::EnterExit);
#if WITH_EDITOR
    if (FParse::Param(FCommandLine::Get(), TEXT("PortalEscapeSmoke")) ||
        FParse::Param(FCommandLine::Get(), TEXT("DeathLimitSmoke")))
    {
        SmokeDeadline = GetWorld()->GetTimeSeconds() + 115;
        SetActorTickEnabled(true);
    }
#endif
}

void APortalObjective::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
#if WITH_EDITOR
    auto* Player = Cast<AElementalFirstPersonCharacter>(UGameplayStatics::GetPlayerPawn(this,0));
    if (FParse::Param(FCommandLine::Get(), TEXT("DeathLimitSmoke")))
    {
        if (Player) RunDeathLimitSmoke(*Player);
        return;
    }
    auto Finish = [&](bool Success, const TCHAR* Reason)
    {
        UE_LOG(LogTemp, Display, TEXT("PORTAL_ESCAPE_SMOKE %s %s"), Success ? TEXT("PASS") : TEXT("FAIL"), Reason);
        SetActorTickEnabled(false);
        if (auto* PC = UGameplayStatics::GetPlayerController(this,0)) PC->ConsoleCommand(TEXT("quit"));
    };
    if (!bValid || GetWorld()->GetTimeSeconds() > SmokeDeadline)
    { Finish(false, TEXT("configuration or timeout")); return; }
    if (!Player) return;
    if (Phase == EPortalPhase::Defeated)
    { Finish(false, TEXT("test player defeated")); return; }
    if (Player->MaxSoulHealth < 1000.f)
        Player->ApplyHealthUpgrades(1000.f, 0.f);
    if (!bSmokeOrdersVerified)
    {
        // Isolate the raid scenario from ambient enemy attacks on the enlarged team map.
        // DeathLimitSmoke independently exercises lethal damage and restart.
        const int32 Orders[6][3] = {{0,1,2},{0,2,1},{1,0,2},{1,2,0},{2,0,1},{2,1,0}};
        for (const auto& Order : Orders)
        {
            for (int32 Index = 0; Index < 3; ++Index)
            {
                if (!TryPickup(Fragments[Order[Index]], Player) || !TryInstall(Player) || Installed() != Index + 1 ||
                    Phase != EPortalPhase::Defending || TryEscape(Player))
                { Finish(false, TEXT("order transitions")); return; }
                Raid->Cancel();
                if (Index < 2) HandleRaidCleared();
            }
            for (auto& Fragment : Fragments)
            {
                Fragment->State = EFragmentState::World;
                Fragment->ShowAtOrigin();
            }
            Phase = EPortalPhase::Collecting;
        }
        bSmokeOrdersVerified = true;
        UE_LOG(LogTemp, Display, TEXT("PORTAL_ESCAPE_SMOKE six installation orders verified"));
    }
    if (Phase == EPortalPhase::Finished)
    {
        if (FParse::Param(FCommandLine::Get(), TEXT("PortalSmokeFromMenu"))) SetActorTickEnabled(false);
        else Finish(true, TEXT("three installations, real enemy deaths, return and exit"));
        return;
    }
    if (Phase == EPortalPhase::Open)
    {
        if (!bSmokeBossVerified) { Finish(false,TEXT("boss missing")); return; }
        Player->SetActorLocation(Exit->GetComponentLocation(), false, nullptr, ETeleportType::TeleportPhysics);
        if (Phase != EPortalPhase::Finished || TryEscape(Player)) Finish(false,TEXT("exit overlap"));
        return;
    }
    if (Raid->CanRetry())
    { Finish(false, TEXT("enemy spawn exhausted retries")); return; }
    if (Phase == EPortalPhase::Collecting)
    {
        if (SmokeStep == 0)
        {
            if (TryInstall(Player) || TryEscape(Player) || !TryPickup(Fragments[2],Player))
            { Finish(false,TEXT("initial guards")); return; }
            Player->ReturnToHub();
            if (Carried() || Fragments[2]->State != EFragmentState::World)
            { Finish(false,TEXT("carried fragment return")); return; }
        }
        const int32 Order[] = {2,0,1};
        if (!TryPickup(Fragments[Order[SmokeStep]],Player) || TryPickup(Fragments[(Order[SmokeStep]+1)%3],Player) ||
            !TryInstall(Player) || TryInstall(Player) || TryEscape(Player))
        { Finish(false,TEXT("pickup or installation")); return; }
        ++SmokeStep;
    }
    if (Phase == EPortalPhase::Defending)
    {
        for (TActorIterator<APawn> It(GetWorld()); It; ++It)
            if (It->ActorHasTag(RaiderTag) && !Dead(*It))
            {
                const bool bBoss = It->ActorHasTag(BossTag);
                if (SmokeAttempt < SmokeStep && (SmokeStep < 3 || bBoss))
                {
                    SmokeAttempt = SmokeStep;
                    Player->ReturnToHub();
                    return;
                }
                if (bBoss)
                {
                    if (Raid->Remaining() > 1) continue;
                    if (SmokeStep != 3 || bSmokeBossVerified || TryEscape(Player) ||
                        !FMath::IsNearlyEqual(It->GetActorScale3D().Z, double(Raid->BossScale)) ||
                        UPortalRaidComponent::DamageMultiplier(*It) != Raid->BossDamageMultiplier)
                    { Finish(false,TEXT("boss settings or duplicate")); return; }
                    auto* HP = Health(*It);
                    auto* Current = FindFProperty<FNumericProperty>(HP->GetClass(), TEXT("CurrentHealth"));
                    if (!Current) { Finish(false,TEXT("boss health property")); return; }
                    auto Read = [&]() { return Current->GetFloatingPointPropertyValue(Current->ContainerPtrToValuePtr<void>(HP)); };
                    const double Before = Read();
                    UGameplayStatics::ApplyDamage(*It, Before * .25, Player->GetController(), Player, UDamageType::StaticClass());
                    if (Dead(*It) || Read() >= Before) { Finish(false,TEXT("boss health")); return; }
                    const float PlayerBefore = Player->SoulHealth;
                    UGameplayStatics::ApplyDamage(Player, 25.f, It->GetController(), *It, UDamageType::StaticClass());
                    const float Lost = PlayerBefore - Player->SoulHealth;
                    if (!FMath::IsNearlyEqual(Lost, 25.f * Raid->BossDamageMultiplier, .01f))
                    { Finish(false,TEXT("boss outgoing damage")); return; }
                    UE_LOG(LogTemp, Display, TEXT("PORTAL_BOSS player lost %.1f HP for 25 base damage"), Lost);
                    bSmokeBossVerified = true;
                    UE_LOG(LogTemp, Display, TEXT("PORTAL_BOSS PASS retry HP %.0f -> %.0f damage x%.2f"), Before, Read(), Raid->BossDamageMultiplier);
                }
                const int32 BeforeCoins = GetWorld()->GetSubsystem<USoulEconomy>()->Balance();
                UGameplayStatics::ApplyDamage(*It, 5000, Player->GetController(), Player, UDamageType::StaticClass());
                if (bBoss)
                {
                    const int32 Earned = GetWorld()->GetSubsystem<USoulEconomy>()->Balance() - BeforeCoins;
                    if (Earned != Raid->BossCoinDrop) { Finish(false,TEXT("boss reward")); return; }
                    UE_LOG(LogTemp, Display, TEXT("PORTAL_BOSS PASS reward %d"), Earned);
                }
            }
    }
#endif
}

APortalObjective* APortalObjective::Find(const UWorld* World)
{
    if (World) for (TActorIterator<APortalObjective> It(World); It; ++It) return *It;
    return nullptr;
}

bool APortalObjective::IsPlayer(const APawn* Pawn) const
{
    return bValid && IsValid(Pawn) && Pawn == UGameplayStatics::GetPlayerPawn(this, 0);
}

APortalFragment* APortalObjective::Carried() const
{
    for (const auto& Fragment : Fragments) if (Fragment && Fragment->State == EFragmentState::Carried) return Fragment;
    return nullptr;
}

int32 APortalObjective::Installed() const
{
    return Fragments.FilterByPredicate([](const APortalFragment* Fragment)
    { return Fragment && Fragment->State == EFragmentState::Installed; }).Num();
}

AActor* APortalObjective::LookTarget(APlayerController* PC) const
{
    if (!PC || !IsPlayer(PC->GetPawn())) return nullptr;
    FVector Eye;
    FRotator View;
    PC->GetPlayerViewPoint(Eye, View);
    FHitResult Hit;
    FCollisionQueryParams Params(SCENE_QUERY_STAT(PortalInteract), false, PC->GetPawn());
    GetWorld()->LineTraceSingleByChannel(Hit, Eye, Eye + View.Vector() * 240, ECC_Visibility, Params);
    auto* Target = Hit.GetActor();
    return Target == this || Fragments.Contains(Cast<APortalFragment>(Target)) ? Target : nullptr;
}

bool APortalObjective::Interact(APlayerController* PC)
{
    auto* Target = LookTarget(PC);
    if (!Target) return false;
    if (Target == this)
    {
        if (Phase == EPortalPhase::Defending && Raid->CanRetry()) Raid->Start(Installed()-1);
        else TryInstall(PC->GetPawn());
    }
    else TryPickup(Cast<APortalFragment>(Target), PC->GetPawn());
    return true;
}

FString APortalObjective::Prompt(APlayerController* PC) const
{
    auto* Target = LookTarget(PC);
    if (!Target) return {};
    if (Target == this)
    {
        if (Phase == EPortalPhase::Defending && Raid->CanRetry()) return TEXT("[ E ]   Повторить рейд");
        if (Phase == EPortalPhase::Collecting)
            return Carried() ? TEXT("[ E ]   Вставить осколок") : TEXT("Найди осколок портала");
        return {};
    }
    if (Phase == EPortalPhase::Defending) return TEXT("Сначала отрази рейд");
    if (Carried()) return TEXT("Сначала отнеси осколок к порталу");
    return FString::Printf(TEXT("[ E ]   Взять осколок «%s»"), *CastChecked<APortalFragment>(Target)->DisplayName.ToString());
}

FString APortalObjective::Status(const APawn* Player) const
{
    if (!bValid) return {};
    FString Progress = FString::Printf(TEXT("Портал %d/3"), Installed());
    if (Phase == EPortalPhase::Defending) return Progress + TEXT(" · ") + Raid->Describe(Player).ToString();
    if (Phase == EPortalPhase::Open) return Progress + TEXT(" · Войди в портал");
    if (const auto* Fragment = Carried())
        return Progress + FString::Printf(TEXT(" · Несёшь «%s» · база %s"), *Fragment->DisplayName.ToString(),
            *Direction(Player, GetActorLocation()));
    return Progress + TEXT(" · Найди три осколка портала");
}

bool APortalObjective::TryPickup(APortalFragment* Fragment, APawn* Player)
{
    if (!IsPlayer(Player) || Phase != EPortalPhase::Collecting || Carried() || !Fragment ||
        !Fragments.Contains(Fragment) || Fragment->State != EFragmentState::World) return false;
    Fragment->State = EFragmentState::Carried;
    GetWorld()->GetSubsystem<USoulQuests>()->OnFragment();
    Fragment->SetActorHiddenInGame(true);
    Fragment->SetActorEnableCollision(false);
    return true;
}

bool APortalObjective::TryInstall(APawn* Player)
{
    auto* Fragment = Carried();
    if (!IsPlayer(Player) || Phase != EPortalPhase::Collecting || !Fragment) return false;
    Fragment->State = EFragmentState::Installed;
    Phase = EPortalPhase::Defending;
    DeathsSinceInstall = 0;
    ShowLifeRefillUntil = GetWorld()->GetTimeSeconds() + 2.5;
    Fragment->SetActorLocation(GetActorTransform().TransformPosition(SocketOffsets[Fragments.IndexOfByKey(Fragment)]));
    Fragment->SetActorHiddenInGame(false);
    Raid->Start(Installed()-1);
    return true;
}

void APortalObjective::HandleRaidCleared()
{
    if (Phase != EPortalPhase::Defending) return;
    Phase = Installed() == 3 ? EPortalPhase::Open : EPortalPhase::Collecting;
    GetWorld()->GetSubsystem<USoulQuests>()->OnRaid();
    if (Phase == EPortalPhase::Open)
    {
        Interaction->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Surface->SetVisibility(true);
        if (OpenSound) UGameplayStatics::PlaySoundAtLocation(this, OpenSound, GetActorLocation());
    }
}

void APortalObjective::HandleReturnToHub(APawn* Player)
{
    if (!IsPlayer(Player) || HasEnded()) return;
    if (auto* Fragment = Carried())
    {
        Fragment->State = EFragmentState::World;
        Fragment->ShowAtOrigin();
    }
    if (Phase == EPortalPhase::Defending) Raid->Start(Installed()-1, 3);
}

bool APortalObjective::ShouldShowLifeRefill() const
{
    return GetWorld()->GetTimeSeconds() < ShowLifeRefillUntil;
}

bool APortalObjective::RegisterPlayerDeath(APawn* Player)
{
    if (!IsValid(Player) || Player != UGameplayStatics::GetPlayerPawn(this, 0) ||
        HasEnded() || LastDeathFrame == GFrameCounter) return false;
    LastDeathFrame = GFrameCounter;
    if (!bValid) return true;

    ++DeathsSinceInstall;
    if (RemainingLives() > 0) return true;

    Phase = EPortalPhase::Defeated;
    Raid->Cancel();
    Exit->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Interaction->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    if (auto* PC = Cast<APlayerController>(Player->GetController()); PC && GetWorld()->IsPaused())
        PC->SetPause(false);
    if (auto* Hero = Cast<AElementalFirstPersonCharacter>(Player)) Hero->StopForDefeat();
    FTimerHandle RestartTimer;
    GetWorldTimerManager().SetTimer(RestartTimer,this,&APortalObjective::RestartAfterDefeat,3.f,false);
    return false;
}

void APortalObjective::RestartAfterDefeat()
{
    if (Phase == EPortalPhase::Defeated)
        UGameplayStatics::OpenLevel(this,TEXT("/Game/Maps/L_VisualPolish"));
}

void APortalObjective::EnterExit(UPrimitiveComponent*, AActor* Actor, UPrimitiveComponent* Other, int32, bool, const FHitResult&)
{
    auto* Pawn = Cast<APawn>(Actor);
    if (Pawn && Other == Pawn->GetRootComponent()) TryEscape(Pawn);
}

bool APortalObjective::TryEscape(APawn* Player)
{
    if (!IsPlayer(Player) || Phase != EPortalPhase::Open) return false;
    auto* PC = Cast<APlayerController>(Player->GetController());
    if (!PC) return false;
    Phase = EPortalPhase::Finished;
    Exit->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Player->SetCanBeDamaged(false);
    Player->DisableInput(PC);
    return true;
}

#if WITH_EDITOR
void APortalObjective::RunDeathLimitSmoke(AElementalFirstPersonCharacter& Player)
{
    static bool bAwaitingReload = false;
    auto* PC = Cast<APlayerController>(Player.GetController());
    const double Now = GetWorld()->GetTimeSeconds();
    if (!PC) return;
    auto Check = [&](bool bPass, const TCHAR* What)
    {
        UE_LOG(LogTemp, Display, TEXT("DEATH_LIMIT_SMOKE %s %s"), bPass ? TEXT("PASS") : TEXT("FAIL"), What);
        if (!bPass)
        {
            SetActorTickEnabled(false);
            PC->ConsoleCommand(TEXT("quit"));
        }
        return bPass;
    };
    if (HasEnded()) return;
    if (Now > SmokeDeadline)
    {
        Check(false,TEXT("timeout"));
        return;
    }
    if (Now < DeathSmokeNextStep || Now < 1 || !Player.ElementalWeapons->IsReady()) return;

    auto* Economy = GetWorld()->GetSubsystem<USoulEconomy>();
    const auto* HUD = PC->GetHUD();
    const auto* QuestComplete = HUD ? FindFProperty<FBoolProperty>(HUD->GetClass(),TEXT("QuestComplete")) : nullptr;
    if (bAwaitingReload)
    {
        int32 Portals = 0;
        int32 FragmentActors = 0;
        for (TActorIterator<APortalObjective> It(GetWorld()); It; ++It) ++Portals;
        for (TActorIterator<APortalFragment> It(GetWorld()); It; ++It) ++FragmentActors;
        const bool bCleanWorld = Portals == 1 && FragmentActors == 3 && Installed() == 0 && !Carried() &&
            RemainingLives() == DeathLimit() && Player.SoulHealth == 100 && Player.MaxSoulHealth == 100 &&
            Economy && Economy->Balance() == 0 &&
            QuestComplete && !QuestComplete->GetPropertyValue_InContainer(HUD) &&
            Player.CanBeDamaged() && !PC->IsMoveInputIgnored() && !PC->IsLookInputIgnored() &&
            Player.GetCharacterMovement()->IsWalking();
        if (Check(bCleanWorld,TEXT("real reload restores player, quest, wallet and unique portal actors")) &&
            Check(TryPickup(Fragments[0],&Player),TEXT("fragment can be collected after reload")))
            PC->ConsoleCommand(TEXT("quit"));
        SetActorTickEnabled(false);
        bAwaitingReload = false;
        return;
    }

    if (SmokeStep == 0)
    {
        FParse::Value(FCommandLine::Get(),TEXT("DeathLimit="),MaxDeathsPerStage);
        Player.ReturnToHub();
        if (!Check(RemainingLives() == DeathLimit(),TEXT("service teleport preserves lives"))) return;
        DeathSmokeNextStep = Now + 3.2;
        ++SmokeStep;
        return;
    }
    if (SmokeStep == 1)
    {
        const int32 Before = RemainingLives();
        bAwaitingReload = Before == 1;
        UGameplayStatics::ApplyDamage(&Player,10000,PC,&Player,nullptr);
        Player.HandlePlayerDeath();
        if (!Check(RemainingLives() == Before - 1,TEXT("lethal damage and duplicate signal subtract one life"))) return;
        if (Before == 1)
        {
            Check(Phase == EPortalPhase::Defeated && !Player.CanBeDamaged(),TEXT("limit one loses on first death"));
            return;
        }
        UGameplayStatics::ApplyDamage(&Player,10000,PC,&Player,nullptr);
        if (!Check(Player.SoulHealth == Player.MaxSoulHealth && RemainingLives() == Before - 1,TEXT("respawn grace"))) return;
        ++SmokeStep;
        return;
    }
    if (SmokeStep == 2)
    {
        if (!bDeathSmokeFallStarted)
        {
            if (!Check(TryPickup(Fragments[0],&Player) && RemainingLives() == DeathLimit()-1,
                TEXT("pickup preserves spent life"))) return;
            bDeathSmokeFallStarted = true;
            Player.SetActorLocation(FVector(0,0,-850),false,nullptr,ETeleportType::TeleportPhysics);
            Player.GetCharacterMovement()->SetMovementMode(MOVE_Falling);
            return;
        }
        if (RemainingLives() == DeathLimit()-1) return;
        if (!Check(!Carried() && Fragments[0]->State == EFragmentState::World && RemainingLives() == DeathLimit()-2,
            TEXT("fall costs one life and returns carried fragment"))) return;
        ++SmokeStep;
    }
    const int32 FragmentIndex = SmokeStep - 3;
    if (FragmentIndex < 3)
    {
        if (FragmentIndex > 0)
        {
            Player.HandlePlayerDeath();
            Player.ReturnToHub();
            const int32 AfterRestart = RemainingLives();
            Raid->Cancel();
            HandleRaidCleared();
            if (!Check(AfterRestart == DeathLimit()-1 && RemainingLives()==AfterRestart,
                TEXT("raid restart and clear preserve spent life"))) return;
        }
        const int32 Before = RemainingLives();
        if (!Check(Before < DeathLimit() && !TryInstall(&Player) && RemainingLives()==Before &&
            TryPickup(Fragments[FragmentIndex],&Player) && RemainingLives()==Before &&
            TryInstall(&Player) && RemainingLives()==DeathLimit() && !TryInstall(&Player),
            TEXT("only successful installation restores all lives"))) return;
        if (FragmentIndex == 2)
        {
            const bool bPurchased = Economy && Economy->Deposit(80) &&
                Economy->TryPurchase(Player,0,true,true,Player.GetActorLocation()).IsEmpty();
            if (QuestComplete) QuestComplete->SetPropertyValue_InContainer(const_cast<AHUD*>(HUD),true);
            if (!Check(bPurchased && Player.MaxSoulHealth==125 && QuestComplete && Economy->Balance()==50,
                TEXT("run contains purchase and quest progress"))) return;
        }
        ++SmokeStep;
        return;
    }
    const int32 Before = RemainingLives();
    auto CountRaiders = [&]()
    {
        int32 Raiders = 0;
        for (TActorIterator<APawn> It(GetWorld()); It; ++It)
            if (It->ActorHasTag(RaiderTag) && !Dead(*It)) ++Raiders;
        return Raiders;
    };
    if (Before == 1 && CountRaiders() == 0) return;
    bAwaitingReload = Before == 1;
    Player.HandlePlayerDeath();
    if (!Check(RemainingLives()==Before-1 && Installed()==3 && Economy->Balance()==50,
        TEXT("raid death costs exactly one and preserves progress"))) return;
    if (Before == 1)
        Check(Phase==EPortalPhase::Defeated && Raid->Remaining()==0 && CountRaiders()==0 &&
            Economy->Collected()==80 && !TryEscape(&Player),
            TEXT("exact limit cancels live raid and enters defeat without payout"));
}
#endif
