#pragma once

#include "CoreMinimal.h"
#include "FrontierArsenal.h"
#include "UObject/Object.h"
#include "FrontierAudio.generated.h"

class UAudioComponent;

UENUM()
enum class EFrontierSfxCue : uint8
{
	Shot,
	Hit,
	Load,
	NextWave,
	End,
	Slash,
	Explode,
	Switch,
	Interact,
	Launch,
	Grapple,
	ShotRevolver,
	ShotWinchester,
	ShotShotgun,
	ShotGatling,
	ShotRailRifle,
	HeadshotCrit,
	EnemyDeath,
	PlayerHit,
	Slide,
	ShieldBreak,
	ShieldRecharge,
	EmptyClick,
	WaveFanfare,
	PickupHeal,
	PickupCoin,
	BossSlam,
	ShrineVictory,
	// Round 31: Reused real-recorded CC0 firearm/bolt/reload/knife/C4, footsteps & Jiahao radio voices
	AwmBolt,
	ReloadRifle,
	ReloadPistol,
	SlashHeavy,
	KnifeDrawButterfly,
	KnifeDrawKarambit,
	KnifeDrawKatana,
	KnifeDrawKunai,
	KnifeDrawPhase,
	KnifeDrawScythe,
	KnifeInspect,
	C4Click,
	Footstep,
	FootLand,
	VoiceJet,
	VoiceKill,
	VoiceWipe,
	// Round 32: Material-aware crisp Western hit/impact cues (ported from soundSynth.ts & foley.ts)
	HitArmor,
	HitMelee,
};

/**
 * Layered audio engine combining real-recorded CC0 1.0 firearm/bolt/cold-steel/C4 &
 * Jiahao radio voice clips (Content/Frontier/Audio/FrontierSfxBank.bin, 32 kHz mono PCM16)
 * with authentic footfalls.ts boot DSP and procedural fallback chimes.
 */
UCLASS()
class FRONTIER_API UFrontierAudioSynth : public UObject
{
	GENERATED_BODY()

public:
	void Initialize();
	void PlayCue(UObject* WorldContext, EFrontierSfxCue Cue, bool bMuted);
	void PlayKnifeDrawCue(UObject* WorldContext, EFrontierKnifeSkinId SkinId, int32 Variant, bool bMuted);
	void PlayFootstepCue(UObject* WorldContext, bool bSprinting, bool bCrouching, bool bMuted);
	void PlayJiahaoVoice(UObject* WorldContext, EFrontierSfxCue VoiceCue, bool bMuted);

	void StopKnifeDrawAudio();
	void StopBoltAudio();

	UFUNCTION(BlueprintPure, Category = "Frontier|Audio")
	int32 GetCueCount() const { return CachedClips.Num(); }

	UFUNCTION(BlueprintPure, Category = "Frontier|Audio")
	bool IsRealAudioBankLoaded() const { return bRealBankLoaded; }

	UFUNCTION(BlueprintPure, Category = "Frontier|Audio")
	int32 GetLoadedRealClipCount() const { return LoadedRealClipCount; }

	UFUNCTION(BlueprintPure, Category = "Frontier|Audio")
	EFrontierSfxCue GetLastCueRequested() const { return LastCueRequested; }

	UFUNCTION(BlueprintPure, Category = "Frontier|Audio")
	int32 GetFootstepPlayedCount() const { return FootstepPlayedCount; }

	UFUNCTION(BlueprintPure, Category = "Frontier|Audio")
	float GetCueDurationSec(EFrontierSfxCue Cue) const;

private:
	struct FFrontierPcmClip
	{
		int32 SampleRate = 24000;
		float Volume = 0.65f;
		TArray<uint8> Bytes;
	};

	struct FAudioLayerSpec
	{
		FName RawKey;
		float OffsetSec = 0.0f;
		float Gain = 1.0f;
		float Rate = 1.0f;
		float HighPassHz = 0.0f;
	};

	bool LoadRealAudioBank(TMap<FName, TArray<float>>& OutRawClips, int32& OutSampleRate);
	static TArray<uint8> FloatToPcm16(const TArray<float>& Samples);
	static FFrontierPcmClip BuildLayeredMix(
		const TMap<FName, TArray<float>>& RawClips,
		int32 SampleRate,
		const TArray<FAudioLayerSpec>& Layers,
		float DefaultVolume,
		float RoomTailAmount = 0.0f,
		bool bAddElectromagneticCrack = false);

	static FFrontierPcmClip GenerateChimeClip(float Hz, float LengthSec, float Fall, float Grit, float DefaultVolume = 0.55f);
	static FFrontierPcmClip GenerateChordClip(float Hz1, float Hz2, float Hz3, float LengthSec, float Sweep, float Grit, float DefaultVolume = 0.58f);
	static FFrontierPcmClip GenerateFootfallClip(int32 SurfaceIdx, int32 MotionIdx, int32 Variation, float DefaultVolume);
	static FFrontierPcmClip GenerateHitFleshClip(float DefaultVolume);
	static FFrontierPcmClip GenerateHitArmorClip(float DefaultVolume);
	static FFrontierPcmClip GenerateHitMeleeClip(float DefaultVolume);
	static FFrontierPcmClip GenerateHeadshotDingClip(float DefaultVolume);
	static FFrontierPcmClip GenerateKillConfirmClip(float DefaultVolume);
	static FFrontierPcmClip GeneratePlayerHurtClip(float DefaultVolume);
	static FFrontierPcmClip GenerateShieldBreakClip(float DefaultVolume);

	UAudioComponent* PlayClipInternal(
		UObject* WorldContext,
		const FFrontierPcmClip& Clip,
		float VolumeScale,
		float PitchMultiplier);

	TMap<EFrontierSfxCue, FFrontierPcmClip> CachedClips;
	TArray<FFrontierPcmClip> FootstepVariations;
	TArray<FFrontierPcmClip> FootLandVariations;

	TWeakObjectPtr<UAudioComponent> ActiveKnifeDrawComp;
	TWeakObjectPtr<UAudioComponent> ActiveBoltComp;
	TWeakObjectPtr<UAudioComponent> ActiveVoiceComp;

	EFrontierSfxCue LastCueRequested = EFrontierSfxCue::Shot;
	uint32 PitchSeed = 1895u;
	int32 FootstepCycle = 0;
	int32 FootstepPlayedCount = 0;
	double LastVoiceTimeSec = -100.0;
	double LastRapidFireTimeSec = -100.0;
	double LastHitCueTimeSec = -100.0;
	float RapidFireDensity = 0.0f;
	int32 LoadedRealClipCount = 0;
	bool bRealBankLoaded = false;
	bool bInitialized = false;
};
