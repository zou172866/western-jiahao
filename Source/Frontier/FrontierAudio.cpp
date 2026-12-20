#include "FrontierAudio.h"
#include "Frontier.h"

#include "Components/AudioComponent.h"
#include "HAL/PlatformTime.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Sound/SoundWaveProcedural.h"

namespace
{
	constexpr int32 MinProceduralSamples = 1024;
	constexpr int32 ImpactSampleRate = 32000;

	// Xorshift32 noise generator in [-1, 1]
	FORCEINLINE float NextWhiteNoise(uint32& State)
	{
		State ^= State << 13;
		State ^= State >> 17;
		State ^= State << 5;
		return static_cast<float>(static_cast<int32>(State)) / 2147483648.0f;
	}

	// WaveType: 0=Sine, 1=Triangle, 2=Sawtooth
	void AddOscSweep(
		TArray<float>& Buf,
		int32 Rate,
		float StartSec,
		float DurSec,
		float HzStart,
		float HzEnd,
		float Gain,
		int32 WaveType,
		float SoftClipDrive = 0.0f,
		float LowpassStartHz = 0.0f,
		float LowpassEndHz = 0.0f)
	{
		const int32 StartIdx = FMath::Max(0, FMath::RoundToInt(StartSec * static_cast<float>(Rate)));
		const int32 Count = FMath::Max(1, FMath::RoundToInt(DurSec * static_cast<float>(Rate)));
		const int32 EndIdx = FMath::Min(Buf.Num(), StartIdx + Count);
		if (StartIdx >= EndIdx)
		{
			return;
		}
		const float Ratio = FMath::Max(0.05f, HzEnd / FMath::Max(1.0f, HzStart));
		const float AttackSamples = FMath::Max(1.0f, 0.0018f * static_cast<float>(Rate));
		double Phase = 0.0;
		float LpState = 0.0f;
		const bool bUseLp = (LowpassStartHz > 20.0f);
		const float LpRatio = bUseLp ? FMath::Max(0.05f, LowpassEndHz / LowpassStartHz) : 1.0f;
		const float InvRate = 1.0f / static_cast<float>(Rate);

		for (int32 I = StartIdx; I < EndIdx; ++I)
		{
			const float U = static_cast<float>(I - StartIdx) / static_cast<float>(Count);
			const float Freq = HzStart * FMath::Pow(Ratio, U);
			Phase += static_cast<double>(Freq * InvRate);
			const float Frac = static_cast<float>(Phase - FMath::FloorToDouble(Phase));

			float Raw = 0.0f;
			if (WaveType == 0)
			{
				Raw = FMath::Sin(2.0f * PI * Frac);
			}
			else if (WaveType == 1)
			{
				Raw = 1.0f - 4.0f * FMath::Abs(Frac - 0.5f);
			}
			else
			{
				Raw = 2.0f * Frac - 1.0f;
			}

			if (bUseLp)
			{
				const float CutHz = FMath::Clamp(LowpassStartHz * FMath::Pow(LpRatio, U), 60.0f, static_cast<float>(Rate) * 0.44f);
				const float Alpha = 1.0f - FMath::Exp(-2.0f * PI * CutHz * InvRate);
				LpState += (Raw - LpState) * Alpha;
				Raw = LpState;
			}

			const float Attack = FMath::Min(1.0f, static_cast<float>(I - StartIdx + 1) / AttackSamples);
			const float Decay = FMath::Pow(0.0012f, U);
			float Val = Raw * Gain * Attack * Decay;
			if (SoftClipDrive > 0.01f)
			{
				Val = FMath::Tanh(Val * SoftClipDrive) / SoftClipDrive;
			}
			Buf[I] += Val;
		}
	}

	// FilterMode: 0=Bandpass, 1=Highpass, 2=Lowpass (RBJ biquad)
	void AddFilteredNoise(
		TArray<float>& Buf,
		int32 Rate,
		uint32 Seed,
		float StartSec,
		float DurSec,
		float HzStart,
		float HzEnd,
		float Q,
		int32 FilterMode,
		float Gain,
		float AttackSec = 0.0015f)
	{
		const int32 StartIdx = FMath::Max(0, FMath::RoundToInt(StartSec * static_cast<float>(Rate)));
		const int32 Count = FMath::Max(1, FMath::RoundToInt(DurSec * static_cast<float>(Rate)));
		const int32 EndIdx = FMath::Min(Buf.Num(), StartIdx + Count);
		if (StartIdx >= EndIdx)
		{
			return;
		}
		const float Ratio = FMath::Max(0.05f, HzEnd / FMath::Max(20.0f, HzStart));
		const float AttackSamples = FMath::Max(1.0f, AttackSec * static_cast<float>(Rate));
		const float SafeQ = FMath::Max(0.35f, Q);

		float X1 = 0.0f, X2 = 0.0f, Y1 = 0.0f, Y2 = 0.0f;
		uint32 Rng = Seed ? Seed : 0x51a97f31u;
		for (int32 I = StartIdx; I < EndIdx; ++I)
		{
			const float U = static_cast<float>(I - StartIdx) / static_cast<float>(Count);
			const float CutHz = FMath::Clamp(HzStart * FMath::Pow(Ratio, U), 40.0f, static_cast<float>(Rate) * 0.44f);
			const float W0 = 2.0f * PI * CutHz / static_cast<float>(Rate);
			const float CosW = FMath::Cos(W0);
			const float SinW = FMath::Sin(W0);
			const float Alpha = SinW / (2.0f * SafeQ);
			const float A0 = 1.0f + Alpha;

			float B0 = 0.0f, B1 = 0.0f, B2 = 0.0f;
			if (FilterMode == 0) // Bandpass (constant 0 dB peak)
			{
				B0 = Alpha / A0;
				B1 = 0.0f;
				B2 = -Alpha / A0;
			}
			else if (FilterMode == 1) // Highpass
			{
				B0 = ((1.0f + CosW) * 0.5f) / A0;
				B1 = -(1.0f + CosW) / A0;
				B2 = ((1.0f + CosW) * 0.5f) / A0;
			}
			else // Lowpass
			{
				B0 = ((1.0f - CosW) * 0.5f) / A0;
				B1 = (1.0f - CosW) / A0;
				B2 = ((1.0f - CosW) * 0.5f) / A0;
			}
			const float A1 = (-2.0f * CosW) / A0;
			const float A2 = (1.0f - Alpha) / A0;

			const float X0 = NextWhiteNoise(Rng);
			const float Y0 = B0 * X0 + B1 * X1 + B2 * X2 - A1 * Y1 - A2 * Y2;
			X2 = X1; X1 = X0;
			Y2 = Y1; Y1 = Y0;

			const float Attack = FMath::Min(1.0f, static_cast<float>(I - StartIdx + 1) / AttackSamples);
			const float Decay = FMath::Pow(0.001f, U);
			Buf[I] += Y0 * Gain * Attack * Decay;
		}
	}

	// Exact port of foley.ts ring(): two slightly inharmonic brass/metal partials (1.0 & 2.37)
	void AddInharmonicBrassRing(TArray<float>& Buf, int32 Rate, float StartSec, float Hz, float Gain, float DecaySec)
	{
		static constexpr float Ratios[2] = { 1.0f, 2.37f };
		for (float R : Ratios)
		{
			const float ModeDur = DecaySec / FMath::Sqrt(R);
			const float ModeGain = Gain / (R * R);
			AddOscSweep(Buf, Rate, StartSec, ModeDur, Hz * R, Hz * R * 0.996f, ModeGain, /*Sine*/0);
		}
	}

	// Exact port of percussion.ts 'rim': crisp wooden/rimshot confirmation accent
	void AddWesternRimshot(TArray<float>& Buf, int32 Rate, float StartSec, float Gain, float PitchScale)
	{
		struct FRimMode { float Hz; float Amp; float DecaySec; };
		static constexpr FRimMode Modes[4] = {
			{ 485.0f,  0.69f, 0.028f },
			{ 822.0f,  0.54f, 0.016f },
			{ 1590.0f, 0.47f, 0.021f },
			{ 2370.0f, 0.32f, 0.009f },
		};
		for (const FRimMode& M : Modes)
		{
			AddOscSweep(Buf, Rate, StartSec, M.DecaySec * 5.0f, M.Hz * PitchScale, M.Hz * PitchScale, M.Amp * Gain * 0.42f, /*Sine*/0);
		}
		AddFilteredNoise(Buf, Rate, 0x24bc125u, StartSec, 0.048f, 3190.0f * PitchScale, 3190.0f * PitchScale, 0.94f, /*BP*/0, Gain * 0.48f, 0.0006f);
	}

	void NormalizeAndFadeImpact(TArray<float>& Buf, float TargetPeak = 0.86f)
	{
		float Peak = 0.0001f;
		for (float V : Buf)
		{
			Peak = FMath::Max(Peak, FMath::Abs(V));
		}
		const float Scale = (Peak > TargetPeak) ? (TargetPeak / Peak) : FMath::Min(1.35f, TargetPeak / Peak);
		for (float& V : Buf)
		{
			V *= Scale;
		}
		const int32 FadeSamples = FMath::Min(96, Buf.Num() / 8);
		for (int32 I = 0; I < FadeSamples; ++I)
		{
			const float F = static_cast<float>(FadeSamples - I) / static_cast<float>(FadeSamples);
			Buf[Buf.Num() - FadeSamples + I] *= F;
		}
	}
}

bool UFrontierAudioSynth::LoadRealAudioBank(TMap<FName, TArray<float>>& OutRawClips, int32& OutSampleRate)
{
	OutRawClips.Reset();
	OutSampleRate = 32000;

	const FString BankPath = FPaths::ProjectContentDir() / TEXT("Frontier/Audio/FrontierSfxBank.bin");
	TArray<uint8> FileBytes;
	if (!FFileHelper::LoadFileToArray(FileBytes, *BankPath))
	{
		UE_LOG(LogFrontier, Warning, TEXT("FrontierSfxBank.bin not found at %s (falling back to procedural audio)"), *BankPath);
		return false;
	}

	if (FileBytes.Num() < 16 || FMemory::Memcmp(FileBytes.GetData(), "FSX1", 4) != 0)
	{
		UE_LOG(LogFrontier, Warning, TEXT("FrontierSfxBank.bin has invalid magic header"));
		return false;
	}

	int32 Offset = 4;
	auto ReadUInt32 = [&](uint32& OutVal) -> bool
	{
		if (Offset + 4 > FileBytes.Num())
		{
			return false;
		}
		FMemory::Memcpy(&OutVal, FileBytes.GetData() + Offset, 4);
		Offset += 4;
		return true;
	};

	uint32 Version = 0;
	uint32 SampleRate = 0;
	uint32 ClipCount = 0;
	if (!ReadUInt32(Version) || !ReadUInt32(SampleRate) || !ReadUInt32(ClipCount) || Version != 1 || SampleRate < 8000 || SampleRate > 96000 || ClipCount == 0 || ClipCount > 256)
	{
		UE_LOG(LogFrontier, Warning, TEXT("FrontierSfxBank.bin metadata out of bounds (v=%u sr=%u n=%u)"), Version, SampleRate, ClipCount);
		return false;
	}

	OutSampleRate = static_cast<int32>(SampleRate);
	for (uint32 I = 0; I < ClipCount; ++I)
	{
		if (Offset + 36 > FileBytes.Num())
		{
			return false;
		}
		ANSICHAR NameBuf[33] = {};
		FMemory::Memcpy(NameBuf, FileBytes.GetData() + Offset, 32);
		Offset += 32;

		uint32 ByteLen = 0;
		if (!ReadUInt32(ByteLen) || (ByteLen & 1u) != 0u || Offset + static_cast<int32>(ByteLen) > FileBytes.Num())
		{
			return false;
		}

		const int32 SampleCount = static_cast<int32>(ByteLen / 2u);
		TArray<float> FloatSamples;
		FloatSamples.SetNumUninitialized(SampleCount);
		const int16* SrcPtr = reinterpret_cast<const int16*>(FileBytes.GetData() + Offset);
		for (int32 S = 0; S < SampleCount; ++S)
		{
			FloatSamples[S] = static_cast<float>(SrcPtr[S]) / 32768.0f;
		}
		Offset += static_cast<int32>(ByteLen);

		OutRawClips.Add(FName(ANSI_TO_TCHAR(NameBuf)), MoveTemp(FloatSamples));
	}

	UE_LOG(LogFrontier, Log, TEXT("Loaded FrontierSfxBank.bin: %d real-recorded clips @ %d Hz"), OutRawClips.Num(), OutSampleRate);
	return OutRawClips.Num() > 0;
}

TArray<uint8> UFrontierAudioSynth::FloatToPcm16(const TArray<float>& Samples)
{
	const int32 FinalCount = FMath::Max(MinProceduralSamples, Samples.Num());
	TArray<uint8> Bytes;
	Bytes.SetNumZeroed(FinalCount * 2);

	const int32 CopyCount = Samples.Num();
	for (int32 I = 0; I < CopyCount; ++I)
	{
		// Soft saturator keeps hard transients punchy without harsh digital clipping
		float V = Samples[I];
		if (FMath::Abs(V) > 0.88f)
		{
			V = FMath::Sign(V) * (0.88f + 0.12f * FMath::Tanh((FMath::Abs(V) - 0.88f) * 6.0f));
		}
		const int16 Q = static_cast<int16>(FMath::Clamp(FMath::RoundToInt(V * 31800.0f), -32767, 32767));
		Bytes[I * 2 + 0] = static_cast<uint8>(Q & 0xFF);
		Bytes[I * 2 + 1] = static_cast<uint8>((Q >> 8) & 0xFF);
	}
	return Bytes;
}

UFrontierAudioSynth::FFrontierPcmClip UFrontierAudioSynth::BuildLayeredMix(
	const TMap<FName, TArray<float>>& RawClips,
	int32 SampleRate,
	const TArray<FAudioLayerSpec>& Layers,
	float DefaultVolume,
	float RoomTailAmount,
	bool bAddElectromagneticCrack)
{
	FFrontierPcmClip Out;
	Out.SampleRate = SampleRate;
	Out.Volume = DefaultVolume;

	int32 MaxSamples = MinProceduralSamples;
	for (const FAudioLayerSpec& Layer : Layers)
	{
		const TArray<float>* Src = RawClips.Find(Layer.RawKey);
		if (!Src || Src->Num() == 0)
		{
			continue;
		}
		const float SafeRate = FMath::Clamp(Layer.Rate, 0.45f, 2.2f);
		const int32 StartIdx = FMath::Max(0, FMath::RoundToInt(Layer.OffsetSec * static_cast<float>(SampleRate)));
		const int32 ScaledLen = FMath::CeilToInt(static_cast<float>(Src->Num()) / SafeRate);
		MaxSamples = FMath::Max(MaxSamples, StartIdx + ScaledLen);
	}

	const int32 ExtraRoomSamples = (RoomTailAmount > 0.01f) ? FMath::RoundToInt(0.14f * static_cast<float>(SampleRate)) : 0;
	TArray<float> Mix;
	Mix.SetNumZeroed(MaxSamples + ExtraRoomSamples);

	for (const FAudioLayerSpec& Layer : Layers)
	{
		const TArray<float>* Src = RawClips.Find(Layer.RawKey);
		if (!Src || Src->Num() == 0)
		{
			continue;
		}
		const float SafeRate = FMath::Clamp(Layer.Rate, 0.45f, 2.2f);
		const int32 StartIdx = FMath::Max(0, FMath::RoundToInt(Layer.OffsetSec * static_cast<float>(SampleRate)));
		const int32 OutLen = FMath::CeilToInt(static_cast<float>(Src->Num()) / SafeRate);

		const bool bUseHp = (Layer.HighPassHz > 10.0f);
		const float HpAlpha = bUseHp
			? (1.0f / (1.0f + (2.0f * PI * Layer.HighPassHz) / static_cast<float>(SampleRate)))
			: 0.0f;
		float PrevIn = 0.0f;
		float PrevOut = 0.0f;

		for (int32 I = 0; I < OutLen; ++I)
		{
			const float SrcPos = static_cast<float>(I) * SafeRate;
			const int32 Idx0 = FMath::FloorToInt(SrcPos);
			if (Idx0 >= Src->Num())
			{
				break;
			}
			const int32 Idx1 = FMath::Min(Idx0 + 1, Src->Num() - 1);
			const float Frac = SrcPos - static_cast<float>(Idx0);
			float Sample = FMath::Lerp((*Src)[Idx0], (*Src)[Idx1], Frac);
			if (bUseHp)
			{
				const float HpVal = HpAlpha * (PrevOut + Sample - PrevIn);
				PrevIn = Sample;
				PrevOut = HpVal;
				Sample = HpVal;
			}
			const int32 DstIdx = StartIdx + I;
			if (DstIdx < Mix.Num())
			{
				Mix[DstIdx] += Sample * Layer.Gain;
			}
		}
	}

	// Optional crisp sci-fi railgun electromagnetic crack layered onto Mosin Nagant real shot
	if (bAddElectromagneticCrack)
	{
		const int32 CrackLen = FMath::Min(Mix.Num(), FMath::RoundToInt(0.18f * static_cast<float>(SampleRate)));
		for (int32 N = 0; N < CrackLen; ++N)
		{
			const float T = static_cast<float>(N) / static_cast<float>(SampleRate);
			const float U = T / 0.18f;
			const float Freq = FMath::Lerp(2650.0f, 440.0f, U);
			const float Env = FMath::Min(1.0f, T * 900.0f) * FMath::Exp(-U * 6.5f);
			Mix[N] += (0.20f * FMath::Sin(2.0f * PI * T * Freq) + 0.10f * FMath::Sin(2.0f * PI * T * Freq * 1.52f)) * Env;
		}
	}

	// Subtle desert canyon early reflection taps (matching soundSynth tapSfxReverb)
	if (RoomTailAmount > 0.01f)
	{
		const int32 Tap1 = FMath::RoundToInt(0.029f * static_cast<float>(SampleRate));
		const int32 Tap2 = FMath::RoundToInt(0.067f * static_cast<float>(SampleRate));
		const int32 Tap3 = FMath::RoundToInt(0.113f * static_cast<float>(SampleRate));
		TArray<float> Dry = Mix;
		const float G1 = RoomTailAmount * 0.42f;
		const float G2 = RoomTailAmount * 0.28f;
		const float G3 = RoomTailAmount * 0.16f;
		float Lp = 0.0f;
		for (int32 I = 0; I < Mix.Num(); ++I)
		{
			float Wet = 0.0f;
			if (I >= Tap1) Wet += Dry[I - Tap1] * G1;
			if (I >= Tap2) Wet += Dry[I - Tap2] * G2;
			if (I >= Tap3) Wet += Dry[I - Tap3] * G3;
			Lp += (Wet - Lp) * 0.24f;
			Mix[I] += Lp;
		}
	}

	// Clean short fade-out at end to prevent click
	const int32 FadeSamples = FMath::Min(96, Mix.Num() / 8);
	for (int32 I = 0; I < FadeSamples; ++I)
	{
		const float F = static_cast<float>(FadeSamples - I) / static_cast<float>(FadeSamples);
		Mix[Mix.Num() - FadeSamples + I] *= F;
	}

	Out.Bytes = FloatToPcm16(Mix);
	return Out;
}

UFrontierAudioSynth::FFrontierPcmClip UFrontierAudioSynth::GenerateChimeClip(float Hz, float LengthSec, float Fall, float Grit, float DefaultVolume)
{
	constexpr int32 SampleRate = 24000;
	const int32 Count = FMath::Max(MinProceduralSamples, FMath::FloorToInt(static_cast<float>(SampleRate) * LengthSec));
	TArray<uint8> PCM;
	PCM.SetNumZeroed(Count * 2);

	FRandomStream Dice(1895);
	const int32 ActiveCount = FMath::Max(1, FMath::FloorToInt(static_cast<float>(SampleRate) * LengthSec));
	for (int32 N = 0; N < ActiveCount; ++N)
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

	FFrontierPcmClip Out;
	Out.SampleRate = SampleRate;
	Out.Volume = DefaultVolume;
	Out.Bytes = MoveTemp(PCM);
	return Out;
}

UFrontierAudioSynth::FFrontierPcmClip UFrontierAudioSynth::GenerateChordClip(float Hz1, float Hz2, float Hz3, float LengthSec, float Sweep, float Grit, float DefaultVolume)
{
	constexpr int32 SampleRate = 24000;
	const int32 ActiveCount = FMath::Max(1, FMath::FloorToInt(static_cast<float>(SampleRate) * LengthSec));
	const int32 Count = FMath::Max(MinProceduralSamples, ActiveCount);
	TArray<uint8> PCM;
	PCM.SetNumZeroed(Count * 2);

	FRandomStream Dice(1896);
	for (int32 N = 0; N < ActiveCount; ++N)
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

	FFrontierPcmClip Out;
	Out.SampleRate = SampleRate;
	Out.Volume = DefaultVolume;
	Out.Bytes = MoveTemp(PCM);
	return Out;
}

// Authentic port of E:\kong\kairos-fps-western\src\game\sfx\footfalls.ts
// SurfaceIdx: 0=sand, 1=wood, 2=stone | MotionIdx: 0=step, 1=land, 2=takeoff, 3=slide
UFrontierAudioSynth::FFrontierPcmClip UFrontierAudioSynth::GenerateFootfallClip(int32 SurfaceIdx, int32 MotionIdx, int32 Variation, float DefaultVolume)
{
	constexpr int32 Rate = 24000;
	constexpr float Ms = static_cast<float>(Rate) / 1000.0f;
	static constexpr float DurationsMs[4] = { 260.0f, 360.0f, 225.0f, 480.0f };
	static constexpr float FrictionTbl[3] = { 1250.0f, 680.0f, 1570.0f };
	static constexpr float GritTbl[3] = { 0.42f, 0.16f, 0.24f };
	static constexpr int32 CountTbl[3] = { 67, 12, 29 };

	const int32 SIdx = FMath::Clamp(SurfaceIdx, 0, 2);
	const int32 MIdx = FMath::Clamp(MotionIdx, 0, 3);
	const float Friction = FrictionTbl[SIdx];
	const float Grit = GritTbl[SIdx];
	const int32 GrainBaseCount = CountTbl[SIdx];

	const int32 NumSamples = FMath::Max(MinProceduralSamples, FMath::RoundToInt(DurationsMs[MIdx] * Ms));
	TArray<float> Samples;
	Samples.SetNumZeroed(NumSamples);

	uint32 Seed = static_cast<uint32>(Variation + 7) * 0x9e3779b1u ^ static_cast<uint32>(NumSamples) ^ static_cast<uint32>(Friction);
	auto NextRand = [&]() -> float
	{
		Seed ^= Seed << 13;
		Seed ^= Seed >> 17;
		Seed ^= Seed << 5;
		return static_cast<float>(Seed) / 4294967296.0f;
	};

	auto Pulse = [&](float StartMs, float Hz, float Q, float Gain, float AttackMs, float DecayMs)
	{
		const int32 From = FMath::Max(0, FMath::RoundToInt(StartMs * Ms));
		const int32 End = FMath::Min(NumSamples, From + FMath::CeilToInt((AttackMs + 6.0f * DecayMs) * Ms));
		if (From >= End)
		{
			return;
		}
		const float W = 2.0f * PI * FMath::Clamp(Hz, 30.0f, 10500.0f) / static_cast<float>(Rate);
		const float Alpha = FMath::Sin(W) / FMath::Max(0.25f, 2.0f * Q);
		const float A = 2.0f * FMath::Cos(W) / (1.0f + Alpha);
		const float B = (1.0f - Alpha) / (1.0f + Alpha);
		const float Scale = FMath::Sqrt(Alpha / (1.0f + Alpha)) / 2147483648.0f;
		const int32 Rise = FMath::Max(1, FMath::RoundToInt(AttackMs * Ms));
		const float Fall = FMath::Exp(-1.0f / FMath::Max(1.0f, DecayMs * Ms));

		float Z1 = 0.0f;
		float Z2 = 0.0f;
		uint32 Noise = static_cast<uint32>(NextRand() * 4294967296.0) * 0x9e3779b1u;
		float CurGain = Gain;
		for (int32 I = From; I < End; ++I)
		{
			Noise ^= Noise << 13;
			Noise ^= Noise >> 17;
			Noise ^= Noise << 5;
			const float X = static_cast<float>(static_cast<int32>(Noise)) * Scale;
			const float Y = X + Z1;
			Z1 = A * Y + Z2;
			Z2 = -X - B * Y;
			if (I < From + Rise)
			{
				Samples[I] += Y * CurGain * (static_cast<float>(I - From) / static_cast<float>(Rise));
			}
			else
			{
				Samples[I] += Y * CurGain;
				CurGain *= Fall;
			}
		}
	};

	const bool bLanding = (MIdx == 1);
	const bool bPush = (MIdx == 2);
	const bool bSliding = (MIdx == 3);
	const float Toe = (bLanding ? 22.0f : (bPush ? 30.0f : 48.0f)) + NextRand() * 18.0f;
	const float Pitch = 0.93f + NextRand() * 0.14f;

	auto Contact = [&](float TMs, float Weight, float Edge)
	{
		Pulse(TMs, (bLanding ? 91.0f : 136.0f) * Pitch, 1.1f, Weight, 2.0f, bLanding ? 39.0f : 20.0f);
		Pulse(TMs, 324.0f * Pitch, 1.2f, Weight * 0.53f, 1.4f, 14.0f);
		if (SIdx == 0) // sand
		{
			Pulse(TMs, 550.0f, 0.85f, Weight * 0.52f, 7.0f, 25.0f);
			Pulse(TMs + 2.0f, 2350.0f, 1.2f, Edge * 0.28f, 9.0f, 22.0f);
		}
		else if (SIdx == 1) // wood
		{
			Pulse(TMs, 182.0f * Pitch, 5.0f, Weight * 0.82f, 1.2f, 34.0f);
			Pulse(TMs, 454.0f * Pitch, 4.0f, Weight * 0.60f, 1.0f, 18.0f);
			Pulse(TMs, 985.0f * Pitch, 2.7f, Edge * 0.88f, 0.4f, 9.0f);
			Pulse(TMs + 1.0f, 2460.0f, 1.3f, Edge * 0.44f, 0.4f, 6.0f);
		}
		else // stone
		{
			Pulse(TMs, 625.0f * Pitch, 1.3f, Edge * 0.78f, 0.55f, 9.0f);
			Pulse(TMs, 1770.0f * Pitch, 1.2f, Edge * 0.98f, 0.4f, 6.0f);
			Pulse(TMs + 1.0f, 3930.0f, 1.1f, Edge * 0.44f, 0.6f, 7.0f);
		}
	};

	if (bSliding)
	{
		Contact(0.0f, 0.59f, 0.35f);
	}
	else if (bPush)
	{
		Contact(0.0f, 0.35f, 0.21f);
		Contact(Toe, 0.66f, 0.78f);
	}
	else
	{
		Contact(0.0f, 1.0f, 1.0f);
		Contact(Toe, 0.54f + NextRand() * 0.18f, 0.43f);
		if (bLanding)
		{
			Contact(Toe + 12.0f + NextRand() * 16.0f, 0.79f, 0.64f);
		}
	}

	Pulse(bPush ? 0.0f : Toe * 0.7f, 890.0f * Pitch, 1.6f, 0.15f, 16.0f, 22.0f);
	const float Span = bSliding ? 389.0f : (bLanding ? 150.0f : (bPush ? 90.0f : 108.0f));
	const float Scuff = bSliding ? 0.36f : (bPush ? 0.25f : (SIdx == 0 ? 0.21f : 0.12f));
	const int32 Sweeps = bSliding ? 8 : 3;
	for (int32 I = 0; I < Sweeps; ++I)
	{
		const float P = (static_cast<float>(I) + 0.36f * NextRand()) / static_cast<float>(Sweeps);
		const float Power = Scuff * (1.0f - P * 0.65f);
		Pulse(Span * P, Friction * (0.86f + NextRand() * 0.3f), 0.95f, Power, 13.0f, bSliding ? 43.0f : 23.0f);
		Pulse(Span * P, Friction * 2.1f, 1.3f, Power * 0.49f, 8.0f, 18.0f);
	}

	const int32 Grains = bSliding ? (GrainBaseCount * 3) : GrainBaseCount;
	for (int32 I = 0; I < Grains; ++I)
	{
		const float P = NextRand();
		const float Power = Grit * (0.25f + 0.75f * NextRand()) * (1.0f - P * 0.57f);
		Pulse(3.0f + Span * P, Friction * (0.7f + 2.6f * NextRand()), 1.7f, Power, 0.25f, 1.0f + 3.0f * NextRand());
	}

	float Low = 0.0f;
	float Peak = 0.0001f;
	for (int32 I = 0; I < NumSamples; ++I)
	{
		Low += 0.009f * (Samples[I] - Low);
		const float EdgeEnv = FMath::Min(1.0f, FMath::Min(static_cast<float>(I) / 10.0f, static_cast<float>(NumSamples - 1 - I) / (12.0f * Ms)));
		Samples[I] = (Samples[I] - Low) * EdgeEnv;
		Peak = FMath::Max(Peak, FMath::Abs(Samples[I]));
	}
	const float Trim = 0.86f / Peak;
	for (int32 I = 0; I < NumSamples; ++I)
	{
		Samples[I] *= Trim;
	}

	FFrontierPcmClip Out;
	Out.SampleRate = Rate;
	Out.Volume = DefaultVolume;
	Out.Bytes = FloatToPcm16(Samples);
	return Out;
}

// Authentic port of E:\kong\kairos-fps-western\src\game\soundSynth.ts playHit(false, 'flesh')
UFrontierAudioSynth::FFrontierPcmClip UFrontierAudioSynth::GenerateHitFleshClip(float DefaultVolume)
{
	const int32 NumSamples = FMath::Max(MinProceduralSamples, FMath::RoundToInt(0.085f * static_cast<float>(ImpactSampleRate)));
	TArray<float> Buf;
	Buf.SetNumZeroed(NumSamples);

	// Soft-clipped visceral low-mid body thud (215 -> 76 Hz, 58ms) + crisp 1100Hz snap (24ms) + dry transient tick
	AddOscSweep(Buf, ImpactSampleRate, 0.000f, 0.058f, 215.0f, 76.0f, 0.68f, /*Triangle*/1, 2.2f);
	AddFilteredNoise(Buf, ImpactSampleRate, 0x11004a1u, 0.000f, 0.026f, 1100.0f, 880.0f, 1.5f, /*BP*/0, 0.56f, 0.0010f);
	AddFilteredNoise(Buf, ImpactSampleRate, 0x26009c3u, 0.000f, 0.013f, 2550.0f, 1850.0f, 2.1f, /*BP*/0, 0.24f, 0.0006f);
	NormalizeAndFadeImpact(Buf, 0.84f);

	FFrontierPcmClip Out;
	Out.SampleRate = ImpactSampleRate;
	Out.Volume = DefaultVolume;
	Out.Bytes = FloatToPcm16(Buf);
	return Out;
}

// Authentic port of E:\kong\kairos-fps-western\src\game\soundSynth.ts playHit(false, 'armor')
UFrontierAudioSynth::FFrontierPcmClip UFrontierAudioSynth::GenerateHitArmorClip(float DefaultVolume)
{
	const int32 NumSamples = FMath::Max(MinProceduralSamples, FMath::RoundToInt(0.098f * static_cast<float>(ImpactSampleRate)));
	TArray<float> Buf;
	Buf.SetNumZeroed(NumSamples);

	// Tight low-mid impact anchor + warm lowpassed steel plate harmonics (1480 / 2340 / 3420 Hz) + 3400Hz click
	AddOscSweep(Buf, ImpactSampleRate, 0.000f, 0.044f, 235.0f, 92.0f, 0.36f, /*Triangle*/1, 1.8f);
	AddOscSweep(Buf, ImpactSampleRate, 0.000f, 0.075f, 1480.0f, 1332.0f, 0.34f, /*Triangle*/1, 0.0f, 3600.0f, 1400.0f);
	AddOscSweep(Buf, ImpactSampleRate, 0.000f, 0.058f, 2340.0f, 2106.0f, 0.24f, /*Triangle*/1, 0.0f, 3600.0f, 1400.0f);
	AddOscSweep(Buf, ImpactSampleRate, 0.000f, 0.042f, 3420.0f, 3078.0f, 0.13f, /*Sine*/0, 0.0f, 3600.0f, 1400.0f);
	AddFilteredNoise(Buf, ImpactSampleRate, 0x34007e5u, 0.000f, 0.024f, 3400.0f, 2800.0f, 2.6f, /*BP*/0, 0.48f, 0.0008f);
	NormalizeAndFadeImpact(Buf, 0.84f);

	FFrontierPcmClip Out;
	Out.SampleRate = ImpactSampleRate;
	Out.Volume = DefaultVolume;
	Out.Bytes = FloatToPcm16(Buf);
	return Out;
}

// Authentic port of E:\kong\kairos-fps-western\src\game\soundSynth.ts playMeleeHit()
UFrontierAudioSynth::FFrontierPcmClip UFrontierAudioSynth::GenerateHitMeleeClip(float DefaultVolume)
{
	const int32 NumSamples = FMath::Max(MinProceduralSamples, FMath::RoundToInt(0.155f * static_cast<float>(ImpactSampleRate)));
	TArray<float> Buf;
	Buf.SetNumZeroed(NumSamples);

	// Crisp blade slash cut (2600 -> 820 Hz) + heavy visceral body thud (205 -> 52 Hz)
	AddFilteredNoise(Buf, ImpactSampleRate, 0x26001f7u, 0.000f, 0.085f, 2650.0f, 820.0f, 1.8f, /*BP*/0, 0.62f, 0.0010f);
	AddOscSweep(Buf, ImpactSampleRate, 0.000f, 0.125f, 205.0f, 52.0f, 0.76f, /*Triangle*/1, 2.4f);
	AddFilteredNoise(Buf, ImpactSampleRate, 0x15503b9u, 0.004f, 0.032f, 1550.0f, 950.0f, 1.5f, /*BP*/0, 0.28f, 0.0008f);
	NormalizeAndFadeImpact(Buf, 0.88f);

	FFrontierPcmClip Out;
	Out.SampleRate = ImpactSampleRate;
	Out.Volume = DefaultVolume;
	Out.Bytes = FloatToPcm16(Buf);
	return Out;
}

// Authentic port of E:\kong\kairos-fps-western\src\game\sfx\foley.ts accent() + visceral punch
UFrontierAudioSynth::FFrontierPcmClip UFrontierAudioSynth::GenerateHeadshotDingClip(float DefaultVolume)
{
	const int32 NumSamples = FMath::Max(MinProceduralSamples, FMath::RoundToInt(0.185f * static_cast<float>(ImpactSampleRate)));
	TArray<float> Buf;
	Buf.SetNumZeroed(NumSamples);

	// Tight impact punch + sharp 1860->720Hz crack + two-partial Western brass helmet dink (1324 Hz & 1770 Hz)
	AddOscSweep(Buf, ImpactSampleRate, 0.000f, 0.052f, 220.0f, 78.0f, 0.46f, /*Triangle*/1, 2.0f);
	AddFilteredNoise(Buf, ImpactSampleRate, 0x1860d21u, 0.000f, 0.047f, 1860.0f, 720.0f, 0.92f, /*BP*/0, 0.56f, 0.0015f);
	AddInharmonicBrassRing(Buf, ImpactSampleRate, 0.000f, 1324.0f, 0.44f, 0.155f);
	AddInharmonicBrassRing(Buf, ImpactSampleRate, 0.008f, 1770.0f, 0.24f, 0.105f);
	NormalizeAndFadeImpact(Buf, 0.88f);

	FFrontierPcmClip Out;
	Out.SampleRate = ImpactSampleRate;
	Out.Volume = DefaultVolume;
	Out.Bytes = FloatToPcm16(Buf);
	return Out;
}

// Authentic port of E:\kong\kairos-fps-western\src\game\soundSynth.ts playLayerBreak('flesh') + foley.ts confirm() rimshot
UFrontierAudioSynth::FFrontierPcmClip UFrontierAudioSynth::GenerateKillConfirmClip(float DefaultVolume)
{
	const int32 NumSamples = FMath::Max(MinProceduralSamples, FMath::RoundToInt(0.215f * static_cast<float>(ImpactSampleRate)));
	TArray<float> Buf;
	Buf.SetNumZeroed(NumSamples);

	// Slight 16ms offset lets the bullet impact transient land first, followed by a clean kill-confirm punch & rim click
	AddOscSweep(Buf, ImpactSampleRate, 0.016f, 0.155f, 205.0f, 48.0f, 0.58f, /*Triangle*/1, 2.2f);
	AddFilteredNoise(Buf, ImpactSampleRate, 0x92045b1u, 0.016f, 0.048f, 920.0f, 640.0f, 1.2f, /*BP*/0, 0.34f, 0.0012f);
	AddWesternRimshot(Buf, ImpactSampleRate, 0.018f, 0.52f, 0.78f);
	NormalizeAndFadeImpact(Buf, 0.84f);

	FFrontierPcmClip Out;
	Out.SampleRate = ImpactSampleRate;
	Out.Volume = DefaultVolume;
	Out.Bytes = FloatToPcm16(Buf);
	return Out;
}

// Authentic port of E:\kong\kairos-fps-western\src\game\soundSynth.ts playPlayerHurt()
UFrontierAudioSynth::FFrontierPcmClip UFrontierAudioSynth::GeneratePlayerHurtClip(float DefaultVolume)
{
	const int32 NumSamples = FMath::Max(MinProceduralSamples, FMath::RoundToInt(0.145f * static_cast<float>(ImpactSampleRate)));
	TArray<float> Buf;
	Buf.SetNumZeroed(NumSamples);

	AddOscSweep(Buf, ImpactSampleRate, 0.000f, 0.125f, 190.0f, 62.0f, 0.74f, /*Triangle*/1, 2.1f, 980.0f, 260.0f);
	AddFilteredNoise(Buf, ImpactSampleRate, 0x52019c7u, 0.000f, 0.055f, 520.0f, 210.0f, 1.1f, /*BP*/0, 0.44f, 0.0015f);
	NormalizeAndFadeImpact(Buf, 0.84f);

	FFrontierPcmClip Out;
	Out.SampleRate = ImpactSampleRate;
	Out.Volume = DefaultVolume;
	Out.Bytes = FloatToPcm16(Buf);
	return Out;
}

// Authentic port of E:\kong\kairos-fps-western\src\game\soundSynth.ts playLayerBreak('shield')
UFrontierAudioSynth::FFrontierPcmClip UFrontierAudioSynth::GenerateShieldBreakClip(float DefaultVolume)
{
	const int32 NumSamples = FMath::Max(MinProceduralSamples, FMath::RoundToInt(0.255f * static_cast<float>(ImpactSampleRate)));
	TArray<float> Buf;
	Buf.SetNumZeroed(NumSamples);

	AddFilteredNoise(Buf, ImpactSampleRate, 0x2800f43u, 0.000f, 0.220f, 2800.0f, 1400.0f, 0.9f, /*HP*/1, 0.56f, 0.0012f);
	AddOscSweep(Buf, ImpactSampleRate, 0.000f, 0.210f, 1420.0f, 210.0f, 0.34f, /*Sawtooth*/2, 0.0f, 2400.0f, 460.0f);
	AddOscSweep(Buf, ImpactSampleRate, 0.000f, 0.095f, 2950.0f, 2124.0f, 0.22f, /*Sine*/0);
	AddOscSweep(Buf, ImpactSampleRate, 0.022f, 0.095f, 3780.0f, 2720.0f, 0.20f, /*Sine*/0);
	NormalizeAndFadeImpact(Buf, 0.84f);

	FFrontierPcmClip Out;
	Out.SampleRate = ImpactSampleRate;
	Out.Volume = DefaultVolume;
	Out.Bytes = FloatToPcm16(Buf);
	return Out;
}

void UFrontierAudioSynth::Initialize()
{
	if (bInitialized)
	{
		return;
	}
	bInitialized = true;

	// 1. Seed procedural cues; Round 32 replaces old ringing sine hit/headshot/death/hurt chimes with authentic Western impact DSP
	CachedClips.Add(EFrontierSfxCue::Shot,           GenerateChimeClip(162.0f,  0.34f,  1.43f,  1.05f, 0.65f));
	CachedClips.Add(EFrontierSfxCue::Hit,            GenerateHitFleshClip(0.78f));
	CachedClips.Add(EFrontierSfxCue::HitArmor,       GenerateHitArmorClip(0.76f));
	CachedClips.Add(EFrontierSfxCue::HitMelee,       GenerateHitMeleeClip(0.86f));
	CachedClips.Add(EFrontierSfxCue::Load,           GenerateChimeClip(565.0f,  0.16f,  0.84f,  0.72f, 0.58f));
	CachedClips.Add(EFrontierSfxCue::NextWave,       GenerateChimeClip(735.0f,  0.58f, -0.26f,  0.0f,  0.58f));
	CachedClips.Add(EFrontierSfxCue::End,            GenerateChimeClip(369.0f,  1.20f,  0.005f, 0.0f,  0.60f));
	CachedClips.Add(EFrontierSfxCue::Slash,          GenerateChimeClip(860.0f,  0.14f,  1.60f,  0.55f, 0.58f));
	CachedClips.Add(EFrontierSfxCue::Explode,        GenerateChimeClip(94.0f,   0.52f,  1.25f,  1.35f, 0.72f));
	CachedClips.Add(EFrontierSfxCue::Switch,         GenerateChimeClip(640.0f,  0.09f, -0.35f,  0.20f, 0.46f));
	CachedClips.Add(EFrontierSfxCue::Interact,       GenerateChimeClip(920.0f,  0.22f, -0.40f,  0.08f, 0.55f));
	CachedClips.Add(EFrontierSfxCue::Launch,         GenerateChimeClip(280.0f,  0.38f, -1.10f,  0.32f, 0.62f));
	CachedClips.Add(EFrontierSfxCue::Grapple,        GenerateChimeClip(520.0f,  0.24f, -0.75f,  0.48f, 0.62f));
	CachedClips.Add(EFrontierSfxCue::ShotRevolver,   GenerateChimeClip(295.0f,  0.22f,  1.55f,  0.95f, 0.65f));
	CachedClips.Add(EFrontierSfxCue::ShotWinchester, GenerateChimeClip(215.0f,  0.29f,  1.40f,  1.00f, 0.65f));
	CachedClips.Add(EFrontierSfxCue::ShotShotgun,    GenerateChimeClip(96.0f,   0.42f,  1.35f,  1.45f, 0.70f));
	CachedClips.Add(EFrontierSfxCue::ShotGatling,    GenerateChimeClip(355.0f,  0.095f, 1.30f,  0.88f, 0.58f));
	CachedClips.Add(EFrontierSfxCue::ShotRailRifle,  GenerateChimeClip(960.0f,  0.36f,  1.72f,  0.52f, 0.66f));
	CachedClips.Add(EFrontierSfxCue::HeadshotCrit,   GenerateHeadshotDingClip(0.84f));
	CachedClips.Add(EFrontierSfxCue::EnemyDeath,     GenerateKillConfirmClip(0.76f));
	CachedClips.Add(EFrontierSfxCue::PlayerHit,      GeneratePlayerHurtClip(0.74f));
	CachedClips.Add(EFrontierSfxCue::ShieldBreak,    GenerateShieldBreakClip(0.78f));
	CachedClips.Add(EFrontierSfxCue::ShieldRecharge, GenerateChordClip(523.2f,  659.3f,  784.0f,  0.32f, -0.32f, 0.02f, 0.56f));
	CachedClips.Add(EFrontierSfxCue::EmptyClick,     GenerateChimeClip(1460.0f, 0.048f, 0.35f,  0.45f, 0.50f));
	CachedClips.Add(EFrontierSfxCue::WaveFanfare,    GenerateChordClip(293.7f,  370.0f,  440.0f,  0.58f, -0.14f, 0.04f, 0.60f));
	CachedClips.Add(EFrontierSfxCue::PickupHeal,     GenerateChordClip(659.3f,  880.0f,  1318.5f, 0.30f, -0.24f, 0.02f, 0.56f));
	CachedClips.Add(EFrontierSfxCue::PickupCoin,     GenerateChordClip(1760.0f, 2349.3f, 3136.0f, 0.24f, -0.05f, 0.06f, 0.58f));
	CachedClips.Add(EFrontierSfxCue::BossSlam,       GenerateChordClip(64.0f,   128.0f,  196.0f,  0.62f,  0.65f, 1.25f, 0.72f));
	CachedClips.Add(EFrontierSfxCue::ShrineVictory,  GenerateChordClip(392.0f,  493.9f,  587.3f,  0.74f, -0.18f, 0.03f, 0.64f));

	// 2. Synthesize authentic Western boot footsteps, landings & sand slides (from footfalls.ts)
	FootstepVariations.Reset();
	for (int32 V = 0; V < 4; ++V)
	{
		// Blend desert sand & packed plaza stone across stride variations
		FootstepVariations.Add(GenerateFootfallClip((V % 3 == 2) ? 2 : 0, 0, V, 0.36f));
	}
	FootLandVariations.Reset();
	for (int32 V = 0; V < 2; ++V)
	{
		FootLandVariations.Add(GenerateFootfallClip(0, 1, V, 0.54f));
	}
	CachedClips.Add(EFrontierSfxCue::Footstep, FootstepVariations[0]);
	CachedClips.Add(EFrontierSfxCue::FootLand, FootLandVariations[0]);
	CachedClips.Add(EFrontierSfxCue::Slide,    GenerateFootfallClip(0, 3, 1, 0.56f));

	// Fallback defaults for extended cues before overriding with real bank
	CachedClips.Add(EFrontierSfxCue::AwmBolt,            GenerateChimeClip(620.0f, 0.22f, 0.65f, 0.60f, 0.62f));
	CachedClips.Add(EFrontierSfxCue::ReloadRifle,        GenerateChimeClip(540.0f, 0.24f, 0.75f, 0.65f, 0.64f));
	CachedClips.Add(EFrontierSfxCue::ReloadPistol,       GenerateChimeClip(760.0f, 0.20f, 0.60f, 0.58f, 0.64f));
	CachedClips.Add(EFrontierSfxCue::SlashHeavy,         GenerateChimeClip(680.0f, 0.20f, 1.65f, 0.75f, 0.72f));
	CachedClips.Add(EFrontierSfxCue::KnifeDrawButterfly, GenerateChimeClip(1420.0f, 0.14f, -0.25f, 0.35f, 0.66f));
	CachedClips.Add(EFrontierSfxCue::KnifeDrawKarambit,  GenerateChimeClip(1580.0f, 0.15f, -0.30f, 0.35f, 0.66f));
	CachedClips.Add(EFrontierSfxCue::KnifeDrawKatana,    GenerateChimeClip(1220.0f, 0.24f, -0.18f, 0.30f, 0.68f));
	CachedClips.Add(EFrontierSfxCue::KnifeDrawKunai,     GenerateChimeClip(1760.0f, 0.14f, -0.32f, 0.35f, 0.66f));
	CachedClips.Add(EFrontierSfxCue::KnifeDrawPhase,     GenerateChimeClip(1920.0f, 0.20f, -0.20f, 0.22f, 0.66f));
	CachedClips.Add(EFrontierSfxCue::KnifeDrawScythe,    GenerateChimeClip(840.0f,  0.26f,  0.25f, 0.40f, 0.70f));
	CachedClips.Add(EFrontierSfxCue::KnifeInspect,       GenerateChimeClip(1680.0f, 0.22f, -0.12f, 0.25f, 0.56f));
	CachedClips.Add(EFrontierSfxCue::C4Click,            GenerateChimeClip(1620.0f, 0.08f,  0.35f, 0.45f, 0.64f));
	CachedClips.Add(EFrontierSfxCue::VoiceJet,           GenerateChordClip(440.0f, 554.0f, 659.0f, 0.18f, -0.15f, 0.05f, 0.35f));
	CachedClips.Add(EFrontierSfxCue::VoiceKill,          GenerateChordClip(523.0f, 659.0f, 784.0f, 0.18f, -0.10f, 0.05f, 0.35f));
	CachedClips.Add(EFrontierSfxCue::VoiceWipe,          GenerateChordClip(392.0f, 523.0f, 659.0f, 0.28f, -0.12f, 0.05f, 0.35f));

	// 3. Load and layer all 29 real-recorded CC0 + Jiahao voice clips from FrontierSfxBank.bin
	TMap<FName, TArray<float>> RawClips;
	int32 BankRate = 32000;
	if (LoadRealAudioBank(RawClips, BankRate))
	{
		bRealBankLoaded = true;
		LoadedRealClipCount = RawClips.Num();

		// Firearms (all 7 weapons — authentic multi-mic CC0 firearm reports)
		if (RawClips.Contains(TEXT("awm_shot")))
		{
			CachedClips.Add(EFrontierSfxCue::Shot, BuildLayeredMix(RawClips, BankRate, {
				{ TEXT("awm_shot"), 0.0f, 1.00f, 1.00f, 0.0f },
			}, 0.96f, 0.16f));
		}
		if (RawClips.Contains(TEXT("awm_bolt")))
		{
			CachedClips.Add(EFrontierSfxCue::AwmBolt, BuildLayeredMix(RawClips, BankRate, {
				{ TEXT("awm_bolt"), 0.0f, 0.92f, 1.00f, 0.0f },
			}, 0.80f, 0.10f));
		}
		if (RawClips.Contains(TEXT("gun_sidearm")))
		{
			CachedClips.Add(EFrontierSfxCue::ShotRevolver, BuildLayeredMix(RawClips, BankRate, {
				{ TEXT("gun_sidearm"), 0.0f, 1.00f, 1.00f, 0.0f },
			}, 0.90f, 0.15f));
		}
		if (RawClips.Contains(TEXT("gun_carbine")))
		{
			CachedClips.Add(EFrontierSfxCue::ShotWinchester, BuildLayeredMix(RawClips, BankRate, {
				{ TEXT("gun_carbine"), 0.0f, 0.98f, 0.94f, 0.0f },
			}, 0.90f, 0.16f));
		}
		if (RawClips.Contains(TEXT("gun_scatter")))
		{
			CachedClips.Add(EFrontierSfxCue::ShotShotgun, BuildLayeredMix(RawClips, BankRate, {
				{ TEXT("gun_scatter"), 0.0f, 1.00f, 0.96f, 0.0f },
			}, 0.95f, 0.18f));
		}
		if (RawClips.Contains(TEXT("gun_twin")))
		{
			CachedClips.Add(EFrontierSfxCue::ShotGatling, BuildLayeredMix(RawClips, BankRate, {
				{ TEXT("gun_twin"), 0.0f, 0.94f, 1.03f, 0.0f },
			}, 0.72f, 0.08f));
		}
		if (RawClips.Contains(TEXT("gun_rail")))
		{
			CachedClips.Add(EFrontierSfxCue::ShotRailRifle, BuildLayeredMix(RawClips, BankRate, {
				{ TEXT("gun_rail"), 0.0f, 0.98f, 1.00f, 0.0f },
			}, 0.92f, 0.20f, /*bAddElectromagneticCrack=*/true));
		}

		// Mechanical Reloads & Weapon Handling
		if (RawClips.Contains(TEXT("reload_rifle")))
		{
			FFrontierPcmClip RifleReload = BuildLayeredMix(RawClips, BankRate, {
				{ TEXT("knife_latch"),  0.000f, 0.34f, 0.92f, 0.0f },
				{ TEXT("reload_rifle"), 0.120f, 0.92f, 1.00f, 0.0f },
			}, 0.80f, 0.12f);
			CachedClips.Add(EFrontierSfxCue::ReloadRifle, RifleReload);
			CachedClips.Add(EFrontierSfxCue::Load, RifleReload);
		}
		if (RawClips.Contains(TEXT("reload_pistol")))
		{
			CachedClips.Add(EFrontierSfxCue::ReloadPistol, BuildLayeredMix(RawClips, BankRate, {
				{ TEXT("knife_latch"),   0.000f, 0.30f, 1.12f, 0.0f },
				{ TEXT("reload_pistol"), 0.075f, 0.94f, 1.00f, 0.0f },
			}, 0.80f, 0.12f));
		}
		if (RawClips.Contains(TEXT("tac_tail_switch")) && RawClips.Contains(TEXT("knife_latch")))
		{
			CachedClips.Add(EFrontierSfxCue::Switch, BuildLayeredMix(RawClips, BankRate, {
				{ TEXT("tac_tail_switch"), 0.000f, 0.56f, 1.12f, 0.0f },
				{ TEXT("knife_latch"),     0.028f, 0.36f, 1.24f, 0.0f },
			}, 0.62f, 0.08f));
		}
		if (RawClips.Contains(TEXT("tac_clacker_click")))
		{
			CachedClips.Add(EFrontierSfxCue::EmptyClick, BuildLayeredMix(RawClips, BankRate, {
				{ TEXT("tac_clacker_click"), 0.000f, 0.78f, 1.38f, 0.0f },
			}, 0.64f, 0.04f));
		}

		// Tactical C4 Clacker & Concussive Blast + Masonry Debris
		if (RawClips.Contains(TEXT("tac_clacker_click")) && RawClips.Contains(TEXT("tac_tail_switch")))
		{
			CachedClips.Add(EFrontierSfxCue::C4Click, BuildLayeredMix(RawClips, BankRate, {
				{ TEXT("tac_clacker_click"), 0.000f, 0.88f, 1.04f, 0.0f },
				{ TEXT("tac_tail_switch"),   0.014f, 0.38f, 1.42f, 0.0f },
			}, 0.78f, 0.06f));
		}
		if (RawClips.Contains(TEXT("tac_blast_punch")) && RawClips.Contains(TEXT("tac_blast_debris")))
		{
			CachedClips.Add(EFrontierSfxCue::Explode, BuildLayeredMix(RawClips, BankRate, {
				{ TEXT("tac_clacker_click"), 0.000f, 0.32f, 1.04f, 0.0f },
				{ TEXT("tac_blast_punch"),   0.010f, 1.00f, 0.96f, 0.0f },
				{ TEXT("tac_blast_debris"),  0.090f, 0.58f, 0.94f, 420.0f },
			}, 0.96f, 0.24f));
		}

		// Grapple & JumpPad real mechanical + whoosh punch
		if (RawClips.Contains(TEXT("tac_mag_clamp")) && RawClips.Contains(TEXT("tac_throw_whoosh")))
		{
			CachedClips.Add(EFrontierSfxCue::Grapple, BuildLayeredMix(RawClips, BankRate, {
				{ TEXT("tac_throw_whoosh"), 0.000f, 0.70f, 1.18f, 0.0f },
				{ TEXT("tac_mag_clamp"),    0.045f, 0.78f, 1.14f, 0.0f },
			}, 0.76f, 0.14f));
			CachedClips.Add(EFrontierSfxCue::Launch, BuildLayeredMix(RawClips, BankRate, {
				{ TEXT("tac_throw_whoosh"), 0.000f, 0.86f, 0.86f, 0.0f },
				{ TEXT("tac_blast_punch"),  0.000f, 0.32f, 1.38f, 0.0f },
			}, 0.78f, 0.14f));
		}

		// All 6 Knife Skin Signature Cold-Steel Draw Foley (exact match to soundSynth.ts lines 1774-1791)
		if (RawClips.Contains(TEXT("knife_clack")) && RawClips.Contains(TEXT("knife_latch")))
		{
			CachedClips.Add(EFrontierSfxCue::KnifeDrawButterfly, BuildLayeredMix(RawClips, BankRate, {
				{ TEXT("knife_clack"), 0.000f, 0.74f, 1.04f, 0.0f },
				{ TEXT("knife_latch"), 0.055f, 0.70f, 1.08f, 0.0f },
			}, 0.84f, 0.16f));
		}
		if (RawClips.Contains(TEXT("knife_draw_steel")) && RawClips.Contains(TEXT("knife_latch")))
		{
			CachedClips.Add(EFrontierSfxCue::KnifeDrawKarambit, BuildLayeredMix(RawClips, BankRate, {
				{ TEXT("knife_draw_steel"), 0.000f, 0.78f, 1.10f, 0.0f },
				{ TEXT("knife_latch"),      0.060f, 0.48f, 1.15f, 0.0f },
			}, 0.84f, 0.16f));
		}
		if (RawClips.Contains(TEXT("knife_latch")) && RawClips.Contains(TEXT("knife_unsheathe")))
		{
			CachedClips.Add(EFrontierSfxCue::KnifeDrawKatana, BuildLayeredMix(RawClips, BankRate, {
				{ TEXT("knife_latch"),     0.000f, 0.44f, 0.84f, 0.0f },
				{ TEXT("knife_unsheathe"), 0.012f, 0.88f, 0.98f, 0.0f },
			}, 0.86f, 0.22f));
		}
		if (RawClips.Contains(TEXT("knife_draw_steel")) && RawClips.Contains(TEXT("knife_blade_zing")))
		{
			CachedClips.Add(EFrontierSfxCue::KnifeDrawPhase, BuildLayeredMix(RawClips, BankRate, {
				{ TEXT("knife_draw_steel"), 0.000f, 0.66f, 1.14f, 0.0f },
				{ TEXT("knife_blade_zing"), 0.015f, 0.62f, 1.16f, 0.0f },
			}, 0.84f, 0.20f));
		}
		if (RawClips.Contains(TEXT("knife_draw_steel")) && RawClips.Contains(TEXT("knife_clack")))
		{
			CachedClips.Add(EFrontierSfxCue::KnifeDrawKunai, BuildLayeredMix(RawClips, BankRate, {
				{ TEXT("knife_draw_steel"), 0.000f, 0.76f, 1.20f, 0.0f },
				{ TEXT("knife_clack"),      0.045f, 0.56f, 1.24f, 0.0f },
			}, 0.84f, 0.15f));
		}
		if (RawClips.Contains(TEXT("knife_unsheathe")))
		{
			CachedClips.Add(EFrontierSfxCue::KnifeDrawScythe, BuildLayeredMix(RawClips, BankRate, {
				{ TEXT("knife_unsheathe"), 0.000f, 0.88f, 0.76f, 0.0f },
			}, 0.88f, 0.22f));
		}

		// Real Cold-Steel Knife Light & Heavy Slash + Inspect Shimmer (soundSynth.ts lines 2028-2036)
		if (RawClips.Contains(TEXT("knife_swish_fast")) && RawClips.Contains(TEXT("knife_slice")))
		{
			CachedClips.Add(EFrontierSfxCue::Slash, BuildLayeredMix(RawClips, BankRate, {
				{ TEXT("knife_swish_fast"), 0.000f, 0.72f, 1.08f, 0.0f },
				{ TEXT("knife_slice"),      0.004f, 0.76f, 1.04f, 0.0f },
			}, 0.84f, 0.16f));
		}
		if (RawClips.Contains(TEXT("knife_swish_heavy")) && RawClips.Contains(TEXT("knife_slice")) && RawClips.Contains(TEXT("knife_blade_zing")))
		{
			CachedClips.Add(EFrontierSfxCue::SlashHeavy, BuildLayeredMix(RawClips, BankRate, {
				{ TEXT("knife_swish_heavy"), 0.000f, 0.88f, 0.82f, 0.0f },
				{ TEXT("knife_slice"),       0.008f, 0.78f, 0.86f, 0.0f },
				{ TEXT("knife_blade_zing"),  0.015f, 0.42f, 0.90f, 0.0f },
			}, 0.90f, 0.20f));
		}
		if (RawClips.Contains(TEXT("knife_steel_ring")) && RawClips.Contains(TEXT("knife_clack")))
		{
			CachedClips.Add(EFrontierSfxCue::KnifeInspect, BuildLayeredMix(RawClips, BankRate, {
				{ TEXT("knife_clack"),      0.000f, 0.50f, 1.12f, 0.0f },
				{ TEXT("knife_steel_ring"), 0.035f, 0.52f, 1.06f, 0.0f },
			}, 0.76f, 0.20f));
		}

		// Jiahao Heavy-Radio Cantonese Voice Lines (boosted ~1.65x so radio voice cuts clearly over combat SFX)
		if (RawClips.Contains(TEXT("voice_jet")))
		{
			CachedClips.Add(EFrontierSfxCue::VoiceJet, BuildLayeredMix(RawClips, BankRate, {
				{ TEXT("voice_jet"), 0.0f, 1.65f, 1.00f, 0.0f },
			}, 0.86f, 0.0f));
		}
		if (RawClips.Contains(TEXT("voice_kill")))
		{
			CachedClips.Add(EFrontierSfxCue::VoiceKill, BuildLayeredMix(RawClips, BankRate, {
				{ TEXT("voice_kill"), 0.0f, 1.65f, 1.00f, 0.0f },
			}, 0.86f, 0.0f));
		}
		if (RawClips.Contains(TEXT("voice_wipe")))
		{
			CachedClips.Add(EFrontierSfxCue::VoiceWipe, BuildLayeredMix(RawClips, BankRate, {
				{ TEXT("voice_wipe"), 0.0f, 1.68f, 1.00f, 0.0f },
			}, 0.90f, 0.0f));
		}
	}
}

UAudioComponent* UFrontierAudioSynth::PlayClipInternal(
	UObject* WorldContext,
	const FFrontierPcmClip& Clip,
	float VolumeScale,
	float PitchMultiplier)
{
	if (!WorldContext || FApp::IsUnattended() || Clip.Bytes.Num() == 0)
	{
		return nullptr;
	}

	USoundWaveProcedural* Wave = NewObject<USoundWaveProcedural>(GetTransientPackage());
	if (!Wave)
	{
		return nullptr;
	}

	Wave->SetSampleRate(Clip.SampleRate);
	Wave->NumChannels = 1;
	Wave->Duration = static_cast<float>(Clip.Bytes.Num() / 2) / static_cast<float>(Clip.SampleRate);
	Wave->SoundGroup = SOUNDGROUP_Effects;
	Wave->bLooping = false;
	Wave->QueueAudio(Clip.Bytes.GetData(), Clip.Bytes.Num());

	const float FinalVol = FMath::Clamp(Clip.Volume * VolumeScale, 0.02f, 1.25f);
	const float FinalPitch = FMath::Clamp(PitchMultiplier, 0.55f, 1.85f);
	return UGameplayStatics::SpawnSound2D(WorldContext, Wave, FinalVol, FinalPitch, 0.0f, nullptr, false, true);
}

void UFrontierAudioSynth::StopKnifeDrawAudio()
{
	if (UAudioComponent* Prev = ActiveKnifeDrawComp.Get())
	{
		if (Prev->IsPlaying())
		{
			Prev->FadeOut(0.032f, 0.0f);
		}
	}
	ActiveKnifeDrawComp.Reset();
}

void UFrontierAudioSynth::StopBoltAudio()
{
	if (UAudioComponent* Prev = ActiveBoltComp.Get())
	{
		if (Prev->IsPlaying())
		{
			Prev->FadeOut(0.035f, 0.0f);
		}
	}
	ActiveBoltComp.Reset();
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

	const FFrontierPcmClip* Clip = CachedClips.Find(Cue);
	if (!Clip || Clip->Bytes.Num() == 0)
	{
		return;
	}

	// Rapid-hit admission gate (36ms, matching soundSynth.ts admit('hit', 0.036)); HeadshotCrit & HitMelee always pass
	if (Cue == EFrontierSfxCue::Hit || Cue == EFrontierSfxCue::HitArmor)
	{
		const double NowSec = FPlatformTime::Seconds();
		if ((NowSec - LastHitCueTimeSec) < 0.036)
		{
			return;
		}
		LastHitCueTimeSec = NowSec;
	}
	else if (Cue == EFrontierSfxCue::HeadshotCrit || Cue == EFrontierSfxCue::HitMelee)
	{
		LastHitCueTimeSec = FPlatformTime::Seconds();
	}

	// Deterministic +/-3% pitch micro-variation for organic rapid-fire & foley feel
	PitchSeed = PitchSeed * 1664525u + 1013904223u;
	const float UnitRand = static_cast<float>((PitchSeed >> 16) & 0xFFFF) / 65535.0f;
	float PitchJitter = 0.97f + 0.06f * UnitRand;
	float VolScale = 1.0f;

	// Rapid-fire density ducking (matching FrontierVoices density limiter for Gatling / spam fire)
	if (Cue == EFrontierSfxCue::ShotGatling || Cue == EFrontierSfxCue::ShotRevolver || Cue == EFrontierSfxCue::ShotWinchester)
	{
		const double NowSec = FPlatformTime::Seconds();
		const float Elapsed = static_cast<float>(NowSec - LastRapidFireTimeSec);
		LastRapidFireTimeSec = NowSec;
		RapidFireDensity = FMath::Clamp(RapidFireDensity * FMath::Exp(-Elapsed * 7.0f) + FMath::Max(0.0f, 0.52f - Elapsed * 2.4f), 0.0f, 1.0f);
		VolScale = 1.0f - RapidFireDensity * 0.24f;
	}

	// Cancel overlapping knife draw foley cleanly if attacking or switching away
	if (Cue == EFrontierSfxCue::Slash || Cue == EFrontierSfxCue::SlashHeavy || Cue == EFrontierSfxCue::Switch)
	{
		StopKnifeDrawAudio();
	}

	// Cancel prior bolt rack if firing/switching
	if (Cue == EFrontierSfxCue::Switch || Cue == EFrontierSfxCue::Shot)
	{
		StopBoltAudio();
	}

	// Keep voice lines natural pitch
	if (Cue == EFrontierSfxCue::VoiceJet || Cue == EFrontierSfxCue::VoiceKill || Cue == EFrontierSfxCue::VoiceWipe)
	{
		PitchJitter = 1.0f;
	}

	UAudioComponent* Spawned = PlayClipInternal(WorldContext, *Clip, VolScale, PitchJitter);
	if (Cue == EFrontierSfxCue::AwmBolt)
	{
		StopBoltAudio();
		ActiveBoltComp = Spawned;
	}
	else if (Cue == EFrontierSfxCue::KnifeDrawButterfly ||
		Cue == EFrontierSfxCue::KnifeDrawKarambit ||
		Cue == EFrontierSfxCue::KnifeDrawKatana ||
		Cue == EFrontierSfxCue::KnifeDrawKunai ||
		Cue == EFrontierSfxCue::KnifeDrawPhase ||
		Cue == EFrontierSfxCue::KnifeDrawScythe)
	{
		StopKnifeDrawAudio();
		ActiveKnifeDrawComp = Spawned;
	}
}

void UFrontierAudioSynth::PlayKnifeDrawCue(UObject* WorldContext, EFrontierKnifeSkinId SkinId, int32 Variant, bool bMuted)
{
	if (!bInitialized)
	{
		Initialize();
	}

	EFrontierSfxCue Cue = EFrontierSfxCue::KnifeDrawButterfly;
	switch (SkinId)
	{
	case EFrontierKnifeSkinId::Karambit: Cue = EFrontierSfxCue::KnifeDrawKarambit; break;
	case EFrontierKnifeSkinId::Katana:   Cue = EFrontierSfxCue::KnifeDrawKatana; break;
	case EFrontierKnifeSkinId::Kunai:    Cue = EFrontierSfxCue::KnifeDrawKunai; break;
	case EFrontierKnifeSkinId::Phase:    Cue = EFrontierSfxCue::KnifeDrawPhase; break;
	case EFrontierKnifeSkinId::Scythe:   Cue = EFrontierSfxCue::KnifeDrawScythe; break;
	case EFrontierKnifeSkinId::Butterfly:
	default:                             Cue = EFrontierSfxCue::KnifeDrawButterfly; break;
	}

	if (!bMuted)
	{
		LastCueRequested = Cue;
	}
	if (bMuted || !WorldContext || FApp::IsUnattended())
	{
		return;
	}

	StopKnifeDrawAudio();
	StopBoltAudio();

	const FFrontierPcmClip* Clip = CachedClips.Find(Cue);
	if (!Clip || Clip->Bytes.Num() == 0)
	{
		return;
	}

	// Exact soundSynth.ts line 1763 variant mirror pitch shift (variant=1 -> 1.04x, variant=0 -> 0.985x)
	const float VariantPitch = (Variant == 1) ? 1.04f : 0.985f;
	ActiveKnifeDrawComp = PlayClipInternal(WorldContext, *Clip, 1.0f, VariantPitch);
}

void UFrontierAudioSynth::PlayFootstepCue(UObject* WorldContext, bool bSprinting, bool bCrouching, bool bMuted)
{
	if (!bInitialized)
	{
		Initialize();
	}
	if (!bMuted)
	{
		++FootstepPlayedCount;
	}
	if (bMuted || !WorldContext || FApp::IsUnattended() || FootstepVariations.Num() == 0)
	{
		return;
	}

	const FFrontierPcmClip& Clip = FootstepVariations[FootstepCycle % FootstepVariations.Num()];
	FootstepCycle = (FootstepCycle + 1) % FootstepVariations.Num();

	const float VolScale = bCrouching ? 0.55f : (bSprinting ? 1.18f : 0.92f);
	PitchSeed = PitchSeed * 1664525u + 1013904223u;
	const float UnitRand = static_cast<float>((PitchSeed >> 16) & 0xFFFF) / 65535.0f;
	const float Pitch = (bSprinting ? 1.03f : 0.98f) + (UnitRand - 0.5f) * 0.08f;
	PlayClipInternal(WorldContext, Clip, VolScale, Pitch);
}

void UFrontierAudioSynth::PlayJiahaoVoice(UObject* WorldContext, EFrontierSfxCue VoiceCue, bool bMuted)
{
	if (!bInitialized)
	{
		Initialize();
	}
	if (VoiceCue != EFrontierSfxCue::VoiceJet && VoiceCue != EFrontierSfxCue::VoiceKill && VoiceCue != EFrontierSfxCue::VoiceWipe)
	{
		return;
	}

	const double NowSec = FPlatformTime::Seconds();
	const bool bIsWipe = (VoiceCue == EFrontierSfxCue::VoiceWipe);
	const double MinCooldown = bIsWipe ? 1.0 : 4.2;
	if (!bIsWipe && (NowSec - LastVoiceTimeSec) < MinCooldown)
	{
		return;
	}

	if (!bMuted)
	{
		LastCueRequested = VoiceCue;
		LastVoiceTimeSec = NowSec;
	}
	if (bMuted || !WorldContext || FApp::IsUnattended())
	{
		return;
	}

	// Never double-talk: cleanly stop any currently playing Jiahao radio line first
	if (UAudioComponent* Prev = ActiveVoiceComp.Get())
	{
		if (Prev->IsPlaying())
		{
			Prev->Stop();
		}
	}

	const FFrontierPcmClip* Clip = CachedClips.Find(VoiceCue);
	if (!Clip || Clip->Bytes.Num() == 0)
	{
		return;
	}
	ActiveVoiceComp = PlayClipInternal(WorldContext, *Clip, 1.0f, 1.0f);
}

float UFrontierAudioSynth::GetCueDurationSec(EFrontierSfxCue Cue) const
{
	if (const FFrontierPcmClip* Clip = CachedClips.Find(Cue))
	{
		if (Clip->SampleRate > 0 && Clip->Bytes.Num() > 0)
		{
			return static_cast<float>(Clip->Bytes.Num() / 2) / static_cast<float>(Clip->SampleRate);
		}
	}
	return 0.0f;
}
