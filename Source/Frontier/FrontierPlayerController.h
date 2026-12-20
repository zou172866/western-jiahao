#pragma once

#include "CoreMinimal.h"
#include "FrontierArsenal.h"
#include "FrontierTypes.h"
#include "GameFramework/PlayerController.h"
#include "FrontierPlayerController.generated.h"

class ACameraActor;
class AFrontierAtlasWorld;
class AFrontierPortraitStudio;
class AFrontierJumpShot;
class SFrontierOverlayWidget;
class SWidget;
class UFrontierAudioSynth;
class UFrontierChallengeManager;
class UFrontierPropManager;

UCLASS()
class FRONTIER_API AFrontierPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	AFrontierPlayerController();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void SetupInputComponent() override;
	virtual void PlayerTick(float DeltaTime) override;

	UFUNCTION(Exec, BlueprintCallable, Category = "Frontier|Emotes")
	void PlayJumpShot();

	UFUNCTION(BlueprintPure, Category = "Frontier|Emotes")
	bool IsJumpShotActive() const;

	UFUNCTION(BlueprintPure, Category = "Frontier|Emotes")
	float GetJumpShotProgress() const;

	// Core gameplay flow
	UFUNCTION(BlueprintCallable, Category = "Frontier|Flow")
	void EnterMainMenu();

	UFUNCTION(BlueprintCallable, Category = "Frontier|Flow")
	void EnterPlazaRoam();

	UFUNCTION(BlueprintCallable, Category = "Frontier|Flow")
	void EnterPlazaChallenge();

	UFUNCTION(BlueprintCallable, Category = "Frontier|Flow")
	void EnterEnemyWaveChallenge();

	UFUNCTION(BlueprintCallable, Category = "Frontier|Flow")
	void PausePlaza();

	UFUNCTION(BlueprintCallable, Category = "Frontier|Flow")
	void ResumePlaza();

	UFUNCTION(BlueprintCallable, Category = "Frontier|Flow")
	void RestartCurrentMode();

	UFUNCTION(BlueprintCallable, Category = "Frontier|Flow")
	void FinishChallenge();

	UFUNCTION(BlueprintCallable, Category = "Frontier|Flow")
	void TogglePause();

	UFUNCTION(BlueprintCallable, Category = "Frontier|Flow")
	void ExecuteMenuAction(int32 ActionIndex);

	// Stage 4: Jiahao 3D Portrait Studio (F6)
	UFUNCTION(BlueprintCallable, Category = "Frontier|Portrait")
	void OpenPortraitStudio();

	UFUNCTION(BlueprintCallable, Category = "Frontier|Portrait")
	void ClosePortraitStudio();

	UFUNCTION(BlueprintCallable, Category = "Frontier|Portrait")
	void TogglePortraitStudio();

	UFUNCTION(BlueprintCallable, Category = "Frontier|Portrait")
	void ExecutePortraitAction(const FString& ActionId);

	UFUNCTION(BlueprintPure, Category = "Frontier|Portrait")
	AFrontierPortraitStudio* GetPortraitStudio() const { return PortraitStudioActor; }

	// Stage 5: 20-Map Scene Atlas Roam (F7) & 15-Stage Campaign Tracking
	UFUNCTION(BlueprintCallable, Category = "Frontier|Atlas")
	void OpenAtlasBrowser();

	UFUNCTION(BlueprintCallable, Category = "Frontier|Atlas")
	void CloseAtlasBrowser();

	UFUNCTION(BlueprintCallable, Category = "Frontier|Atlas")
	void ToggleAtlasBrowser();

	UFUNCTION(BlueprintCallable, Category = "Frontier|Atlas")
	void SelectAtlasMap(int32 CategoryIndex, int32 SlotIndex);

	UFUNCTION(BlueprintCallable, Category = "Frontier|Atlas")
	void EnterAtlasWalkMode();

	UFUNCTION(BlueprintCallable, Category = "Frontier|Atlas")
	void EnterAtlasFlyMode();

	UFUNCTION(BlueprintCallable, Category = "Frontier|Atlas")
	void ReturnToAtlasSelect();

	UFUNCTION(BlueprintPure, Category = "Frontier|Atlas")
	AFrontierAtlasWorld* GetAtlasWorld() const { return AtlasWorldActor; }

	UFUNCTION(BlueprintPure, Category = "Frontier|Atlas")
	bool IsAtlasHudHidden() const { return bAtlasHudHidden; }

	UFUNCTION(BlueprintPure, Category = "Frontier|Campaign")
	int32 GetVisitedAtlasCount() const { return VisitedAtlasMaps.Num(); }

	UFUNCTION(BlueprintPure, Category = "Frontier|Campaign")
	int32 GetCompletedCampaignStageCount() const { return CompletedCampaignStages.Num(); }

	bool HasVisitedAtlasMap(const FString& MapId) const { return VisitedAtlasMaps.Contains(MapId); }
	bool HasCompletedCampaignStage(int32 StageIndex) const { return CompletedCampaignStages.Contains(StageIndex); }

	// Combat & input
	UFUNCTION(BlueprintCallable, Category = "Frontier|Combat")
	bool FireWeaponShot();

	UFUNCTION(BlueprintCallable, Category = "Frontier|Combat")
	bool FireMeleeHeavyStrike();

	UFUNCTION(BlueprintCallable, Category = "Frontier|Combat")
	bool TriggerReloadInput();

	UFUNCTION(BlueprintCallable, Category = "Frontier|Combat")
	void SetScriptAiming(bool bInAiming);

	UFUNCTION(BlueprintCallable, Category = "Frontier|Combat")
	bool AimAtFirstActiveDrone();

	UFUNCTION(BlueprintCallable, Category = "Frontier|Combat")
	bool AimAtFirstActiveEnemy(bool bAimHead = false);

	UFUNCTION(BlueprintCallable, Category = "Frontier|Combat")
	bool AimAtFirstArmedBarrel();

	// Phase 1: Multi-weapon (6 imported + AWM), 6 V1 Sundown knives, and first-person hand gestures
	UFUNCTION(BlueprintCallable, Category = "Frontier|Arsenal")
	void SelectWeaponById(EFrontierWeaponId WeaponId);

	UFUNCTION(BlueprintCallable, Category = "Frontier|Arsenal")
	void SelectKnifeSkinById(EFrontierKnifeSkinId SkinId);

	UFUNCTION(BlueprintCallable, Category = "Frontier|Arsenal")
	void CycleWeapon(int32 Delta);

	UFUNCTION(BlueprintCallable, Category = "Frontier|Arsenal")
	void CycleFirearm(int32 Delta);

	UFUNCTION(BlueprintCallable, Category = "Frontier|Arsenal")
	void CycleKnifeSkin(int32 Delta);

	UFUNCTION(BlueprintCallable, Category = "Frontier|Arsenal")
	void TriggerThumbsDownGesture();

	UFUNCTION(BlueprintCallable, Category = "Frontier|Arsenal")
	void TriggerInspectGesture();

	UFUNCTION(BlueprintPure, Category = "Frontier|Arsenal")
	EFrontierWeaponId GetEquippedWeaponId() const { return EquippedWeaponId; }

	UFUNCTION(BlueprintPure, Category = "Frontier|Arsenal")
	EFrontierKnifeSkinId GetKnifeSkinId() const { return EquippedKnifeSkinId; }

	UFUNCTION(BlueprintPure, Category = "Frontier|Arsenal")
	EFrontierHandGesture GetActiveHandGesture() const;

	UFUNCTION(BlueprintPure, Category = "Frontier|Arsenal")
	FString GetActiveWeaponDisplayName() const;

	UFUNCTION(BlueprintPure, Category = "Frontier|Arsenal")
	int32 GetActiveWeaponMaxAmmo() const;

	UFUNCTION(BlueprintPure, Category = "Frontier|Arsenal")
	int32 GetStoredWeaponAmmo(EFrontierWeaponId WeaponId) const;

	UFUNCTION(BlueprintPure, Category = "Frontier|Arsenal")
	bool IsActiveWeaponMelee() const;

	UFUNCTION(BlueprintPure, Category = "Frontier|Arsenal")
	float GetSniperScopeOverlayAlpha() const;

	UFUNCTION(BlueprintPure, Category = "Frontier|Arsenal")
	float GetGatlingHeatAlpha() const;

	// Phase 2: Plaza interactive props & grapple
	UFUNCTION(BlueprintCallable, Category = "Frontier|Props")
	bool TriggerPlazaInteract();

	UFUNCTION(BlueprintCallable, Category = "Frontier|Props")
	bool TriggerPlazaGrapple();

	UFUNCTION(BlueprintPure, Category = "Frontier|Props")
	UFrontierPropManager* GetPropManager() const { return PropManager; }

	UFUNCTION(BlueprintPure, Category = "Frontier|Props")
	FString GetPropInteractPrompt() const;

	UFUNCTION(BlueprintPure, Category = "Frontier|Props")
	FString GetPropToastText() const;

	UFUNCTION(BlueprintPure, Category = "Frontier|Props")
	FString GetActiveBuffsSummary() const;

	void HandleShrineTriggered(bool bMountainBossShrine);

	UFUNCTION(BlueprintCallable, Category = "Frontier|Input")
	void ApplyLookInputDegrees(float YawDeltaDeg, float PitchDeltaDeg);

	// Settings & isolated Stage 3 SaveGame
	UFUNCTION(BlueprintCallable, Category = "Frontier|Settings")
	void SetQualityPreset(int32 LevelIndex);

	UFUNCTION(BlueprintCallable, Category = "Frontier|Settings")
	void CycleQualityPreset();

	UFUNCTION(BlueprintCallable, Category = "Frontier|Settings")
	void CycleLookSensitivity();

	UFUNCTION(BlueprintCallable, Category = "Frontier|Settings")
	void SetLookSensitivity(float InSensitivity);

	UFUNCTION(BlueprintPure, Category = "Frontier|Settings")
	float GetLookSensitivity() const { return LookSensitivity; }

	UFUNCTION(BlueprintCallable, Category = "Frontier|Settings")
	void ToggleFpsDisplay();

	UFUNCTION(BlueprintCallable, Category = "Frontier|Settings")
	void ToggleVSync();

	UFUNCTION(BlueprintCallable, Category = "Frontier|Settings")
	void ToggleMute();

	UFUNCTION(BlueprintCallable, Category = "Frontier|Settings")
	void ToggleFullscreen();

	UFUNCTION(BlueprintCallable, Category = "Frontier|Save")
	bool SaveProfileToDisk();

	UFUNCTION(BlueprintCallable, Category = "Frontier|Save")
	bool LoadProfileFromDisk();

	UFUNCTION(BlueprintCallable, Category = "Frontier|Save")
	bool SaveCurrentRunToSlot(int32 SlotIndex, const FString& Label = TEXT(""));

	UFUNCTION(BlueprintCallable, Category = "Frontier|Save")
	bool LoadRunFromSlot(int32 SlotIndex);

	UFUNCTION(BlueprintCallable, Category = "Frontier|Save")
	TArray<FFrontierRunSaveSummary> ListRunSaveSlots() const;

	UFUNCTION(BlueprintCallable, Category = "Frontier|Diagnostics")
	void CaptureViewportScreenshot(const FString& FilePath, bool bIncludeUI = true);

	// Readback accessors for HUD and PIE verification
	UFUNCTION(BlueprintPure, Category = "Frontier|Flow")
	EFrontierPlayMode GetPlayMode() const { return PlayMode; }

	UFUNCTION(BlueprintPure, Category = "Frontier|Flow")
	bool WasChallengeMode() const { return bWasChallengeMode; }

	UFUNCTION(BlueprintPure, Category = "Frontier|Flow")
	bool DidWinLastChallenge() const { return bWonLastChallenge; }

	UFUNCTION(BlueprintPure, Category = "Frontier|Flow")
	bool DidSetNewBestRecord() const { return bSetNewBestRecord; }

	UFUNCTION(BlueprintPure, Category = "Frontier|Settings")
	int32 GetQualityPreset() const { return QualityLevel; }

	UFUNCTION(BlueprintPure, Category = "Frontier|Settings")
	bool IsFpsVisible() const { return bShowFps; }

	UFUNCTION(BlueprintPure, Category = "Frontier|Settings")
	bool IsVSyncEnabled() const { return bVSyncEnabled; }

	UFUNCTION(BlueprintPure, Category = "Frontier|Settings")
	bool IsAudioMuted() const { return bMuted; }

	UFUNCTION(BlueprintPure, Category = "Frontier|Challenge")
	float GetBestChallengeTimeSec() const { return BestChallengeTimeSec; }

	UFUNCTION(BlueprintPure, Category = "Frontier|Challenge")
	int32 GetChallengeCleared() const;

	UFUNCTION(BlueprintPure, Category = "Frontier|Challenge")
	int32 GetChallengeAttempts() const;

	UFUNCTION(BlueprintPure, Category = "Frontier|Challenge")
	int32 GetChallengeWaveIndex() const;

	UFUNCTION(BlueprintPure, Category = "Frontier|Challenge")
	int32 GetChallengeAmmo() const;

	UFUNCTION(BlueprintPure, Category = "Frontier|Challenge")
	float GetChallengeElapsedSec() const;

	UFUNCTION(BlueprintPure, Category = "Frontier|Challenge")
	float GetScopeZoomAlpha() const;

	UFUNCTION(BlueprintPure, Category = "Frontier|Challenge")
	bool IsHoldingScopeBreath() const;

	UFUNCTION(BlueprintPure, Category = "Frontier|Challenge")
	bool IsEnemyWaveTrack() const;

	UFUNCTION(BlueprintPure, Category = "Frontier|Challenge")
	int32 GetChallengeTotalTargets() const;

	UFUNCTION(BlueprintPure, Category = "Frontier|Challenge")
	int32 GetChallengeTotalWaves() const;

	UFUNCTION(BlueprintPure, Category = "Frontier|Challenge")
	float GetChallengeTimeLimitSec() const;

	UFUNCTION(BlueprintPure, Category = "Frontier|Enemy")
	int32 GetAliveEnemyCount() const;

	UFUNCTION(BlueprintPure, Category = "Frontier|Enemy")
	bool HasActiveBoss() const;

	UFUNCTION(BlueprintPure, Category = "Frontier|Enemy")
	FString GetActiveBossName() const;

	UFUNCTION(BlueprintPure, Category = "Frontier|Enemy")
	float GetActiveBossHealthFraction() const;

	UFUNCTION(BlueprintPure, Category = "Frontier|Enemy")
	bool IsActiveBossEnraged() const;

	UFUNCTION(BlueprintPure, Category = "Frontier|Combat")
	float GetPlayerHealthFraction() const;

	UFUNCTION(BlueprintPure, Category = "Frontier|Combat")
	float GetPlayerShieldFraction() const;

	UFUNCTION(BlueprintPure, Category = "Frontier|Combat")
	int32 GetPlayerHealthInt() const;

	UFUNCTION(BlueprintPure, Category = "Frontier|Combat")
	int32 GetPlayerShieldInt() const;

	UFUNCTION(BlueprintPure, Category = "Frontier|Combat")
	float GetPlayerHitFlashAlpha() const;

	UFUNCTION(BlueprintPure, Category = "Frontier|Combat")
	float GetPlayerShieldBreakFlashAlpha() const;

	UFUNCTION(BlueprintPure, Category = "Frontier|Combat")
	bool ShouldShowVitalsHud() const;

	UFUNCTION(BlueprintPure, Category = "Frontier|Combat")
	FString GetCombatBannerText() const;

	UFUNCTION(BlueprintPure, Category = "Frontier|Combat")
	bool IsCombatBannerVisible() const;

	UFUNCTION(BlueprintPure, Category = "Frontier|Combat")
	bool WasDefeatedByHealth() const;

	UFUNCTION(BlueprintPure, Category = "Frontier|Combat")
	int32 GetKillStreakCount() const;

	UFUNCTION(BlueprintPure, Category = "Frontier|Combat")
	float GetKillStreakWindowFraction() const;

	UFUNCTION(BlueprintPure, Category = "Frontier|Combat")
	FString GetRunRankTitle() const;

	UFUNCTION(BlueprintPure, Category = "Frontier|Combat")
	bool ShouldShowTacticalRadar() const;

	UFUNCTION(BlueprintPure, Category = "Frontier|Combat")
	float GetDirectionalHitAlpha() const;

	UFUNCTION(BlueprintPure, Category = "Frontier|Combat")
	float GetDirectionalHitAngleRad() const;

	UFUNCTION(BlueprintPure, Category = "Frontier|Combat")
	bool IsScopeTargetLocked() const { return bScopeTargetLocked; }

	UFUNCTION(BlueprintPure, Category = "Frontier|Combat")
	bool IsScopeHeadshotLocked() const { return bScopeHeadshotLocked; }

	UFUNCTION(BlueprintPure, Category = "Frontier|Movement")
	float GetSpeedLinesAlpha() const { return SpeedLinesAlpha; }

	UFUNCTION(BlueprintPure, Category = "Frontier|Challenge")
	UFrontierChallengeManager* GetChallengeManager() const { return ChallengeManager; }
	const TArray<FFrontierDroneScreenMarker>& GetCachedTargetMarkers() const { return CachedTargetMarkers; }

	FString GetQualityDisplayLabel() const;
	FString GetSettingsSummaryString() const;
	int32 GetSmoothedFps() const { return FMath::RoundToInt(SmoothedFps); }

private:
	void StopJumpShot();
	UPROPERTY(Transient)
	TObjectPtr<AFrontierJumpShot> JumpShot;
	void EnsureMenuCamera();
	void EnsurePortraitStudio();
	void EnsureAtlasWorld();
	void SetPlazaActorsHiddenForAtlas(bool bHide);
	void MarkAtlasVisited(const FString& MapId, int32 CampaignStageIdx);
	void MountOverlayUI();
	void UnmountOverlayUI();
	void ApplyInputModeForState(EFrontierPlayMode NextMode);
	void ApplyVideoSettings();
	void StartRunInternal(bool bChallengeMode, bool bEnemyWaves = false);
	void HandleApplicationActivationChanged(bool bIsActive);

	void HandleEscapePressed();
	void HandleEnterPressed();
	void HandleJumpPressed();
	void HandleJumpReleased();
	void HandleFirePressed();
	void HandleFireReleased();
	void HandleAimPressed();
	void HandleAimReleased();
	void HandleReloadPressed();
	void HandleWeaponDirect5();
	void HandleWeaponDirect6();
	void HandleWeaponDirect7();
	void HandleWeaponDirect8();
	void HandleWeaponDirect9();
	void HandleWeaponDirect0();
	void HandleCycleKnifeSkinKey();
	void HandleThumbsDownKey();
	void HandleInteractKey();
	void HandleGrappleKey();
	void HandleEnemyWaveKey();
	void HandleQualityPerformance();
	void HandleQualityBalanced();
	void HandleQualityFine();
	void HandlePortraitToggleKey();
	void HandlePortraitTabKey();
	void HandlePortraitKitKey();
	void HandlePortraitStillKey();
	void HandlePortraitHideKey();
	void HandlePortraitPreset1();
	void HandlePortraitPreset2();
	void HandlePortraitPreset3();
	void HandlePortraitPreset4();
	void HandleMouseWheelUp();
	void HandleMouseWheelDown();
	void HandleAtlasToggleKey();
	void HandleAtlasFlyToggleKey();
	void HandleAtlasLeftKey();
	void HandleAtlasRightKey();
	void HandleAtlasUpKey();
	void HandleAtlasDownKey();

	UPROPERTY()
	TObjectPtr<ACameraActor> MenuCameraActor;

	UPROPERTY()
	TObjectPtr<AFrontierPortraitStudio> PortraitStudioActor;

	UPROPERTY()
	TObjectPtr<AFrontierAtlasWorld> AtlasWorldActor;

	UPROPERTY()
	TArray<TWeakObjectPtr<AActor>> HiddenPlazaActors;

	UPROPERTY()
	TObjectPtr<UFrontierAudioSynth> AudioSynth;

	UPROPERTY()
	TObjectPtr<UFrontierChallengeManager> ChallengeManager;

	UPROPERTY()
	TObjectPtr<UFrontierPropManager> PropManager;

	TSharedPtr<SFrontierOverlayWidget> OverlayWidget;
	TSharedPtr<SWidget> ViewportWidgetContainer;
	FDelegateHandle AppActivationHandle;

	EFrontierPlayMode PlayMode = EFrontierPlayMode::MainMenu;
	EFrontierPlayMode ModeBeforeStudio = EFrontierPlayMode::MainMenu;
	bool bWasPausedBeforeStudio = false;
	bool bStudioDragging = false;
	bool bWasChallengeMode = false;
	bool bWasEnemyWaveMode = false;
	bool bWonLastChallenge = false;
	bool bSetNewBestRecord = false;
	bool bMouseAimHeld = false;
	bool bScriptAimHeld = false;
	bool bMouseFireHeld = false;
	EFrontierWeaponId EquippedWeaponId = EFrontierWeaponId::AWM;
	EFrontierWeaponId LastFirearmId = EFrontierWeaponId::AWM;
	EFrontierKnifeSkinId EquippedKnifeSkinId = EFrontierKnifeSkinId::Butterfly;

	int32 QualityLevel = 1;
	bool bVSyncEnabled = true;
	bool bShowFps = false;
	bool bMuted = false;
	float BestChallengeTimeSec = 0.0f;
	bool bAtlasHudHidden = false;
	TArray<int32> CompletedCampaignStages;
	TArray<FString> VisitedAtlasMaps;

	float LookSensitivity = 1.0f;
	float SmoothedFps = 60.0f;
	float MenuCameraDriftTime = 0.0f;
	bool bScopeTargetLocked = false;
	bool bScopeHeadshotLocked = false;
	float SpeedLinesAlpha = 0.0f;

	TArray<FFrontierDroneScreenMarker> CachedTargetMarkers;
};
