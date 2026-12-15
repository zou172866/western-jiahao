#include "FrontierAudio.h"

#include "Kismet/GameplayStatics.h"
#include "Sound/SoundWaveProcedural.h"

void UFrontierAudioSynth::Initialize()
{
	if (bInitialized)
	{
		return;
	}
	bInitialized = true;

	// Exact parameters from native/actions.gd lines 73-77.
	CachedPCM.Add(EFrontierSfxCue::Shot,     GenerateChimePCM(162.0f,  0.34f,  1.43f,  1.05f));
	CachedPCM.Add(EFrontierSfxCue::Hit,      GenerateChimePCM(1140.0f, 0.43f,  0.25f,  0.15f));
	CachedPCM.Add(EFrontierSfxCue::Load,     GenerateChimePCM(565.0f,  0.16f,  0.84f,  0.72f));
	CachedPCM.Add(EFrontierSfxCue::NextWave, GenerateChimePCM(735.0f,  0.58f, -0.26f,  0.0f));
	CachedPCM.Add(EFrontierSfxCue::End,      GenerateChimePCM(369.0f,  1.20f,  0.005f, 0.0f));

	// Extended cues for multi-weapon arsenal, melee, props & grapple
	CachedPCM.Add(EFrontierSfxCue::Slash,    GenerateChimePCM(860.0f,  0.14f,  1.60f,  0.55f));
	CachedPCM.Add(EFrontierSfxCue::Explode,  GenerateChimePCM(94.0f,   0.52f,  1.25f,  1.35f));
	CachedPCM.Add(EFrontierSfxCue::Switch,   GenerateChimePCM(640.0f,  0.09f, -0.35f,  0.20f));
	CachedPCM.Add(EFrontierSfxCue::Interact,       GenerateChimePCM(920.0f,  0.22f, -0.40f,  0.08f));
	CachedPCM.Add(EFrontierSfxCue::Launch,         GenerateChimePCM(280.0f,  0.38f, -1.10f,  0.32f));
	CachedPCM.Add(EFrontierSfxCue::Grapple,        GenerateChimePCM(520.0f,  0.24f, -0.75f,  0.48f));

	// Round 1: Weapon-distinct & combat feedback cues
	CachedPCM.Add(EFrontierSfxCue::ShotRevolver,   GenerateChimePCM(295.0f,  0.22f,  1.55f,  0.95f));
	CachedPCM.Add(EFrontierSfxCue::ShotWinchester, GenerateChimePCM(215.0f,  0.29f,  1.40f,  1.00f));
	CachedPCM.Add(EFrontierSfxCue::ShotShotgun,    GenerateChimePCM(96.0f,   0.42f,  1.35f,  1.45f));
	CachedPCM.Add(EFrontierSfxCue::ShotGatling,    GenerateChimePCM(355.0f,  0.095f, 1.30f,  0.88f));
	CachedPCM.Add(EFrontierSfxCue::ShotRailRifle,  GenerateChimePCM(960.0f,  0.36f,  1.72f,  0.52f));
	CachedPCM.Add(EFrontierSfxCue::HeadshotCrit,   GenerateChordPCM(1568.0f, 2093.0f, 3136.0f, 0.26f, -0.06f, 0.04f));
	CachedPCM.Add(EFrontierSfxCue::EnemyDeath,     GenerateChimePCM(210.0f,  0.38f,  1.35f,  0.42f));
	CachedPCM.Add(EFrontierSfxCue::PlayerHit,      GenerateChimePCM(118.0f,  0.22f,  0.95f,  0.80f));
	CachedPCM.Add(EFrontierSfxCue::Slide,          GenerateChimePCM(410.0f,  0.26f,  0.85f,  1.15f));

	// Round 8: Layered multi-harmonic shield, dry-fire & wave fanfare cues
	CachedPCM.Add(EFrontierSfxCue::ShieldBreak,    GenerateChordPCM(920.0f,  640.0f,  310.0f,  0.34f,  0.72f, 0.65f));
	CachedPCM.Add(EFrontierSfxCue::ShieldRecharge, GenerateChordPCM(523.2f,  659.3f,  784.0f,  0.32f, -0.32f, 0.02f));
	CachedPCM.Add(EFrontierSfxCue::EmptyClick,     GenerateChimePCM(1460.0f, 0.048f, 0.35f,  0.45f));
	CachedPCM.Add(EFrontierSfxCue::WaveFanfare,    GenerateChordPCM(293.7f,  370.0f,  440.0f,  0.58f, -0.14f, 0.04f));

	// Round 17: Distinct foley & Boss slam / Shrine victory cues
	CachedPCM.Add(EFrontierSfxCue::PickupHeal,     GenerateChordPCM(659.3f,  880.0f,  1318.5f, 0.30f, -0.24f, 0.02f));
	CachedPCM.Add(EFrontierSfxCue::PickupCoin,     GenerateChordPCM(1760.0f, 2349.3f, 3136.0f, 0.24f, -0.05f, 0.06f));
	CachedPCM.Add(EFrontierSfxCue::BossSlam,       GenerateChordPCM(64.0f,   128.0f,  196.0f,  0.62f,  0.65f, 1.25f));
	CachedPCM.Add(EFrontierSfxCue::ShrineVictory,  GenerateChordPCM(392.0f,  493.9f,  587.3f,  0.74f, -0.18f, 0.03f));
}

TArray<uint8> UFrontierAudioSynth::GenerateChimePCM(float Hz, float LengthSec, float Fall, float Grit)
{
	constexpr int32 SampleRate = 24000;
	const int32 Count = FMath::Max(1, FMath::FloorToInt(static_cast<float>(SampleRate) * LengthSec));
	TArray<uint8> PCM;
	PCM.SetNumUninitialized(Count * 2);

	FRandomStream Dice(1895);
	for (int32 N = 0; N < Count; ++N)
	{
		const float T = static_cast<float>(N) / static_cast<float>(SampleRate);
		const float Point = T / LengthSec;
		const float Phase = 2.0f * PI * T * Hz * (1.0f - Fall * Point * 0.5f);
		float Sample =
			0.58f * FMath::Sin(Phase) +
			0.19f * FMath::Sin(Phase * 2.02f) +
			Grit * Dice.FRandRange(-1.0f, 1.0f) * FMath::Exp(-Point * 13.0f);
		Sample *= FMath::Min(1.0f, T * 700.0f) * FMath::Exp(-Point * 4.6f) * (1.0f - Point);
		const int16 Quantized = static_cast<int16>(FMath::RoundToInt(24500.0f * FMath::Clamp(Sample, -1.0f, 1.0f)));
		PCM[N * 2 + 0] = static_cast<uint8>(Quantized & 0xFF);
		PCM[N * 2 + 1] = static_cast<uint8>((Quantized >> 8) & 0xFF);
	}
	return PCM;
}

TArray<uint8> UFrontierAudioSynth::GenerateChordPCM(float Hz1, float Hz2, float Hz3, float LengthSec, float Sweep, float Grit)
{
	constexpr int32 SampleRate = 24000;
	const int32 Count = FMath::Max(1, FMath::FloorToInt(static_cast<float>(SampleRate) * LengthSec));
	TArray<uint8> PCM;
	PCM.SetNumUninitialized(Count * 2);

	FRandomStream Dice(1896);
	for (int32 N = 0; N < Count; ++N)
	{
		const float T = static_cast<float>(N) / static_cast<float>(SampleRate);
		const float Point = T / LengthSec;
		const float FreqScale = 1.0f - Sweep * Point * 0.5f;
		const float P1 = 2.0f * PI * T * Hz1 * FreqScale;
		const float P2 = 2.0f * PI * T * Hz2 * FreqScale;
		const float P3 = 2.0f * PI * T * Hz3 * FreqScale;
		float Sample =
			0.40f * FMath::Sin(P1) +
			0.30f * FMath::Sin(P2) +
			0.22f * FMath::Sin(P3) +
			Grit * Dice.FRandRange(-1.0f, 1.0f) * FMath::Exp(-Point * 11.0f);
		Sample *= FMath::Min(1.0f, T * 520.0f) * FMath::Exp(-Point * 3.8f) * (1.0f - Point);
		const int16 Quantized = static_cast<int16>(FMath::RoundToInt(24000.0f * FMath::Clamp(Sample, -1.0f, 1.0f)));
		PCM[N * 2 + 0] = static_cast<uint8>(Quantized & 0xFF);
		PCM[N * 2 + 1] = static_cast<uint8>((Quantized >> 8) & 0xFF);
	}
	return PCM;
}

void UFrontierAudioSynth::PlayCue(UObject* WorldContext, EFrontierSfxCue Cue, bool bMuted)
{
	if (!bInitialized)
	{
		Initialize();
	}
	if (!bMuted)
	{
		LastCueRequested = Cue;
	}
	if (bMuted || !WorldContext || FApp::IsUnattended())
	{
		return;
	}

	const TArray<uint8>* Bytes = CachedPCM.Find(Cue);
	if (!Bytes || Bytes->Num() == 0)
	{
		return;
	}

	USoundWaveProcedural* Wave = NewObject<USoundWaveProcedural>(GetTransientPackage());
	if (!Wave)
	{
		return;
	}

	Wave->SetSampleRate(24000);
	Wave->NumChannels = 1;
	Wave->Duration = static_cast<float>(Bytes->Num() / 2) / 24000.0f;
	Wave->SoundGroup = SOUNDGROUP_Effects;
	Wave->bLooping = false;
	Wave->QueueAudio(Bytes->GetData(), Bytes->Num());

	// Subtle +/-4% deterministic pitch micro-variation for organic rapid-fire & foley feel
	PitchSeed = PitchSeed * 1664525u + 1013904223u;
	const float UnitRand = static_cast<float>((PitchSeed >> 16) & 0xFFFF) / 65535.0f;
	const float PitchJitter = 0.96f + 0.08f * UnitRand;

	// -10 dB ≈ 0.316 linear gain matching native/actions.gd line 71.
	UGameplayStatics::PlaySound2D(WorldContext, Wave, 0.35f, PitchJitter);
}
