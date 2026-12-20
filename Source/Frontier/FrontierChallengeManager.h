#pragma once

#include "CoreMinimal.h"
#include "FrontierArsenal.h"
#include "FrontierTypes.h"
#include "UObject/Object.h"
#include "FrontierChallengeManager.generated.h"

class AFrontierCharacter;
class AFrontierDroneActor;
class AFrontierEnemyActor;
class AFrontierExplosiveBarrel;
class AFrontierPickupOrb;
class AFrontierProjectileActor;
class APlayerController;
class UFrontierAudioSynth;

/**
 * Manages the Saint City Plaza 60-second 3-wave (9 clockwork birds) timed challenge,
 * weapon ammo/reload/cooldown state, hitscan detection with LOS occlusion, and HUD markers.
 */
UCLASS()
class FRONTIER_API UFrontierChallengeManager : public UObject
{
	GENERATED_BODY()

public:
	static constexpr int32 MagazineCapacity = 5;
	static constexpr int32 TotalTargets = 9;
	static constexpr int32 TargetsPerWave = 3;
	static constexpr int32 EnemyWaveTotalWaves = 4;
	static constexpr int32 EnemyWaveTotalTargets = 18;
	static constexpr float TimeLimitSec = 60.0f;
	static constexpr float EnemyWaveTimeLimitSec = 180.0f;
	static constexpr float ShotCooldownSec = 0.51f;
	static constexpr float ReloadDurationSec = 1.35f;
	static constexpr float WaveDelaySec = 1.40f;
	static constexpr float HitRadiusCm = 75.0f;

	void Initialize(UWorld* World, UFrontierAudioSynth* InAudio);
	void StartRun(bool bInChallengeMode);
	void StartEnemyWaveRun();
	void SpawnShrineEncounter(bool bMountainBoss);
	void ClearAllEnemies();
	void ClearAllProjectiles();
	void ClearAllPickups();
	void SetEnemiesHidden(bool bHide);
	UFUNCTION(BlueprintPure, Category = "Frontier|Enemy")
	bool AreEnemiesHidden() const { return bEnemiesHiddenForAtlas; }
	void RestoreState(bool bInChallengeMode, int32 InWave, int32 InCleared, int32 InAttempts, int32 InMagazine, float InElapsed);

	/** Returns true if challenge just finished (won, time expired, or player defeated). */
	bool TickRun(
		float DeltaSeconds,
		bool bMuted,
		const FVector& PlayerLocation = FVector(-1750.0f, 0.0f, 91.0f),
		AFrontierCharacter* PlayerChar = nullptr,
		bool bPlayerVulnerable = true);

	/** Returns true if a shot was fired. Sets OutJustCompleted if 9th bird or final enemy was hit. */
	bool TryShoot(AFrontierCharacter* Shooter, bool bMuted, bool& OutJustCompleted, bool bHeavyMelee = false);

	bool TryReload(bool bMuted);

	void CollectScreenMarkers(APlayerController* PC, AFrontierCharacter* Shooter, TArray<FFrontierDroneScreenMarker>& OutMarkers) const;

	bool HasClearPath(const FVector& Eye, const FVector& Target, const AActor* IgnoreActor) const;

	AFrontierDroneActor* GetActiveDrone(int32 Index) const;
	AFrontierDroneActor* GetFirstActiveDrone() const;

	UFUNCTION(BlueprintPure, Category = "Frontier|Enemy")
	AFrontierEnemyActor* GetFirstAliveEnemy() const;

	UFUNCTION(BlueprintPure, Category = "Frontier|Enemy")
	AFrontierEnemyActor* GetActiveBossEnemy() const;

	UFUNCTION(BlueprintPure, Category = "Frontier|Enemy")
	int32 GetAliveEnemyCount() const;

	UFUNCTION(BlueprintPure, Category = "Frontier|Enemy")
	TArray<AFrontierEnemyActor*> GetActiveEnemiesList() const;

	UFUNCTION(BlueprintPure, Category = "Frontier|Enemy")
	int32 GetLastShotHeadshots() const { return LastShotHeadshots; }

	UFUNCTION(BlueprintPure, Category = "Frontier|Combat")
	int32 GetVfxSpawnCount() const { return VfxSpawnCount; }

	UFUNCTION(BlueprintPure, Category = "Frontier|Combat")
	int32 GetShellEjectsSpawnedCount() const { return ShellEjectsSpawnedCount; }

	UFUNCTION(BlueprintPure, Category = "Frontier|Combat")
	int32 GetDeathBurstsSpawnedCount() const { return DeathBurstsSpawnedCount; }

	UFUNCTION(BlueprintPure, Category = "Frontier|Combat")
	int32 GetBossSlamsTriggeredCount() const { return BossSlamsTriggeredCount; }

	UFUNCTION(BlueprintPure, Category = "Frontier|Combat")
	int32 GetTelegraphGlintsSpawnedCount() const { return TelegraphGlintsSpawnedCount; }

	UFUNCTION(BlueprintPure, Category = "Frontier|Combat")
	int32 GetHeavyMeleeStrikesCount() const { return HeavyMeleeStrikesCount; }

	UFUNCTION(BlueprintPure, Category = "Frontier|Combat")
	int32 GetReloadCompletionsCount() const { return ReloadCompletionsCount; }

	UFUNCTION(BlueprintPure, Category = "Frontier|Combat")
	int32 GetRailMultiHitsCount() const { return RailMultiHitsCount; }

	UFUNCTION(BlueprintPure, Category = "Frontier|Combat")
	int32 GetPointBlankShotgunHitsCount() const { return PointBlankShotgunHitsCount; }

	UFUNCTION(BlueprintPure, Category = "Frontier|Combat")
	int32 GetAirborneTrickshotsCount() const { return AirborneTrickshotsCount; }

	void EvaluateAimTargetLock(AFrontierCharacter* Shooter, bool& OutTargetLocked, bool& OutHeadshotLocked) const;

	UFUNCTION(BlueprintPure, Category = "Frontier|Combat")
	int32 GetActiveKillFeedCount() const { return KillFeed.Num(); }

	UFUNCTION(BlueprintPure, Category = "Frontier|Combat")
	int32 GetShrineTrialsCompletedCount() const { return ShrineTrialsCompletedCount; }

	UFUNCTION(BlueprintPure, Category = "Frontier|Audio")
	UFrontierAudioSynth* GetAudioSynth() const { return AudioSynth; }

	const TArray<FFrontierKillFeedEntry>& GetKillFeed() const { return KillFeed; }

	UFUNCTION(BlueprintPure, Category = "Frontier|Combat")
	int32 GetActiveDamagePopupCount() const { return DamagePopups.Num(); }

	UFUNCTION(BlueprintPure, Category = "Frontier|Combat")
	int32 GetActiveProjectileCount() const { return Projectiles.Num(); }

	UFUNCTION(BlueprintPure, Category = "Frontier|Combat")
	int32 GetProjectilesSpawnedCount() const { return ProjectilesSpawnedCount; }

	UFUNCTION(BlueprintPure, Category = "Frontier|Combat")
	int32 GetProjectilesInterceptedCount() const { return ProjectilesInterceptedCount; }

	UFUNCTION(BlueprintPure, Category = "Frontier|Combat")
	FVector GetFirstActiveProjectileLocation() const;

	UFUNCTION(BlueprintPure, Category = "Frontier|Combat")
	int32 GetPlayerDamageEventsCount() const { return PlayerDamageEventsCount; }

	UFUNCTION(BlueprintPure, Category = "Frontier|Combat")
	FString GetCombatBannerText() const { return CombatBannerRemaining > 0.0f ? CombatBannerText : FString(); }

	UFUNCTION(BlueprintPure, Category = "Frontier|Combat")
	bool IsCombatBannerVisible() const { return CombatBannerRemaining > 0.0f && !CombatBannerText.IsEmpty(); }

	UFUNCTION(BlueprintPure, Category = "Frontier|Combat")
	bool WasDefeatedByHealth() const { return bDefeatedByPlayerHealth; }

	UFUNCTION(BlueprintPure, Category = "Frontier|Combat")
	int32 GetKillStreakCount() const { return KillStreakCount; }

	UFUNCTION(BlueprintPure, Category = "Frontier|Combat")
	float GetKillStreakWindowFraction() const { return FMath::Clamp(KillStreakWindowSec / 4.6f, 0.0f, 1.0f); }

	UFUNCTION(BlueprintPure, Category = "Frontier|Combat")
	FString GetRunRankTitle() const;

	UFUNCTION(BlueprintPure, Category = "Frontier|Combat")
	int32 GetRunIntercepts() const { return RunIntercepts; }

	UFUNCTION(BlueprintPure, Category = "Frontier|Combat")
	int32 GetRunAirborneTrickshots() const { return RunAirborneTrickshots; }

	UFUNCTION(BlueprintPure, Category = "Frontier|Combat")
	int32 GetRunRailMultiHits() const { return RunRailMultiHits; }

	UFUNCTION(BlueprintPure, Category = "Frontier|Combat")
	int32 GetRunHeadshots() const { return RunHeadshots; }

	UFUNCTION(BlueprintPure, Category = "Frontier|Combat")
	int32 GetRunMaxKillStreak() const { return RunMaxKillStreak; }

	UFUNCTION(BlueprintPure, Category = "Frontier|Combat")
	int32 GetRunTotalDamage() const { return FMath::RoundToInt(RunTotalDamage); }

	UFUNCTION(BlueprintPure, Category = "Frontier|Combat")
	int32 GetRunDamageTaken() const { return FMath::RoundToInt(RunDamageTaken); }

	UFUNCTION(BlueprintPure, Category = "Frontier|Combat")
	int32 GetArmedBarrelCount() const;

	UFUNCTION(BlueprintPure, Category = "Frontier|Combat")
	int32 GetBarrelDetonationsCount() const { return BarrelDetonationsCount; }

	UFUNCTION(BlueprintPure, Category = "Frontier|Combat")
	int32 GetActivePickupCount() const { return Pickups.Num(); }

	UFUNCTION(BlueprintPure, Category = "Frontier|Combat")
	int32 GetPickupsSpawnedCount() const { return PickupsSpawnedCount; }

	UFUNCTION(BlueprintPure, Category = "Frontier|Combat")
	int32 GetPickupsCollectedCount() const { return PickupsCollectedCount; }

	UFUNCTION(BlueprintPure, Category = "Frontier|Combat")
	FVector GetFirstActivePickupLocation() const;

	const TArray<TObjectPtr<AFrontierPickupOrb>>& GetPickupsList() const { return Pickups; }

	AFrontierExplosiveBarrel* GetFirstArmedBarrel() const;
	const TArray<TObjectPtr<AFrontierExplosiveBarrel>>& GetBarrelsList() const { return Barrels; }

	void ShowCombatBanner(const FString& Text, float DurationSec = 3.0f, bool bHighPriority = false);

	bool WasLastHitCritical() const { return bLastHitCritical; }
	const TArray<FFrontierDamagePopup>& GetDamagePopups() const { return DamagePopups; }

	void SetActiveWeapon(EFrontierWeaponId InWeaponId);
	EFrontierWeaponId GetActiveWeaponId() const { return ActiveWeaponId; }
	int32 GetMaxMagazine() const;
	UFUNCTION(BlueprintPure, Category = "Frontier|Arsenal")
	int32 GetStoredWeaponAmmo(EFrontierWeaponId WeaponId) const;
	float GetActiveReloadDuration() const;
	void RefillCurrentMagazine();
	void SetTemporaryReloadScale(float InScale, float DurationSec);
	float GetTemporaryReloadRemaining() const { return TemporaryReloadRemaining; }

	EFrontierChallengeTrack GetChallengeTrack() const { return ChallengeTrack; }
	bool IsEnemyWaveTrack() const { return ChallengeTrack == EFrontierChallengeTrack::EnemyWaves; }
	int32 GetTotalTargets() const { return IsEnemyWaveTrack() ? EnemyWaveTotalTargets : TotalTargets; }
	int32 GetTotalWaves() const { return IsEnemyWaveTrack() ? EnemyWaveTotalWaves : 3; }
	float GetActiveTimeLimitSec() const { return IsEnemyWaveTrack() ? EnemyWaveTimeLimitSec : TimeLimitSec; }

	bool IsChallengeMode() const { return bChallengeMode; }
	bool DidWin() const { return !bDefeatedByPlayerHealth && Cleared >= GetTotalTargets(); }
	float GetElapsedSec() const { return ElapsedSec; }
	int32 GetCleared() const { return Cleared; }
	int32 GetAttempts() const { return Attempts; }
	int32 GetMagazine() const { return Magazine; }
	int32 GetWaveIndex() const { return WaveIndex; }
	float GetWaveDelayRemaining() const { return WaveDelayRemaining; }
	float GetReloadRemaining() const { return ReloadRemaining; }
	float GetFlashRemaining() const { return FlashRemaining; }
	float GetHitMarkerRemaining() const { return HitMarkerRemaining; }
	int32 GetAccuracyPercent() const { return FMath::RoundToInt(100.0f * static_cast<float>(Cleared) / static_cast<float>(FMath::Max(1, Attempts))); }

private:
	void RegisterArenaKills(int32 KillsAdded);
	void CheckShrineTrialCompletion(AFrontierCharacter* PlayerChar, bool bMuted);
	void PushKillFeed(const FString& WeaponTag, const FString& VictimName, bool bHeadshot, bool bExplosive, bool bBoss);
	FString GetActiveWeaponShortTag() const;
	void MaybeSpawnEnemyDrop(AFrontierEnemyActor* KilledEnemy, const AFrontierCharacter* PlayerChar);
	void EnsureBarrelsSpawned();
	void DetonateBarrel(AFrontierExplosiveBarrel* Barrel, bool bMuted, bool& OutJustCompleted);
	void EnsureDronesSpawned();
	void UpdateAllDronePoses();
	void SpawnEnemyWave(int32 InWaveIndex);
	AFrontierEnemyActor* SpawnSingleEnemy(uint8 KindValue, const FVector& SpawnLoc, int32 SlotIdx);

	TWeakObjectPtr<UWorld> CachedWorld;
	UPROPERTY()
	TObjectPtr<UFrontierAudioSynth> AudioSynth;

	UPROPERTY()
	TArray<TObjectPtr<AFrontierDroneActor>> Drones;

	UPROPERTY()
	TArray<TObjectPtr<AFrontierEnemyActor>> Enemies;

	UPROPERTY()
	TArray<TObjectPtr<AFrontierProjectileActor>> Projectiles;

	UPROPERTY()
	TArray<TObjectPtr<AFrontierExplosiveBarrel>> Barrels;

	UPROPERTY()
	TArray<TObjectPtr<AFrontierPickupOrb>> Pickups;

	EFrontierChallengeTrack ChallengeTrack = EFrontierChallengeTrack::ClockworkBirds;
	EFrontierWeaponId ActiveWeaponId = EFrontierWeaponId::AWM;
	TMap<EFrontierWeaponId, int32> WeaponMagazines;
	bool bChallengeMode = false;
	bool bEnemiesHiddenForAtlas = false;
	float ElapsedSec = 0.0f;
	int32 Cleared = 0;
	int32 Attempts = 0;
	int32 Magazine = MagazineCapacity;
	int32 WaveIndex = 0;
	float WaveDelayRemaining = 0.0f;
	float CooldownRemaining = 0.0f;
	float AwmBoltDelayRemaining = 0.0f;
	float ReloadRemaining = 0.0f;
	float ActiveReloadTotal = ReloadDurationSec;
	float TemporaryReloadScale = 1.0f;
	float TemporaryReloadRemaining = 0.0f;
	float FlashRemaining = 0.0f;
	float HitMarkerRemaining = 0.0f;
	bool bLastHitCritical = false;
	int32 ShotSeed = 1895;
	int32 PopupScatterCounter = 0;
	int32 LastShotHeadshots = 0;
	int32 VfxSpawnCount = 0;
	int32 ShellEjectsSpawnedCount = 0;
	int32 DeathBurstsSpawnedCount = 0;
	int32 BossSlamsTriggeredCount = 0;
	int32 TelegraphGlintsSpawnedCount = 0;
	int32 HeavyMeleeStrikesCount = 0;
	int32 ReloadCompletionsCount = 0;
	int32 RailMultiHitsCount = 0;
	int32 PointBlankShotgunHitsCount = 0;
	int32 AirborneTrickshotsCount = 0;
	int32 ShrineTrialsCompletedCount = 0;
	bool bActiveShrineTrial = false;
	bool bActiveShrineWasBoss = false;
	int32 ProjectilesSpawnedCount = 0;
	int32 ProjectilesInterceptedCount = 0;
	int32 PlayerDamageEventsCount = 0;
	int32 BarrelDetonationsCount = 0;
	int32 PickupsSpawnedCount = 0;
	int32 PickupsCollectedCount = 0;
	int32 DropRollCounter = 0;
	int32 KillStreakCount = 0;
	int32 RunHeadshots = 0;
	int32 RunMaxKillStreak = 0;
	int32 RunIntercepts = 0;
	int32 RunAirborneTrickshots = 0;
	int32 RunRailMultiHits = 0;
	float RunTotalDamage = 0.0f;
	float RunDamageTaken = 0.0f;
	float KillStreakWindowSec = 0.0f;
	bool bDefeatedByPlayerHealth = false;
	bool bBannerIsHighPriority = false;
	FString CombatBannerText;
	float CombatBannerRemaining = 0.0f;
	TArray<FFrontierDamagePopup> DamagePopups;
	TArray<FFrontierKillFeedEntry> KillFeed;
};
