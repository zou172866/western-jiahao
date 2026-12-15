#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "FrontierAudio.generated.h"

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
};

/**
 * Deterministic procedural chime synthesizer matching native/actions.gd::_chime
 * (24 kHz 16-bit mono PCM played via USoundWaveProcedural).
 */
UCLASS()
class FRONTIER_API UFrontierAudioSynth : public UObject
{
	GENERATED_BODY()

public:
	void Initialize();
	void PlayCue(UObject* WorldContext, EFrontierSfxCue Cue, bool bMuted);

private:
	static TArray<uint8> GenerateChimePCM(float Hz, float LengthSec, float Fall, float Grit);
	static TArray<uint8> GenerateChordPCM(float Hz1, float Hz2, float Hz3, float LengthSec, float Sweep, float Grit);

	TMap<EFrontierSfxCue, TArray<uint8>> CachedPCM;
	bool bInitialized = false;
};
