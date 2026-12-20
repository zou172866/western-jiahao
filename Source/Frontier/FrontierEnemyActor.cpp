#include "FrontierEnemyActor.h"
#include "Frontier.h"
#include "FrontierCombatVfx.h"

#include "Components/PointLightComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"

namespace FrontierEnemyCatalog
{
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
	BaseBoneTransforms.Reset();
	bHasHeadBone = false;
	if (!EnemyMesh || !EnemyMesh->GetSkinnedAsset())
	{
		return;
	}
	const FReferenceSkeleton& RefSkel = EnemyMesh->GetSkinnedAsset()->GetRefSkeleton();
	const int32 NumBones = RefSkel.GetNum();
	for (int32 i = 0; i < NumBones; ++i)
	{
		const FName BoneName = RefSkel.GetBoneName(i);
		const FTransform BaseXform = EnemyMesh->GetBoneTransformByName(BoneName, EBoneSpaces::ComponentSpace);
		BaseBoneTransforms.Add(BoneName, BaseXform);
		if (BoneName == FName(TEXT("Head")))
		{
			bHasHeadBone = true;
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

void AFrontierEnemyActor::ApplyProceduralRig(float DeltaSeconds, float HorizontalSpeedCm, const FVector& PlayerLocation)
{
	if (!EnemyMesh || BaseBoneTransforms.Num() == 0)
	{
		return;
	}

	const float StrideNorm = FMath::Clamp(HorizontalSpeedCm / 320.0f, 0.25f, 1.35f);
	StridePhase += DeltaSeconds * (4.2f + StrideNorm * 3.8f);

	if (RigType == EFrontierEnemyRig::Humanoid16 || RigType == EFrontierEnemyRig::Humanoid18Boss)
	{
		const float S = FMath::Sin(StridePhase);
		const float C = FMath::Cos(StridePhase);
		const float LegSwing = (bIsBoss ? 19.0f : 26.0f) * S * FMath::Min(1.0f, StrideNorm);
		const float ArmSwing = (bIsBoss ? 16.0f : 22.0f) * S;
		const float BobZ = FMath::Abs(S) * (bIsBoss ? 6.5f : 8.5f);
		const float FlinchPitch = -16.0f * HitFlinchAlpha - 14.0f * HeadshotStaggerAlpha;
		const float HeadSnapPitch = -34.0f * HeadshotStaggerAlpha;
		const float HeadSnapYaw = ((SlotIndex % 2) == 0 ? 18.0f : -18.0f) * HeadshotStaggerAlpha;

		LastProceduralBoneAngleDeg = FMath::Abs(LegSwing) + FMath::Abs(ArmSwing) + FMath::Abs(HeadSnapPitch);

		ApplyBoneDelta(FName(TEXT("Pelvis")), FRotator(FlinchPitch * 0.4f, S * 5.0f, C * 3.0f), FVector(0.0f, 0.0f, BobZ));
		ApplyBoneDelta(FName(TEXT("Chest")), FRotator(FlinchPitch, -S * 7.5f, 0.0f));
		ApplyBoneDelta(FName(TEXT("Head")), FRotator(FlinchPitch * 0.6f + HeadSnapPitch + 4.0f * C, S * 8.0f + HeadSnapYaw, 0.0f));

		ApplyBoneDelta(FName(TEXT("LeftThigh")), FRotator(LegSwing, 0.0f, 0.0f));
		ApplyBoneDelta(FName(TEXT("RightThigh")), FRotator(-LegSwing, 0.0f, 0.0f));
		ApplyBoneDelta(FName(TEXT("LeftShin")), FRotator(FMath::Max(0.0f, -LegSwing * 0.85f), 0.0f, 0.0f));
		ApplyBoneDelta(FName(TEXT("RightShin")), FRotator(FMath::Max(0.0f, LegSwing * 0.85f), 0.0f, 0.0f));

		const float TelegraphArmLift = 38.0f * AttackTelegraphAlpha;
		ApplyBoneDelta(FName(TEXT("LeftUpperArm")), FRotator(-ArmSwing - TelegraphArmLift * 0.6f, 0.0f, -6.0f - 12.0f * AttackTelegraphAlpha));
		ApplyBoneDelta(FName(TEXT("RightUpperArm")), FRotator(ArmSwing + 10.0f - TelegraphArmLift, 0.0f, 6.0f + 12.0f * AttackTelegraphAlpha));
		ApplyBoneDelta(FName(TEXT("LeftForearm")), FRotator(-14.0f - 8.0f * C - TelegraphArmLift * 0.4f, 0.0f, 0.0f));
		ApplyBoneDelta(FName(TEXT("RightForearm")), FRotator(-18.0f + 8.0f * C - TelegraphArmLift * 0.5f, 0.0f, 0.0f));

		if (RigType == EFrontierEnemyRig::Humanoid18Boss)
		{
			const float SpinRate = bEnraged ? 340.0f : 135.0f;
			const float SpinDeg = FMath::Fmod(AnimTime * SpinRate, 360.0f);
			ApplyBoneDelta(FName(TEXT("DialLeft")), FRotator(0.0f, 0.0f, SpinDeg));
			ApplyBoneDelta(FName(TEXT("DialRight")), FRotator(0.0f, 0.0f, -SpinDeg));
		}
	}
	else if (RigType == EFrontierEnemyRig::AerialArchon)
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
