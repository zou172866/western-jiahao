#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "FrontierSaveGame.generated.h"

/**
 * Isolated UE 5.9 profile & settings save stored under Saved/SaveGames/FrontierProfile_UE5.sav.
 * Never reads or writes web localStorage or %APPDATA%/GoldenFrontierNative.
 */
UCLASS()
class FRONTIER_API UFrontierProfileSaveGame : public USaveGame
{
	GENERATED_BODY()

public:
	static constexpr const TCHAR* ProfileSlotName = TEXT("FrontierProfile_UE5");
	static constexpr int32 MaxRunSlots = 3;

	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Frontier|Save")
	int32 SaveVersion = 1;

	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Frontier|Save")
	int32 QualityLevel = 1; // 0: 性能, 1: 均衡, 2: 精细

	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Frontier|Save")
	bool bVSync = true;

	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Frontier|Save")
	bool bShowFps = false;

	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Frontier|Save")
	bool bMuted = false;

	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Frontier|Save")
	float LookSensitivity = 1.0f;

	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Frontier|Save")
	float BestPlazaChallengeSec = 0.0f;

	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Frontier|Save")
	TArray<int32> CompletedCampaignStages;

	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Frontier|Save")
	TArray<FString> VisitedAtlasMaps;
};

/**
 * Isolated 3-slot run snapshot save stored under Saved/SaveGames/FrontierRunSlot_0..2.sav.
 */
UCLASS()
class FRONTIER_API UFrontierRunSaveGame : public USaveGame
{
	GENERATED_BODY()

public:
	static FString GetRunSlotName(int32 SlotIndex);

	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Frontier|Save")
	int32 SaveVersion = 1;

	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Frontier|Save")
	int32 SlotIndex = 0;

	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Frontier|Save")
	FString Label;

	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Frontier|Save")
	FString SavedAtIso;

	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Frontier|Save")
	FString ModeId = TEXT("roam");

	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Frontier|Save")
	FString MapId = TEXT("plaza");

	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Frontier|Save")
	int32 Wave = 0;

	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Frontier|Save")
	int32 Cleared = 0;

	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Frontier|Save")
	int32 Attempts = 0;

	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Frontier|Save")
	int32 Magazine = 5;

	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Frontier|Save")
	float ElapsedSec = 0.0f;

	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Frontier|Save")
	FVector PlayerLocation = FVector(-1750.0f, 0.0f, 93.8f);

	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Frontier|Save")
	float PlayerYaw = 0.0f;
};
