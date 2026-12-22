#include "ElementalWeaponComponent.h"
#include "SanctuaryAudio.h"
#include "VisualPolish/VisualPolish.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "EngineUtils.h"
#include "ElementalFirstPersonCharacter.h"
#include "ElementalWeaponDefinition.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimSequence.h"
#include "Camera/CameraComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/LocalPlayer.h"
#include "Engine/StaticMesh.h"
#include "Components/PointLightComponent.h"
#include "Engine/World.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "GameFramework/PlayerController.h"
#include "Engine/BlueprintGeneratedClass.h"
#include "Engine/InputActionDelegateBinding.h"
#include "UObject/StructOnScope.h"
#include "UObject/UnrealType.h"
#include "Kismet/GameplayStatics.h"
#include "Animation/AnimMontage.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "InputCoreTypes.h"
#include "Math/RotationMatrix.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
bool IsMenuWorld(const UWorld* World)
{
 // PIE prefixes the map name. The UI-only level must retain its widget input.
 return World && World->GetMapName().EndsWith(TEXT("L_Main_menu"));
}
void ForwardGameplayInput(AActor* Actor,FName Action,EInputEvent Event,FKey Key)
{
 if(!Actor)return;
 for(UClass* Class=Actor->GetClass();Class;Class=Class->GetSuperClass())
  if(UBlueprintGeneratedClass* BP=Cast<UBlueprintGeneratedClass>(Class))
   for(UDynamicBlueprintBinding* Dynamic:BP->DynamicBindingObjects)
    if(UInputActionDelegateBinding* Input=Cast<UInputActionDelegateBinding>(Dynamic))
     for(const FBlueprintInputActionDelegateBinding& Binding:Input->InputActionDelegateBindings)
      if(Binding.InputActionName==Action && Binding.InputKeyEvent==Event)
       if(UFunction* Function=Actor->FindFunction(Binding.FunctionNameToBind))
       {
        FStructOnScope Params(Function);
        for(TFieldIterator<FProperty> It(Function);It;++It)
         if(It->HasAnyPropertyFlags(CPF_Parm) && It->GetCPPType()==TEXT("FKey"))
          *It->ContainerPtrToValuePtr<FKey>(Params.GetStructMemory())=Key;
        Actor->ProcessEvent(Function,Params.GetStructMemory());
       }
}
}

void UElementalWeaponComponent::SetGameplayFiring(bool Firing)
{
 if(bGameplayFiring==Firing)return;
 bGameplayFiring=Firing;
 ForwardGameplayInput(Character,TEXT("FireInput"),Firing ? IE_Pressed:IE_Released,EKeys::LeftMouseButton);
}
UElementalWeaponComponent::UElementalWeaponComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    StreamShape = Sphere.Object;
    HeartSystem=ConstructorHelpers::FObjectFinder<UNiagaraSystem>(TEXT("/Game/VisualPolish/NS_FlameHeart")).Object;
    Guns[0]=ConstructorHelpers::FObjectFinder<UStaticMesh>(TEXT("/Game/VisualPolish/Eclipse/SM_Vesper")).Object;
    FlashModels[0]=ConstructorHelpers::FObjectFinder<UStaticMesh>(TEXT("/Game/VisualPolish/Eclipse/SM_VesperFlash")).Object;
    TrailModels[0]=ConstructorHelpers::FObjectFinder<UStaticMesh>(TEXT("/Game/VisualPolish/Eclipse/SM_VesperTrail")).Object;
    Guns[1]=ConstructorHelpers::FObjectFinder<UStaticMesh>(TEXT("/Game/VisualPolish/Eclipse/SM_Argent")).Object;
    FlashModels[1]=ConstructorHelpers::FObjectFinder<UStaticMesh>(TEXT("/Game/VisualPolish/Eclipse/SM_ArgentFlash")).Object;
    TrailModels[1]=ConstructorHelpers::FObjectFinder<UStaticMesh>(TEXT("/Game/VisualPolish/Eclipse/SM_ArgentTrail")).Object;
}

bool UElementalWeaponComponent::IsReady() const
{
    const AElementalFirstPersonCharacter* Owner = Cast<AElementalFirstPersonCharacter>(GetOwner());
    if(!GetWorld() || !Owner) return false;
    if(IsMenuWorld(GetWorld())) return false;
    return Owner && Owner->WeaponLoadout.Num() == 2 && Owner->WeaponLoadout[0] && Owner->WeaponLoadout[1]
        && Owner->WeaponLoadout[0]->Mesh && Owner->WeaponLoadout[1]->Mesh;
}

UElementalWeaponDefinition* UElementalWeaponComponent::Definition() const
{
    return IsReady() ? Cast<AElementalFirstPersonCharacter>(GetOwner())->WeaponLoadout[Frame.WeaponIndex].Get() : nullptr;
}

void UElementalWeaponComponent::BeginPlay()
{
    Super::BeginPlay();
    Character = Cast<AElementalFirstPersonCharacter>(GetOwner());
    if(IsMenuWorld(GetWorld()))
    {
        SetComponentTickEnabled(false);
        return;
    }
    if (!IsReady())
    {
        UE_LOG(LogTemp, Warning, TEXT("Elemental weapons: assign both generated weapon definitions to WeaponLoadout."));
        return;
    }
    VisualDirector=AVisualPolishDirector::ForEffects(GetWorld());
    HipFOV = Character->GetFirstPersonCameraComponent()->FieldOfView;
    WeaponRoot = NewObject<USceneComponent>(Character, TEXT("ElementalWeaponRoot"));
    Character->AddInstanceComponent(WeaponRoot);
    WeaponRoot->SetupAttachment(Character->GetFirstPersonCameraComponent());
    WeaponRoot->RegisterComponent();
    const auto MakeVisual = [this](const FName Name, USceneComponent* Parent)
    {
        UStaticMeshComponent* Mesh = NewObject<UStaticMeshComponent>(Character, Name);
        Character->AddInstanceComponent(Mesh);
        Mesh->SetupAttachment(Parent);
        Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Mesh->SetGenerateOverlapEvents(false);
        Mesh->SetCanEverAffectNavigation(false);
        Mesh->SetOnlyOwnerSee(true);
        Mesh->SetCastShadow(false);
        Mesh->FirstPersonPrimitiveType = EFirstPersonPrimitiveType::FirstPerson;
        Mesh->RegisterComponent();
        return Mesh;
    };
    WeaponMesh = MakeVisual(TEXT("ElementalWeaponMesh"), WeaponRoot);
    FlashMesh=MakeVisual(TEXT("ShotFlash"),WeaponRoot);
    FlashMesh->SetVisibility(false);
    FlashLight=NewObject<UPointLightComponent>(Character,TEXT("ShotLight"));
    FlashLight->SetupAttachment(WeaponRoot);
    FlashLight->SetCastShadows(false);
    FlashLight->SetAttenuationRadius(140);
    FlashLight->SetIntensity(0);
    FlashLight->RegisterComponent();
    // Stream is in world space so traces and visual endpoints agree.
    StreamMesh = MakeVisual(TEXT("ElementalStream"), Character->GetRootComponent());
    StreamMesh->SetStaticMesh(StreamShape);
    StreamMesh->SetVisibility(false);
    ApplyWeapon();
}

void UElementalWeaponComponent::BindInputs(UInputComponent* Input)
{
    ReleaseInput();
    if(!IsReady()) return;
    UEnhancedInputComponent* Enhanced = Cast<UEnhancedInputComponent>(Input);
    const APawn* Pawn = Cast<APawn>(GetOwner());
    APlayerController* PC = Pawn ? Cast<APlayerController>(Pawn->GetController()) : nullptr;
    ULocalPlayer* Local = PC ? PC->GetLocalPlayer() : nullptr;
    UEnhancedInputLocalPlayerSubsystem* Subsystem = Local ? Local->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>() : nullptr;
    if (!Enhanced || !Subsystem) return;
    Mapping = NewObject<UInputMappingContext>(this);
    const auto Action = [this](const TCHAR* Name)
    {
        UInputAction* Result = NewObject<UInputAction>(this, MakeUniqueObjectName(this, UInputAction::StaticClass(), Name));
        Result->ValueType = EInputActionValueType::Boolean;
        Result->bConsumesActionAndAxisMappings = true;
        Result->TriggerEventsThatConsumeLegacyKeys = static_cast<int32>(ETriggerEvent::Triggered) | static_cast<int32>(ETriggerEvent::Started) | static_cast<int32>(ETriggerEvent::Ongoing) | static_cast<int32>(ETriggerEvent::Completed) | static_cast<int32>(ETriggerEvent::Canceled);
        return Result;
    };
    FireAction = Action(TEXT("ElementalFire"));
    AimAction = Action(TEXT("ElementalAim"));
    ReloadAction=Action(TEXT("MagazineReload"));
    Mapping->MapKey(ReloadAction,EKeys::R);
    BindingHandles.Add(Enhanced->BindAction(ReloadAction,ETriggerEvent::Started,this,&ThisClass::StartReload).GetHandle());
    Mapping->MapKey(FireAction, EKeys::LeftMouseButton);
    Mapping->MapKey(AimAction, EKeys::RightMouseButton);
    BindingHandles.Add(Enhanced->BindAction(FireAction, ETriggerEvent::Started, this, &ThisClass::StartFire).GetHandle());
    BindingHandles.Add(Enhanced->BindAction(FireAction, ETriggerEvent::Completed, this, &ThisClass::StopFire).GetHandle());
    BindingHandles.Add(Enhanced->BindAction(FireAction, ETriggerEvent::Canceled, this, &ThisClass::StopFire).GetHandle());
    BindingHandles.Add(Enhanced->BindAction(AimAction, ETriggerEvent::Started, this, &ThisClass::StartAim).GetHandle());
    BindingHandles.Add(Enhanced->BindAction(AimAction, ETriggerEvent::Completed, this, &ThisClass::StopAim).GetHandle());
    BindingHandles.Add(Enhanced->BindAction(AimAction, ETriggerEvent::Canceled, this, &ThisClass::StopAim).GetHandle());
    BoundInput = Enhanced;
    InputSubsystem = Subsystem;
    Subsystem->AddMappingContext(Mapping, 10);
}

void UElementalWeaponComponent::ReleaseInput()
{
    if (UEnhancedInputComponent* Input = BoundInput.Get())
        for (uint32 Handle : BindingHandles) Input->RemoveBindingByHandle(Handle);
    if (InputSubsystem.IsValid() && Mapping) InputSubsystem->RemoveMappingContext(Mapping);
    ReloadDuration=0;
    BindingHandles.Empty();
    BoundInput.Reset();
    InputSubsystem.Reset();
    SetGameplayFiring(false);
    bGameplaySelectionReady=false; GameplayMuzzle.Reset();
    bTrigger = bAiming = bHaveLook = false;
    QueuedWeapon = -1;
    Motion = AnabiosisWeapons::MotionState();
    Frame = AnabiosisWeapons::MotionFrame();
    StopPlume();
    if (StreamMesh) StreamMesh->SetVisibility(false);
    if (Character && WeaponRoot) ApplyWeapon();
    if (Character && WeaponRoot)
    {
        Character->GetFirstPersonCameraComponent()->SetFieldOfView(HipFOV);
        Character->GetFirstPersonCameraComponent()->SetFirstPersonFieldOfView(HipFOV);
    }
}

void UElementalWeaponComponent::EndPlay(const EEndPlayReason::Type Reason)
{
    ReleaseInput();
    Super::EndPlay(Reason);
}

void UElementalWeaponComponent::StopPlume()
{
    if(NiagaraStream && NiagaraStream->IsActive())NiagaraStream->DeactivateImmediate();
    if(FlameHeart && FlameHeart->IsActive())FlameHeart->DeactivateImmediate();
}

void UElementalWeaponComponent::StartReload()
{
    if(!Character || !GunNumber || ReloadDuration>0 || Frame.Switching || !ActiveGun.IsValid())return;
    static const FName Spent[]={TEXT("RifleSpent"),TEXT("PistolSpent"),TEXT("FireSpent"),TEXT("WaterSpent")};
    for(auto* Component:Character->GetComponents())
    {
        if(Component->GetClass()->GetFName()!=TEXT("BPC_Magazines_C"))continue;
        const auto* Field=FindFProperty<FIntProperty>(Component->GetClass(),Spent[GunNumber-1]);
        if(!Field || Field->GetPropertyValue_InContainer(Component)<=0)return;
        StopFire();
        StopAim();
        Magazine=Component;
        ReloadGun=ActiveGun;
        ReloadTime=0;
        ReloadDuration=GunNumber==1?2.35f:GunNumber==2?1.28f:1.75f;
        if(GunNumber<=2)USanctuaryAudio::Play(GetWorld(),GunNumber==1?TEXT("RifleReload"):TEXT("PistolReload"),.48f);
        return;
    }
}

void UElementalWeaponComponent::TickReload(float Dt)
{
    if(ReloadDuration<=0)return;
    if(!ReloadGun.IsValid() || ReloadGun!=ActiveGun || !Magazine.IsValid()){
        ReloadDuration=0;
        return;
    }
    ReloadTime+=Dt;
    if(ReloadTime<ReloadDuration)return;
    ReloadDuration=0;
    // Use the magazine Blueprint's own slot, capacity and HUD refresh once.
    if(UFunction* Reload=Magazine->FindFunction(TEXT("ReloadCurrent"))){
        FStructOnScope Args(Reload);
        Magazine->ProcessEvent(Reload,Args.GetStructMemory());
        ++CompletedReloads;
    }
}

void UElementalWeaponComponent::StartFire() { if(!IsReloading())bTrigger = true; }
void UElementalWeaponComponent::StopFire() { bTrigger = false; SetGameplayFiring(false); StopPlume(); if (StreamMesh) StreamMesh->SetVisibility(false); }
void UElementalWeaponComponent::StartAim() { if(!IsReloading())bAiming = true; }
void UElementalWeaponComponent::StopAim() { bAiming = false; }
void UElementalWeaponComponent::SelectFlame() { RequestSlot(3); }
void UElementalWeaponComponent::SelectWater() { RequestSlot(4); }

void UElementalWeaponComponent::ApplyWeapon()
{
    const UElementalWeaponDefinition* Def = Definition();
    if (!Def || !WeaponMesh) return;
    WeaponMesh->SetStaticMesh(GunNumber==1 || GunNumber==2 ? Guns[GunNumber-1].Get() : Def->Mesh.Get());
    WeaponMesh->SetRelativeTransform(FTransform(Def->MeshRotation, Def->MeshTranslation, FVector(Def->MeshScale)));
    StreamMesh->SetMaterial(0, Def->StreamMaterial);
    StreamMesh->SetVisibility(false);
    if (UAnimInstance* Anim = Character->GetFirstPersonMesh()->GetAnimInstance()) Anim->Montage_Stop(.06f);
}

namespace
{
struct FWeaponReloadPose
{
    FVector Lift;
    FRotator Turn;
    FVector ServicePoint;
    FVector HandTravel;
    FVector HandFinish;
    float FinishTime;
};

const FWeaponReloadPose& ReloadPose(int32 Slot)
{
    static const FWeaponReloadPose Poses[] = {
        // Rifle: draw down the magazine, seat it and pull the charging handle.
        {{4,-5,6},{8,-21,49},{13,-3,-6},{0,0,-19},{-9,-2,13},.72f},
        // Pistol: tip the grip into view, press the magazine up and rack the slide.
        {{-5,-3,10},{18,-15,63},{1,-3,-8},{0,-2,-14},{-7,-1,17},.64f},
        // Flamethrower: lower the nozzle and reach back to lock the fuel valve.
        {{-7,-3,-4},{-12,-24,28},{-6,-9,7},{-10,-6,2},{3,-3,6},.69f},
        // Water launcher: expose the chamber and pump its handle forward.
        {{2,-4,5},{7,-17,-33},{19,-7,1},{5,-5,-7},{13,0,2},.76f},
    };
    return Poses[FMath::Clamp(Slot,1,4)-1];
}

float ReloadPulse(float Time, float Start, float Peak, float End)
{
    return FMath::SmoothStep(Start,Peak,Time)*(1.f-FMath::SmoothStep(Peak,End,Time));
}
}

void UElementalWeaponComponent::TickComponent(float Dt, ELevelTick TickType, FActorComponentTickFunction* TickFunction)
{
    Super::TickComponent(Dt, TickType, TickFunction);
    LimitFlameTravel(Dt);
    if (!WeaponRoot || !Character || !Character->IsLocallyControlled())
    {
        StopPlume();
    if (StreamMesh) StreamMesh->SetVisibility(false);
        return;
    }
    SyncWeapon();
    TickReload(Dt);
    const double Age=GetWorld()->GetTimeSeconds()-LastEmission;
    const bool Lit=GunNumber>0 && GunNumber<=2 && Age<.068;
    FlashMesh->SetVisibility(Lit);
    FlashLight->SetIntensity(Lit ? 32000.f*(1-Age/.068) : 0);
    AnabiosisWeapons::MotionInput Input;
    Input.DeltaSeconds = Dt;
    Input.Speed = Character->GetVelocity().Size2D();
    Input.Aiming = bAiming;
    Input.Trigger = bTrigger && !IsReloading();
    Input.SelectWeapon = QueuedWeapon;
    Input.ForceSwitch=bEquip;
    bEquip=false;
    QueuedWeapon = -1;
    const FRotator Look = Character->GetControlRotation();
    Character->GetFirstPersonCameraComponent()->SetWorldRotation(Look);
    const FRotator Change = (Look - PreviousLook).GetNormalized();
    if (bHaveLook && Dt > SMALL_NUMBER)
    {
        Input.TurnYawRate = Change.Yaw / Dt;
        Input.TurnPitchRate = Change.Pitch / Dt;
    }
    bHaveLook = true;
    PreviousLook = Look;
    Frame = Motion.Update(Input);
    if (Frame.WeaponChanged) ApplyWeapon();
    // Restore gameplay after the source Blueprint BeginPlay/UI setup completes.
    if (!bGameplaySelectionReady)
        if (APlayerController* PC = Cast<APlayerController>(Character->GetController()))
        {
            PC->SetInputMode(FInputModeGameOnly());
            PC->bShowMouseCursor = false;
        }
    bGameplaySelectionReady=true;
    if(UAnimInstance* Anim=Character->GetFirstPersonMesh()->GetAnimInstance())
     if(UAnimMontage* Montage=Anim->GetCurrentActiveMontage())
      if(Montage->GetFName()==TEXT("MF_Pistol_Idle_ADS_Montage"))Anim->Montage_Stop(0,Montage);
    const UElementalWeaponDefinition* Def = Definition();
    if (!Def) return;
    // Draw along a shallow arc. The view model settles to the right of the reticle.
    const float Blend=static_cast<float>(Frame.AimAlpha);
    const float Aim=FMath::SmoothStep(0.f,1.f,Blend);
    const float Arc=4.f*Aim*(1.f-Aim);
    FVector Position = FMath::Lerp(Def->HipLocation, Def->AimLocation, Aim);
    Position+=FVector(.8f*Arc,1.1f*Arc,-1.35f*Arc);
    const float AimStability=1.f-.65f*Aim;
    FVector Kick=FVector::ZeroVector;
    FRotator KickRotation=FRotator::ZeroRotator;
    if(GunNumber<=2)
    {
        // Follow the actual shot event, including single shots and short bursts.
        const float Impulse=ReloadPulse(Age,-.024f,0.f,GunNumber==1?.104f:.19f);
        Kick.X=-(GunNumber==1?3.2f:4.5f)*Impulse;
        KickRotation.Pitch=(GunNumber==1?4.5f:10.f)*Impulse;
        KickRotation.Roll=(GunNumber==1?1.6f:-3.4f)*Impulse;
    }
    else if(GunNumber==3)
    {
        Kick.X=-2.9*Frame.RecoilBack;
        Kick.Z=-.45*Frame.RecoilBack;
        KickRotation.Pitch=2.3*Frame.RecoilPitch;
        KickRotation.Roll=.85*Frame.RecoilBack;
    }
    else
    {
        const float Pressure=ReloadPulse(Age,-.018f,0.f,.10f);
        Kick=FVector(-1.65*Pressure,0,.8*Pressure);
        KickRotation.Pitch=2.8*Pressure;
    }
    const bool Sprint=Character->IsSprinting() && Input.Speed>100 && !bAiming && !bTrigger && !IsReloading();
    SprintBlend=FMath::FInterpTo(SprintBlend,Sprint?1.f:0.f,Dt,10.f);
    const float Travel=FMath::Clamp(float(-Character->GetVelocity().Z)*.004f,-2.f,2.f);
    VerticalLag=FMath::FInterpTo(VerticalLag,Travel,Dt,12.f);
    Position+=FVector(-2.1,Frame.WalkSide*1.25,-2.7+Frame.WalkUp)*SprintBlend;
    Position.Z+=VerticalLag*(1-.75f*Aim);
    KickRotation.Roll-=SprintBlend*8;
    Position+=Kick*Def->RecoilScale+FVector(0,Frame.WalkSide,Frame.WalkUp-Frame.SwitchDrop*32);
    const FQuat BaseRotation=FQuat::Slerp(Def->HipRotation.Quaternion(),Def->AimRotation.Quaternion(),Aim);
    const FRotator MotionRotation(
        KickRotation.Pitch*Def->RecoilScale*AimStability+Frame.SwayPitch*Def->SwayScale,
        Frame.SwayYaw*Def->SwayScale,Frame.Roll-4.f*Arc-2.f*Aim+KickRotation.Roll*AimStability);
    const auto& Pose=ReloadPose(GunNumber);
    const float T=ReloadAlpha();
    const float Lift=ReloadPulse(T,0.f,.26f,1.f);
    const float Finish=ReloadPulse(T,Pose.FinishTime-.09f,Pose.FinishTime,Pose.FinishTime+.12f);
    Position+=Pose.Lift*Lift-Pose.HandFinish*(.17f*Finish);
    const FRotator ReloadRotation=Pose.Turn*Lift+FRotator(-3,0,4)*Finish;
    WeaponRoot->SetRelativeLocationAndRotation(Position, (ReloadRotation.Quaternion()*BaseRotation*MotionRotation.Quaternion()).GetNormalized());
    const float FOV = FMath::Lerp(HipFOV, Def->AimFOV, Aim);
    Character->GetFirstPersonCameraComponent()->SetFieldOfView(FOV);
    Character->GetFirstPersonCameraComponent()->SetFirstPersonFieldOfView(FOV);
    if (Frame.Switching)
    {
        if (UAnimInstance* Anim = Character->GetFirstPersonMesh()->GetAnimInstance()) Anim->Montage_Stop(.04f);
    }
    else if (Frame.FirePulse && Def->AttackPose)
    {
        if (UAnimInstance* Anim = Character->GetFirstPersonMesh()->GetAnimInstance())
            Anim->PlaySlotAnimationAsDynamicMontage(Def->AttackPose, TEXT("DefaultSlot"), .035f, .08f,
                                                   Frame.WeaponIndex == 1 ? 1.8f : 1.f);
    }
    UpdateStream();
    UpdateWaterParticles();
}

void UElementalWeaponComponent::UpdateStream()
{
    const UElementalWeaponDefinition* Def=Definition();
    if(!VisualDirector.IsValid())
        VisualDirector=AVisualPolishDirector::ForEffects(GetWorld());
    AVisualPolishDirector* Director=VisualDirector.Get();
    const bool Active=Frame.Attacking && bTrigger && Def;
    StreamMesh->SetVisibility(false);
    // Preserve the existing Blueprint firing loop between the water visual pulses.
    if(!Def || !Frame.Firing || !GunNumber || Frame.WeaponIndex!=(GunNumber-1)%2)
    {
        SetGameplayFiring(false);
        StopPlume();
        return;
    }
    const UCameraComponent* Camera=Character->GetFirstPersonCameraComponent();
    const FVector Offset=GunNumber==1 ? FVector(61,0,2) : GunNumber==2 ? FVector(32,0,5) : Def->MuzzleOffset;
    const FVector Start=WeaponRoot->GetComponentTransform().TransformPosition(Offset);
    FCollisionQueryParams Params(SCENE_QUERY_STAT(ElementalVisualStream),true,Character);
    FHitResult Hit;
    const FVector ViewStart=Camera->GetComponentLocation();
    if(GetWorld()->LineTraceSingleByChannel(Hit,ViewStart,Start,ECC_Visibility,Params))
    {
        SetGameplayFiring(false);
        StreamMesh->SetVisibility(false);
        StopPlume();
        return;
    }
    FVector Target=ViewStart+Camera->GetForwardVector()*(Def->StreamRange+100);
    FHitResult ViewHit;
    const bool ViewBlocked=GetWorld()->LineTraceSingleByChannel(ViewHit,ViewStart,Target,ECC_Visibility,Params);
    if(ViewBlocked)Target=ViewHit.ImpactPoint;
    FVector Direction=(Target-Start).GetSafeNormal();
    const float DesiredLength=FMath::Min(static_cast<float>((Target-Start).Size()),Def->StreamRange);
    FVector End=Start+Direction*DesiredLength;
    bool Impact=GetWorld()->LineTraceSingleByChannel(Hit,Start,End,ECC_Visibility,Params);
    if(Impact) End=Hit.ImpactPoint;
    else if(ViewBlocked && FVector::DistSquared(Start,Target)<=FMath::Square(Def->StreamRange)) {Hit=ViewHit;Impact=true;}
    const float Length=static_cast<float>((End-Start).Size());
    Direction=(End-Start).GetSafeNormal();
    const bool Flame=GunNumber==3;
    if(GameplayMuzzle.IsValid())
    {
        // The old gun is attached to an animated hand socket. Keep its hidden
        // firing arrow aligned after the skeleton refreshes later in this frame.
        GameplayMuzzle->SetAbsolute(true,true,false);
        GameplayMuzzle->SetWorldLocationAndRotation(Start,Direction.Rotation());
    }
    ShotAxis=Direction;
    SetGameplayFiring(true);
    if(!Active || !Flame || GetWorld()->GetTimeSeconds()-LastEmission>.27)
    {
        StopPlume();
        return;
    }
    if(Flame && Director && Director->FlameFX)
    {
        StreamMesh->SetVisibility(false);
        if(!NiagaraStream)
        {
            NiagaraStream=NewObject<UNiagaraComponent>(Character,TEXT("NiagaraFlameStream"));
            Character->AddInstanceComponent(NiagaraStream);
            NiagaraStream->SetAutoActivate(false);
            NiagaraStream->SetAsset(Director->FlameFX);
            NiagaraStream->SetupAttachment(WeaponRoot);
            NiagaraStream->SetAbsolute(true,true,true);
            NiagaraStream->SetWorldLocationAndRotation(Start,FRotationMatrix::MakeFromZ(Direction).ToQuat());
            NiagaraStream->RegisterComponent();
            if(HeartSystem)
            {
                FlameHeart=NewObject<UNiagaraComponent>(Character,TEXT("ElementalIgnition"));
                Character->AddInstanceComponent(FlameHeart);
                FlameHeart->SetAutoActivate(false);
                FlameHeart->SetAsset(HeartSystem);
                FlameHeart->SetupAttachment(NiagaraStream);
                FlameHeart->RegisterComponent();
            }
        }
        const FNiagaraVariable MaterialParameter(FNiagaraTypeDefinition(UMaterialInterface::StaticClass()),TEXT("User.EffectMaterial"));
        UMaterialInstanceDynamic* ClipMaterial=Cast<UMaterialInstanceDynamic>(NiagaraStream->GetOverrideParameters().GetUObject(MaterialParameter));
        if(!ClipMaterial)
            if(UMaterialInterface* Source=Cast<UMaterialInterface>(Director->FlameFX->GetExposedParameters().GetUObject(MaterialParameter)))
            {
                ClipMaterial=UMaterialInstanceDynamic::Create(Source,NiagaraStream);
                NiagaraStream->SetVariableMaterial(TEXT("User.EffectMaterial"),ClipMaterial);
                if(FlameHeart)FlameHeart->SetVariableMaterial(TEXT("User.EffectMaterial"),ClipMaterial);
            }
        if(ClipMaterial)
        {
            ClipMaterial->SetVectorParameterValue(TEXT("ClipOrigin"),FLinearColor(Start.X,Start.Y,Start.Z));
            ClipMaterial->SetVectorParameterValue(TEXT("ClipDirection"),FLinearColor(Direction.X,Direction.Y,Direction.Z));
            ClipMaterial->SetScalarParameterValue(TEXT("ClipLength"),Length);
            ClipMaterial->SetScalarParameterValue(TEXT("ClipEnabled"),1);
        }
        NiagaraStream->SetWorldLocationAndRotation(Start,FRotationMatrix::MakeFromZ(Direction).ToQuat());
        NiagaraStream->SetWorldScale3D(FVector(FMath::Max(.015f,Def->StreamRange/500.f)));
        if(!NiagaraStream->IsActive()) NiagaraStream->Activate(true);
        if(FlameHeart && !FlameHeart->IsActive())FlameHeart->Activate(true);
    }
    else
    {
        StopPlume();
        StreamMesh->SetVisibility(Def->StreamMaterial!=nullptr);
        const float Width=Def->StreamWidth;
        StreamMesh->SetWorldTransform(FTransform(FRotationMatrix::MakeFromZ(Direction).ToQuat(),
            (Start+End)*.5,FVector(Width/100,Width/100,FMath::Max(Length,.1f)/100)));
    }
}

FElementalArmTargets UElementalWeaponComponent::GetArmTargets() const
{
    FElementalArmTargets Result;
    const UElementalWeaponDefinition* Def = Definition();
    if (!Def || !WeaponRoot || !Character) return Result;
    const FTransform Mesh = Character->GetFirstPersonMesh()->GetComponentTransform();
    const FTransform Weapon = WeaponRoot->GetComponentTransform();
    const FTransform View = Character->GetFirstPersonCameraComponent()->GetComponentTransform();
    Result.Pose = Def->HoldPose;
    Result.RightHand = Mesh.InverseTransformPosition(Weapon.TransformPosition(Def->RightHandOffset));
    const float T=ReloadAlpha();
    const auto& Pose=ReloadPose(GunNumber);
    const float Grip=FMath::SmoothStep(.05f,.24f,T)*(1.f-FMath::SmoothStep(.79f,1.f,T));
    const float Reach=ReloadPulse(T,.21f,.39f,.56f);
    const float Finish=ReloadPulse(T,Pose.FinishTime-.12f,Pose.FinishTime,Pose.FinishTime+.13f);
    const FVector Service=Def->RightHandOffset+Pose.ServicePoint;
    const FVector Hand=FMath::Lerp(Def->LeftHandOffset,Service,Grip)+Pose.HandTravel*Reach+Pose.HandFinish*Finish;
    Result.LeftHand = Mesh.InverseTransformPosition(Weapon.TransformPosition(Hand));
    Result.RightElbow = Mesh.InverseTransformPosition(View.TransformPosition(Def->RightElbowOffset));
    Result.LeftElbow = Mesh.InverseTransformPosition(View.TransformPosition(Def->LeftElbowOffset));
    const FQuat NeutralView = FRotator(0, Character->GetActorRotation().Yaw, 0).Quaternion();
    const FQuat DeltaWorld = Weapon.GetRotation() * NeutralView.Inverse();
    Result.WristRotation = (Mesh.GetRotation().Inverse() * DeltaWorld * Mesh.GetRotation()).Rotator();
    Result.Valid = Result.Pose != nullptr;
    return Result;
}
