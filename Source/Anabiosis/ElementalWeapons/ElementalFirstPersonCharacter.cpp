#include "ElementalFirstPersonCharacter.h"
#include "SoulHUD.h"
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
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"

AElementalFirstPersonCharacter::AElementalFirstPersonCharacter()
{
    PrimaryActorTick.bCanEverTick=true;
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
    if(GetWorld()->GetMapName().EndsWith(TEXT("L_Main_menu"))){
        USoulHUD::ShowTitle(Cast<APlayerController>(GetController()));
        return;
    }
    USoulHUD::Attach(Cast<APlayerController>(GetController()));
    if (!ElementalWeapons->IsReady()) return;
    EquipPilgrim();
    StartPosition=GetActorLocation();
    bTraining=GetWorld()->GetMapName().EndsWith(TEXT("L_Tutorial"));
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

void AElementalFirstPersonCharacter::Tick(float Dt)
{
    Super::Tick(Dt);
    auto* PC=Cast<APlayerController>(GetController());
    auto* Move=GetCharacterMovement();
    const bool bWantsSprint=PC && IsLocallyControlled() && !PC->bShowMouseCursor &&
        (bTraining || GetWorld()->GetMapName().EndsWith(TEXT("L_VisualPolish"))) &&
        (PC->IsInputKeyDown(EKeys::LeftShift) || PC->IsInputKeyDown(EKeys::RightShift));
    if(bWantsSprint && !bSprinting)
    {
        WalkSpeedBeforeSprint=Move->MaxWalkSpeed;
    }
    else if(!bWantsSprint && bSprinting)
        Move->MaxWalkSpeed=WalkSpeedBeforeSprint;
    bSprinting=bWantsSprint;
    if(bSprinting)Move->MaxWalkSpeed=WalkSpeedBeforeSprint*(TrustDelta<=-75?1.08f:1.35f);
    if(bSprinting && Move->IsMovingOnGround() && GetVelocity().SizeSquared2D()>FMath::Square(WalkSpeedBeforeSprint))
        SprintSeconds=FMath::Min(8.f,SprintSeconds+Dt);
}

void AElementalFirstPersonCharacter::UnPossessed()
{
    ElementalWeapons->ReleaseInput();
    Super::UnPossessed();
}

float AElementalFirstPersonCharacter::TakeDamage(float Amount, FDamageEvent const& Event, AController* Source, AActor* Causer)
{
    if(!ElementalWeapons->IsReady() || !GetWorld()->GetMapName().EndsWith(TEXT("L_VisualPolish")))
        return Super::TakeDamage(Amount,Event,Source,Causer);
    if(GetWorld()->GetTimeSeconds()<GraceUntil || !CanBeDamaged())return 0;
    if(TrustDelta>=75)Amount*=1.2f;
    const float Applied=Super::TakeDamage(Amount*(ElementalWeapons->CurrentGun()>=3 ? 1.f-.1f*Protection[ElementalWeapons->EquippedSlot()] : 1.f),Event,Source,Causer);
    SoulHealth=FMath::Clamp(SoulHealth-Applied,0.f,SoulMaxHealth);
    if(SoulHealth<=0.f)ReturnToHub();
    return Applied;
}

void AElementalFirstPersonCharacter::ReturnToHub()
{
    ElementalWeapons->CancelForMenu();
    GetCharacterMovement()->StopMovementImmediately();
    SetActorLocation(StartPosition,false,nullptr,ETeleportType::TeleportPhysics);
    if(Controller && (bTraining || GetWorld()->GetMapName().EndsWith(TEXT("L_VisualPolish"))))
        Controller->SetControlRotation(FRotator(0,90,0));
    SoulHealth=SoulMaxHealth;
    GraceUntil=GetWorld()->GetTimeSeconds()+3;
}
