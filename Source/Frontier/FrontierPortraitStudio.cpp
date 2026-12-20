#include "FrontierPortraitStudio.h"
#include "Frontier.h"

#include "Camera/CameraComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/SpotLightComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Kismet/KismetMathLibrary.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

namespace FrontierPortraitPresets
{
	// (OrbitYawDeg, PitchDeg, TargetHeightCm, DistanceCm)
	// UE Camera FOV is HORIZONTAL (~50-54 deg at 16:9 -> ~30-32 deg vertical FOV).
	// Slight negative pitch on face/bust looks subtly up under the wide hat brim so Jiahao's eyes
	// and head-neck-shoulder junction read clearly against the dusk vista, matching src/art/jiahao.webp.
	static const FVector4 Frames[4] = {
		FVector4(-18.0f, -2.5f, 157.0f, 118.0f), // 0: 面部 (Face + full hat crown + scarf collar)
		FVector4(-32.0f, -1.5f, 146.0f, 182.0f), // 1: 半身 (Hero 3/4 bust: hat, eyes, neck, dragon shoulders)
		FVector4(-16.0f,  1.5f,  94.0f, 395.0f), // 2: 全身 (Full upright standing proportions, boots to hat)
		FVector4(162.0f,  2.5f,  95.0f, 405.0f), // 3: 背面 (Full back: hat, copper pack, slung Frontier 1874, boots)
	};
}

AFrontierPortraitStudio::AFrontierPortraitStudio()
{
	PrimaryActorTick.bCanEverTick = false;

	StudioRoot = CreateDefaultSubobject<USceneComponent>(TEXT("StudioRoot"));
	SetRootComponent(StudioRoot);

	CharacterTurntable = CreateDefaultSubobject<USceneComponent>(TEXT("CharacterTurntable"));
	CharacterTurntable->SetupAttachment(StudioRoot);

	JiahaoMesh = CreateDefaultSubobject<UPoseableMeshComponent>(TEXT("JiahaoMesh"));
	JiahaoMesh->SetupAttachment(CharacterTurntable);
	// Face looks along glTF +Z -> UE +Y. Rotate +90 deg so his face looks along -X toward camera at (-Dist, 0, Z)
	// while the glowing sunset & Saint City plaza sit behind him along +X.
	JiahaoMesh->SetRelativeRotation(FRotator(0.0f, 90.0f, 0.0f));
	// Center neck pivot matching actor.gd FACE=(-0.039, 1.542, 0.062)
	JiahaoMesh->SetRelativeLocation(FVector(6.2f, 3.9f, 0.0f));
	JiahaoMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	JiahaoMesh->SetCastShadow(true);

	static ConstructorHelpers::FObjectFinder<USkeletalMesh> JiahaoAsset(
		TEXT("/Game/Frontier/Models/Jiahao/jiahao/SkeletalMeshes/jiahao.jiahao"));
	if (JiahaoAsset.Succeeded())
	{
		JiahaoMesh->SetSkinnedAssetAndUpdate(JiahaoAsset.Object);
	}
	else
	{
		UE_LOG(LogFrontier, Warning, TEXT("Could not locate Jiahao SkeletalMesh asset."));
	}

	StudioCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("StudioCamera"));
	StudioCamera->SetupAttachment(StudioRoot);
	StudioCamera->SetFieldOfView(50.0f);
	StudioCamera->bConstrainAspectRatio = false;

	// 3-point sunset portrait lighting matching native/portrait/studio.gd
	KeyLight = CreateDefaultSubobject<USpotLightComponent>(TEXT("KeyLight"));
	KeyLight->SetupAttachment(StudioRoot);
	KeyLight->SetRelativeLocation(FVector(-145.0f, -130.0f, 195.0f));
	KeyLight->SetRelativeRotation(UKismetMathLibrary::FindLookAtRotation(FVector(-145.0f, -130.0f, 195.0f), FVector(0.0f, 0.0f, 138.0f)));
	KeyLight->SetIntensityUnits(ELightUnits::Candelas);
	KeyLight->SetIntensity(18.0f);
	KeyLight->SetLightColor(FLinearColor::FromSRGBColor(FColor(255, 221, 185)));
	KeyLight->SetAttenuationRadius(520.0f);
	KeyLight->SetOuterConeAngle(46.0f);
	KeyLight->SetInnerConeAngle(22.0f);
	KeyLight->SetCastShadows(true);

	FillLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("FillLight"));
	FillLight->SetupAttachment(StudioRoot);
	FillLight->SetRelativeLocation(FVector(-120.0f, 135.0f, 175.0f));
	FillLight->SetIntensityUnits(ELightUnits::Candelas);
	FillLight->SetIntensity(4.5f);
	FillLight->SetLightColor(FLinearColor::FromSRGBColor(FColor(209, 219, 255)));
	FillLight->SetAttenuationRadius(420.0f);
	FillLight->SetCastShadows(false);

	RimLight = CreateDefaultSubobject<USpotLightComponent>(TEXT("RimLight"));
	RimLight->SetupAttachment(StudioRoot);
	RimLight->SetRelativeLocation(FVector(125.0f, -95.0f, 215.0f));
	RimLight->SetRelativeRotation(UKismetMathLibrary::FindLookAtRotation(FVector(125.0f, -95.0f, 215.0f), FVector(0.0f, 0.0f, 148.0f)));
	RimLight->SetIntensityUnits(ELightUnits::Candelas);
	RimLight->SetIntensity(22.0f);
	RimLight->SetLightColor(FLinearColor::FromSRGBColor(FColor(255, 153, 83)));
	RimLight->SetAttenuationRadius(460.0f);
	RimLight->SetOuterConeAngle(44.0f);
	RimLight->SetInnerConeAngle(20.0f);
	RimLight->SetCastShadows(false);

	SetStudioActive(false);
}

void AFrontierPortraitStudio::SetStudioActive(bool bInActive)
{
	bStudioActive = bInActive;
	SetActorHiddenInGame(!bInActive);

	if (KeyLight) KeyLight->SetVisibility(bInActive);
	if (FillLight) FillLight->SetVisibility(bInActive);
	if (RimLight) RimLight->SetVisibility(bInActive);

	if (bInActive)
	{
		bShowReferenceArt = false;
		bHudHidden = false;
		bAutoSpin = false;
		bStill = false;
		ApplyTravelKitVisibility();
		SelectPreset(1, true);
	}
}

void AFrontierPortraitStudio::SelectPreset(int32 PresetIndex, bool bInstant)
{
	SelectedPreset = FMath::Clamp(PresetIndex, 0, 3);
	bAutoSpin = false;
	const FVector4 Target = FrontierPortraitPresets::Frames[SelectedPreset];
	const float DeltaYaw = FMath::FindDeltaAngleDegrees(CurrentView.X, Target.X);
	GoalView = FVector4(CurrentView.X + DeltaYaw, Target.Y, Target.Z, Target.W);
	if (bInstant)
	{
		CurrentView = GoalView;
		UpdateCameraFrame();
	}
}

void AFrontierPortraitStudio::ResetCurrentPreset()
{
	SelectPreset(SelectedPreset, false);
}

void AFrontierPortraitStudio::OrbitByPixels(float DeltaX, float DeltaY)
{
	bAutoSpin = false;
	GoalView.X += DeltaX * 0.42f;
	GoalView.Y = FMath::Clamp(GoalView.Y - DeltaY * 0.28f, -18.0f, 28.0f);
}

void AFrontierPortraitStudio::OrbitByDegrees(float YawDeltaDeg, float PitchDeltaDeg)
{
	bAutoSpin = false;
	GoalView.X += YawDeltaDeg;
	GoalView.Y = FMath::Clamp(GoalView.Y + PitchDeltaDeg, -18.0f, 28.0f);
}

void AFrontierPortraitStudio::ZoomByWheel(float WheelDelta)
{
	const float Factor = (WheelDelta > 0.0f) ? 0.89f : 1.12f;
	GoalView.W = FMath::Clamp(GoalView.W * Factor, 92.0f, 470.0f);
}

void AFrontierPortraitStudio::ToggleAutoSpin()
{
	bAutoSpin = !bAutoSpin;
}

void AFrontierPortraitStudio::ToggleStill()
{
	bStill = !bStill;
}

void AFrontierPortraitStudio::ToggleTravelKit()
{
	bShowTravelKit = !bShowTravelKit;
	ApplyTravelKitVisibility();
}

void AFrontierPortraitStudio::ToggleReferenceArt()
{
	bShowReferenceArt = !bShowReferenceArt;
	if (bShowReferenceArt)
	{
		bHudHidden = false;
	}
}

void AFrontierPortraitStudio::ToggleHudHidden()
{
	if (!bShowReferenceArt)
	{
		bHudHidden = !bHudHidden;
	}
}

void AFrontierPortraitStudio::ApplyTravelKitVisibility()
{
	if (!JiahaoMesh || !JiahaoMesh->GetSkinnedAsset())
	{
		return;
	}
	const int32 NumMats = JiahaoMesh->GetNumMaterials();
	for (int32 i = 0; i < NumMats; ++i)
	{
		if (UMaterialInterface* Mat = JiahaoMesh->GetMaterial(i))
		{
			const FString Name = Mat->GetName();
			if (Name.Contains(TEXT("Jiahao___saddlery")) || Name.Contains(TEXT("Slung_Frontier_1874")))
			{
				JiahaoMesh->ShowMaterialSection(i, 0, bShowTravelKit, 0);
			}
		}
	}
}

void AFrontierPortraitStudio::UpdateCameraFrame()
{
	if (!CharacterTurntable || !StudioCamera)
	{
		return;
	}

	CharacterTurntable->SetRelativeRotation(FRotator(0.0f, CurrentView.X, 0.0f));

	const float PitchRad = FMath::DegreesToRadians(CurrentView.Y);
	const float Dist = CurrentView.W;
	const float TargetZ = CurrentView.Z;

	// Subtle horizontal rule-of-thirds composition for hero bust (matching jiahao.webp)
	const float BustWeight = FMath::Clamp(1.0f - FMath::Abs(Dist - 182.0f) / 100.0f, 0.0f, 1.0f);
	const float SideShiftY = -12.0f * BustWeight;

	const FVector TargetLoc(0.0f, SideShiftY, TargetZ);
	const FVector CamOffset(
		-FMath::Cos(PitchRad) * Dist,
		SideShiftY,
		FMath::Sin(PitchRad) * Dist);
	const FVector CamLoc = TargetLoc + CamOffset;

	StudioCamera->SetRelativeLocation(CamLoc);
	StudioCamera->SetRelativeRotation(UKismetMathLibrary::FindLookAtRotation(CamLoc, TargetLoc));
	StudioCamera->SetFieldOfView(FMath::Lerp(48.0f, 54.0f, FMath::Clamp((Dist - 115.0f) / 285.0f, 0.0f, 1.0f)));
}

void AFrontierPortraitStudio::UpdateBreathingPose(float DeltaSeconds)
{
	if (!JiahaoMesh || !JiahaoMesh->GetSkinnedAsset())
	{
		return;
	}

	BreatheElapsed += DeltaSeconds;
	if (!bCapturedBaseBones)
	{
		BaseChestRot = JiahaoMesh->GetBoneRotationByName(FName(TEXT("Chest")), EBoneSpaces::ComponentSpace);
		BaseHeadRot = JiahaoMesh->GetBoneRotationByName(FName(TEXT("Head")), EBoneSpaces::ComponentSpace);
		bCapturedBaseBones = true;
	}

	// Subtle upright breathing & micro-head gaze matching native/portrait/actor.gd
	const float Inhale = FMath::Sin(BreatheElapsed * 1.56f + 0.23f * FMath::Sin(BreatheElapsed * 0.85f));
	FRotator ChestRot = BaseChestRot;
	ChestRot.Pitch += -0.35f * Inhale;
	ChestRot.Yaw += 0.45f * FMath::Sin(BreatheElapsed * 0.69f);
	JiahaoMesh->SetBoneRotationByName(FName(TEXT("Chest")), ChestRot, EBoneSpaces::ComponentSpace);

	FRotator HeadRot = BaseHeadRot;
	HeadRot.Pitch += 0.5f * FMath::Sin(BreatheElapsed * 1.12f);
	HeadRot.Yaw += -3.5f + 1.4f * FMath::Sin(BreatheElapsed * 0.74f);
	JiahaoMesh->SetBoneRotationByName(FName(TEXT("Head")), HeadRot, EBoneSpaces::ComponentSpace);
}

void AFrontierPortraitStudio::TickStudio(float DeltaSeconds)
{
	if (!bStudioActive)
	{
		return;
	}

	const float Dt = FMath::Clamp(DeltaSeconds, 0.0f, 0.1f);
	if (!bShowReferenceArt)
	{
		if (bAutoSpin)
		{
			GoalView.X += Dt * 28.6f;
		}
		const float Alpha = 1.0f - FMath::Exp(-Dt * 15.5f);
		CurrentView = FMath::Lerp(CurrentView, GoalView, Alpha);
		if (!bStill)
		{
			UpdateBreathingPose(Dt);
		}
		UpdateCameraFrame();
	}
}
