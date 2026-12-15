#include "FrontierDroneActor.h"
#include "Frontier.h"

#include "Components/PoseableMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "UObject/ConstructorHelpers.h"

namespace FrontierDroneWaves
{
	// Exact 3-wave spawn coordinates from native/actions.gd converted to UE cm:
	// UE_X = -Godot_Z * 100, UE_Y = +Godot_X * 100, UE_Z = +Godot_Y * 100.
	static const FVector WaveHomes[3][3] = {
		{ FVector(400.0f,  -700.0f, 420.0f), FVector(1100.0f,    0.0f, 520.0f), FVector( 400.0f,  800.0f, 340.0f) },
		{ FVector(500.0f, -1300.0f, 580.0f), FVector( 100.0f,  450.0f, 450.0f), FVector(1200.0f, 1300.0f, 620.0f) },
		{ FVector(-200.0f, -900.0f, 550.0f), FVector( 700.0f,  100.0f, 450.0f), FVector(   0.0f, 1000.0f, 640.0f) },
	};
}

AFrontierDroneActor::AFrontierDroneActor()
{
	PrimaryActorTick.bCanEverTick = false;

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	DroneMesh = CreateDefaultSubobject<UPoseableMeshComponent>(TEXT("DroneMesh"));
	DroneMesh->SetupAttachment(Root);
	DroneMesh->SetRelativeLocation(FVector(0.0f, 0.0f, -11.0f));
	DroneMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	DroneMesh->SetCastShadow(true);

	static ConstructorHelpers::FObjectFinder<USkeletalMesh> DroneAsset(
		TEXT("/Game/Frontier/Models/Drone/drone/SkeletalMeshes/drone.drone"));
	if (DroneAsset.Succeeded())
	{
		DroneMesh->SetSkinnedAssetAndUpdate(DroneAsset.Object);
	}
	else
	{
		UE_LOG(LogFrontier, Warning, TEXT("Could not locate Clockwork Drone SkeletalMesh asset."));
	}

	SetActorScale3D(FVector(2.42f));
	SetDroneActive(false);
}

void AFrontierDroneActor::SetDroneActive(bool bInActive)
{
	bDroneActive = bInActive;
	SetActorHiddenInGame(!bInActive);
}

void AFrontierDroneActor::UpdateFlightPose(float ElapsedSec, int32 WaveIndex, int32 BirdIndex)
{
	if (!bDroneActive)
	{
		return;
	}

	const int32 W = FMath::Clamp(WaveIndex, 0, 2);
	const int32 I = FMath::Clamp(BirdIndex, 0, 2);
	const float T = ElapsedSec * (0.68f + static_cast<float>(W) * 0.39f) + static_cast<float>(I) * 2.29f;

	const FVector Home = FrontierDroneWaves::WaveHomes[W][I];
	const FVector Offset(
		-FMath::Cos(T * 0.85f) * 170.0f,
		 FMath::Sin(T) * 240.0f,
		 FMath::Sin(T * 1.64f) * 59.0f);
	SetActorLocation(Home + Offset);

	// Gentle bank & hover rotation facing plaza entrance (-X)
	const float PitchDeg = FMath::RadiansToDegrees(FMath::Sin(T) * 0.12f);
	const float YawDeg = 180.0f + FMath::RadiansToDegrees(FMath::Cos(T) * 0.46f);
	const float RollDeg = FMath::RadiansToDegrees(FMath::Sin(T * 0.92f) * 0.19f);
	SetActorRotation(FRotator(PitchDeg, YawDeg, RollDeg));

	if (DroneMesh && DroneMesh->GetSkinnedAsset())
	{
		if (!bHasCapturedBaseWingRot)
		{
			BaseLeftWingRot = DroneMesh->GetBoneRotationByName(FName(TEXT("LeftWing")), EBoneSpaces::ComponentSpace);
			BaseRightWingRot = DroneMesh->GetBoneRotationByName(FName(TEXT("RightWing")), EBoneSpaces::ComponentSpace);
			bHasCapturedBaseWingRot = true;
		}
		const float FlapDeg = FMath::RadiansToDegrees(0.19f + 0.46f * FMath::Sin(5.9f * ElapsedSec + static_cast<float>(I)));
		FRotator LeftRot = BaseLeftWingRot;
		LeftRot.Roll += FlapDeg;
		FRotator RightRot = BaseRightWingRot;
		RightRot.Roll -= FlapDeg;
		DroneMesh->SetBoneRotationByName(FName(TEXT("LeftWing")), LeftRot, EBoneSpaces::ComponentSpace);
		DroneMesh->SetBoneRotationByName(FName(TEXT("RightWing")), RightRot, EBoneSpaces::ComponentSpace);
	}
}

FVector AFrontierDroneActor::GetTargetCenterWorld() const
{
	return GetActorLocation();
}
