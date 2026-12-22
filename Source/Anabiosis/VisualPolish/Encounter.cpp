#include "VisualPolish.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "IslandArt.h"
#include "Components/CapsuleComponent.h"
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
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Plane(TEXT("/Engine/BasicShapes/Plane"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Spark(TEXT("/Game/VisualPolish/Encounter/M_ImpactStar"));
    Quad=Plane.Object; ImpactStar=Spark.Object;
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Orb(TEXT("/Engine/BasicShapes/Sphere"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Light(TEXT("/Game/VisualPolish/M_SpellDawn"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Fire(TEXT("/Game/VisualPolish/M_SpellCinder"));
    CastOrb=Orb.Object;
    CastGold=Light.Object;
    CastRed=Fire.Object;
    for(const TCHAR* Name:{TEXT("Custodian"),TEXT("Herald"),TEXT("Sagitta"),TEXT("Sibyl"),TEXT("Siege"),TEXT("Razor"),TEXT("Gnasher"),TEXT("Notary")})
        for(const TCHAR* Kind:{TEXT("Torso"),TEXT("Mask"),TEXT("Wing"),TEXT("Left"),TEXT("Right"),TEXT("Leg")})
        {
            const FString Path=FString::Printf(TEXT("/Game/VisualPolish/Eclipse/SM_%s%s"),Name,Kind);
            Forms.Add(ConstructorHelpers::FObjectFinder<UStaticMesh>(*Path).Object);
        }
}

void UEnemyVisualComponent::SetupVariant()
{
    if(GetNetMode()==NM_DedicatedServer)return;
    auto* A=GetOwner();
    const FName Class=A->GetClass()->GetFName();
    Form=A->IsA<AIslandAdvisor>()?3:Class==TEXT("BP_QuestDemon_C")?7:
        Class==TEXT("BP_FlyingAngel_C")?2:Class==TEXT("BP_FlyingDemon_C")?6:
        Style==EEnemyVisualStyle::Angel?0:Style==EEnemyVisualStyle::FlyingAngel?1:Style==EEnemyVisualStyle::Demon?4:5;
    for(int I=0;I<6;I++)if(!Forms.IsValidIndex(Form*6+I) || !Forms[Form*6+I])return;
    if(auto* Skin=A->FindComponentByClass<USkeletalMeshComponent>())
    {
        Skin->SetVisibility(false,false);
        Skin->SetHiddenInGame(true,false);
    }
    if(Form==3)
        for(auto* Old:TInlineComponentArray<UStaticMeshComponent*>(A))Old->SetVisibility(false,false);
    for(int Part:{0,1,2,2,3,4,5,5})
    {
        auto* Piece=NewObject<UStaticMeshComponent>(A);
        A->AddInstanceComponent(Piece);
        Piece->SetStaticMesh(Forms[Form*6+Part]);
        Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Piece->SetCanEverAffectNavigation(false);
        Piece->SetReceivesDecals(false);
        Piece->SetupAttachment(Parts.IsEmpty()?A->GetRootComponent():Parts[0].Get());
        if(Parts.IsEmpty())Piece->SetAbsolute(false,true,true);
        Piece->RegisterComponent();
        Parts.Add(Piece);
    }
    Phase=(A->GetUniqueID()%1024)*.73f;
    Facing=FRotator(0,-90,0);
    UpdateVariant(0);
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
}

void UEnemyVisualComponent::BeginArrival()
{
    ArrivalAge=0;
    UpdateVariant(0);
}

FVector UEnemyVisualComponent::CastingOrigin() const
{
    if(Parts.Num()!=8)return GetOwner()->GetActorLocation()+FVector(0,0,55);
    return Parts[0]->GetComponentTransform().TransformPosition(FVector(61,22,51));
}

void UEnemyVisualComponent::CancelSpell()
{
    bCasting=false;
    if(Charge)Charge->SetVisibility(false);
}

void UEnemyVisualComponent::PlayFactionStrike(bool Casting)
{
    FactionStrikeAt=GetWorld()->GetTimeSeconds();
    bCasting=Casting;
    if(!Casting || Parts.Num()!=8)return;
    if(!Charge)
    {
        Charge=NewObject<UStaticMeshComponent>(GetOwner());
        Charge->SetStaticMesh(CastOrb);
        Charge->SetMaterial(0,Form<=2?CastGold.Get():CastRed.Get());
        Charge->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Charge->SetCastShadow(false);
        Charge->SetCanEverAffectNavigation(false);
        Charge->SetupAttachment(Parts[0]);
        Charge->RegisterComponent();
    }
    Charge->SetRelativeScale3D(FVector(.02));
    Charge->SetVisibility(true);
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
    if(Parts.Num()!=8 || Dead)return;
    auto* A=GetOwner();
    const float Time=GetWorld()->GetTimeSeconds();
    const float Speed=A->GetVelocity().Size2D();
    const float Run=FMath::Clamp(Speed/240.f,0.f,1.f);
    const bool NPC=Form==3 || Form==7;
    const bool Air=Form==1 || Form==2 || Form==6;
    const float Wave=FMath::Sin(Time*(Form==6?8:3)+Phase);
    Gait+=Dt*FMath::Clamp(Speed*.043f,0.f,17.f);
    const float Stride=Run*FMath::Sin(Gait);
    const float AttackAge=static_cast<float>(Time-FactionStrikeAt);
    ArrivalAge+=Dt;
    const float Rise=NPC?1.f:FMath::SmoothStep(0.f,.68f,ArrivalAge);
    if(!bCasting)CastBlend=FMath::FInterpTo(CastBlend,0.f,Dt,9.f);
    else CastBlend=FMath::SmoothStep(0.f,.62f,AttackAge);
    const float Windup=CastBlend;
    const float Strike=bCasting?0.f:FMath::SmoothStep(0.f,.21f,AttackAge)*(1.f-FMath::SmoothStep(.23f,.47f,AttackAge));
    if(bCasting && Charge)
    {
        Charge->SetRelativeLocation(FVector(31+Windup*30,22,30+21*Windup));
        Charge->SetRelativeScale3D(FVector(.045+.21*Windup+.015*FMath::Sin(Time*34)));
        if(AttackAge>.85f)CancelSpell();
    }
    static constexpr float HalfWidth[]={24,19,14,19,34,20,19,26};
    static constexpr float Scale[]={1.19f,1.f,.85f,1.42f,1.27f,1.02f,.66f,1.39f};
    const float Size=Scale[Form]*(A->ActorHasTag(TEXT("GateBoss"))?A->GetActorScale3D().Z:1.f)*(.06f+.94f*Rise);
    const float W=HalfWidth[Form];
    float Height=NPC?82*Size:0;
    if(auto* C=Cast<ACharacter>(A))
        Height=Air?0:75*Size-C->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
    if(NPC)
    {
        FRotator Goal(0,-90,0);
        if(auto* Pawn=UGameplayStatics::GetPlayerPawn(A,0))
        {
            FVector Delta=Pawn->GetActorLocation()-A->GetActorLocation();Delta.Z=0;
            if(Delta.SizeSquared()<FMath::Square(1050.))Goal=Delta.Rotation();
        }
        Facing=FMath::RInterpTo(Facing,Goal,Dt,5.f);
    }
    else Facing=FRotator(0,A->GetActorRotation().Yaw,0);
    const float Lift=Air?7*Wave-(A->GetActorLocation().Z>200?225:93)*(1-Rise):NPC?2*Wave:3*FMath::Abs(Stride);
    Parts[0]->SetWorldLocationAndRotation(A->GetActorLocation()+FVector(0,0,Height+Lift),
        Facing+FRotator(12*Pulse-Run*(Form==5?26:8)-12*Strike,0,2*Stride));
    Parts[0]->SetWorldScale3D(FVector(Size));
    Parts[1]->SetRelativeLocationAndRotation(FVector(Form==6?22:Form>=4?12:1,0,Form==6?34:54),
        FRotator(2*Wave,4*FMath::Sin(Time+Phase),0));
    for(int I=0;I<2;I++)
    {
        const int D=I?1:-1;
        Parts[2+I]->SetRelativeScale3D(FVector(1,D,1));
        Parts[2+I]->SetRelativeLocationAndRotation(FVector(-10,0,30),FRotator(0,D*(Air?20*Wave:3*Wave),D*(Air?12*Wave:0)));
        Parts[4+I]->SetRelativeLocationAndRotation(FVector(0,D*W, NPC || Form==1 ? 25 : 36),
            FRotator((NPC || Form==2?2*Wave:-24*Stride*D+3*Wave)-56*Strike*(I?1.f:.4f)-Windup*(I?74:42),0,D*Windup*19));
        Parts[6+I]->SetRelativeScale3D(FVector(1,D,1));
        Parts[6+I]->SetRelativeLocationAndRotation(FVector(0,D*W*.38,0),
            FRotator(Air?-14+D*8*Wave:32*Stride*D-14*(1-Rise),0,0));
    }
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
 float Dist=Index==3?640:Index==7?500:Index==1?610:510;
 if(Index==3)Center.Z+=115;
 if(Index==7){Center.Z+=112;Dist=580;}
 if(Index==2 || Index==6)Dist=Index==6?330:410;
 if(Index==7)Center.Z-=5;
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
