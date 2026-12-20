#include "FrontierEnemyActor.h"
#include "Frontier.h"
#include "FrontierCombatVfx.h"

#include "Components/PointLightComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"

namespace FrontierEnemyCatalog
{
	struct FHumanoidGaitProfile
	{
		float StrideCm = 104.0f;
		float LiftCm = 13.4f;
		float ShiftCm = 3.4f;
		float LeanRad = 0.095f;
		float BreathFreq = 1.60f;
		float KickAmp = 0.09f;
		float ShoulderSwing = 0.14f;
		bool bFreeArms = false;
	};

	static const FHumanoidGaitProfile& GetGaitProfile(EFrontierEnemyKind Kind)
	{
		// Exact cm-scaled port of E:\kong\kairos-fps-western\src\engine\westernHumanoidMotion.ts profiles
		static const FHumanoidGaitProfile BossProf      = { 176.0f, 20.0f, 7.0f, 0.045f, 1.28f, 0.110f, 0.130f, false };
		static const FHumanoidGaitProfile ReaperProf    = { 142.0f, 17.0f, 5.5f, 0.105f, 1.55f, 0.080f, 0.210f, false };
		static const FHumanoidGaitProfile JuggProf      = { 148.0f, 19.0f, 8.0f, 0.086f, 1.10f, 0.065f, 0.130f, true  };
		static const FHumanoidGaitProfile PrismProf     = { 119.0f, 14.0f, 4.4f, 0.038f, 1.50f, 0.100f, 0.110f, false };
		static const FHumanoidGaitProfile BastionProf   = { 134.0f, 17.0f, 6.5f, 0.056f, 1.18f, 0.075f, 0.120f, true  };
		static const FHumanoidGaitProfile GoblinProf    = {  81.0f, 11.0f, 4.1f, 0.102f, 1.62f, 0.000f, 0.160f, true  };
		static const FHumanoidGaitProfile LoaderProf    = { 118.0f, 14.5f, 4.2f, 0.055f, 1.20f, 0.064f, 0.078f, true  };
		static const FHumanoidGaitProfile RaiderProf    = { 104.0f, 13.4f, 3.4f, 0.095f, 1.83f, 0.107f, 0.145f, false };
		static const FHumanoidGaitProfile TrooperProf   = {  88.0f,  9.8f, 2.6f, 0.055f, 1.52f, 0.068f, 0.103f, false };
		static const FHumanoidGaitProfile StalkerProf   = { 116.0f, 10.9f, 2.2f, 0.078f, 1.31f, 0.136f, 0.122f, false };

		switch (Kind)
		{
		case EFrontierEnemyKind::Boss:       return BossProf;
		case EFrontierEnemyKind::Reaper:     return ReaperProf;
		case EFrontierEnemyKind::Juggernaut: return JuggProf;
		case EFrontierEnemyKind::Prism:      return PrismProf;
		case EFrontierEnemyKind::Bastion:    return BastionProf;
		case EFrontierEnemyKind::Goblin:     return GoblinProf;
		case EFrontierEnemyKind::Loader:     return LoaderProf;
		case EFrontierEnemyKind::Trooper:    return TrooperProf;
		case EFrontierEnemyKind::Stalker:    return StalkerProf;
		case EFrontierEnemyKind::Raider:
		default:                             return RaiderProf;
		}
	}

	FORCEINLINE float WrapAngleRad(float Delta)
	{
		return Delta - (2.0f * PI) * FMath::RoundToFloat(Delta / (2.0f * PI));
	}

	FORCEINLINE float FollowHeadingRad(float Current, float Target, float Response, float MaxSpeed, float Dt)
	{
		const float Alpha = 1.0f - FMath::Exp(-Response * Dt);
		const float Step = WrapAngleRad(Target - Current) * Alpha;
		return Current + FMath::Clamp(Step, -MaxSpeed * Dt, MaxSpeed * Dt);
	}

	// UE ComponentSpace for all 11 imported humanoid rigs: +X = Left, +Y = Forward, +Z = Up.
	// YawLeft > 0 turns nose (+Y) toward Left (+X); PitchFwd > 0 tilts Up (+Z) toward Forward (+Y);
	// RollRight > 0 tilts Up (+Z) toward Right (-X). Matches mat4SetTRSUniformInto(Ry*Rx*Rz).
	FORCEINLINE FQuat MakeGaitQuat(float YawLeftRad, float PitchFwdRad, float RollRightRad)
	{
		const FQuat QY(FVector(0.0f, 0.0f, 1.0f), -YawLeftRad);
		const FQuat QP(FVector(1.0f, 0.0f, 0.0f), -PitchFwdRad);
		const FQuat QR(FVector(0.0f, 1.0f, 0.0f), -RollRightRad);
		return (QY * QP * QR).GetNormalized();
	}

	// Bind-to-posed delta transform rotating about BindPivot and translating by Offset
	FORCEINLINE FTransform MakePivotDelta(const FVector& BindPivot, const FQuat& Rot, const FVector& Offset = FVector::ZeroVector)
	{
		const FVector T = (BindPivot + Offset) - Rot.RotateVector(BindPivot);
		return FTransform(Rot, T, FVector::OneVector);
	}

	// Shortest-arc delta transform aligning segment BindA->BindB onto PosedA->PosedB with zero joint gap
	FORCEINLINE FTransform MakeAlignSegmentDelta(const FVector& BindA, const FVector& BindB, const FVector& PosedA, const FVector& PosedB)
	{
		const FVector RestDir = (BindB - BindA).GetSafeNormal();
		const FVector TargetDir = (PosedB - PosedA).GetSafeNormal();
		FQuat Q = FQuat::Identity;
		if (!RestDir.IsNearlyZero() && !TargetDir.IsNearlyZero())
		{
			Q = FQuat::FindBetweenNormals(RestDir, TargetDir);
		}
		const FVector T = PosedA - Q.RotateVector(BindA);
		return FTransform(Q, T, FVector::OneVector);
	}

	// Analytical 2-bone law-of-cosines IK solver in ComponentSpace
	static void SolveTwoBoneIk(
		const FVector& BindOrigin,
		const FVector& BindMid,
		const FVector& BindTip,
		float L1,
		float L2,
		const FVector& PosedOrigin,
		FVector& InOutTarget,
		const FVector& PoleDir,
		FVector& OutPosedMid,
		FTransform& OutProximalDelta,
		FTransform& OutDistalDelta)
	{
		const FVector Diff = InOutTarget - PosedOrigin;
		const float Dist = FMath::Max(1e-3f, Diff.Size());
		const FVector U = Diff / Dist;
		const float Reach = FMath::Clamp(Dist, FMath::Abs(L1 - L2) + 0.1f, L1 + L2 - 0.1f);
		const float Along = (L1 * L1 - L2 * L2 + Reach * Reach) / (2.0f * Reach);
		const float Bend = FMath::Sqrt(FMath::Max(0.0f, L1 * L1 - Along * Along));

		FVector BendDir = PoleDir - U * FVector::DotProduct(PoleDir, U);
		if (BendDir.SizeSquared() < 1e-6f)
		{
			BendDir = FVector(0.0f, 1.0f, 0.0f) - U * U.Y;
		}
		BendDir.Normalize();

		OutPosedMid = PosedOrigin + U * Along + BendDir * Bend;
		InOutTarget = PosedOrigin + U * Reach;
		OutProximalDelta = MakeAlignSegmentDelta(BindOrigin, BindMid, PosedOrigin, OutPosedMid);
		OutDistalDelta = MakeAlignSegmentDelta(BindMid, BindTip, OutPosedMid, InOutTarget);
	}

	static const FFrontierEnemySpec Specs[15] = {
		// 9x 16-bone V2 Humanoids
		{
			EFrontierEnemyKind::Goblin, EFrontierEnemyRig::Humanoid16,
			TEXT("goblin"), TEXT("矿坑哥布林"),
			TEXT("/Game/Frontier/Models/Enemies/goblin/SkeletalMeshes/goblin.goblin"),
			false, false, 100.0f, 390.0f, 320.0f, 56.0f, 165.0f, 32.0f, 1.0f
		},
		{
			EFrontierEnemyKind::Loader, EFrontierEnemyRig::Humanoid16,
			TEXT("loader"), TEXT("蒸汽装卸机甲"),
			TEXT("/Game/Frontier/Models/Enemies/loader/SkeletalMeshes/loader.loader"),
			false, false, 220.0f, 250.0f, 520.0f, 84.0f, 245.0f, 38.0f, 1.0f
		},
		{
			EFrontierEnemyKind::Raider, EFrontierEnemyRig::Humanoid16,
			TEXT("raider"), TEXT("荒野掠夺者"),
			TEXT("/Game/Frontier/Models/Enemies/raider/SkeletalMeshes/raider.raider"),
			false, false, 110.0f, 355.0f, 440.0f, 58.0f, 188.0f, 30.0f, 1.0f
		},
		{
			EFrontierEnemyKind::Trooper, EFrontierEnemyRig::Humanoid16,
			TEXT("trooper"), TEXT("发条步兵"),
			TEXT("/Game/Frontier/Models/Enemies/trooper/SkeletalMeshes/trooper.trooper"),
			false, false, 130.0f, 310.0f, 560.0f, 56.0f, 198.0f, 30.0f, 1.0f
		},
		{
			EFrontierEnemyKind::Stalker, EFrontierEnemyRig::Humanoid16,
			TEXT("stalker"), TEXT("沙影潜行者"),
			TEXT("/Game/Frontier/Models/Enemies/stalker/SkeletalMeshes/stalker.stalker"),
			false, false, 115.0f, 420.0f, 340.0f, 56.0f, 195.0f, 30.0f, 1.0f
		},
		{
			EFrontierEnemyKind::Weaver, EFrontierEnemyRig::Humanoid16,
			TEXT("weaver"), TEXT("脉冲编织者"),
			TEXT("/Game/Frontier/Models/Enemies/weaver/SkeletalMeshes/weaver.weaver"),
			false, false, 135.0f, 320.0f, 640.0f, 58.0f, 202.0f, 32.0f, 1.0f
		},
		{
			EFrontierEnemyKind::Reaper, EFrontierEnemyRig::Humanoid16,
			TEXT("reaper"), TEXT("铜刃收割者"),
			TEXT("/Game/Frontier/Models/Enemies/reaper/SkeletalMeshes/reaper.reaper"),
			false, false, 210.0f, 340.0f, 420.0f, 88.0f, 275.0f, 38.0f, 1.0f
		},
		{
			EFrontierEnemyKind::Juggernaut, EFrontierEnemyRig::Humanoid16,
			TEXT("juggernaut"), TEXT("重装巨像"),
			TEXT("/Game/Frontier/Models/Enemies/juggernaut/SkeletalMeshes/juggernaut.juggernaut"),
			false, false, 310.0f, 210.0f, 560.0f, 115.0f, 360.0f, 46.0f, 0.92f
		},
		{
			EFrontierEnemyKind::Bastion, EFrontierEnemyRig::Humanoid16,
			TEXT("bastion"), TEXT("铁壁堡垒"),
			TEXT("/Game/Frontier/Models/Enemies/bastion/SkeletalMeshes/bastion.bastion"),
			false, false, 290.0f, 220.0f, 540.0f, 118.0f, 335.0f, 44.0f, 0.92f
		},
		// 2x 18-bone Boss/Elite Humanoids (16 + DialLeft/DialRight)
		{
			EFrontierEnemyKind::Prism, EFrontierEnemyRig::Humanoid18Boss,
			TEXT("prism"), TEXT("棱镜执法者"),
			TEXT("/Game/Frontier/Models/Enemies/prism/SkeletalMeshes/prism.prism"),
			false, false, 230.0f, 290.0f, 620.0f, 74.0f, 245.0f, 38.0f, 1.0f
		},
		{
			EFrontierEnemyKind::Boss, EFrontierEnemyRig::Humanoid18Boss,
			TEXT("boss"), TEXT("铜日统领 · 秘藏首领"),
			TEXT("/Game/Frontier/Models/Enemies/boss/SkeletalMeshes/boss.boss"),
			false, true, 760.0f, 240.0f, 640.0f, 128.0f, 395.0f, 54.0f, 1.0f
		},
		// 4x Aerial / Mechanical Custom Rigs
		{
			EFrontierEnemyKind::Archon, EFrontierEnemyRig::AerialArchon,
			TEXT("archon"), TEXT("穹顶执政官"),
			TEXT("/Game/Frontier/Models/Enemies/archon/SkeletalMeshes/archon.archon"),
			true, false, 165.0f, 340.0f, 760.0f, 96.0f, 240.0f, 42.0f, 0.95f
		},
		{
			EFrontierEnemyKind::Leviathan, EFrontierEnemyRig::AerialLeviathan,
			TEXT("leviathan"), TEXT("飞艇利维坦"),
			TEXT("/Game/Frontier/Models/Enemies/leviathan/SkeletalMeshes/leviathan.leviathan"),
			true, false, 250.0f, 280.0f, 880.0f, 125.0f, 175.0f, 48.0f, 1.0f
		},
		{
			EFrontierEnemyKind::Pulsar, EFrontierEnemyRig::AerialPulsar,
			TEXT("pulsar"), TEXT("脉冲陀螺核"),
			TEXT("/Game/Frontier/Models/Enemies/pulsar/SkeletalMeshes/pulsar.pulsar"),
			true, false, 175.0f, 320.0f, 740.0f, 98.0f, 220.0f, 46.0f, 0.95f
		},
		{
			EFrontierEnemyKind::Tesseract, EFrontierEnemyRig::AerialTesseract,
			TEXT("tesseract"), TEXT("超立方守卫"),
			TEXT("/Game/Frontier/Models/Enemies/tesseract/SkeletalMeshes/tesseract.tesseract"),
			true, false, 230.0f, 270.0f, 760.0f, 120.0f, 280.0f, 50.0f, 0.85f
		},
	};
}

const FFrontierEnemySpec& AFrontierEnemyActor::GetEnemySpec(EFrontierEnemyKind Kind)
{
	const int32 Index = FMath::Clamp(static_cast<int32>(Kind), 0, 14);
	return FrontierEnemyCatalog::Specs[Index];
}

AFrontierEnemyActor::AFrontierEnemyActor()
{
	PrimaryActorTick.bCanEverTick = false;

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	EnemyMesh = CreateDefaultSubobject<UPoseableMeshComponent>(TEXT("EnemyMesh"));
	EnemyMesh->SetupAttachment(Root);
	EnemyMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	EnemyMesh->SetCastShadow(true);
	EnemyMesh->SetBoundsScale(2.0f);

	BossAuraLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("BossAuraLight"));
	BossAuraLight->SetupAttachment(Root);
	BossAuraLight->SetRelativeLocation(FVector(-35.0f, 0.0f, 320.0f));
	BossAuraLight->SetIntensityUnits(ELightUnits::Lumens);
	BossAuraLight->SetIntensity(0.0f);
	BossAuraLight->SetSourceRadius(95.0f);
	BossAuraLight->SetAttenuationRadius(680.0f);
	BossAuraLight->SetCastShadows(false);
	BossAuraLight->SetVisibility(false);

	SetEnemyActive(false);
}

bool AFrontierEnemyActor::TraceFloorAt(const FVector& Pos, float& OutFloorZ) const
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}
	FCollisionQueryParams Params(SCENE_QUERY_STAT(FrontierEnemyFloor), true, this);
	FHitResult Hit;
	const FVector Start(Pos.X, Pos.Y, Pos.Z + 140.0f);
	const FVector End(Pos.X, Pos.Y, Pos.Z - 320.0f);
	if (World->LineTraceSingleByChannel(Hit, Start, End, ECC_WorldStatic, Params) && Hit.bBlockingHit)
	{
		OutFloorZ = Hit.ImpactPoint.Z;
		return true;
	}
	return false;
}

void AFrontierEnemyActor::InitializeEnemy(EFrontierEnemyKind InKind, const FVector& InSpawnLocation, int32 InSlotIndex)
{
	const FFrontierEnemySpec& Spec = GetEnemySpec(InKind);
	EnemyKind = InKind;
	RigType = Spec.Rig;
	bAerial = Spec.bAerial;
	bIsBoss = Spec.bBoss;
	SlotIndex = InSlotIndex;
	MaxHP = Spec.MaxHP;
	CurrentHP = Spec.MaxHP;
	BaseVisualScale = Spec.VisualScale;
	AnimTime = static_cast<float>(InSlotIndex) * 1.13f;
	StridePhase = static_cast<float>(InSlotIndex) * 1.7f;
	HitFlinchAlpha = 0.0f;
	HeadshotStaggerAlpha = 0.0f;
	KnockbackVelocity = FVector::ZeroVector;
	AttackCooldownSec = 1.65f + static_cast<float>(InSlotIndex % 4) * 0.48f;
	AttackTelegraphSec = 0.0f;
	AttackTelegraphAlpha = 0.0f;
	DodgeVelocity = FVector::ZeroVector;
	DodgeRemainingSec = 0.0f;
	DodgeCooldownSec = 0.0f;
	DodgeFlipSign = ((InSlotIndex % 2) == 0) ? 1.0f : -1.0f;
	DodgesTriggeredCount = 0;
	bEnraged = false;
	bJustEnraged = false;
	DeathElapsed = 0.0f;
	bDying = false;
	LastFloorGapCm = 0.0f;
	LastProceduralBoneAngleDeg = 0.0f;
	LastMaxJointErrorCm = 0.0f;
	LastFootStrideSpreadCm = 0.0f;
	LastMaxFootLiftCm = 0.0f;
	LastHandToGripErrorCm = 0.0f;
	GaitState = FHumanoidGaitState();

	if (Spec.AssetPath && EnemyMesh)
	{
		static TMap<EFrontierEnemyKind, TWeakObjectPtr<USkeletalMesh>> CachedEnemyMeshes;
		USkeletalMesh* LoadedMesh = nullptr;
		if (const TWeakObjectPtr<USkeletalMesh>* Found = CachedEnemyMeshes.Find(InKind))
		{
			LoadedMesh = Found->Get();
		}
		if (!LoadedMesh)
		{
			LoadedMesh = LoadObject<USkeletalMesh>(nullptr, Spec.AssetPath);
			if (LoadedMesh)
			{
				CachedEnemyMeshes.Add(InKind, LoadedMesh);
			}
		}
		if (LoadedMesh)
		{
			EnemyMesh->SetSkinnedAssetAndUpdate(LoadedMesh);
			CaptureBaseBoneTransforms();
		}
		else
		{
			UE_LOG(LogFrontier, Warning, TEXT("Failed to load Enemy SkeletalMesh: %s"), Spec.AssetPath);
		}
	}

	FVector SpawnLoc = InSpawnLocation;
	FloorTraceCooldown = 0.0f;
	bHasCachedFloorZ = false;
	if (!bAerial)
	{
		float FloorZ = 0.0f;
		if (TraceFloorAt(FVector(SpawnLoc.X, SpawnLoc.Y, 60.0f), FloorZ))
		{
			SpawnLoc.Z = FloorZ;
			CachedFloorZ = FloorZ;
			bHasCachedFloorZ = true;
			LastFloorGapCm = 0.0f;
		}
	}
	HomeLocation = SpawnLoc;
	SetActorLocationAndRotation(SpawnLoc, FRotator(0.0f, 180.0f, 0.0f));
	SetActorScale3D(FVector(BaseVisualScale));
	if (EnemyMesh)
	{
		EnemyMesh->SetRelativeLocation(FVector::ZeroVector);
		const float MeshYawOffset = (RigType == EFrontierEnemyRig::Humanoid16 || RigType == EFrontierEnemyRig::Humanoid18Boss) ? -90.0f : 0.0f;
		EnemyMesh->SetRelativeRotation(FRotator(0.0f, MeshYawOffset, 0.0f));
	}
	if (RigType == EFrontierEnemyRig::Humanoid16 || RigType == EFrontierEnemyRig::Humanoid18Boss)
	{
		InitHumanoidGaitRig();
		ResetHumanoidFootAnchors(SpawnLoc, FMath::DegreesToRadians(180.0f), BaseVisualScale);
	}
	SetEnemyActive(true);
	if (BossAuraLight)
	{
		BossAuraLight->SetVisibility(bIsBoss);
		BossAuraLight->SetLightColor(FLinearColor(1.0f, 0.64f, 0.16f));
		BossAuraLight->SetIntensity(bIsBoss ? 900.0f : 0.0f);
	}
}

void AFrontierEnemyActor::CaptureBaseBoneTransforms()
{
	OrderedBoneNames.Reset();
	BaseBoneTransforms.Reset();
	bHasHeadBone = false;
	if (!EnemyMesh || !EnemyMesh->GetSkinnedAsset())
	{
		return;
	}
	// Compute clean bind-pose ComponentSpace transforms directly from RefSkeleton (immune to recycled actor pose)
	const FReferenceSkeleton& RefSkel = EnemyMesh->GetSkinnedAsset()->GetRefSkeleton();
	const int32 NumBones = RefSkel.GetNum();
	TArray<FTransform> RefCS = RefSkel.GetRefBonePose();
	for (int32 i = 0; i < NumBones; ++i)
	{
		const int32 ParentIdx = RefSkel.GetParentIndex(i);
		if (ParentIdx != INDEX_NONE && RefCS.IsValidIndex(ParentIdx))
		{
			RefCS[i] = RefCS[i] * RefCS[ParentIdx];
		}
		const FName BoneName = RefSkel.GetBoneName(i);
		OrderedBoneNames.Add(BoneName);
		BaseBoneTransforms.Add(BoneName, RefCS[i]);
		if (BoneName == FName(TEXT("Head")))
		{
			bHasHeadBone = true;
		}
	}
}

void AFrontierEnemyActor::InitHumanoidGaitRig()
{
	GaitState.bHasCompleteHumanoidRig = false;
	auto FindPos = [&](const TCHAR* Name, FVector& OutPos) -> bool
	{
		if (const FTransform* T = BaseBoneTransforms.Find(FName(Name)))
		{
			OutPos = T->GetLocation();
			return true;
		}
		return false;
	};

	auto InitLimb = [&](FHumanoidLimbBind& OutLimb, const TCHAR* N0, const TCHAR* N1, const TCHAR* N2, const FVector& DefaultPole, bool bForceForwardPole) -> bool
	{
		if (!FindPos(N0, OutLimb.Origin) || !FindPos(N1, OutLimb.Mid) || !FindPos(N2, OutLimb.Tip))
		{
			OutLimb.bValid = false;
			return false;
		}
		OutLimb.ProximalLen = FMath::Max(1.0f, FVector::Dist(OutLimb.Origin, OutLimb.Mid));
		OutLimb.DistalLen = FMath::Max(1.0f, FVector::Dist(OutLimb.Mid, OutLimb.Tip));
		const FVector A = OutLimb.Tip - OutLimb.Origin;
		const FVector K = OutLimb.Mid - OutLimb.Origin;
		const float ADotA = FMath::Max(1e-4f, A.SizeSquared());
		const float U = FVector::DotProduct(K, A) / ADotA;
		FVector P = K - U * A;
		if (P.Size() > 0.25f)
		{
			P.Normalize();
		}
		else
		{
			P = DefaultPole;
		}
		if (bForceForwardPole && P.Y < 0.25f)
		{
			P = FVector(P.X * 0.35f, 1.0f, 0.0f).GetSafeNormal();
		}
		OutLimb.Pole = P;
		OutLimb.bValid = true;
		return true;
	};

	const bool bHasCore =
		FindPos(TEXT("Pelvis"), GaitState.PelvisBind) &&
		FindPos(TEXT("Chest"), GaitState.ChestBind) &&
		FindPos(TEXT("Head"), GaitState.HeadBind);
	const bool bHasLegs =
		InitLimb(GaitState.Legs[0].Bind, TEXT("LeftThigh"), TEXT("LeftShin"), TEXT("LeftFoot"), FVector(0.12f, 1.0f, 0.0f), true) &&
		InitLimb(GaitState.Legs[1].Bind, TEXT("RightThigh"), TEXT("RightShin"), TEXT("RightFoot"), FVector(-0.12f, 1.0f, 0.0f), true);
	const bool bHasArms =
		InitLimb(GaitState.Arms[0], TEXT("LeftUpperArm"), TEXT("LeftForearm"), TEXT("LeftHand"), FVector(0.35f, -0.9f, -0.15f), false) &&
		InitLimb(GaitState.Arms[1], TEXT("RightUpperArm"), TEXT("RightForearm"), TEXT("RightHand"), FVector(-0.35f, -0.9f, -0.15f), false);

	if (FindPos(TEXT("Grip"), GaitState.GripBind))
	{
		GaitState.PropBoneName = FName(TEXT("Grip"));
	}
	else if (FindPos(TEXT("BackBoiler"), GaitState.GripBind))
	{
		GaitState.PropBoneName = FName(TEXT("BackBoiler"));
	}
	else
	{
		GaitState.GripBind = GaitState.ChestBind;
		GaitState.PropBoneName = NAME_None;
	}

	GaitState.bHasDials =
		FindPos(TEXT("DialLeft"), GaitState.DialBind[0]) &&
		FindPos(TEXT("DialRight"), GaitState.DialBind[1]);
	GaitState.bHasCompleteHumanoidRig = bHasCore && bHasLegs && bHasArms;
}

void AFrontierEnemyActor::ResetHumanoidFootAnchors(const FVector& CurLoc, float ActorYawRad, float Scale)
{
	const float SafeScale = FMath::Max(0.1f, Scale);
	const FVector2D FwdW(FMath::Cos(ActorYawRad), FMath::Sin(ActorYawRad));
	const FVector2D LeftW(FMath::Sin(ActorYawRad), -FMath::Cos(ActorYawRad));

	GaitState.bInitialized = true;
	GaitState.PrevLoc = CurLoc;
	GaitState.HeadingYawRad = ActorYawRad;
	GaitState.ChestYawRad = ActorYawRad;
	GaitState.GazeYawRad = ActorYawRad;
	GaitState.VelXY = FVector2D::ZeroVector;
	GaitState.YawRateRad = 0.0f;
	GaitState.StepAccum = 0.90f;
	GaitState.NextLeg = (SlotIndex & 1);
	GaitState.bFromRest = true;
	GaitState.Weight = 0.0f;
	GaitState.StrideSwing = 0.0f;
	GaitState.PelvisDropCm = 0.0f;
	GaitState.ChestDropCm = 0.0f;
	GaitState.AimAlpha = 0.0f;
	GaitState.RecoilKick = 0.0f;

	for (int32 i = 0; i < 2; ++i)
	{
		FHumanoidLegState& Leg = GaitState.Legs[i];
		const FVector2D LocalXY(Leg.Bind.Tip.X, Leg.Bind.Tip.Y);
		Leg.WorldXY = FVector2D(CurLoc.X, CurLoc.Y) + (LeftW * LocalXY.X + FwdW * LocalXY.Y) * SafeScale;
		Leg.FromXY = Leg.WorldXY;
		Leg.GoalXY = Leg.WorldXY;
		Leg.WorldYawRad = ActorYawRad;
		Leg.FromYawRad = ActorYawRad;
		Leg.GoalYawRad = ActorYawRad;
		Leg.ElapsedSec = 0.0f;
		Leg.DurationSec = 0.0f;
		Leg.LiftCm = 0.0f;
		Leg.PitchRad = 0.0f;
	}
}

void AFrontierEnemyActor::WriteFullBoneDeltas(const TMap<FName, FTransform>& BoneDeltas)
{
	if (!EnemyMesh)
	{
		return;
	}
	// Parent-before-child order (RefSkeleton topological index order) prevents any UPoseableMeshComponent child drift
	for (const FName& BoneName : OrderedBoneNames)
	{
		const FTransform* Base = BaseBoneTransforms.Find(BoneName);
		if (!Base)
		{
			continue;
		}
		if (const FTransform* Delta = BoneDeltas.Find(BoneName))
		{
			const FTransform FinalCS = (*Base) * (*Delta);
			EnemyMesh->SetBoneTransformByName(BoneName, FinalCS, EBoneSpaces::ComponentSpace);
		}
		else
		{
			EnemyMesh->SetBoneTransformByName(BoneName, *Base, EBoneSpaces::ComponentSpace);
		}
	}
}

void AFrontierEnemyActor::SetEnemyActive(bool bInActive)
{
	bEnemyActive = bInActive;
	SetActorHiddenInGame(!bInActive);
	if (BossAuraLight)
	{
		BossAuraLight->SetVisibility(bInActive && bIsBoss && !bDying);
	}
}

void AFrontierEnemyActor::ApplyKnockbackImpulse(const FVector& ImpulseCmPerSec)
{
	if (!IsEnemyAlive())
	{
		return;
	}
	const float Resistance = bIsBoss ? 0.28f : (MaxHP >= 240.0f ? 0.55f : 1.0f);
	KnockbackVelocity += FVector(ImpulseCmPerSec.X, ImpulseCmPerSec.Y, 0.0f) * Resistance;
	const float Speed2D = KnockbackVelocity.Size2D();
	if (Speed2D > 1100.0f)
	{
		KnockbackVelocity *= (1100.0f / Speed2D);
	}
}

float AFrontierEnemyActor::GetAuraLightIntensity() const
{
	return (BossAuraLight && BossAuraLight->IsVisible()) ? BossAuraLight->Intensity : 0.0f;
}

void AFrontierEnemyActor::ApplyBoneDelta(FName BoneName, const FRotator& DeltaRot, const FVector& DeltaTranslation)
{
	if (!EnemyMesh)
	{
		return;
	}
	const FTransform* Base = BaseBoneTransforms.Find(BoneName);
	if (!Base)
	{
		return;
	}
	FTransform Out = *Base;
	Out.SetRotation((FQuat(DeltaRot) * Base->GetRotation()).GetNormalized());
	Out.AddToTranslation(DeltaTranslation);
	EnemyMesh->SetBoneTransformByName(BoneName, Out, EBoneSpaces::ComponentSpace);
}

bool AFrontierEnemyActor::ConsumeJustEnraged()
{
	if (bJustEnraged)
	{
		bJustEnraged = false;
		return true;
	}
	return false;
}

void AFrontierEnemyActor::TickEnemy(
	float DeltaSeconds,
	const FVector& PlayerLocation,
	bool bCanAttack,
	FFrontierEnemyAttackEvent* OutAttack,
	const FVector& FlankSeparationDir)
{
	if (!bEnemyActive)
	{
		return;
	}

	const float Dt = FMath::Clamp(DeltaSeconds, 0.0f, 0.1f);
	AnimTime += Dt;
	HitFlinchAlpha = FMath::Max(0.0f, HitFlinchAlpha - Dt * 4.2f);
	HeadshotStaggerAlpha = FMath::Max(0.0f, HeadshotStaggerAlpha - Dt * 2.6f);

	if (bDying)
	{
		DeathElapsed += Dt;
		const float U = FMath::Clamp(DeathElapsed / 0.65f, 0.0f, 1.0f);
		if (EnemyMesh)
		{
			const float MeshYawOffset = (RigType == EFrontierEnemyRig::Humanoid16 || RigType == EFrontierEnemyRig::Humanoid18Boss) ? -90.0f : 0.0f;
			EnemyMesh->SetRelativeRotation(FRotator(-82.0f * U, MeshYawOffset, 18.0f * U));
			EnemyMesh->SetRelativeLocation(FVector(0.0f, 0.0f, -24.0f * U));
		}
		const float Shrink = FMath::Lerp(BaseVisualScale, BaseVisualScale * 0.12f, FMath::SmoothStep(0.55f, 1.0f, U));
		SetActorScale3D(FVector(Shrink));
		if (DeathElapsed >= 0.65f)
		{
			SetEnemyActive(false);
		}
		return;
	}

	const FFrontierEnemySpec& Spec = GetEnemySpec(EnemyKind);
	FVector CurLoc = GetActorLocation();
	float MoveSpeedUsed = 0.0f;

	if (bAerial)
	{
		const float T = AnimTime * (0.72f + (SlotIndex % 3) * 0.16f) + static_cast<float>(SlotIndex) * 1.9f;
		const float SwoopDip = FMath::Square(FMath::Max(0.0f, FMath::Sin(T * 0.48f))) * 75.0f;
		const FVector Offset(
			FMath::Cos(T * 0.85f) * 260.0f,
			FMath::Sin(T) * 320.0f,
			FMath::Sin(T * 1.45f) * 65.0f - SwoopDip);
		CurLoc = HomeLocation + Offset;
		SetActorLocation(CurLoc);

		const FVector ToPlayer = PlayerLocation - CurLoc;
		const float TargetYaw = ToPlayer.IsNearlyZero() ? 180.0f : ToPlayer.Rotation().Yaw;
		const float CurYaw = FMath::FInterpTo(GetActorRotation().Yaw, TargetYaw, Dt, 4.0f);
		const float BankRoll = FMath::Sin(T) * 14.0f;
		const float DivePitch = -14.0f * AttackTelegraphAlpha - (SwoopDip / 75.0f) * 10.0f;
		SetActorRotation(FRotator(DivePitch, CurYaw, BankRoll));
		MoveSpeedUsed = Spec.MoveSpeedCm;
	}
	else
	{
		// Ground navigation within open Saint City Plaza square (keeps clear of outer shops)
		FVector ToPlayer2D(PlayerLocation.X - CurLoc.X, PlayerLocation.Y - CurLoc.Y, 0.0f);
		const float Dist2D = ToPlayer2D.Size();
		const FVector DirToPlayer = (Dist2D > 10.0f) ? (ToPlayer2D / Dist2D) : FVector(-1.0f, 0.0f, 0.0f);
		const FVector Tangent(-DirToPlayer.Y, DirToPlayer.X, 0.0f);
		const float StrafeSign = ((SlotIndex % 2) == 0 ? 1.0f : -1.0f) * FMath::Sin(AnimTime * 0.65f + static_cast<float>(SlotIndex));

		FVector MoveDir = FVector::ZeroVector;
		if (Dist2D > Spec.PreferredRangeCm + 60.0f)
		{
			MoveDir = (DirToPlayer * 0.88f + Tangent * (0.35f * StrafeSign)).GetSafeNormal();
		}
		else if (Dist2D < Spec.PreferredRangeCm - 120.0f)
		{
			MoveDir = (-DirToPlayer * 0.55f + Tangent * (0.80f * StrafeSign)).GetSafeNormal();
		}
		else
		{
			MoveDir = Tangent * StrafeSign;
		}

		if (!MoveDir.IsNearlyZero() || !FlankSeparationDir.IsNearlyZero())
		{
			const float EnrageSpeedBoost = bEnraged ? 1.28f : 1.0f;
			MoveSpeedUsed = Spec.MoveSpeedCm * EnrageSpeedBoost * (HitFlinchAlpha > 0.1f ? 0.45f : 1.0f);
			const FVector CombinedDir = (MoveDir + FlankSeparationDir * 0.65f).GetClampedToMaxSize2D(1.0f);
			CurLoc.X = FMath::Clamp(CurLoc.X + CombinedDir.X * MoveSpeedUsed * Dt, -1420.0f, 1480.0f);
			CurLoc.Y = FMath::Clamp(CurLoc.Y + CombinedDir.Y * MoveSpeedUsed * Dt, -980.0f, 980.0f);
		}
		if (!KnockbackVelocity.IsNearlyZero(1.0f))
		{
			CurLoc.X = FMath::Clamp(CurLoc.X + KnockbackVelocity.X * Dt, -1420.0f, 1480.0f);
			CurLoc.Y = FMath::Clamp(CurLoc.Y + KnockbackVelocity.Y * Dt, -980.0f, 980.0f);
			KnockbackVelocity *= FMath::Exp(-Dt * 7.5f);
		}
		if (DodgeCooldownSec > 0.0f)
		{
			DodgeCooldownSec = FMath::Max(0.0f, DodgeCooldownSec - Dt);
		}
		if (DodgeRemainingSec > 0.0f)
		{
			DodgeRemainingSec = FMath::Max(0.0f, DodgeRemainingSec - Dt);
			CurLoc.X = FMath::Clamp(CurLoc.X + DodgeVelocity.X * Dt, -1420.0f, 1480.0f);
			CurLoc.Y = FMath::Clamp(CurLoc.Y + DodgeVelocity.Y * Dt, -980.0f, 980.0f);
			MoveSpeedUsed = FMath::Max(MoveSpeedUsed, DodgeVelocity.Size2D());
		}

		FloorTraceCooldown -= Dt;
		if (!bHasCachedFloorZ || FloorTraceCooldown <= 0.0f)
		{
			float TracedZ = CurLoc.Z;
			if (TraceFloorAt(CurLoc, TracedZ))
			{
				CachedFloorZ = TracedZ;
				bHasCachedFloorZ = true;
			}
			FloorTraceCooldown = 0.06f;
		}
		if (bHasCachedFloorZ)
		{
			CurLoc.Z = FMath::FInterpTo(CurLoc.Z, CachedFloorZ, Dt, 18.0f);
			LastFloorGapCm = FMath::Abs(CurLoc.Z - CachedFloorZ);
		}
		SetActorLocation(CurLoc);

		const float TargetYaw = DirToPlayer.Rotation().Yaw;
		const FRotator NewRot = FMath::RInterpTo(GetActorRotation(), FRotator(0.0f, TargetYaw, 0.0f), Dt, 6.5f);
		SetActorRotation(NewRot);
	}

	// Live combat attack cadence & telegraph windup (melee bruisers vs ranged plasma bolts vs Boss fan barrage)
	if (bCanAttack && OutAttack)
	{
		const bool bMeleeEnemy =
			(EnemyKind == EFrontierEnemyKind::Goblin ||
			 EnemyKind == EFrontierEnemyKind::Stalker ||
			 EnemyKind == EFrontierEnemyKind::Reaper ||
			 EnemyKind == EFrontierEnemyKind::Loader ||
			 EnemyKind == EFrontierEnemyKind::Juggernaut ||
			 EnemyKind == EFrontierEnemyKind::Bastion);

		const float DistToPlayer = FVector::Dist2D(CurLoc, PlayerLocation);
		const float EffectiveRange = bMeleeEnemy ? (Spec.PreferredRangeCm + 125.0f) : 2800.0f;

		if (AttackTelegraphSec > 0.0f)
		{
			AttackTelegraphSec = FMath::Max(0.0f, AttackTelegraphSec - Dt);
			AttackTelegraphAlpha = FMath::Clamp(1.0f - (AttackTelegraphSec / 0.42f), 0.0f, 1.0f);
			if (AttackTelegraphSec <= 0.0f)
			{
				const FVector FireOrigin = GetBodyTargetWorld() + FVector(0.0f, 0.0f, bIsBoss ? 48.0f : 18.0f);
				const FVector TargetAim = PlayerLocation + FVector(0.0f, 0.0f, 18.0f);
				const FVector AimDir = (TargetAim - FireOrigin).GetSafeNormal();
				if (bMeleeEnemy)
				{
					if (DistToPlayer <= EffectiveRange + 75.0f)
					{
						OutAttack->bTriggered = true;
						OutAttack->bMelee = true;
						OutAttack->Origin = FireOrigin;
						OutAttack->Direction = AimDir;
						OutAttack->Damage = (EnemyKind == EFrontierEnemyKind::Juggernaut || EnemyKind == EFrontierEnemyKind::Loader) ? 16.0f : 11.0f;
						OutAttack->Color = FLinearColor(1.0f, 0.22f, 0.10f, 1.0f);
					}
					AttackCooldownSec = 1.65f;
				}
				else if (bIsBoss)
				{
					if (DistToPlayer <= 440.0f)
					{
						OutAttack->bTriggered = true;
						OutAttack->bMelee = false;
						OutAttack->bShockwaveSlam = true;
						OutAttack->SlamRadiusCm = bEnraged ? 520.0f : 450.0f;
						OutAttack->Origin = CurLoc + FVector(0.0f, 0.0f, 18.0f);
						OutAttack->Direction = AimDir;
						OutAttack->Damage = bEnraged ? 24.0f : 18.0f;
						OutAttack->Color = bEnraged ? FLinearColor(1.0f, 0.20f, 0.06f, 1.0f) : FLinearColor(1.0f, 0.62f, 0.14f, 1.0f);
						AttackCooldownSec = bEnraged ? 2.0f : 2.55f;
					}
					else
					{
						OutAttack->bTriggered = true;
						OutAttack->bMelee = false;
						OutAttack->Origin = FireOrigin;
						OutAttack->Direction = AimDir;
						OutAttack->Damage = bEnraged ? 15.0f : 12.0f;
						OutAttack->BoltSpeedCm = bEnraged ? 1320.0f : 1180.0f;
						OutAttack->Color = bEnraged ? FLinearColor(1.0f, 0.18f, 0.06f, 1.0f) : FLinearColor(1.0f, 0.56f, 0.12f, 1.0f);
						OutAttack->BurstCount = bEnraged ? 5 : 3;
						OutAttack->SpreadDeg = bEnraged ? 28.0f : 16.0f;
						AttackCooldownSec = bEnraged ? 1.75f : 2.35f;
					}
				}
				else
				{
					const bool bCyanEnergy = (EnemyKind == EFrontierEnemyKind::Weaver || EnemyKind == EFrontierEnemyKind::Prism || bAerial);
					OutAttack->bTriggered = true;
					OutAttack->bMelee = false;
					OutAttack->Origin = FireOrigin;
					OutAttack->Direction = AimDir;
					OutAttack->Damage = bAerial ? 11.0f : 10.0f;
					OutAttack->BoltSpeedCm = bAerial ? 1240.0f : 1160.0f;
					OutAttack->Color = bCyanEnergy ? FLinearColor(0.14f, 0.82f, 1.0f, 1.0f) : FLinearColor(1.0f, 0.44f, 0.10f, 1.0f);
					OutAttack->BurstCount = (EnemyKind == EFrontierEnemyKind::Prism || EnemyKind == EFrontierEnemyKind::Tesseract) ? 2 : 1;
					OutAttack->SpreadDeg = (OutAttack->BurstCount > 1) ? 9.0f : 0.0f;
					AttackCooldownSec = bAerial ? 2.45f : 2.20f;
				}
				AttackTelegraphAlpha = 0.0f;
				if (OutAttack->bTriggered)
				{
					GaitState.RecoilKick = 1.0f;
				}
			}
		}
		else
		{
			AttackTelegraphAlpha = FMath::Max(0.0f, AttackTelegraphAlpha - Dt * 5.0f);
			AttackCooldownSec -= Dt;
			if (AttackCooldownSec <= 0.0f && DistToPlayer <= EffectiveRange)
			{
				AttackTelegraphSec = 0.42f;
				const bool bCyanWarn = (EnemyKind == EFrontierEnemyKind::Weaver || EnemyKind == EFrontierEnemyKind::Prism || bAerial);
				OutAttack->bTelegraphStarted = true;
				OutAttack->Origin = GetBodyTargetWorld() + FVector(0.0f, 0.0f, bIsBoss ? 48.0f : 22.0f);
				OutAttack->Color = bCyanWarn
					? FLinearColor(0.20f, 0.90f, 1.0f, 1.0f)
					: FLinearColor(1.0f, 0.42f, 0.10f, 1.0f);
			}
		}
	}
	else
	{
		AttackTelegraphSec = 0.0f;
		AttackTelegraphAlpha = FMath::Max(0.0f, AttackTelegraphAlpha - Dt * 6.0f);
	}

	// Hit scale feedback pop (+ subtle pulse during attack telegraph or Boss enrage)
	const float EnragePulse = bEnraged ? (0.025f * FMath::Sin(AnimTime * 9.0f)) : 0.0f;
	const float HitPop = 1.0f + 0.05f * FMath::Sin(PI * HitFlinchAlpha) + 0.04f * AttackTelegraphAlpha + EnragePulse;
	SetActorScale3D(FVector(BaseVisualScale * HitPop));

	if (BossAuraLight && bIsBoss)
	{
		if (bEnraged)
		{
			const float Flare = 1950.0f + 550.0f * (0.5f + 0.5f * FMath::Sin(AnimTime * 8.5f));
			BossAuraLight->SetLightColor(FLinearColor(1.0f, 0.22f, 0.05f));
			BossAuraLight->SetIntensity(Flare);
		}
		else
		{
			const float Warm = 680.0f + 160.0f * (0.5f + 0.5f * FMath::Sin(AnimTime * 3.2f));
			BossAuraLight->SetLightColor(FLinearColor(1.0f, 0.64f, 0.16f));
			BossAuraLight->SetIntensity(Warm);
		}
		BossAuraLight->SetVisibility(true);
	}

	ApplyProceduralRig(Dt, MoveSpeedUsed, PlayerLocation);
}

void AFrontierEnemyActor::ApplyWeaverGlideRig(float DeltaSeconds)
{
	using namespace FrontierEnemyCatalog;

	const float Phase = AnimTime * 2.05f + static_cast<float>(SlotIndex) * 1.31f;
	const float Sway = FMath::Sin(Phase);
	const float Hem = FMath::Sin(Phase - 0.72f);
	const float Lift = (AttackTelegraphAlpha > 0.01f) ? (AttackTelegraphAlpha * (0.65f + 0.35f * FMath::Sin(Phase * 1.8f))) : 0.0f;
	const float HoverZ = 8.0f + 5.0f * FMath::Sin(Phase * 0.9f);
	const float HitRecoil = HitFlinchAlpha * 0.24f + HeadshotStaggerAlpha * 0.32f;

	auto Hinge = [&](const TCHAR* Name, const FTransform& ParentDelta, float PitchFwd, float YawLeft, float RollRight, const FVector& Offset = FVector::ZeroVector) -> FTransform
	{
		const FTransform* Base = BaseBoneTransforms.Find(FName(Name));
		const FVector Bind = Base ? Base->GetLocation() : FVector::ZeroVector;
		const FTransform Local = MakePivotDelta(Bind, MakeGaitQuat(YawLeft, PitchFwd, RollRight), Offset);
		return Local * ParentDelta;
	};

	const FTransform PelvisDelta = Hinge(TEXT("Pelvis"), FTransform::Identity, -0.026f * Sway, 0.028f * Hem, 0.035f * Sway, FVector(0.0f, 0.0f, HoverZ));
	const FTransform ChestDelta = Hinge(TEXT("Chest"), PelvisDelta, 0.042f * Hem - HitRecoil, 0.067f * Sway, -0.021f * Hem);
	const FTransform HeadDelta = Hinge(TEXT("Head"), ChestDelta, 0.035f * Sway - HeadshotStaggerAlpha * 0.45f, 0.085f * FMath::Sin(Phase * 0.54f), 0.025f * Hem);

	TMap<FName, FTransform> BoneDeltas;
	BoneDeltas.Reserve(16);
	BoneDeltas.Add(FName(TEXT("Pelvis")), PelvisDelta);
	BoneDeltas.Add(FName(TEXT("Chest")), ChestDelta);
	BoneDeltas.Add(FName(TEXT("Head")), HeadDelta);

	for (int32 i = 0; i < 2; ++i)
	{
		const float Side = (i == 0) ? 1.0f : -1.0f;
		const TCHAR* ThighName = (i == 0) ? TEXT("LeftThigh") : TEXT("RightThigh");
		const TCHAR* ShinName = (i == 0) ? TEXT("LeftShin") : TEXT("RightShin");
		const TCHAR* FootName = (i == 0) ? TEXT("LeftFoot") : TEXT("RightFoot");
		const TCHAR* UpperName = (i == 0) ? TEXT("LeftUpperArm") : TEXT("RightUpperArm");
		const TCHAR* ForeName = (i == 0) ? TEXT("LeftForearm") : TEXT("RightForearm");
		const TCHAR* HandName = (i == 0) ? TEXT("LeftHand") : TEXT("RightHand");

		const FTransform ThighD = Hinge(ThighName, PelvisDelta, 0.08f + Side * 0.055f * Hem, 0.0f, Side * 0.034f * Sway);
		const FTransform ShinD = Hinge(ShinName, ThighD, -0.10f + Side * 0.046f * Sway, 0.0f, 0.0f);
		BoneDeltas.Add(FName(ThighName), ThighD);
		BoneDeltas.Add(FName(ShinName), ShinD);
		BoneDeltas.Add(FName(FootName), ShinD);

		const FTransform UpperD = Hinge(UpperName, ChestDelta, Side * 0.07f * Hem - 0.32f * Lift, 0.0f, Side * (0.055f * Sway + 0.14f * Lift));
		const FTransform ForeD = Hinge(ForeName, UpperD, -0.055f * Sway - 0.24f * Lift, Side * 0.045f * Hem, 0.0f);
		BoneDeltas.Add(FName(UpperName), UpperD);
		BoneDeltas.Add(FName(ForeName), ForeD);
		BoneDeltas.Add(FName(HandName), ForeD);
	}
	if (const FTransform* RightHandD = BoneDeltas.Find(FName(TEXT("RightHand"))))
	{
		BoneDeltas.Add(FName(TEXT("Grip")), *RightHandD);
	}

	WriteFullBoneDeltas(BoneDeltas);
	LastMaxJointErrorCm = 0.0f;
	LastFootStrideSpreadCm = FVector::Dist2D(
		BoneDeltas[FName(TEXT("LeftFoot"))].TransformPosition(GaitState.Legs[0].Bind.Tip),
		BoneDeltas[FName(TEXT("RightFoot"))].TransformPosition(GaitState.Legs[1].Bind.Tip));
	LastMaxFootLiftCm = HoverZ;
	LastHandToGripErrorCm = 0.0f;
	LastProceduralBoneAngleDeg = FMath::Max(6.0f, FMath::RadiansToDegrees(FMath::Abs(Sway * 0.16f) + Lift * 0.35f + HitRecoil));
}

void AFrontierEnemyActor::ApplyHumanoidIkLocomotion(float DeltaSeconds, const FVector& CurLoc, float ActorYawRad, float Scale)
{
	using namespace FrontierEnemyCatalog;

	const float Dt = FMath::Clamp(DeltaSeconds, 0.0f, 0.08f);
	const float SafeScale = FMath::Max(0.1f, Scale);

	// Re-anchor feet cleanly if just spawned or teleported by tests/events
	if (!GaitState.bInitialized || FVector::Dist2D(CurLoc, GaitState.PrevLoc) > FMath::Max(120.0f, Dt * 1300.0f))
	{
		ResetHumanoidFootAnchors(CurLoc, ActorYawRad, SafeScale);
	}

	const FHumanoidGaitProfile& Prof = GetGaitProfile(EnemyKind);
	const float DtSafe = FMath::Max(1e-4f, Dt);
	const FVector2D DeltaWorld(CurLoc.X - GaitState.PrevLoc.X, CurLoc.Y - GaitState.PrevLoc.Y);

	// Smooth heading separation: hips & feet lag slightly behind chest & gaze for lifelike turns
	const float NewHeading = FollowHeadingRad(GaitState.HeadingYawRad, ActorYawRad, 7.0f, 6.0f, Dt);
	const float DeltaHeading = WrapAngleRad(NewHeading - GaitState.HeadingYawRad);
	GaitState.HeadingYawRad = NewHeading;
	GaitState.ChestYawRad = FollowHeadingRad(GaitState.ChestYawRad, ActorYawRad, 14.0f, 8.0f, Dt);
	GaitState.GazeYawRad = FollowHeadingRad(GaitState.GazeYawRad, ActorYawRad, 23.0f, 10.0f, Dt);

	const float DistMovedCm = DeltaWorld.Size() / SafeScale;
	const float TurnTravelCm = FMath::Abs(DeltaHeading) * 24.0f;
	const FVector2D RawVel = DeltaWorld / DtSafe;
	const float VelFilter = 1.0f - FMath::Exp(-Dt * 15.0f);
	GaitState.VelXY = FMath::Lerp(GaitState.VelXY, RawVel, VelFilter);
	GaitState.YawRateRad = FMath::Lerp(GaitState.YawRateRad, FMath::Clamp(DeltaHeading / DtSafe, -5.0f, 5.0f), VelFilter);

	const FVector2D FwdW(FMath::Cos(NewHeading), FMath::Sin(NewHeading));
	const FVector2D LeftW(FMath::Sin(NewHeading), -FMath::Cos(NewHeading));
	const float SideSpeedLeft = FVector2D::DotProduct(GaitState.VelXY, LeftW) / SafeScale;
	const float FrontSpeedFwd = FVector2D::DotProduct(GaitState.VelXY, FwdW) / SafeScale;
	const float SpeedCm = FMath::Sqrt(SideSpeedLeft * SideSpeedLeft + FrontSpeedFwd * FrontSpeedFwd);
	const float YawRateLeft = -GaitState.YawRateRad; // positive when turning left (toward +X_cs)
	const float TravelSpeedCm = FMath::Sqrt(SpeedCm * SpeedCm + (YawRateLeft * 24.0f) * (YawRateLeft * 24.0f));

	const float Gait = FMath::Clamp(TravelSpeedCm / 125.0f, 0.0f, 1.0f);
	const float Run = FMath::Clamp((SpeedCm - 150.0f) / 230.0f, 0.0f, 1.0f);
	const float Lateral = SideSpeedLeft / FMath::Max(50.0f, SpeedCm);
	const float Forward = FrontSpeedFwd / FMath::Max(50.0f, SpeedCm);

	const float StrideCm = Prof.StrideCm * (1.0f - 0.33f * FMath::Abs(Lateral)) * FMath::Clamp(0.14f + 0.0026f * TravelSpeedCm, 0.14f, 0.97f);
	const float PeriodSec = FMath::Clamp(StrideCm / FMath::Max(10.0f, TravelSpeedCm), 0.085f, 0.52f);
	const float SwingTimeSec = PeriodSec * FMath::Lerp(0.85f, 1.24f, Run);
	const float StanceTimeSec = 2.0f * PeriodSec - SwingTimeSec;
	const bool bWalking = (SwingTimeSec <= PeriodSec);

	GaitState.StepAccum += FMath::Min(1.0f, FMath::Sqrt(DistMovedCm * DistMovedCm + TurnTravelCm * TurnTravelCm) / FMath::Max(12.0f, StrideCm));

	// Early reach-based lift if trailing leg approaches full extension during sudden dodge/strafe
	if (TravelSpeedCm > 25.0f)
	{
		float WorstUrgency = 1.0f;
		for (int32 i = 0; i < 2; ++i)
		{
			const FHumanoidLegState& Leg = GaitState.Legs[i];
			if (Leg.DurationSec > 0.0f)
			{
				continue;
			}
			const FVector2D RelW = (Leg.WorldXY - FVector2D(CurLoc.X, CurLoc.Y)) / SafeScale;
			const float Hx = FVector2D::DotProduct(RelW, LeftW) - Leg.Bind.Origin.X;
			const float Hy = FVector2D::DotProduct(RelW, FwdW) - Leg.Bind.Origin.Y;
			const float Reach = Leg.Bind.ProximalLen + Leg.Bind.DistalLen - 0.3f;
			const float Vertical = FMath::Max(10.0f, Leg.Bind.Origin.Z - Leg.Bind.Tip.Z - 8.3f);
			const float ReleaseSq = FMath::Max(80.0f, Reach * Reach - Vertical * Vertical);
			const float RateLeft = -SideSpeedLeft - YawRateLeft * (Hy + Leg.Bind.Origin.Y);
			const float RateFwd = -FrontSpeedFwd + YawRateLeft * (Hx + Leg.Bind.Origin.X);
			const float NextX = Hx + RateLeft * 0.045f;
			const float NextY = Hy + RateFwd * 0.045f;
			const float Urgency = (NextX * NextX + NextY * NextY) / ReleaseSq;
			if ((Hx * RateLeft + Hy * RateFwd) > 0.0f && Urgency > WorstUrgency)
			{
				WorstUrgency = Urgency;
				GaitState.NextLeg = i;
				GaitState.StepAccum = 1.0f;
				break;
			}
		}
	}

	if (GaitState.StepAccum >= 1.0f && GaitState.bFromRest && SpeedCm > 4.0f)
	{
		if (bWalking)
		{
			const FVector2D BootDiff = GaitState.Legs[0].WorldXY - GaitState.Legs[1].WorldXY;
			GaitState.NextLeg = (FVector2D::DotProduct(BootDiff, GaitState.VelXY) < 0.0f) ? 0 : 1;
		}
		GaitState.bFromRest = false;
	}

	auto StartStep = [&](FHumanoidLegState& Leg, float Dur)
	{
		Leg.ElapsedSec = 0.0f;
		Leg.DurationSec = FMath::Max(0.06f, Dur);
		Leg.FromXY = Leg.WorldXY;
		Leg.FromYawRad = Leg.WorldYawRad;
	};

	const int32 OtherIdx = 1 - GaitState.NextLeg;
	if (GaitState.StepAccum >= 1.0f &&
		GaitState.Legs[GaitState.NextLeg].DurationSec <= 0.0f &&
		(!bWalking || GaitState.Legs[OtherIdx].DurationSec <= 0.0f))
	{
		StartStep(GaitState.Legs[GaitState.NextLeg], SwingTimeSec);
		GaitState.NextLeg = OtherIdx;
		GaitState.StepAccum = FMath::Fmod(GaitState.StepAccum, 1.0f);
	}

	GaitState.RecoilKick *= FMath::Exp(-Dt * 15.5f);
	GaitState.AimAlpha = FMath::Lerp(GaitState.AimAlpha, AttackTelegraphAlpha, 1.0f - FMath::Exp(-Dt * 8.0f));

	const bool bStopping = (TravelSpeedCm < 11.0f);
	const float ToeWorldYawOffset = -FMath::Clamp(Lateral * 0.38f + YawRateLeft * 0.04f, -0.48f, 0.48f);

	for (int32 i = 0; i < 2; ++i)
	{
		FHumanoidLegState& Leg = GaitState.Legs[i];
		if (Leg.DurationSec > SwingTimeSec && !bStopping)
		{
			Leg.ElapsedSec *= (SwingTimeSec / Leg.DurationSec);
			Leg.DurationSec = SwingTimeSec;
		}
		const float Remaining = FMath::Max(0.0f, Leg.DurationSec - Leg.ElapsedSec - Dt);
		const float Predict = bStopping ? 0.0f : (Remaining + 0.5f * StanceTimeSec);
		const float FutureHeading = NewHeading + FMath::Clamp(GaitState.YawRateRad * Predict, -0.45f, 0.45f);
		const FVector2D FwdF(FMath::Cos(FutureHeading), FMath::Sin(FutureHeading));
		const FVector2D LeftF(FMath::Sin(FutureHeading), -FMath::Cos(FutureHeading));
		const float SideSign = (i == 0) ? 1.0f : -1.0f;

		// Narrow wide gunslinger rest stagger during locomotion so passing boots clear cleanly
		const float BaseLeft = Leg.Bind.Tip.X;
		const float BaseFwd = FMath::Lerp(
			Leg.Bind.Tip.Y,
			Leg.Bind.Origin.Y + SideSign * (2.5f + FMath::Abs(Lateral) * 6.5f),
			Gait * 0.86f);
		Leg.GoalXY = FVector2D(CurLoc.X, CurLoc.Y) + (LeftF * BaseLeft + FwdF * BaseFwd) * SafeScale + GaitState.VelXY * Predict;
		Leg.GoalYawRad = FutureHeading + ToeWorldYawOffset;
	}

	// Cleanly settle one boot at a time when stopping in mid-stride
	if (bStopping && GaitState.Legs[0].DurationSec <= 0.0f && GaitState.Legs[1].DurationSec <= 0.0f)
	{
		for (int32 k = 0; k < 2; ++k)
		{
			const int32 Idx = (GaitState.NextLeg + k) % 2;
			FHumanoidLegState& Leg = GaitState.Legs[Idx];
			if (FVector2D::Distance(Leg.GoalXY, Leg.WorldXY) > 2.7f * SafeScale ||
				FMath::Abs(WrapAngleRad(Leg.GoalYawRad - Leg.WorldYawRad)) > 0.10f)
			{
				StartStep(Leg, 0.24f);
				GaitState.NextLeg = 1 - Idx;
				break;
			}
		}
		GaitState.StepAccum = 0.90f;
		GaitState.bFromRest = true;
	}

	// Advance each foot's world trajectory & compute ComponentSpace ankle target in Heading frame
	FVector FootTargetCS[2];
	float MaxLiftCm = 0.0f;
	for (int32 i = 0; i < 2; ++i)
	{
		FHumanoidLegState& Leg = GaitState.Legs[i];
		Leg.LiftCm = 0.0f;
		Leg.PitchRad = 0.0f;
		if (Leg.DurationSec > 0.0f)
		{
			Leg.ElapsedSec += Dt;
			const float T = FMath::Min(1.0f, Leg.ElapsedSec / Leg.DurationSec);
			const float Blend = T * T * (3.0f - 2.0f * T);
			const float Arch = 4.0f * T * (1.0f - T);
			Leg.WorldXY = FMath::Lerp(Leg.FromXY, Leg.GoalXY, Blend);
			Leg.WorldYawRad = Leg.FromYawRad + WrapAngleRad(Leg.GoalYawRad - Leg.FromYawRad) * Blend;
			const float StepReachCm = FVector2D::Distance(Leg.GoalXY, Leg.FromXY) / SafeScale;
			Leg.LiftCm = Arch * Arch * FMath::Clamp(StepReachCm * 0.19f, 1.6f, Prof.LiftCm * (1.0f + Run * 0.28f));
			Leg.PitchRad = FMath::Sin(T * 2.0f * PI) * Arch * (Leg.LiftCm * 0.01f) * 1.9f * Forward;
			if (T >= 1.0f)
			{
				Leg.DurationSec = 0.0f;
			}
		}
		MaxLiftCm = FMath::Max(MaxLiftCm, Leg.LiftCm);
		const FVector2D RelW = (Leg.WorldXY - FVector2D(CurLoc.X, CurLoc.Y)) / SafeScale;
		FootTargetCS[i] = FVector(
			FVector2D::DotProduct(RelW, LeftW),
			FVector2D::DotProduct(RelW, FwdW),
			Leg.Bind.Tip.Z + Leg.LiftCm);
	}

	// Pelvis sway, stride counter-swing, and exact leg-reach drop so planted soles never float or hyperextend
	const float Breath = FMath::Sin(AnimTime * Prof.BreathFreq + static_cast<float>(SlotIndex) * 1.7f);
	const float IdleWeight = FMath::Sin(AnimTime * 0.77f + static_cast<float>(SlotIndex) * 1.71f);
	const float SupportWeight = FMath::Clamp((GaitState.Legs[1].LiftCm - GaitState.Legs[0].LiftCm) / FMath::Max(1.0f, Prof.LiftCm), -1.0f, 1.0f);
	GaitState.Weight = FMath::Lerp(GaitState.Weight, FMath::Lerp(IdleWeight * 0.52f, SupportWeight, Gait), 1.0f - FMath::Exp(-Dt * 11.0f));

	const float ForeAftCm = (FootTargetCS[0].Y - GaitState.Legs[0].Bind.Origin.Y) - (FootTargetCS[1].Y - GaitState.Legs[1].Bind.Origin.Y);
	const float StepSwing = FMath::Clamp(ForeAftCm / FMath::Max(20.0f, StrideCm * 0.65f), -1.0f, 1.0f);
	GaitState.StrideSwing = FMath::Lerp(GaitState.StrideSwing, StepSwing * FMath::Clamp(SpeedCm / 85.0f, 0.0f, 1.0f), 1.0f - FMath::Exp(-Dt * 14.0f));

	const float HitRecoilRad = FMath::Clamp(HitFlinchAlpha * 0.24f + HeadshotStaggerAlpha * 0.22f, 0.0f, 0.36f);
	const float HitRollRad = ((SlotIndex % 2) == 0 ? 1.0f : -1.0f) * HitFlinchAlpha * 0.09f;

	const float PelvisYawLeft = Gait * 0.23f * Lateral - 0.055f * GaitState.StrideSwing;
	const float PelvisRollRight = -GaitState.Weight * 0.030f;
	const float SwayLeftCm = GaitState.Weight * Prof.ShiftCm;
	FTransform PelvisDelta = MakePivotDelta(
		GaitState.PelvisBind,
		MakeGaitQuat(PelvisYawLeft, 0.0f, PelvisRollRight),
		FVector(SwayLeftCm, 0.0f, 0.0f));

	const float StrideBobCm = Gait * FMath::Abs(GaitState.StrideSwing) * 1.8f;
	float DropCm = 0.6f + Gait * 2.8f + GaitState.AimAlpha * 1.9f - StrideBobCm;
	FVector HipPosed[2];
	for (int32 i = 0; i < 2; ++i)
	{
		HipPosed[i] = PelvisDelta.TransformPosition(GaitState.Legs[i].Bind.Origin);
		if (GaitState.Legs[i].DurationSec > 0.0f)
		{
			continue;
		}
		const float HorizSq = FMath::Square(HipPosed[i].X - FootTargetCS[i].X) + FMath::Square(HipPosed[i].Y - FootTargetCS[i].Y);
		const float MaxLen = GaitState.Legs[i].Bind.ProximalLen + GaitState.Legs[i].Bind.DistalLen - 0.1f;
		const float VertReach = FMath::Sqrt(FMath::Max(0.0f, MaxLen * MaxLen - HorizSq));
		DropCm = FMath::Max(DropCm, HipPosed[i].Z - FootTargetCS[i].Z - VertReach);
	}
	DropCm = FMath::Clamp(DropCm, -2.0f, 15.0f);
	GaitState.PelvisDropCm = (Dt <= 0.0f)
		? DropCm
		: FMath::Max(DropCm, FMath::Lerp(GaitState.PelvisDropCm, DropCm, 1.0f - FMath::Exp(-Dt * 9.0f)));
	PelvisDelta.AddToTranslation(FVector(0.0f, 0.0f, -GaitState.PelvisDropCm));

	// Solve both legs with exact 2-bone analytical IK (knees always bending forward +Y_cs)
	TMap<FName, FTransform> BoneDeltas;
	BoneDeltas.Reserve(20);
	BoneDeltas.Add(FName(TEXT("Pelvis")), PelvisDelta);

	float MaxKneeBendDeg = 0.0f;
	for (int32 i = 0; i < 2; ++i)
	{
		const FHumanoidLegState& Leg = GaitState.Legs[i];
		const float SideSign = (i == 0) ? 1.0f : -1.0f;
		HipPosed[i] = PelvisDelta.TransformPosition(Leg.Bind.Origin);
		FVector KneePole(
			FMath::Lerp(Leg.Bind.Pole.X, SideSign * 0.16f, Gait * 0.83f),
			FMath::Lerp(Leg.Bind.Pole.Y, 1.0f, Gait * 0.83f),
			Leg.Bind.Pole.Z * (1.0f - Gait));
		if (KneePole.Y < 0.25f)
		{
			KneePole = FVector(SideSign * 0.14f, 1.0f, 0.0f);
		}
		KneePole.Normalize();

		FVector SolvedKnee = FVector::ZeroVector;
		FTransform ThighDelta, ShinDelta;
		SolveTwoBoneIk(
			Leg.Bind.Origin, Leg.Bind.Mid, Leg.Bind.Tip,
			Leg.Bind.ProximalLen, Leg.Bind.DistalLen,
			HipPosed[i], FootTargetCS[i], KneePole,
			SolvedKnee, ThighDelta, ShinDelta);

		// Foot rotates cleanly around its solved ankle target
		const float FootYawLeft = -WrapAngleRad(Leg.WorldYawRad - NewHeading);
		const FTransform FootDelta = MakePivotDelta(
			Leg.Bind.Tip,
			MakeGaitQuat(FootYawLeft, Leg.PitchRad, 0.0f),
			FootTargetCS[i] - Leg.Bind.Tip);

		const TCHAR* ThighName = (i == 0) ? TEXT("LeftThigh") : TEXT("RightThigh");
		const TCHAR* ShinName = (i == 0) ? TEXT("LeftShin") : TEXT("RightShin");
		const TCHAR* FootName = (i == 0) ? TEXT("LeftFoot") : TEXT("RightFoot");
		BoneDeltas.Add(FName(ThighName), ThighDelta);
		BoneDeltas.Add(FName(ShinName), ShinDelta);
		BoneDeltas.Add(FName(FootName), FootDelta);

		const FVector ThighDir = (SolvedKnee - HipPosed[i]).GetSafeNormal();
		const FVector ShinDir = (FootTargetCS[i] - SolvedKnee).GetSafeNormal();
		MaxKneeBendDeg = FMath::Max(MaxKneeBendDeg, FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(ThighDir, ShinDir), -1.0f, 1.0f))));
	}

	// Torso counter-rotation, breathing, aim brace, recoil kick & backward headshot stagger
	const float Kick = Prof.KickAmp * GaitState.RecoilKick;
	const float BreathAmp = 1.0f - 0.65f * GaitState.AimAlpha;
	const float Swing = GaitState.StrideSwing * (1.0f - 0.48f * GaitState.AimAlpha);
	const float ShoulderYawLeft = Swing * Prof.ShoulderSwing;
	const float TurnYawLeft = FMath::Clamp(-WrapAngleRad(GaitState.ChestYawRad - NewHeading), -0.58f, 0.58f);
	const float LookYawLeft = FMath::Clamp(-WrapAngleRad(GaitState.GazeYawRad - NewHeading) - TurnYawLeft, -0.32f, 0.32f);

	GaitState.ChestDropCm = (Dt <= 0.0f)
		? GaitState.PelvisDropCm
		: FMath::Lerp(GaitState.ChestDropCm, GaitState.PelvisDropCm, 1.0f - FMath::Exp(-Dt * 9.0f));
	const float SettleCm = FMath::Clamp(GaitState.PelvisDropCm - GaitState.ChestDropCm, -2.5f, 2.5f);
	const float ChestRollRight = Lateral * Gait * 0.045f - GaitState.Weight * 0.043f - FMath::Clamp(YawRateLeft * (SpeedCm * 0.01f) * 0.009f, -0.065f, 0.065f);

	const FTransform ChestLocalDelta = MakePivotDelta(
		GaitState.ChestBind,
		MakeGaitQuat(
			TurnYawLeft + ShoulderYawLeft - PelvisYawLeft * 0.88f,
			Breath * 0.012f * BreathAmp + Forward * Gait * Prof.LeanRad - SettleCm * 0.0065f - Kick - HitRecoilRad - GaitState.AimAlpha * 0.025f,
			ChestRollRight - PelvisRollRight * 0.62f + HitRollRad),
		FVector(-SwayLeftCm * 0.20f, -2.3f * GaitState.RecoilKick, SettleCm * 0.55f + Breath * 0.45f * BreathAmp));
	const FTransform ChestDelta = ChestLocalDelta * PelvisDelta;
	BoneDeltas.Add(FName(TEXT("Chest")), ChestDelta);

	const float HeadSnapPitch = -0.55f * HeadshotStaggerAlpha;
	const float HeadSnapYaw = ((SlotIndex % 2) == 0 ? 0.28f : -0.28f) * HeadshotStaggerAlpha;
	const FTransform HeadLocalDelta = MakePivotDelta(
		GaitState.HeadBind,
		MakeGaitQuat(
			LookYawLeft - ShoulderYawLeft * 0.72f + HeadSnapYaw,
			-Forward * Gait * Prof.LeanRad * 0.62f + HitRecoilRad * 0.25f + Kick * 0.32f + HeadSnapPitch,
			-ChestRollRight * 0.70f - HitRollRad * 0.27f));
	BoneDeltas.Add(FName(TEXT("Head")), HeadLocalDelta * ChestDelta);

	// Upper limbs: Free-arm brawlers (Goblin/Loader/Juggernaut/Bastion) vs Two-handed Weapon Grip IK (Raider/Trooper/Stalker/Reaper/Prism/Boss)
	float HandToGripErrCm = 0.0f;
	if (Prof.bFreeArms)
	{
		for (int32 i = 0; i < 2; ++i)
		{
			const float SideSign = (i == 0) ? 1.0f : -1.0f;
			const float ArmAmp = (EnemyKind == EFrontierEnemyKind::Goblin)
				? ((i == 0) ? 0.85f : 0.48f)
				: (EnemyKind == EFrontierEnemyKind::Bastion)
					? ((i == 0) ? 0.14f : 0.52f)
					: (EnemyKind == EFrontierEnemyKind::Juggernaut ? 0.40f : 0.24f);
			const float TelegraphRaise = (i == 1 ? -0.45f : -0.22f) * GaitState.AimAlpha;
			const FTransform UpperLocal = MakePivotDelta(
				GaitState.Arms[i].Origin,
				MakeGaitQuat(-TurnYawLeft * 0.16f, SideSign * Swing * ArmAmp - Kick + TelegraphRaise, SideSign * GaitState.Weight * 0.02f));
			const FTransform UpperDelta = UpperLocal * ChestDelta;
			const FTransform ForeLocal = MakePivotDelta(
				GaitState.Arms[i].Mid,
				MakeGaitQuat(0.0f, -0.09f * FMath::Abs(Swing) - GaitState.AimAlpha * 0.22f, 0.0f));
			const FTransform ForeDelta = ForeLocal * UpperDelta;

			const TCHAR* UpperName = (i == 0) ? TEXT("LeftUpperArm") : TEXT("RightUpperArm");
			const TCHAR* ForeName = (i == 0) ? TEXT("LeftForearm") : TEXT("RightForearm");
			const TCHAR* HandName = (i == 0) ? TEXT("LeftHand") : TEXT("RightHand");
			BoneDeltas.Add(FName(UpperName), UpperDelta);
			BoneDeltas.Add(FName(ForeName), ForeDelta);
			BoneDeltas.Add(FName(HandName), ForeDelta);
		}
		if (GaitState.PropBoneName != NAME_None)
		{
			BoneDeltas.Add(GaitState.PropBoneName, (EnemyKind == EFrontierEnemyKind::Goblin) ? BoneDeltas[FName(TEXT("RightHand"))] : ChestDelta);
		}
	}
	else
	{
		// Solve both arms in Chest space so LeftHand & RightHand stay locked onto the weapon Grip
		const float ScytheSweep = (EnemyKind == EFrontierEnemyKind::Reaper) ? (GaitState.AimAlpha * 0.34f + Swing * 0.15f) : 0.0f;
		const FTransform GripInChest = MakePivotDelta(
			GaitState.GripBind,
			MakeGaitQuat(
				-ShoulderYawLeft * 0.55f - TurnYawLeft * 0.16f + ScytheSweep,
				-0.62f * Kick - 0.045f * GaitState.AimAlpha + 0.010f * Breath * BreathAmp + SettleCm * 0.0072f,
				-ChestRollRight * 0.45f - ScytheSweep * 0.35f),
			FVector(0.6f * GaitState.Weight, -3.6f * GaitState.RecoilKick - Gait * 0.5f, 1.4f * GaitState.AimAlpha + 0.3f * Breath * BreathAmp + SettleCm * 0.40f));

		for (int32 i = 0; i < 2; ++i)
		{
			const float SideSign = (i == 0) ? 1.0f : -1.0f;
			const FHumanoidLimbBind& Arm = GaitState.Arms[i];
			const FVector ShoulderInChest(
				Arm.Origin.X,
				Arm.Origin.Y - 0.7f * GaitState.RecoilKick - SideSign * (1.4f * Swing + 1.8f * TurnYawLeft),
				Arm.Origin.Z + 0.4f * GaitState.AimAlpha + 0.3f * GaitState.RecoilKick - SideSign * GaitState.Weight * Gait * 0.9f);
			FVector WristTargetInChest = GripInChest.TransformPosition(Arm.Tip);
			const FVector DesiredWrist = WristTargetInChest;

			FVector ElbowPole(
				Arm.Pole.X + SideSign * (0.15f * GaitState.RecoilKick + 0.07f * Gait) + Swing * 0.075f,
				Arm.Pole.Y + SideSign * TurnYawLeft * 0.15f,
				Arm.Pole.Z - SideSign * Swing * 0.08f);
			ElbowPole = ElbowPole.GetSafeNormal();
			if (ElbowPole.IsNearlyZero())
			{
				ElbowPole = FVector(SideSign * 0.4f, -0.9f, -0.15f).GetSafeNormal();
			}

			FVector SolvedElbow = FVector::ZeroVector;
			FTransform UpperInChest, ForeInChest;
			SolveTwoBoneIk(
				Arm.Origin, Arm.Mid, Arm.Tip,
				Arm.ProximalLen, Arm.DistalLen,
				ShoulderInChest, WristTargetInChest, ElbowPole,
				SolvedElbow, UpperInChest, ForeInChest);

			HandToGripErrCm = FMath::Max(HandToGripErrCm, FVector::Dist(WristTargetInChest, DesiredWrist));

			const TCHAR* UpperName = (i == 0) ? TEXT("LeftUpperArm") : TEXT("RightUpperArm");
			const TCHAR* ForeName = (i == 0) ? TEXT("LeftForearm") : TEXT("RightForearm");
			BoneDeltas.Add(FName(UpperName), UpperInChest * ChestDelta);
			BoneDeltas.Add(FName(ForeName), ForeInChest * ChestDelta);
		}

		const FTransform GripDelta = GripInChest * ChestDelta;
		if (GaitState.PropBoneName != NAME_None)
		{
			BoneDeltas.Add(GaitState.PropBoneName, GripDelta);
		}
		BoneDeltas.Add(FName(TEXT("LeftHand")), GripDelta);
		BoneDeltas.Add(FName(TEXT("RightHand")), GripDelta);
	}

	// Boss & Prism chest-mounted sundial / clock dials spin cleanly around their forward spindle (+Y_cs = RollRight)
	if (GaitState.bHasDials)
	{
		const float SpinBoost = bEnraged ? 2.6f : 1.0f;
		const float LeftRate = ((EnemyKind == EFrontierEnemyKind::Prism) ? 0.65f : 0.90f) * SpinBoost;
		const float RightRate = ((EnemyKind == EFrontierEnemyKind::Prism) ? -1.45f : -1.05f) * SpinBoost;
		BoneDeltas.Add(FName(TEXT("DialLeft")), MakePivotDelta(GaitState.DialBind[0], MakeGaitQuat(0.0f, 0.0f, AnimTime * LeftRate)) * ChestDelta);
		BoneDeltas.Add(FName(TEXT("DialRight")), MakePivotDelta(GaitState.DialBind[1], MakeGaitQuat(0.0f, 0.0f, AnimTime * RightRate)) * ChestDelta);
	}

	// Rotate finished pose from Heading frame back into Actor ComponentSpace so boots stay 100% world-locked
	const float RootCorrRad = WrapAngleRad(NewHeading - ActorYawRad);
	if (FMath::Abs(RootCorrRad) > 1e-5f)
	{
		const FTransform RootCorr(FQuat(FVector::UpVector, RootCorrRad), FVector::ZeroVector, FVector::OneVector);
		for (auto& Pair : BoneDeltas)
		{
			Pair.Value = Pair.Value * RootCorr;
		}
	}

	WriteFullBoneDeltas(BoneDeltas);

	// Measure exact solved joint continuity error (thigh->shin & shin->foot) for runtime verification
	float MaxJointErr = 0.0f;
	for (int32 i = 0; i < 2; ++i)
	{
		const FHumanoidLimbBind& B = GaitState.Legs[i].Bind;
		const FTransform& ThighD = BoneDeltas[FName(i == 0 ? TEXT("LeftThigh") : TEXT("RightThigh"))];
		const FTransform& ShinD = BoneDeltas[FName(i == 0 ? TEXT("LeftShin") : TEXT("RightShin"))];
		const FTransform& FootD = BoneDeltas[FName(i == 0 ? TEXT("LeftFoot") : TEXT("RightFoot"))];
		const float KneeErr = FVector::Dist(ThighD.TransformPosition(B.Mid), ShinD.TransformPosition(B.Mid));
		const float AnkleErr = FVector::Dist(ShinD.TransformPosition(B.Tip), FootD.TransformPosition(B.Tip));
		MaxJointErr = FMath::Max(MaxJointErr, FMath::Max(KneeErr, AnkleErr));
	}

	LastMaxJointErrorCm = MaxJointErr;
	LastFootStrideSpreadCm = FVector::Dist2D(
		BoneDeltas[FName(TEXT("LeftFoot"))].TransformPosition(GaitState.Legs[0].Bind.Tip),
		BoneDeltas[FName(TEXT("RightFoot"))].TransformPosition(GaitState.Legs[1].Bind.Tip));
	LastMaxFootLiftCm = MaxLiftCm;
	LastHandToGripErrorCm = HandToGripErrCm;
	LastProceduralBoneAngleDeg = FMath::Max(
		4.0f,
		MaxKneeBendDeg + FMath::Abs(GaitState.StrideSwing) * 26.0f + HeadshotStaggerAlpha * 32.0f + GaitState.AimAlpha * 14.0f);

	GaitState.PrevLoc = CurLoc;
}

void AFrontierEnemyActor::ApplyProceduralRig(float DeltaSeconds, float HorizontalSpeedCm, const FVector& PlayerLocation)
{
	if (!EnemyMesh || BaseBoneTransforms.Num() == 0)
	{
		return;
	}

	if (RigType == EFrontierEnemyRig::Humanoid16 || RigType == EFrontierEnemyRig::Humanoid18Boss)
	{
		if (GaitState.bHasCompleteHumanoidRig)
		{
			if (EnemyKind == EFrontierEnemyKind::Weaver)
			{
				ApplyWeaverGlideRig(DeltaSeconds);
			}
			else
			{
				ApplyHumanoidIkLocomotion(
					DeltaSeconds,
					GetActorLocation(),
					FMath::DegreesToRadians(GetActorRotation().Yaw),
					BaseVisualScale);
			}
			return;
		}
	}

	if (RigType == EFrontierEnemyRig::AerialArchon)
	{
		const float Flap = 28.0f * FMath::Sin(AnimTime * 5.6f);
		LastProceduralBoneAngleDeg = FMath::Abs(Flap);
		ApplyBoneDelta(FName(TEXT("LeftWing")), FRotator(0.0f, 0.0f, Flap));
		ApplyBoneDelta(FName(TEXT("RightWing")), FRotator(0.0f, 0.0f, -Flap));
		ApplyBoneDelta(FName(TEXT("LeftArm")), FRotator(12.0f * FMath::Cos(AnimTime * 3.0f), 0.0f, 0.0f));
		ApplyBoneDelta(FName(TEXT("RightArm")), FRotator(-12.0f * FMath::Cos(AnimTime * 3.0f), 0.0f, 0.0f));
	}
	else if (RigType == EFrontierEnemyRig::AerialLeviathan)
	{
		const float Spin = FMath::Fmod(AnimTime * 460.0f, 360.0f);
		LastProceduralBoneAngleDeg = 45.0f;
		ApplyBoneDelta(FName(TEXT("Propeller")), FRotator(0.0f, 0.0f, Spin));
	}
	else if (RigType == EFrontierEnemyRig::AerialPulsar)
	{
		const float Spin = FMath::Fmod(AnimTime * 165.0f, 360.0f);
		LastProceduralBoneAngleDeg = 45.0f;
		ApplyBoneDelta(FName(TEXT("OuterRing")), FRotator(0.0f, Spin, 0.0f));
		ApplyBoneDelta(FName(TEXT("MiddleRing")), FRotator(Spin * 1.25f, 0.0f, 0.0f));
		ApplyBoneDelta(FName(TEXT("InnerRing")), FRotator(0.0f, 0.0f, -Spin * 1.6f));
	}
	else if (RigType == EFrontierEnemyRig::AerialTesseract)
	{
		const float Spin = FMath::Fmod(AnimTime * 110.0f, 360.0f);
		LastProceduralBoneAngleDeg = 45.0f;
		ApplyBoneDelta(FName(TEXT("DialFront")), FRotator(0.0f, 0.0f, Spin));
		ApplyBoneDelta(FName(TEXT("DialBack")), FRotator(0.0f, 0.0f, -Spin));
		ApplyBoneDelta(FName(TEXT("DialLeft")), FRotator(Spin, 0.0f, 0.0f));
		ApplyBoneDelta(FName(TEXT("DialRight")), FRotator(-Spin, 0.0f, 0.0f));
		ApplyBoneDelta(FName(TEXT("DialTop")), FRotator(0.0f, Spin, 0.0f));
		ApplyBoneDelta(FName(TEXT("DialBottom")), FRotator(0.0f, -Spin, 0.0f));
	}
}

bool AFrontierEnemyActor::ApplyDamage(float Amount, bool bIsHeadshot)
{
	if (!IsEnemyAlive())
	{
		return false;
	}
	const float FinalDmg = FMath::Max(1.0f, Amount * (bIsHeadshot ? 2.0f : 1.0f));
	CurrentHP = FMath::Max(0.0f, CurrentHP - FinalDmg);
	HitFlinchAlpha = 1.0f;
	if (bIsHeadshot)
	{
		HeadshotStaggerAlpha = 1.0f;
		// Precision headshots stagger enemy attack windups
		if (AttackTelegraphSec > 0.0f)
		{
			AttackTelegraphSec = FMath::Min(0.62f, AttackTelegraphSec + 0.24f);
		}
	}

	if (bIsBoss && !bEnraged && CurrentHP > 0.0f && CurrentHP <= MaxHP * 0.5f)
	{
		bEnraged = true;
		bJustEnraged = true;
		AttackCooldownSec = 0.55f;
		UE_LOG(LogFrontier, Log, TEXT("Boss entered Phase 2 Enrage (HP=%.0f/%.0f)"), CurrentHP, MaxHP);
	}

	if (CurrentHP <= 0.0f)
	{
		bDying = true;
		DeathElapsed = 0.0f;
		UE_LOG(LogFrontier, Log, TEXT("Enemy defeated: %s (Headshot=%d)"), *GetEnemyDisplayName(), bIsHeadshot ? 1 : 0);
		return true;
	}

	// Agile Stalker & Reaper assassins trigger an evasive lateral dodge-step on non-lethal hit
	if ((EnemyKind == EFrontierEnemyKind::Stalker || EnemyKind == EFrontierEnemyKind::Reaper) && DodgeCooldownSec <= 0.0f)
	{
		const FVector RightDir = FVector::CrossProduct(FVector::UpVector, GetActorForwardVector()).GetSafeNormal2D();
		if (!RightDir.IsNearlyZero())
		{
			DodgeVelocity = RightDir * (820.0f * DodgeFlipSign);
			DodgeFlipSign = -DodgeFlipSign;
			DodgeRemainingSec = 0.28f;
			DodgeCooldownSec = 2.4f;
			++DodgesTriggeredCount;
			if (UWorld* World = GetWorld())
			{
				AFrontierCombatVfx::SpawnImpactSpark(World, GetBodyTargetWorld(), FLinearColor(0.24f, 0.90f, 1.0f, 1.0f), 26.0f, 0.20f);
			}
		}
	}
	return false;
}

FString AFrontierEnemyActor::GetEnemyDisplayName() const
{
	return FString(GetEnemySpec(EnemyKind).DisplayName);
}

FString AFrontierEnemyActor::GetLoadedMeshName() const
{
	return (EnemyMesh && EnemyMesh->GetSkinnedAsset()) ? EnemyMesh->GetSkinnedAsset()->GetName() : TEXT("");
}

int32 AFrontierEnemyActor::GetBoneCount() const
{
	return EnemyMesh ? EnemyMesh->GetNumBones() : 0;
}

FVector AFrontierEnemyActor::GetBodyTargetWorld() const
{
	const FFrontierEnemySpec& Spec = GetEnemySpec(EnemyKind);
	if (bAerial)
	{
		return GetActorLocation();
	}
	return GetActorLocation() + FVector(0.0f, 0.0f, Spec.BodyHeightCm * 0.52f * BaseVisualScale);
}

FVector AFrontierEnemyActor::GetHeadTargetWorld() const
{
	if (bHasHeadBone && EnemyMesh && EnemyMesh->GetSkinnedAsset())
	{
		const FVector BoneLoc = EnemyMesh->GetBoneLocationByName(FName(TEXT("Head")), EBoneSpaces::WorldSpace);
		if (!BoneLoc.IsNearlyZero())
		{
			return BoneLoc;
		}
	}
	const FFrontierEnemySpec& Spec = GetEnemySpec(EnemyKind);
	return GetActorLocation() + FVector(0.0f, 0.0f, (bAerial ? 40.0f : Spec.BodyHeightCm * 0.86f * BaseVisualScale));
}

FVector AFrontierEnemyActor::GetMarkerAnchorWorld() const
{
	const FFrontierEnemySpec& Spec = GetEnemySpec(EnemyKind);
	const float TopZ = bAerial ? (Spec.BodyHeightCm * 0.55f) : (Spec.BodyHeightCm * BaseVisualScale + 54.0f);
	return GetActorLocation() + FVector(0.0f, 0.0f, TopZ);
}

float AFrontierEnemyActor::GetBodyHitRadiusCm() const
{
	return GetEnemySpec(EnemyKind).BodyRadiusCm * BaseVisualScale * 1.25f;
}

float AFrontierEnemyActor::GetHeadHitRadiusCm() const
{
	return GetEnemySpec(EnemyKind).HeadRadiusCm * BaseVisualScale * 1.30f;
}
