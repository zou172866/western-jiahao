#pragma once

#include "CoreMinimal.h"
#include "FrontierTypes.generated.h"

UENUM(BlueprintType)
enum class EFrontierPlayMode : uint8
{
	MainMenu  UMETA(DisplayName = "MainMenu"),
	Roam      UMETA(DisplayName = "Roam"),
	Challenge UMETA(DisplayName = "Challenge"),
	Paused         UMETA(DisplayName = "Paused"),
	Finished       UMETA(DisplayName = "Finished"),
	PortraitStudio UMETA(DisplayName = "PortraitStudio"),
	AtlasSelect    UMETA(DisplayName = "AtlasSelect"),
	AtlasWalk      UMETA(DisplayName = "AtlasWalk"),
	AtlasFly       UMETA(DisplayName = "AtlasFly"),
};

inline bool IsFrontierPlayingMode(EFrontierPlayMode Mode)
{
	return Mode == EFrontierPlayMode::Roam || Mode == EFrontierPlayMode::Challenge;
}

inline bool IsFrontierAtlasMode(EFrontierPlayMode Mode)
{
	return Mode == EFrontierPlayMode::AtlasSelect
		|| Mode == EFrontierPlayMode::AtlasWalk
		|| Mode == EFrontierPlayMode::AtlasFly;
}

UENUM(BlueprintType)
enum class EFrontierChallengeTrack : uint8
{
	ClockworkBirds UMETA(DisplayName = "ClockworkBirds"),
	EnemyWaves     UMETA(DisplayName = "EnemyWaves"),
};

USTRUCT(BlueprintType)
struct FFrontierDroneScreenMarker
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Frontier|HUD")
	FVector2D ScreenPos = FVector2D::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category = "Frontier|HUD")
	bool bVisible = false;

	UPROPERTY(BlueprintReadOnly, Category = "Frontier|HUD")
	bool bIsEnemy = false;

	UPROPERTY(BlueprintReadOnly, Category = "Frontier|HUD")
	bool bIsBoss = false;

	UPROPERTY(BlueprintReadOnly, Category = "Frontier|HUD")
	float HealthFraction = 1.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Frontier|HUD")
	bool bTelegraphing = false;
};

struct FFrontierDamagePopup
{
	FVector WorldLocation = FVector::ZeroVector;
	FVector2D ScreenJitterPx = FVector2D::ZeroVector;
	int32 DamageAmount = 0;
	bool bIsHeadshot = false;
	bool bIsKill = false;
	float AgeSec = 0.0f;
	float LifeSec = 0.85f;
};

struct FFrontierKillFeedEntry
{
	FString WeaponTag;
	FString VictimName;
	bool bHeadshot = false;
	bool bExplosive = false;
	bool bBoss = false;
	float AgeSec = 0.0f;
	float LifeSec = 4.2f;
};

USTRUCT(BlueprintType)
struct FFrontierRunSaveSummary
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Frontier|Save")
	int32 SlotIndex = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Frontier|Save")
	bool bOccupied = false;

	UPROPERTY(BlueprintReadOnly, Category = "Frontier|Save")
	FString Label;

	UPROPERTY(BlueprintReadOnly, Category = "Frontier|Save")
	FString SavedAtIso;

	UPROPERTY(BlueprintReadOnly, Category = "Frontier|Save")
	FString ModeId;

	UPROPERTY(BlueprintReadOnly, Category = "Frontier|Save")
	FString MapId;

	UPROPERTY(BlueprintReadOnly, Category = "Frontier|Save")
	int32 Wave = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Frontier|Save")
	int32 Cleared = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Frontier|Save")
	float ElapsedSec = 0.0f;
};
