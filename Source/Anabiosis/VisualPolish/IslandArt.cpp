#include "IslandArt.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "UnrealClient.h"

namespace
{
void SetDecorativeMesh(UStaticMeshComponent* Mesh)
{
    Mesh->SetMobility(EComponentMobility::Movable);
    Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Mesh->SetGenerateOverlapEvents(false);
    Mesh->SetCanEverAffectNavigation(false);
    Mesh->SetReceivesDecals(false);
}
}

AIslandModuleBatch::AIslandModuleBatch()
{
    Geometry=CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Architecture"));
    SetDecorativeMesh(Geometry);
    Geometry->SetReceivesDecals(true);
    SetRootComponent(Geometry);
}

AIslandAdvisor::AIslandAdvisor()
{
    PrimaryActorTick.bCanEverTick=true;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Anchor")));
    Robes=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Vestments"));
    LeftWing=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Port"));
    RightWing=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Starboard"));
    Codex=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Book"));
    Nimbus=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Aureole"));
    for(auto* Part:{Robes.Get(),LeftWing.Get(),RightWing.Get(),Codex.Get(),Nimbus.Get()})
    {
        SetDecorativeMesh(Part);
        Part->SetupAttachment(Part==Robes.Get()?GetRootComponent():Robes.Get());
    }
    // The original quest Blueprint can rotate its skeletal root during play.
    Robes->SetUsingAbsoluteRotation(true);
    Robes->SetRelativeRotation(FRotator(0,-90,0));
    LeftWing->SetRelativeLocation(FVector(-12,-16,147));
    RightWing->SetRelativeLocation(FVector(-12,16,147));
    RightWing->SetRelativeScale3D(FVector(1,-1,1));
    Nimbus->SetRelativeLocation(FVector(-24,0,183));
    Codex->SetRelativeLocation(FVector(44,0,131));
}

void AIslandAdvisor::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime);
    const float T=GetWorld()->GetTimeSeconds();
    FRotator Facing(0,-90,0);
    if (const APawn* Player = UGameplayStatics::GetPlayerPawn(this,0))
    {
        FVector ToPlayer = Player->GetActorLocation() - GetActorLocation();
        ToPlayer.Z = 0;
        if (ToPlayer.SizeSquared() < FMath::Square(700.) && !ToPlayer.IsNearlyZero())
            Facing = ToPlayer.Rotation();
    }
    Robes->SetWorldRotation(FMath::RInterpTo(Robes->GetComponentRotation(), Facing, DeltaTime, 4.f));
    const float Wave=FMath::Sin(T*1.65f);
    Robes->SetRelativeLocation(FVector(0,0,3*Wave));
    const float Spread=4.5f*FMath::Sin(T*1.65f-.7f);
    LeftWing->SetRelativeRotation(FRotator(0,Spread,0));
    RightWing->SetRelativeRotation(FRotator(0,-Spread,0));
    Codex->SetRelativeLocation(FVector(44,0,131+2*FMath::Cos(T*2)));
    Nimbus->SetRelativeRotation(FRotator(0,0,6*FMath::Sin(.56f*T)));
#if WITH_EDITOR
    if(FParse::Param(FCommandLine::Get(),TEXT("AdvisorReview")))
    {
        auto* PC=UGameplayStatics::GetPlayerController(this,0);
        if(!PC || !PC->GetPawn())return;
        APawn* Pawn=PC->GetPawn();
        if(T<3)
        {
            Pawn->SetActorLocation(GetActorLocation()+FVector(0,-365,100));
            PC->SetControlRotation(FRotator(-6,90,0));
        }
        if(T>2 && T-DeltaTime<=2)
            FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/TEXT("Advisor.png"),true,false);
        if(T>3 && T<5)
        {
            Pawn->SetActorLocation(GetActorLocation()+FVector(0,-255,100));
            PC->SetControlRotation(FRotator(-8,90,0));
        }
        if(T>4 && T-DeltaTime<=4)
            FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/TEXT("AdvisorNear.png"),true,false);
        if(T>5)PC->ConsoleCommand(TEXT("quit"));
    }
#endif
}
