#include "VisualPolish.h"
#include "EngineUtils.h"
#include "Components/PointLightComponent.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/DirectionalLight.h"
#include "Engine/PostProcessVolume.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "UnrealClient.h"

void AVisualPolishDirector::SetupAtmosphere()
{
    if(!SkyMaterial || GetNetMode()==NM_DedicatedServer)return;
    for(TActorIterator<AStaticMeshActor> It(GetWorld());It;++It){
        auto* Mesh=It->GetStaticMeshComponent();
        if(Mesh->Bounds.SphereRadius<500000)continue;
        It->SetActorHiddenInGame(false);
        Mesh->SetVisibility(true);
        SkyInstance=Mesh->CreateDynamicMaterialInstance(0,SkyMaterial);
        break;
    }
    if(!SkyInstance)return;
    for(TActorIterator<AActor> It(GetWorld());It;++It){
        const FName Type=It->GetClass()->GetFName();
        if(Type==TEXT("SkyAtmosphere") || Type==TEXT("VolumetricCloud"))It->SetActorHiddenInGame(true);
        if(Type==TEXT("ExponentialHeightFog")){
            auto* F=It->FindComponentByClass<UExponentialHeightFogComponent>();
            if(It->GetActorLocation().Z < -1000)It->SetActorHiddenInGame(true);
            else FogLayer=F;
        }
        if(auto* Light=Cast<ADirectionalLight>(*It))SunLight=Light->GetLightComponent();
        if(auto* Volume=Cast<APostProcessVolume>(*It);Volume && Volume->bUnbound && Volume->Priority==100){
            auto& P=Volume->Settings;
            P.bOverride_AutoExposureMinBrightness=P.bOverride_AutoExposureMaxBrightness=true;
            P.AutoExposureMinBrightness=P.AutoExposureMaxBrightness=9.65f;
            P.bOverride_AutoExposureBias=true; P.AutoExposureBias=0;
            P.bOverride_BloomIntensity=true; P.BloomIntensity=.32f;
            P.bOverride_VignetteIntensity=true; P.VignetteIntensity=.37f;
            P.bOverride_ColorContrast=true;P.ColorContrast=FVector4(1,1,1,1.06);
            P.bOverride_MotionBlurAmount=true;P.MotionBlurAmount=0;
        }
    }
    if(FogLayer){
        FogLayer->SetVolumetricFog(false);
        FogLayer->SetFogCutoffDistance(45000);
        FogLayer->SetFogHeightFalloff(.28f);
        FogLayer->SetStartDistance(850);
        FogLayer->SetFogMaxOpacity(.78f);
    }
    // Bounce from the void keeps unlit sides of ruins readable at fixed exposure.
    if(auto* Sun=Cast<UDirectionalLightComponent>(SunLight))Sun->SetForwardShadingPriority(1);
    auto* Fill=NewObject<UDirectionalLightComponent>(this);
    Fill->SetMobility(EComponentMobility::Movable);
    Fill->SetCastShadows(false);
    Fill->SetLightColor(FLinearColor(.47f,.55f,1));
    Fill->SetIntensity(1100.f);
    Fill->SetWorldRotation(FRotator(-24,142,0));
    Fill->RegisterComponent();
    UpdateAtmosphere();
}

void AVisualPolishDirector::UpdateAtmosphere()
{
    auto* Player=UGameplayStatics::GetPlayerCharacter(this,0);
    if(!Player)return;
    // Each bridge spans 2450..6050 cm from the centre of the hub.
    const float X=Player->GetActorLocation().X;
    float Realm=FMath::Sign(X)*FMath::SmoothStep(2450.f,6050.f,FMath::Abs(X));
    if(!SkyInstance || FMath::Abs(Realm-LastRealm)<.002f)return;
    LastRealm=Realm;
    SkyInstance->SetScalarParameterValue(TEXT("Realm"),Realm);
    auto Blend=[Realm](FLinearColor A,FLinearColor B,FLinearColor D){
        return FMath::Lerp(B,Realm<0?A:D,FMath::Abs(Realm));
    };
    if(SunLight){
        SunLight->SetLightColor(Blend({1,.89,.68},{1,.58,.38},{1,.32,.21}));
        SunLight->SetIntensity(6400-900*Realm);
    }
    if(FogLayer){
        FogLayer->SetFogDensity(.022f+.005f*Realm);
        FogLayer->SetFogInscatteringColor(Blend({.54,.62,.88},{.38,.14,.22},{.58,.047,.026})*740);
    }
}

void AVisualPolishDirector::SpawnSigil(ACharacter* Demon)
{
    if(!SigilMaterial || !SigilPlane || !Demon || GetNetMode()==NM_DedicatedServer)return;
    FHitResult Hit;
    FVector P=Demon->GetActorLocation();
    FCollisionQueryParams Query(SCENE_QUERY_STAT(SpawnSigil),false,Demon);
    if(!GetWorld()->LineTraceSingleByObjectType(Hit,P+FVector(0,0,40),P-FVector(0,0,650),FCollisionObjectQueryParams(ECC_WorldStatic),Query))return;
    auto* Plane=NewObject<UStaticMeshComponent>(this);
    Plane->SetStaticMesh(SigilPlane);
    Plane->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Plane->SetCanEverAffectNavigation(false);
    Plane->SetCastShadow(false);
    Plane->SetMaterial(0,SigilMaterial);
    Plane->SetWorldLocationAndRotation(Hit.ImpactPoint+Hit.ImpactNormal*10.f,FRotationMatrix::MakeFromZ(Hit.ImpactNormal).Rotator());
    Plane->SetWorldScale3D(FVector(3.4));
    Plane->RegisterComponent();
    Plane->CreateDynamicMaterialInstance(0);
    auto* Glow=NewObject<UPointLightComponent>(this);
    Glow->SetMobility(EComponentMobility::Movable);
    Glow->SetCastShadows(false);
    Glow->SetLightColor(FLinearColor(1,.052,.008));
    Glow->SetAttenuationRadius(340);
    Glow->SetIntensity(0);
    Glow->SetupAttachment(Plane);
    Glow->SetRelativeLocation(FVector(0,0,24));
    Glow->RegisterComponent();
#if WITH_EDITOR
    if(FParse::Param(FCommandLine::Get(),TEXT("IslandReview")))
        UE_LOG(LogTemp,Display,TEXT("SIGIL %s actor %s surface %s"),*Plane->GetComponentLocation().ToString(),*P.ToString(),*GetNameSafe(Hit.GetActor()));
#endif
    Sigils.Add(Plane,GetWorld()->GetTimeSeconds());
}

void AVisualPolishDirector::TickSigils()
{
    for(auto It=Sigils.CreateIterator();It;++It){
        auto* Plane=It.Key().Get();
        float Age=GetWorld()->GetTimeSeconds()-It.Value();
        if(!Plane || Age>=2.f){
            if(Plane){
                if(auto* Glow=Plane->GetChildComponent(0))Glow->DestroyComponent();
                Plane->DestroyComponent();
            }
            It.RemoveCurrent();
            continue;
        }
        const float Pulse=(.25f+.75f*FMath::SmoothStep(0.f,.35f,Age))*(1-FMath::SmoothStep(.65f,2.f,Age));
        if(auto* Glow=Cast<UPointLightComponent>(Plane->GetChildComponent(0)))Glow->SetIntensity(85000*Pulse);
        if(auto* MID=Cast<UMaterialInstanceDynamic>(Plane->GetMaterial(0)))MID->SetScalarParameterValue(TEXT("Pulse"),Pulse);
    }
}
#if WITH_EDITOR
void AVisualPolishDirector::CaptureAtmosphere()
{
    auto* Player=UGameplayStatics::GetPlayerCharacter(this,0);
    auto* PC=UGameplayStatics::GetPlayerController(this,0);
    if(!Player || !PC)return;
    Player->SetCanBeDamaged(false);
    Player->GetCharacterMovement()->DisableMovement();
    const int Stage=ReviewStep/17,Frame=ReviewStep++%17;
    if(Stage==10){
        if(Frame==0)Player->SetActorLocation(FVector(0,0,-1100));
        if(Frame==6){
            UE_LOG(LogTemp,Display,TEXT("WORLD fall return %s sigils %d"),*Player->GetActorLocation().ToString(),Sigils.Num());
            PC->ConsoleCommand(TEXT("quit"));
        }
        return;
    }
    const FVector Points[]={{-520,-2130,115},{-7600,-1900,680},{0,-2500,600},{8500,-2300,460},{8500,-2100,320},
        {-620,780,150},{-8500,1180,755},{8500,1180,755},{2050,-1350,115},{2510,-1350,115}};
    if(Frame==0 && Stage!=0){
        Player->SetActorLocation(Points[Stage]);
        PC->SetControlRotation(FRotator(Stage==4?-31:Stage>=8?-24:Stage==5?0:9,Stage==5?34:Stage>=8?0:Stage>=6?90:76,0));
        if(Stage==4){
            UClass* Class=LoadClass<ACharacter>(nullptr,TEXT("/Game/VisualPolish/BP_EnemyDemonNormal.BP_EnemyDemonNormal_C"));
            if(Class){
                FActorSpawnParameters Params;Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
                if(auto* C=GetWorld()->SpawnActor<ACharacter>(Class,FVector(8640,-1530,120),FRotator(0,-90,0),Params))C->GetCharacterMovement()->DisableMovement();
            }
        }
    }
    if(Stage>=8)Player->SetActorLocation(Points[Stage]+FVector(Frame*27,0,0));
    if(Stage>=8 && (Frame==4 || Frame==9))
        FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/FString::Printf(TEXT("Seam%d_%d.png"),Stage,Frame),false,false);
    if(Frame==(Stage==4?7:14)){
        UE_LOG(LogTemp,Display,TEXT("WORLD stage %d realm %.2f sigils %d"),Stage,LastRealm,Sigils.Num());
        FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/FString::Printf(TEXT("Island%d.png"),Stage),false,false);
    }
}
#endif

