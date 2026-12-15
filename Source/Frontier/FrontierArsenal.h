#pragma once

#include "CoreMinimal.h"
#include "FrontierArsenal.generated.h"

UENUM(BlueprintType)
enum class EFrontierWeaponId : uint8
{
	AWM              UMETA(DisplayName = "AWM"),
	Revolver         UMETA(DisplayName = "Revolver"),
	Winchester       UMETA(DisplayName = "Winchester"),
	CoachShotgun     UMETA(DisplayName = "CoachShotgun"),
	Gatling          UMETA(DisplayName = "Gatling"),
	RailRifle        UMETA(DisplayName = "RailRifle"),
	PlungerDetonator UMETA(DisplayName = "PlungerDetonator"),
	Knife            UMETA(DisplayName = "Knife"),
};

UENUM(BlueprintType)
enum class EFrontierKnifeSkinId : uint8
{
	Butterfly UMETA(DisplayName = "Butterfly"),
	Karambit  UMETA(DisplayName = "Karambit"),
	Katana    UMETA(DisplayName = "Katana"),
	Kunai     UMETA(DisplayName = "Kunai"),
	Phase     UMETA(DisplayName = "Phase"),
	Scythe    UMETA(DisplayName = "Scythe"),
};

UENUM(BlueprintType)
enum class EFrontierHandGesture : uint8
{
	None       UMETA(DisplayName = "None"),
	ThumbsDown UMETA(DisplayName = "ThumbsDown"),
	Inspect    UMETA(DisplayName = "Inspect"),
	Interact   UMETA(DisplayName = "Interact"),
};

enum class EFrontierLeftHandPose : uint8
{
	Grip,
	Open,
	Plunger,
};

enum class EFrontierRightHandPose : uint8
{
	Grip,
	Open,
	Knife,
	Thumb,
};

struct FFrontierWeaponSpec
{
	EFrontierWeaponId Id = EFrontierWeaponId::AWM;
	const TCHAR* CodeName = TEXT("awm");
	const TCHAR* DisplayName = TEXT("AWM 狙击步枪");
	const TCHAR* MeshAssetPath = nullptr;
	bool bIsSkeletalWeapon = false;
	bool bIsMelee = false;
	bool bIsExplosive = false;
	bool bAutomatic = false;
	bool bHasSniperScope = false;

	int32 MagazineSize = 5;
	float ShotCooldownSec = 0.51f;
	float ReloadDurationSec = 1.35f;
	int32 PelletCount = 1;
	float SpreadDeg = 0.0f;
	float Damage = 120.0f;
	float MaxRangeCm = 20000.0f;
	float BlastRadiusCm = 0.0f;
	float AdsFovDeg = 33.0f;
	float RecoilScale = 1.0f;

	// Local transform inside WeaponPivot (which sits at camera-space scale 0.104)
	FVector MeshLocalLocation = FVector::ZeroVector;
	FRotator MeshLocalRotation = FRotator::ZeroRotator;
	FVector MeshLocalScale = FVector::OneVector;

	// Per-weapon hand assets & offsets inside WeaponPivot
	EFrontierLeftHandPose LeftHandPose = EFrontierLeftHandPose::Grip;
	EFrontierRightHandPose RightHandPose = EFrontierRightHandPose::Grip;
	FVector LeftHandLocation = FVector(88.6f, 1.9f, -5.2f);
	FRotator LeftHandRotation = FRotator(-6.7f, -3.4f, 5.7f);
	FVector RightHandLocation = FVector(-22.5f, 5.8f, -13.1f);
	FRotator RightHandRotation = FRotator(2.6f, -9.7f, -32.5f);
	bool bShowLeftHand = true;
	bool bShowRightHand = true;
};

struct FFrontierKnifeSpec
{
	EFrontierKnifeSkinId SkinId = EFrontierKnifeSkinId::Butterfly;
	const TCHAR* CodeName = TEXT("butterfly");
	const TCHAR* DisplayName = TEXT("蝴蝶刀 · V1落日");
	const TCHAR* MeshAssetPath = nullptr;
	FVector LocalLocation = FVector::ZeroVector;
	FRotator LocalRotation = FRotator::ZeroRotator;
	FVector LocalScale = FVector(1.35f);
};

namespace FrontierArsenal
{
	constexpr int32 FirearmCount = 7; // AWM + 6 imported firearms
	constexpr int32 TotalWeaponCount = 8; // 7 firearms + Knife
	constexpr int32 KnifeSkinCount = 6;

	const FFrontierWeaponSpec& GetWeaponSpec(EFrontierWeaponId Id);
	const FFrontierKnifeSpec& GetKnifeSpec(EFrontierKnifeSkinId SkinId);

	EFrontierWeaponId GetNextWeapon(EFrontierWeaponId Current, int32 Delta);
	EFrontierWeaponId GetNextFirearm(EFrontierWeaponId Current, int32 Delta);
	EFrontierKnifeSkinId GetNextKnifeSkin(EFrontierKnifeSkinId Current, int32 Delta);

	const TCHAR* GetLeftHandAssetPath(EFrontierLeftHandPose Pose);
	const TCHAR* GetRightHandAssetPath(EFrontierRightHandPose Pose);
	const TCHAR* GetDynamiteC4AssetPath();
}
