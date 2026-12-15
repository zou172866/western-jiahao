#pragma once

#include "CoreMinimal.h"
#include "FrontierInteractableActor.h"
#include "UObject/Object.h"
#include "FrontierPropManager.generated.h"

class AFrontierCharacter;
class AFrontierPlayerController;
class UFrontierAudioSynth;

/**
 * Manages Saint City outer-plaza / test-zone interactive props (no progression system):
 * JumpPad, LootChest, SupplyCrate, SlotMachine, UpgradeForge, Blood/Mountain Shrines,
 * VaultPortal, and overhead GrappleAnchors.
 */
UCLASS()
class FRONTIER_API UFrontierPropManager : public UObject
{
	GENERATED_BODY()

public:
	void Initialize(UWorld* InWorld, UFrontierAudioSynth* InAudio);
	void EnsurePropsSpawned();
	void SetPropsHidden(bool bHide);
	void ResetProps(AFrontierCharacter* Char);

	void TickProps(float DeltaSeconds, AFrontierCharacter* Char, AFrontierPlayerController* PC, bool bMuted);

	bool TryInteractFocused(AFrontierCharacter* Char, AFrontierPlayerController* PC, bool bMuted);
	bool TryInteractProp(AFrontierInteractableActor* Prop, AFrontierCharacter* Char, AFrontierPlayerController* PC, bool bMuted);
	bool TryGrappleFocused(AFrontierCharacter* Char, AFrontierPlayerController* PC, bool bMuted);

	void ShowToast(const FString& Message, float DurationSec = 2.6f);

	UFUNCTION(BlueprintPure, Category = "Frontier|Props")
	int32 GetSpawnedPropCount() const { return Props.Num(); }

	UFUNCTION(BlueprintPure, Category = "Frontier|Props")
	int32 GetAtmospherePropCount() const { return AtmosphereProps.Num(); }

	const TArray<TObjectPtr<AFrontierInteractableActor>>& GetPropsList() const { return Props; }

	UFUNCTION(BlueprintPure, Category = "Frontier|Props")
	AFrontierInteractableActor* FindPropByKind(EFrontierPropKind Kind) const;

	UFUNCTION(BlueprintPure, Category = "Frontier|Props")
	bool AreAllPropsLoaded() const;

	UFUNCTION(BlueprintPure, Category = "Frontier|Props")
	float GetMaxGroundFloorGapCm() const;

	UFUNCTION(BlueprintPure, Category = "Frontier|Props")
	FString GetInteractPromptText() const { return ActiveInteractPrompt; }

	UFUNCTION(BlueprintPure, Category = "Frontier|Props")
	FString GetToastText() const { return ToastRemaining > 0.0f ? ToastMessage : FString(); }

	UFUNCTION(BlueprintPure, Category = "Frontier|Props")
	bool HasGrappleLock() const { return bHasGrappleLock; }

	FVector2D GetGrappleLockScreenPos() const { return GrappleLockScreenPos; }
	FString GetGrappleLockLabel() const { return GrappleLockLabel; }

	UFUNCTION(BlueprintPure, Category = "Frontier|Props")
	int32 GetTotalInteractionsCount() const { return TotalInteractions; }

	UFUNCTION(BlueprintPure, Category = "Frontier|Props")
	int32 GetJumpPadLaunchCount() const { return JumpPadLaunches; }

	UFUNCTION(BlueprintPure, Category = "Frontier|Props")
	int32 GetGrappleUseCount() const { return GrappleUses; }

	UFUNCTION(BlueprintPure, Category = "Frontier|Props")
	int32 GetPropVfxSpawnedCount() const { return PropVfxSpawnedCount; }

	UFUNCTION(BlueprintPure, Category = "Frontier|Props")
	float GetSpeedBoostRemaining() const { return SpeedBoostRemaining; }

	UFUNCTION(BlueprintPure, Category = "Frontier|Props")
	float GetLowGravityRemaining() const { return LowGravityRemaining; }

private:
	AFrontierInteractableActor* SpawnOneProp(
		EFrontierPropKind Kind,
		const FString& DisplayName,
		const FString& PromptVerb,
		const FVector& Loc,
		const FRotator& Rot,
		float Scale,
		bool bSnapToFloor);
	void SpawnAtmosphereSetDressing();
	AActor* SpawnWorldDecor(
		const TCHAR* AssetPath,
		const FVector& Loc,
		const FRotator& Rot,
		float Scale,
		bool bAddWarmLanternLight = false);

	TWeakObjectPtr<UWorld> CachedWorld;
	UPROPERTY()
	TObjectPtr<UFrontierAudioSynth> AudioSynth;

	UPROPERTY()
	TArray<TObjectPtr<AFrontierInteractableActor>> Props;

	UPROPERTY()
	TArray<TObjectPtr<AActor>> AtmosphereProps;

	TWeakObjectPtr<AFrontierInteractableActor> FocusedInteractable;
	TWeakObjectPtr<AFrontierInteractableActor> FocusedGrappleAnchor;

	FString ActiveInteractPrompt;
	FString ToastMessage;
	float ToastRemaining = 0.0f;

	bool bHasGrappleLock = false;
	FVector2D GrappleLockScreenPos = FVector2D::ZeroVector;
	FString GrappleLockLabel;

	float SpeedBoostRemaining = 0.0f;
	float LowGravityRemaining = 0.0f;
	int32 SlotSpinCounter = 0;
	int32 ForgeUseCounter = 0;
	int32 TotalInteractions = 0;
	int32 JumpPadLaunches = 0;
	int32 GrappleUses = 0;
	int32 PropVfxSpawnedCount = 0;
	bool bPropsHiddenForAtlas = false;
};
