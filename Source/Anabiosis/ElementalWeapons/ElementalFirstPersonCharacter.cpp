#include "ElementalFirstPersonCharacter.h"
#include "SoulHUD.h"
#include "ElementalWeaponComponent.h"
#include "ElementalFirstPersonAnimInstance.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"

AElementalFirstPersonCharacter::AElementalFirstPersonCharacter()
{
    ElementalWeapons = CreateDefaultSubobject<UElementalWeaponComponent>(TEXT("ElementalWeapons"));
}

void AElementalFirstPersonCharacter::BeginPlay()
{
    Super::BeginPlay();
    if(GetWorld()->GetMapName().EndsWith(TEXT("L_Main_menu"))){
        USoulHUD::ShowTitle(Cast<APlayerController>(GetController()));
        return;
    }
    if (!ElementalWeapons->IsReady()) return;
    StartPosition=GetActorLocation();
    USoulHUD::Attach(Cast<APlayerController>(GetController()));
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
}

void AElementalFirstPersonCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
    Super::SetupPlayerInputComponent(PlayerInputComponent);
    ElementalWeapons->BindInputs(PlayerInputComponent);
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
    const float Applied=Super::TakeDamage(Amount*(1.f-.1f*Protection[ElementalWeapons->EquippedSlot()]),Event,Source,Causer);
    SoulHealth=FMath::Clamp(SoulHealth-Applied,0.f,100.f);
    if(SoulHealth<=0.f)ReturnToHub();
    return Applied;
}

void AElementalFirstPersonCharacter::ReturnToHub()
{
    ElementalWeapons->CancelForMenu();
    GetCharacterMovement()->StopMovementImmediately();
    SetActorLocation(StartPosition,false,nullptr,ETeleportType::TeleportPhysics);
    SoulHealth=100.f;
    GraceUntil=GetWorld()->GetTimeSeconds()+3;
}
