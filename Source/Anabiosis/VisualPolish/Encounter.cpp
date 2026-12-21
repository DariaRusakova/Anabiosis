#include "VisualPolish.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "IslandArt.h"
#include "Animation/AnimSequence.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "UnrealClient.h"
#include "GameFramework/Character.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "NiagaraFunctionLibrary.h"

UEnemyVisualComponent::UEnemyVisualComponent()
{
    PrimaryComponentTick.bCanEverTick=true;
    static ConstructorHelpers::FObjectFinder<UStaticMesh> FindArchon(TEXT("/Game/VisualPolish/Eclipse/SM_Archon"));
    Archon=FindArchon.Object;
    static ConstructorHelpers::FObjectFinder<UStaticMesh> FindArchonWings(TEXT("/Game/VisualPolish/Eclipse/SM_ArchonWings"));
    ArchonWings=FindArchonWings.Object;
    static ConstructorHelpers::FObjectFinder<UStaticMesh> FindMaw(TEXT("/Game/VisualPolish/Eclipse/SM_Maw"));
    Maw=FindMaw.Object;
    static ConstructorHelpers::FObjectFinder<UStaticMesh> FindScutes(TEXT("/Game/VisualPolish/Eclipse/SM_Scutes"));
    Scutes=FindScutes.Object;
    PrimaryComponentTick.TickInterval=.033f;
    static ConstructorHelpers::FObjectFinder<USkeletalMesh> Body(TEXT("/Game/assets/lowpoly_angel_knight/SkeletalMeshes/lowpoly_angel_knight"));
    static ConstructorHelpers::FObjectFinder<UAnimSequence> Idle(TEXT("/Game/assets/lowpoly_angel_knight/SkeletalMeshes/lowpoly_angel_knightroot_Float_Idle_1"));
    static ConstructorHelpers::FObjectFinder<UAnimSequence> Move(TEXT("/Game/assets/lowpoly_angel_knight/SkeletalMeshes/lowpoly_angel_knightroot_Fly"));
    static ConstructorHelpers::FObjectFinder<UAnimSequence> Hit(TEXT("/Game/assets/lowpoly_angel_knight/SkeletalMeshes/lowpoly_angel_knightroot_Float_Damage_1"));
    static ConstructorHelpers::FObjectFinder<UAnimSequence> GroundIdle(TEXT("/Game/assets/lowpoly_angel_knight/SkeletalMeshes/lowpoly_angel_knightroot_Stand_Idle"));
    static ConstructorHelpers::FObjectFinder<UAnimSequence> GroundMove(TEXT("/Game/assets/lowpoly_angel_knight/SkeletalMeshes/lowpoly_angel_knightroot_Stand_Run"));
    static ConstructorHelpers::FObjectFinder<UAnimSequence> GroundHit(TEXT("/Game/assets/lowpoly_angel_knight/SkeletalMeshes/lowpoly_angel_knightroot_Stand_Damage"));
    Stand=GroundIdle.Object; Jog=GroundMove.Object; Stagger=GroundHit.Object;
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Visor(TEXT("/Game/VisualPolish/Eclipse/SM_Vigil"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Collar(TEXT("/Game/VisualPolish/Eclipse/SM_Gorget"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Curl(TEXT("/Game/VisualPolish/Eclipse/SM_Ram"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Rock(TEXT("/Game/VisualPolish/Eclipse/SM_Basalt"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Disk(TEXT("/Game/VisualPolish/Eclipse/SM_Dawn"));
    Dawn=Disk.Object;
    Vigil=Visor.Object; Gorget=Collar.Object; Ram=Curl.Object; Basalt=Rock.Object;
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Horns(TEXT("/Game/VisualPolish/Eclipse/SM_Viper"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Wings(TEXT("/Game/VisualPolish/Eclipse/SM_Barbs"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Sun(TEXT("/Game/VisualPolish/Eclipse/SM_Seraph"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Plate(TEXT("/Game/VisualPolish/Eclipse/SM_Aegis"));
    Mantle=Wings.Object; Halo=Sun.Object; Aegis=Plate.Object;
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Finish(TEXT("/Game/VisualPolish/Encounter/M_Relic"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Plane(TEXT("/Engine/BasicShapes/Plane"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Spark(TEXT("/Game/VisualPolish/Encounter/M_ImpactStar"));
    static ConstructorHelpers::FObjectFinder<UAnimSequence> Run(TEXT("/Game/assets/blood_demon_1/SkeletalMeshes/blood_demon_1Demon_Moving"));
    static ConstructorHelpers::FObjectFinder<UAnimSequence> Wait(TEXT("/Game/assets/blood_demon_1/SkeletalMeshes/blood_demon_1Demon_Idle"));
    Scuttle=Run.Object; Stalk=Wait.Object; Quad=Plane.Object; ImpactStar=Spark.Object;
    Knight=Body.Object; Hover=Idle.Object; Fly=Move.Object; Flinch=Hit.Object;
    Crest=Horns.Object; Relic=Finish.Object;
}

UStaticMeshComponent* UEnemyVisualComponent::Ornament(UStaticMesh* Model,FName Bone)
{
    if(!Model || Mesh->GetBoneIndex(Bone)==INDEX_NONE)return nullptr;
    auto* Part=NewObject<UStaticMeshComponent>(GetOwner());
    Part->SetStaticMesh(Model);
    Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Part->SetCanEverAffectNavigation(false);
    Part->SetCastShadow(false);
    Part->SetupAttachment(Mesh,Bone);
    // Follow bone translation without inheriting the source rig's axes or import scale.
    Part->SetAbsolute(false,true,true);
    Part->SetWorldRotation(GetOwner()->GetActorQuat());
    Part->RegisterComponent();
    return Part;
}

void UEnemyVisualComponent::SetupVariant()
{
    if(GetNetMode()==NM_DedicatedServer)return;
    const bool Archer=GetOwner()->GetClass()->GetName()==TEXT("BP_FlyingAngel_C");
    const bool Biter=GetOwner()->GetClass()->GetName()==TEXT("BP_FlyingDemon_C");
    Phase=GetOwner()->GetUniqueID()*.73f;
    const bool Ground=Style==EEnemyVisualStyle::Angel;
    if(Ground){Hover=Stand; Fly=Jog; Flinch=Stagger;}
    if((Ground || Style==EEnemyVisualStyle::FlyingAngel) && Knight && Hover && Fly && Flinch && Relic)
    {
        IsKnight=true;
        if(!Archer)
        {
        Mesh->SetAnimInstanceClass(nullptr);
        Mesh->SetSkeletalMeshAsset(Knight);
        Mesh->EmptyOverrideMaterials();
        Mesh->SetRelativeScale3D(FVector(Ground?.57f:.56f));
        Mesh->SetRelativeLocation(FVector(0,0,Ground?-26:-59));
        Mesh->PlayAnimation(Hover,true);
        }
        Crown=Ornament(Archer?Archon:(Ground?Vigil:Halo),TEXT("head_x_04"));
        Shoulders=Ornament(Archer?ArchonWings:(Ground?Gorget:Aegis),TEXT("spine_02_x_02"));
        if(Archer)Mesh->HideBoneByName(TEXT("Shield2"),EPhysBodyOp::PBO_None);
        if(Ground && Dawn)
        {
            Shield=Ornament(Dawn,TEXT("hand_l_035"));
            if(Shield)Mesh->HideBoneByName(TEXT("Shield2"),EPhysBodyOp::PBO_None);
        }
        Glow=FLinearColor(165,300,480);
        for(int32 I=0;I<Mesh->GetNumMaterials();++I)
        {
            const bool Wing=I==5 || I==7, Gold=I==3 || I==4;
            if((Ground || Archer) && Wing)
            {
                for(int LOD=0;LOD<Knight->GetLODNum();++LOD)Mesh->ShowMaterialSection(I,I,false,LOD);
            }
            auto* M=Mesh->CreateDynamicMaterialInstance(I,Relic);
            if(!M)continue;
            M->SetVectorParameterValue(TEXT("Enamel"),Wing?FLinearColor(.85,.94,1):
                Gold?(Ground?FLinearColor(.72,.68,.55):FLinearColor(.87,.5,.12)):FLinearColor(.035,.055,.13));
            M->SetVectorParameterValue(TEXT("Glow"),Wing?Glow:Gold?(Ground?FLinearColor(64,54,42):FLinearColor(100,40,4)):FLinearColor(5,9,22));
            if(I==5)Accent=M;
        }
    }
    if(Style==EEnemyVisualStyle::Demon)
    {
        if(Biter)
        {
            Crown=Ornament(Maw,TEXT("HeadBase_JNT_07"));
            Shoulders=Ornament(Scutes,TEXT("Spine_JNT_02_04"));
            return;
        }
        Mesh->SetRelativeScale3D(FVector(1.25,1.1,1.14));
        Mesh->SetRelativeLocation(FVector(0,0,-69));
        Crown=Ornament(Ram,TEXT("HeadBase_JNT_07"));
        Shoulders=Ornament(Basalt,TEXT("Spine_JNT_02_04"));
    }
    if(Style==EEnemyVisualStyle::FastDemon)
    {
        Mesh->SetRelativeScale3D(FVector(.87,.88,1.1));
        Mesh->SetRelativeLocation(FVector(0,0,-70));
        if(Stalk && Scuttle)Mesh->PlayAnimation(Stalk,true);
        Mesh->GlobalAnimRateScale=1.32f;
        Crown=Ornament(Crest,TEXT("HeadBase_JNT_07"));
        Shoulders=Ornament(Mantle,TEXT("Spine_JNT_02_04"));
    }
}

void UEnemyVisualComponent::ShowImpact(FVector Location)
{
    if(GetNetMode()==NM_DedicatedServer)return;
    const bool Holy=Style==EEnemyVisualStyle::Angel || Style==EEnemyVisualStyle::FlyingAngel;
    const FVector Out=(Location-GetOwner()->GetActorLocation()).GetSafeNormal();
    if(HitFX)UNiagaraFunctionLibrary::SpawnSystemAtLocation(this,HitFX,Location,Out.Rotation());
    if(auto* Camera=UGameplayStatics::GetPlayerCameraManager(this,0);Camera && Quad && ImpactStar)
    {
        const FVector View=(Camera->GetCameraLocation()-Location).GetSafeNormal();
        if(!Star)
        {
            Star=NewObject<UStaticMeshComponent>(GetOwner());
            Star->SetStaticMesh(Quad);
            Star->SetCastShadow(false);
            Star->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Star->SetCanEverAffectNavigation(false);
            Star->RegisterComponent();
            Star->CreateDynamicMaterialInstance(0,ImpactStar);
        }
        Star->SetWorldLocationAndRotation(Location+View*24,FRotationMatrix::MakeFromZ(View).Rotator());
        Star->SetWorldScale3D(FVector(1.15));
        if(auto* M=Cast<UMaterialInstanceDynamic>(Star->GetMaterial(0)))
        {
            M->SetVectorParameterValue(TEXT("Tint"),Holy?FLinearColor(.34,.72,1):FLinearColor(1,.17,.014));
            M->SetScalarParameterValue(TEXT("Age"),0);
        }
    }
    if(!HitLight)
    {
        HitLight=NewObject<UPointLightComponent>(GetOwner());
        HitLight->SetMobility(EComponentMobility::Movable);
        HitLight->SetCastShadows(false);
        HitLight->SetAttenuationRadius(185);
        HitLight->SetLightColor(Holy?FLinearColor(.35,.74,1):FLinearColor(1,.085,.008));
        HitLight->RegisterComponent();
    }
    HitLight->SetWorldLocation(Location+Out*28);
    HitLight->SetIntensity(39000);
    const float Now=GetWorld()->GetTimeSeconds();
    if(IsKnight && Crown && Crown->GetStaticMesh()!=Archon && Now>ReactUntil+.5f)
    {
        Mesh->PlayAnimation(Flinch,false);
        ReactUntil=Now+FMath::Min(.42f,Flinch->GetPlayLength());
    }
}

void UEnemyVisualComponent::UpdateVariant(float Dt)
{
    const float Pulse=Flash/.18f;
    if(Star)
    {
        if(Flash<=0){Star->DestroyComponent();Star=nullptr;}
        else if(auto* M=Cast<UMaterialInstanceDynamic>(Star->GetMaterial(0)))
            M->SetScalarParameterValue(TEXT("Age"),1-Pulse);
    }
    if(HitLight)
    {
        if(Flash>0)HitLight->SetIntensity(39000*Pulse*Pulse);
        else {HitLight->DestroyComponent();HitLight=nullptr;}
    }
    if(!Mesh || Dead || GetNetMode()==NM_DedicatedServer)return;
    const float Now=GetWorld()->GetTimeSeconds();
    const float Speed=GetOwner()->GetVelocity().Size2D();
    const bool Travel=Speed>(Moving?18:55);
    if(Accent)Accent->SetVectorParameterValue(TEXT("Glow"),Glow*(.95f+.14f*FMath::Sin(Phase+Now*4)+Pulse*3));
    if(IsKnight && (!Crown || Crown->GetStaticMesh()!=Archon))
    {
        if(Now>=ReactUntil && (Travel!=Moving || ReactUntil>0))
        {
            Mesh->PlayAnimation(Travel?Fly:Hover,true);
            ReactUntil=0;
        }
        const float Bob=Style==EEnemyVisualStyle::Angel?0:FMath::Sin(Phase+Now*2.5f);
        // Imported flight and recoil clips translate the pelvis. Keep the torso over the gameplay capsule.
        const FVector Root=Mesh->GetSocketTransform(TEXT("root_x_00"),RTS_Component).GetLocation();
        FVector Drift=Mesh->GetRelativeTransform().TransformVector(Root);
        Drift.Z=0;
        Mesh->SetRelativeLocation(BaseLocation-Drift.GetClampedToMaxSize(125)+FVector(-6*Pulse,0,7*Bob));
    }
    if(Style==EEnemyVisualStyle::FastDemon)
    {
        if(Travel!=Moving && Stalk && Scuttle)Mesh->PlayAnimation(Travel?Scuttle:Stalk,true);
        Mesh->GlobalAnimRateScale=FMath::FInterpTo(Mesh->GlobalAnimRateScale,Travel?1.5f:1.12f,Dt,9);
        Mesh->SetRelativeLocation(BaseLocation+FVector(-8*Pulse,0,3*Pulse));
    }
    const FQuat Facing=GetOwner()->GetActorQuat();
    if(Shield)
    {
        Shield->SetWorldLocationAndRotation(Mesh->GetSocketLocation(Shield->GetAttachSocketName())+
            Facing.RotateVector(FVector(13,-7,0)),Facing*FRotator(0,-15,0).Quaternion());
    }
    if(Crown)
    {
        Crown->SetWorldScale3D(FVector(Crown->GetStaticMesh()==Archon?.83:Crown->GetStaticMesh()==Maw?.86:IsKnight?1.25:1.22));
        Crown->SetWorldLocationAndRotation(Mesh->GetSocketLocation(Crown->GetAttachSocketName())+
            Facing.RotateVector(IsKnight?FVector(6,0,0):Crown->GetStaticMesh()==Maw?FVector(10,0,0):FVector(14,0,9)),
            Facing*FRotator(Travel?-12:0,0,0).Quaternion());
    }
    if(Shoulders)
    {
        Shoulders->SetWorldLocationAndRotation(Mesh->GetSocketLocation(Shoulders->GetAttachSocketName())+
            Facing.RotateVector(IsKnight?FVector(9,0,0):FVector(7,0,9)),Facing);
    }
    Moving=Travel;
}

#if WITH_EDITOR
void AVisualPolishDirector::ReviewCast()
{
 auto* PC=UGameplayStatics::GetPlayerController(this,0);
 if(!PC || !PC->GetPawn())return;
 const int Index=ReviewStep/40, Step=ReviewStep++%40;
 if(Index>=8){PC->ConsoleCommand(TEXT("quit"));return;}
 const TCHAR* Models[]={TEXT("VisualPolish/BP_EnemyAngelNormal"),TEXT("VisualPolish/BP_EnemyAngelFlying"),TEXT("Enemy/BP_FlyingAngel"),nullptr,
 TEXT("VisualPolish/BP_EnemyDemonNormal"),TEXT("VisualPolish/BP_EnemyDemonFast"),TEXT("Enemy/BP_FlyingDemon"),nullptr};
 if(!Step)
 {
  PC->GetPawn()->SetCanBeDamaged(false);
  PC->GetPawn()->SetActorLocation(FVector(0,-2600,110));
  if(Index==0)
  {
   auto* Cam=GetWorld()->SpawnActor<ACameraActor>();
   Cam->GetCameraComponent()->bConstrainAspectRatio=false;
   Cam->GetCameraComponent()->FieldOfView=52;
   PC->SetViewTarget(Cam);
  }
  for(TActorIterator<AIslandAdvisor> Guide(GetWorld());Guide;++Guide)Guide->SetActorHiddenInGame(Index!=3);
  if(Models[Index])
  {
   const FString Name=Models[Index];
   UClass* Type=LoadClass<AActor>(nullptr,*(TEXT("/Game/")+Name+TEXT(".")+FPaths::GetCleanFilename(Name)+TEXT("_C")));
   FActorSpawnParameters Params;
   Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
   if(Type)CastTarget=GetWorld()->SpawnActor<AActor>(Type,FVector(0,-1750,604),FRotator(0,-90,0),Params);
  }
  else for(TActorIterator<AActor> It(GetWorld());It;++It)
   if(Index==3 ? It->IsA<AIslandAdvisor>() : It->GetClass()->GetName()==TEXT("BP_QuestDemon_C"))CastTarget=*It;
 }
 auto* Target=CastTarget.Get();
 if(!Target)return;
 if(Models[Index])
 {
  if(auto* C=Cast<ACharacter>(Target))C->GetCharacterMovement()->DisableMovement();
  Target->SetActorEnableCollision(false);
  Target->SetActorLocationAndRotation(FVector(0,-1750,604),FRotator(0,-90,0));
 }
 FVector Center=Target->GetActorLocation();
 float Dist=Index==3?640:Index==7?500:475;
 if(Index==7 && KeeperVisual.IsValid())KeeperVisual->SetWorldRotation(FRotator(0,-90,0));
 if(Index==3)Center.Z+=115;
 if(Index==7){Center.Z+=112;Dist=580;}
 if(Index==2 || Index==6)
 {
  FVector Bounds;
  Target->GetActorBounds(false,Center,Bounds);
  Dist=Index==6?405:370;
 }
 if(Index==2 || Index==6)
 {
  if(auto* Mesh=Target->FindComponentByClass<USkeletalMeshComponent>())Center=Mesh->Bounds.Origin;
 }
 if(auto* Cam=Cast<ACameraActor>(PC->GetViewTarget()))Cam->SetActorLocationAndRotation(Center-FVector(0,Dist,0),FRotator(0,90,0));
 if(Step==34)FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/FString::Printf(TEXT("Cast%d.png"),Index),false,false);
 if(Step==39){if(Models[Index])Target->Destroy();CastTarget.Reset();}
}

void AVisualPolishDirector::ReviewEncounters()
{
    auto* PC=UGameplayStatics::GetPlayerController(this,0);
    auto* Player=UGameplayStatics::GetPlayerCharacter(this,0);
    if(!PC || !Player)return;
    const int Step=ReviewStep++;
    if(Step==0)
    {
        Player->SetCanBeDamaged(false);
        Player->GetCharacterMovement()->DisableMovement();
        Player->SetActorLocation(FVector(0,-2210,132));
        PC->SetControlRotation(FRotator(-10,90,0));
        const bool Normal=FParse::Param(FCommandLine::Get(),TEXT("GroundPair"));
        for(const auto* Name:{Normal?TEXT("BP_EnemyDemonNormal"):TEXT("BP_EnemyDemonFast"),Normal?TEXT("BP_EnemyAngelNormal"):TEXT("BP_EnemyAngelFlying")})
        {
            UClass* Class=LoadClass<ACharacter>(nullptr,*FString::Printf(TEXT("/Game/VisualPolish/%s.%s_C"),Name,Name));
            FActorSpawnParameters Params;
            Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
            if(Class)if(auto* C=GetWorld()->SpawnActor<ACharacter>(Class,FVector(SmokeEnemies.Num()?145:-145,-1740,91),FRotator(0,-90,0),Params))
            {
                C->GetCharacterMovement()->DisableMovement();
                C->SetActorEnableCollision(false);
                SmokeEnemies.Add(C);
            }
        }
    }
    for(int I=0;I<SmokeEnemies.Num();++I)
    {
        auto* C=SmokeEnemies[I].Get();
        if(!C)continue;
        auto* V=C->FindComponentByClass<UEnemyVisualComponent>();
        auto* M=C->GetMesh();
        if(!V)continue;
        if(Step==20 || Step==33 || Step==39)
        {
            UE_LOG(LogTemp,Display,TEXT("MOB %d %s center %s head %s anchor %s"),Step,*M->GetSkeletalMeshAsset()->GetName(),
                *(M->Bounds.Origin-C->GetActorLocation()).ToString(),*(M->GetSocketLocation(I?TEXT("head_x_04"):TEXT("HeadBase_JNT_07"))-C->GetActorLocation()).ToString(),
                *(M->GetSocketLocation(I?TEXT("foot_l_0190"):TEXT("L_Foot_JNT_044"))-C->GetActorLocation()).ToString());
        }
        if(Step==26)C->GetCharacterMovement()->Velocity=FVector(0,-250,0);
        if(Step==36)C->GetCharacterMovement()->Velocity=FVector::ZeroVector;
        if(Step==38)V->PlayHit(C->GetActorLocation()+FVector(0,-44,I?28:0));
        if(Step==51)V->PlayDeath();
    }
    if(Step==44)WeaponImpact(Player->GetActorLocation()+FVector(0,240,0),FVector::ForwardVector,false);
    if(Step==47)WeaponImpact(Player->GetActorLocation()+FVector(0,240,0),FVector::ForwardVector,true);
    if(Step==22 || Step==33 || Step==39 || Step==52)
        FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/FString::Printf(TEXT("Mobs%d.png"),Step),false,false);
    if(Step==65)PC->ConsoleCommand(TEXT("quit"));
}
#endif
