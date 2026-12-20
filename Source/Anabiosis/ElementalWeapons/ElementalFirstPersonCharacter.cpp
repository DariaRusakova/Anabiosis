#include "ElementalFirstPersonCharacter.h"
#include "PortalEscape.h"
#include "SoulHUD.h"
#include "SoulQuests.h"
#include "TimerManager.h"
#include "ElementalWeaponComponent.h"
#include "ElementalFirstPersonAnimInstance.h"
#include "Camera/CameraComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/SkeletalMesh.h"
#if WITH_EDITOR
#include "Camera/CameraActor.h"
#include "UnrealClient.h"
#endif
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "UObject/UnrealType.h"

AElementalFirstPersonCharacter::AElementalFirstPersonCharacter()
{
    ShopProducts.SetNum(4);
    ShopProducts[0].Tiers = {{30,125},{60,150},{100,175}};
    ShopProducts[1].Tiers = {{40,1},{80,2},{120,3}};
    ShopProducts[2].Tiers = {{30,10},{70,20}};
    ShopProducts[3] = ShopProducts[2];
    static ConstructorHelpers::FObjectFinder<USkeletalMesh> Body(TEXT("/Game/Characters/Mannequins/Meshes/SKM_Quinn_Simple"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Face(TEXT("/Game/VisualPolish/Eclipse/SM_PilgrimMask"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cape(TEXT("/Game/VisualPolish/Eclipse/SM_PilgrimMantle"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Wrist(TEXT("/Game/VisualPolish/Eclipse/SM_PilgrimCuff"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Finish(TEXT("/Game/VisualPolish/Encounter/M_Relic"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> BeltMesh(TEXT("/Game/VisualPolish/Eclipse/SM_PilgrimBelt"));
    Belt=BeltMesh.Object;
    Pilgrim=Body.Object; Mask=Face.Object; Mantle=Cape.Object; Cuff=Wrist.Object; Cloth=Finish.Object;
    ElementalWeapons = CreateDefaultSubobject<UElementalWeaponComponent>(TEXT("ElementalWeapons"));
}

void AElementalFirstPersonCharacter::EquipPilgrim()
{
    if(!Pilgrim || !Cloth)return;
    const FReferenceSkeleton& Bones=Pilgrim->GetRefSkeleton();
    for(auto* Body:{GetMesh(),GetFirstPersonMesh()})
    {
        const bool Local=Body==GetFirstPersonMesh();
        Body->SetSkeletalMeshAsset(Pilgrim);
        Body->EmptyOverrideMaterials();
        for(int32 Slot=0;Slot<Body->GetNumMaterials();++Slot)
        {
            if(auto* Material=Body->CreateDynamicMaterialInstance(Slot,Cloth))
            {
                Material->SetVectorParameterValue(TEXT("Enamel"),Slot?FLinearColor(.16,.085,.055):FLinearColor(.045,.065,.105));
                Material->SetVectorParameterValue(TEXT("Glow"),FLinearColor(7,9,16));
            }
        }
        auto Attach=[&](UStaticMesh* Asset,FName Socket,FQuat Rot,FVector Offset)
        {
            auto* Part=NewObject<UStaticMeshComponent>(this);
            Part->SetStaticMesh(Asset);
            Part->SetupAttachment(Body,Socket);
            Part->SetRelativeLocationAndRotation(Offset,Rot);
            Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Part->SetCanEverAffectNavigation(false);
            Part->SetCastShadow(!Local);
            Part->SetOnlyOwnerSee(Local);
            Part->SetOwnerNoSee(!Local);
            Part->FirstPersonPrimitiveType=Body->FirstPersonPrimitiveType;
            Part->RegisterComponent();
            return Part;
        };
        // Align bracers with each forearm in the bind pose, including the mirrored wrist.
        for(FName Hand:{FName(TEXT("hand_l")),FName(TEXT("hand_r"))})
        {
            const int32 Id=Bones.FindBoneIndex(Hand);
            if(!Cuff || Id==INDEX_NONE)continue;
            const FVector Wrist=Bones.GetRefBonePose()[Id].GetLocation();
            Attach(Cuff,Bones.GetBoneName(Bones.GetParentIndex(Id)),(-Wrist).Rotation().Quaternion(),Wrist*.91);
        }
        if(!Local)
        {
            auto Armor=[&](UStaticMesh* Asset,FName Socket)
            {
                int32 Bone=Bones.FindBoneIndex(Socket);
                if(!Asset || Bone==INDEX_NONE)return;
                FQuat Basis=FQuat::Identity;
                while(Bone!=INDEX_NONE)
                {
                    Basis=Bones.GetRefBonePose()[Bone].GetRotation()*Basis;
                    Bone=Bones.GetParentIndex(Bone);
                }
                Attach(Asset,Socket,Basis.Inverse()*Body->GetRelativeRotation().Quaternion().Inverse(),FVector::ZeroVector);
            };
            Armor(Belt,TEXT("pelvis"));
            for(FName Foot:{FName(TEXT("foot_l")),FName(TEXT("foot_r"))})
            {
                const int32 Id=Bones.FindBoneIndex(Foot);
                if(!Cuff || Id==INDEX_NONE)continue;
                const FVector Ankle=Bones.GetRefBonePose()[Id].GetLocation();
                auto* Greave=Attach(Cuff,Bones.GetBoneName(Bones.GetParentIndex(Id)),(-Ankle).Rotation().Quaternion(),Ankle*.89);
                Greave->SetRelativeScale3D(FVector(1.7,1.55,1.55));
            }
            Armor(Mask,TEXT("head"));
            Armor(Mantle,TEXT("spine_05"));
        }
    }
}

void AElementalFirstPersonCharacter::BeginPlay()
{
    Super::BeginPlay();
    if (auto* Economy = GetWorld()->GetSubsystem<USoulEconomy>()) Economy->Apply(*this);
    if(GetWorld()->GetMapName().EndsWith(TEXT("L_Main_menu"))){
        USoulHUD::ShowTitle(Cast<APlayerController>(GetController()));
        return;
    }
    USoulHUD::Attach(Cast<APlayerController>(GetController()));
    StartPosition=GetActorLocation();
    if (!ElementalWeapons->IsReady()) return;
    EquipPilgrim();
    // A stable camera avoids feedback between hand IK, animated head and view.
    UCameraComponent* Camera = GetFirstPersonCameraComponent();
    Camera->AttachToComponent(GetCapsuleComponent(), FAttachmentTransformRules::SnapToTargetNotIncludingScale);
    Camera->SetRelativeLocationAndRotation(FVector(0,0,64), FRotator::ZeroRotator);
    Camera->SetFirstPersonScale(1);
    Camera->SetFirstPersonFieldOfView(Camera->FieldOfView);
    GetFirstPersonMesh()->HideBoneByName(TEXT("head"), EPhysBodyOp::PBO_None);
    GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
    GetFirstPersonMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
    ElementalWeapons->AddTickPrerequisiteComponent(GetMesh());
    GetFirstPersonMesh()->AddTickPrerequisiteComponent(GetMesh());
    GetFirstPersonMesh()->AddTickPrerequisiteComponent(ElementalWeapons);
    GetFirstPersonMesh()->SetAnimInstanceClass(UElementalFirstPersonAnimInstance::StaticClass());
#if WITH_EDITOR
    if(FParse::Param(FCommandLine::Get(),TEXT("PilgrimReview")))
    {
        GetWorldTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this,[this]()
        {
            auto* PC=Cast<APlayerController>(GetController());
            if(!PC)return;
            SetCanBeDamaged(false);
            SetActorLocationAndRotation(FVector(0,-2110,98),FRotator(0,90,0));
            GetCharacterMovement()->DisableMovement();
            const FVector Eye=GetActorLocation()+FVector(-82,238,18);
            auto* CameraActor=GetWorld()->SpawnActor<ACameraActor>(Eye,(GetActorLocation()-Eye).Rotation());
            CameraActor->GetCameraComponent()->SetFieldOfView(75);
            PC->SetViewTarget(CameraActor);
            FTimerHandle Shot,Quit;
            GetWorldTimerManager().SetTimer(Shot,[](){FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/TEXT("Pilgrim.png"),false,false);},3.f,false);
            GetWorldTimerManager().SetTimer(Quit,FTimerDelegate::CreateWeakLambda(PC,[PC](){PC->ConsoleCommand(TEXT("quit"));}),4.f,false);
        }));
    }
#endif
}

void AElementalFirstPersonCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
    Super::SetupPlayerInputComponent(PlayerInputComponent);
    // In PIE, local possession can happen after BeginPlay and level Blueprint setup.
    GetWorldTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this,[this](){
        USoulHUD::Attach(Cast<APlayerController>(GetController()));
    }));
    ElementalWeapons->BindInputs(PlayerInputComponent);
}

void AElementalFirstPersonCharacter::UnPossessed()
{
    StopSprint();
    ElementalWeapons->ReleaseInput();
    Super::UnPossessed();
}

float AElementalFirstPersonCharacter::TakeDamage(float Amount, FDamageEvent const& Event, AController* Source, AActor* Causer)
{
    if(!GetWorld()->GetMapName().EndsWith(TEXT("L_VisualPolish")))
        return Super::TakeDamage(Amount,Event,Source,Causer);
    if(GetWorld()->GetTimeSeconds()<GraceUntil || !CanBeDamaged())return 0;
    Amount *= UPortalRaidComponent::DamageMultiplier(Causer);
    const int32 Slot=ElementalWeapons->EquippedSlot();
    const float Applied=Super::TakeDamage(Amount*(1.f-.01f*(Slot>=0 && Slot<2?Protection[Slot]:0)),Event,Source,Causer);
    if (Applied > 0) RegenerateAfter = GetWorld()->GetTimeSeconds() + 5.f;
    SoulHealth=FMath::Clamp(SoulHealth-Applied,0.f,MaxSoulHealth);
    SyncBlueprintHealth();
    if(SoulHealth<=0.f)HandlePlayerDeath();
    return Applied;
}

void AElementalFirstPersonCharacter::HandlePlayerDeath()
{
    auto* Objective = APortalObjective::Find(GetWorld());
    if (!Objective || Objective->RegisterPlayerDeath(this)) ReturnToHub();
}

void AElementalFirstPersonCharacter::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    auto* PC=Cast<APlayerController>(GetController());
    if(!PC || !PC->IsInputKeyDown(EKeys::LeftShift) || PC->IsMoveInputIgnored() ||
        !CanBeDamaged() || !GetWorld()->GetSubsystem<USoulQuests>()->SprintUnlocked())
    {
        StopSprint();
        return;
    }
    if(!bSprinting)
    {
        PreSprintSpeed=GetCharacterMovement()->MaxWalkSpeed;
        GetCharacterMovement()->MaxWalkSpeed=FMath::Max(SprintSpeed,PreSprintSpeed);
        bSprinting=true;
    }
}

void AElementalFirstPersonCharacter::StopSprint()
{
    if(bSprinting)GetCharacterMovement()->MaxWalkSpeed=PreSprintSpeed;
    bSprinting=false;
}

void AElementalFirstPersonCharacter::ReturnToHub()
{
    auto* Objective = APortalObjective::Find(GetWorld());
    if (Objective && Objective->HasEnded()) return;
    StopSprint();
    ElementalWeapons->CancelForMenu();
    GetCharacterMovement()->StopMovementImmediately();
    SetActorLocation(StartPosition,false,nullptr,ETeleportType::TeleportPhysics);
    SoulHealth=MaxSoulHealth;
    SyncBlueprintHealth();
    RegenerateAfter=0;
    GraceUntil=GetWorld()->GetTimeSeconds()+3;
    if (Objective) Objective->HandleReturnToHub(this);
}

void AElementalFirstPersonCharacter::StopForDefeat()
{
    StopSprint();
    SoulHealth = 0;
    SyncBlueprintHealth();
    SetCanBeDamaged(false);
    GetWorldTimerManager().ClearTimer(RegenerationTimer);
    ElementalWeapons->CancelForMenu();
    GetCharacterMovement()->StopMovementImmediately();
    GetCharacterMovement()->DisableMovement();
    if (auto* PC = Cast<APlayerController>(GetController()))
    {
        DisableInput(PC);
        PC->SetIgnoreMoveInput(true);
        PC->SetIgnoreLookInput(true);
    }
}

void AElementalFirstPersonCharacter::ApplyHealthUpgrades(float Maximum, float Regeneration)
{
    Maximum = FMath::Max(100.f, Maximum);
    SoulHealth = FMath::Clamp(SoulHealth + FMath::Max(0.f,Maximum-MaxSoulHealth),0.f,Maximum);
    MaxSoulHealth = Maximum;
    SyncBlueprintHealth();
    RegenerationRate = FMath::Max(0.f,Regeneration);
    if (RegenerationRate > 0 && !GetWorldTimerManager().IsTimerActive(RegenerationTimer))
    {
        LastRegenerationUpdate = GetWorld()->GetTimeSeconds();
        GetWorldTimerManager().SetTimer(RegenerationTimer,this,&AElementalFirstPersonCharacter::UpdateRegeneration,.1f,true);
    }
    else if (RegenerationRate <= 0)
    {
        GetWorldTimerManager().ClearTimer(RegenerationTimer);
    }
}

bool AElementalFirstPersonCharacter::IsRegenerating() const
{
    return RegenerationRate > 0 && SoulHealth > 0 && SoulHealth < MaxSoulHealth &&
        CanBeDamaged() && !GetWorld()->IsPaused() && GetWorld()->GetTimeSeconds() > RegenerateAfter;
}

void AElementalFirstPersonCharacter::UpdateRegeneration()
{
    const float Now = GetWorld()->GetTimeSeconds();
    if (IsRegenerating())
    {
        const float ActiveSeconds = FMath::Max(0.f,Now-FMath::Max(LastRegenerationUpdate,RegenerateAfter));
        SoulHealth = FMath::Min(MaxSoulHealth,SoulHealth + RegenerationRate * ActiveSeconds);
        SyncBlueprintHealth();
    }
    LastRegenerationUpdate = Now;
}

void AElementalFirstPersonCharacter::SyncBlueprintHealth()
{
    for (auto* Component : GetComponents())
    {
        if (Component->GetClass()->GetName() != TEXT("BPC_Health_C")) continue;
        auto Write = [Component](FName Name, float Value)
        {
            if (auto* Property = FindFProperty<FNumericProperty>(Component->GetClass(), Name);
                Property && Property->IsFloatingPoint())
                Property->SetFloatingPointPropertyValue(Property->ContainerPtrToValuePtr<void>(Component), Value);
        };
        Write(TEXT("MaxHealth"), MaxSoulHealth);
        Write(TEXT("CurrentHealth"), SoulHealth);
        if (auto* Dead = FindFProperty<FBoolProperty>(Component->GetClass(), TEXT("bIsDead")))
            Dead->SetPropertyValue_InContainer(Component, SoulHealth <= 0);
    }
}
