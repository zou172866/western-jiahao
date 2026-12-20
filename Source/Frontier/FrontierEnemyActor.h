#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FrontierEnemyActor.generated.h"

class UPointLightComponent;
class UPoseableMeshComponent;

UENUM(BlueprintType)
enum class EFrontierEnemyKind : uint8
{
	Goblin     UMETA(DisplayName = "Goblin"),
	Loader     UMETA(DisplayName = "Loader"),
	Raider     UMETA(DisplayName = "Raider"),
	Trooper    UMETA(DisplayName = "Trooper"),
	Stalker    UMETA(DisplayName = "Stalker"),
	Weaver     UMETA(DisplayName = "Weaver"),
	Reaper     UMETA(DisplayName = "Reaper"),
	Juggernaut UMETA(DisplayName = "Juggernaut"),
	Bastion    UMETA(DisplayName = "Bastion"),
	Prism      UMETA(DisplayName = "Prism"),
	Boss       UMETA(DisplayName = "Boss"),
	Archon     UMETA(DisplayName = "Archon"),
	Leviathan  UMETA(DisplayName = "Leviathan"),
	Pulsar     UMETA(DisplayName = "Pulsar"),
	Tesseract  UMETA(DisplayName = "Tesseract"),
};

enum class EFrontierEnemyRig : uint8
{
	Humanoid16,
	Humanoid18Boss,
	AerialArchon,
	AerialLeviathan,
	AerialPulsar,
	AerialTesseract,
};

struct FFrontierEnemyAttackEvent
{
	bool bTriggered = false;
	bool bTelegraphStarted = false;
	bool bMelee = false;
	bool bShockwaveSlam = false;
	float SlamRadiusCm = 0.0f;
	FVector Origin = FVector::ZeroVector;
	FVector Direction = FVector::ForwardVector;
	float Damage = 10.0f;
	float BoltSpeedCm = 1200.0f;
	FLinearColor Color = FLinearColor(1.0f, 0.34f, 0.10f, 1.0f);
	int32 BurstCount = 1;
	float SpreadDeg = 0.0f;
};

struct FFrontierEnemySpec
{
	EFrontierEnemyKind Kind = EFrontierEnemyKind::Goblin;
	EFrontierEnemyRig Rig = EFrontierEnemyRig::Humanoid16;
	const TCHAR* CodeName = TEXT("goblin");
	const TCHAR* DisplayName = TEXT("矿坑哥布林");
	const TCHAR* AssetPath = nullptr;
	bool bAerial = false;
	bool bBoss = false;
	float MaxHP = 100.0f;
	float MoveSpeedCm = 340.0f;
	float PreferredRangeCm = 460.0f;
	float BodyRadiusCm = 52.0f;
	float BodyHeightCm = 165.0f;
	float HeadRadiusCm = 28.0f;
	float VisualScale = 1.0f;
};

/**
 * Runtime enemy actor supporting all 15 imported /Game/Frontier/Models/Enemies/* SkeletalMeshes:
 * - 16-bone V2 humanoids (goblin, loader, raider, trooper, stalker, weaver, reaper, juggernaut, bastion)
 * - 18-bone dial elites/bosses (boss, prism)
 * - Aerial/mechanical custom rigs (archon, leviathan, pulsar, tesseract)
 */
UCLASS()
class FRONTIER_API AFrontierEnemyActor : public AActor
{
	GENERATED_BODY()

public:
	AFrontierEnemyActor();

	static const FFrontierEnemySpec& GetEnemySpec(EFrontierEnemyKind Kind);

	void InitializeEnemy(EFrontierEnemyKind InKind, const FVector& InSpawnLocation, int32 InSlotIndex);
	void SetEnemyActive(bool bInActive);
	void TickEnemy(
		float DeltaSeconds,
		const FVector& PlayerLocation,
		bool bCanAttack = true,
		FFrontierEnemyAttackEvent* OutAttack = nullptr,
		const FVector& FlankSeparationDir = FVector::ZeroVector);

	/** Applies damage; returns true if this hit killed the enemy. */
	bool ApplyDamage(float Amount, bool bIsHeadshot);

	void ApplyKnockbackImpulse(const FVector& ImpulseCmPerSec);

	UFUNCTION(BlueprintPure, Category = "Frontier|Enemy")
	float GetKnockbackSpeedCm() const { return KnockbackVelocity.Size2D(); }

	UFUNCTION(BlueprintPure, Category = "Frontier|Enemy")
	float GetAuraLightIntensity() const;

	UFUNCTION(BlueprintPure, Category = "Frontier|Enemy")
	bool IsEnraged() const { return bEnraged; }

	bool ConsumeJustEnraged();

	UFUNCTION(BlueprintPure, Category = "Frontier|Enemy")
	bool IsEnemyActive() const { return bEnemyActive; }

	UFUNCTION(BlueprintPure, Category = "Frontier|Enemy")
	bool IsEnemyAlive() const { return bEnemyActive && !bDying && CurrentHP > 0.0f; }

	UFUNCTION(BlueprintPure, Category = "Frontier|Enemy")
	bool IsBossEnemy() const { return bIsBoss; }

	UFUNCTION(BlueprintPure, Category = "Frontier|Enemy")
	EFrontierEnemyKind GetEnemyKind() const { return EnemyKind; }

	UFUNCTION(BlueprintPure, Category = "Frontier|Enemy")
	FString GetEnemyDisplayName() const;

	UFUNCTION(BlueprintPure, Category = "Frontier|Enemy")
	FString GetLoadedMeshName() const;

	UFUNCTION(BlueprintPure, Category = "Frontier|Enemy")
	int32 GetBoneCount() const;

	UFUNCTION(BlueprintPure, Category = "Frontier|Enemy")
	float GetCurrentHP() const { return CurrentHP; }

	UFUNCTION(BlueprintPure, Category = "Frontier|Enemy")
	float GetMaxHP() const { return MaxHP; }

	UFUNCTION(BlueprintPure, Category = "Frontier|Enemy")
	float GetHealthFraction() const { return MaxHP > SMALL_NUMBER ? FMath::Clamp(CurrentHP / MaxHP, 0.0f, 1.0f) : 0.0f; }

	UFUNCTION(BlueprintPure, Category = "Frontier|Enemy")
	float GetFloorGapCm() const { return LastFloorGapCm; }

	UFUNCTION(BlueprintPure, Category = "Frontier|Enemy")
	float GetLastProceduralBoneAngleDeg() const { return LastProceduralBoneAngleDeg; }

	UFUNCTION(BlueprintPure, Category = "Frontier|Enemy")
	float GetHeadshotStaggerAlpha() const { return HeadshotStaggerAlpha; }

	UFUNCTION(BlueprintPure, Category = "Frontier|Enemy")
	bool IsTelegraphingAttack() const { return AttackTelegraphSec > 0.0f; }

	UFUNCTION(BlueprintPure, Category = "Frontier|Enemy")
	bool IsDodging() const { return DodgeRemainingSec > 0.0f; }

	UFUNCTION(BlueprintPure, Category = "Frontier|Enemy")
	int32 GetDodgesTriggeredCount() const { return DodgesTriggeredCount; }

	UFUNCTION(BlueprintPure, Category = "Frontier|Enemy")
	float GetMaxJointContinuityErrorCm() const { return LastMaxJointErrorCm; }

	UFUNCTION(BlueprintPure, Category = "Frontier|Enemy")
	float GetFootStrideSpreadCm() const { return LastFootStrideSpreadCm; }

	UFUNCTION(BlueprintPure, Category = "Frontier|Enemy")
	float GetCurrentFootLiftCm() const { return LastMaxFootLiftCm; }

	UFUNCTION(BlueprintPure, Category = "Frontier|Enemy")
	float GetHandToGripMaxErrorCm() const { return LastHandToGripErrorCm; }

	FVector GetBodyTargetWorld() const;
	FVector GetHeadTargetWorld() const;
	FVector GetMarkerAnchorWorld() const;
	float GetBodyHitRadiusCm() const;
	float GetHeadHitRadiusCm() const;

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Frontier|Enemy")
	TObjectPtr<UPoseableMeshComponent> EnemyMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Frontier|Enemy")
	TObjectPtr<UPointLightComponent> BossAuraLight;

private:
	struct FHumanoidLimbBind
	{
		FVector Origin = FVector::ZeroVector;
		FVector Mid = FVector::ZeroVector;
		FVector Tip = FVector::ZeroVector;
		FVector Pole = FVector(0.0f, 1.0f, 0.0f);
		float ProximalLen = 40.0f;
		float DistalLen = 40.0f;
		bool bValid = false;
	};

	struct FHumanoidLegState
	{
		FHumanoidLimbBind Bind;
		FVector2D WorldXY = FVector2D::ZeroVector;
		float WorldYawRad = 0.0f;
		FVector2D FromXY = FVector2D::ZeroVector;
		float FromYawRad = 0.0f;
		FVector2D GoalXY = FVector2D::ZeroVector;
		float GoalYawRad = 0.0f;
		float ElapsedSec = 0.0f;
		float DurationSec = 0.0f;
		float LiftCm = 0.0f;
		float PitchRad = 0.0f;
	};

	struct FHumanoidGaitState
	{
		bool bInitialized = false;
		FVector PrevLoc = FVector::ZeroVector;
		float HeadingYawRad = 0.0f;
		float ChestYawRad = 0.0f;
		float GazeYawRad = 0.0f;
		FVector2D VelXY = FVector2D::ZeroVector;
		float YawRateRad = 0.0f;
		float StepAccum = 0.90f;
		int32 NextLeg = 0;
		bool bFromRest = true;
		float Weight = 0.0f;
		float StrideSwing = 0.0f;
		float PelvisDropCm = 0.0f;
		float ChestDropCm = 0.0f;
		float AimAlpha = 0.0f;
		float RecoilKick = 0.0f;
		FHumanoidLegState Legs[2];
		FHumanoidLimbBind Arms[2];
		FVector PelvisBind = FVector::ZeroVector;
		FVector ChestBind = FVector::ZeroVector;
		FVector HeadBind = FVector::ZeroVector;
		FVector GripBind = FVector::ZeroVector;
		FName PropBoneName = FName(TEXT("Grip"));
		FVector DialBind[2] = { FVector::ZeroVector, FVector::ZeroVector };
		bool bHasDials = false;
		bool bHasCompleteHumanoidRig = false;
	};

	void CaptureBaseBoneTransforms();
	void InitHumanoidGaitRig();
	void ResetHumanoidFootAnchors(const FVector& CurLoc, float ActorYawRad, float Scale);
	void ApplyHumanoidIkLocomotion(float DeltaSeconds, const FVector& CurLoc, float ActorYawRad, float Scale);
	void ApplyWeaverGlideRig(float DeltaSeconds);
	void ApplyProceduralRig(float DeltaSeconds, float HorizontalSpeedCm, const FVector& PlayerLocation);
	void ApplyBoneDelta(FName BoneName, const FRotator& DeltaRot, const FVector& DeltaTranslation = FVector::ZeroVector);
	void WriteFullBoneDeltas(const TMap<FName, FTransform>& BoneDeltas);
	bool TraceFloorAt(const FVector& Pos, float& OutFloorZ) const;

	EFrontierEnemyKind EnemyKind = EFrontierEnemyKind::Goblin;
	EFrontierEnemyRig RigType = EFrontierEnemyRig::Humanoid16;
	bool bAerial = false;
	bool bIsBoss = false;
	bool bEnemyActive = false;
	bool bDying = false;

	FVector HomeLocation = FVector::ZeroVector;
	FVector KnockbackVelocity = FVector::ZeroVector;
	FVector DodgeVelocity = FVector::ZeroVector;
	float DodgeRemainingSec = 0.0f;
	float DodgeCooldownSec = 0.0f;
	float DodgeFlipSign = 1.0f;
	int32 DodgesTriggeredCount = 0;
	int32 SlotIndex = 0;
	float MaxHP = 100.0f;
	float CurrentHP = 100.0f;
	float AnimTime = 0.0f;
	float StridePhase = 0.0f;
	float HitFlinchAlpha = 0.0f;
	float HeadshotStaggerAlpha = 0.0f;
	float AttackCooldownSec = 1.8f;
	float AttackTelegraphSec = 0.0f;
	float AttackTelegraphAlpha = 0.0f;
	bool bEnraged = false;
	bool bJustEnraged = false;
	float DeathElapsed = 0.0f;
	float FloorTraceCooldown = 0.0f;
	float CachedFloorZ = 0.0f;
	bool bHasCachedFloorZ = false;
	float LastFloorGapCm = 0.0f;
	float LastProceduralBoneAngleDeg = 0.0f;
	float LastMaxJointErrorCm = 0.0f;
	float LastFootStrideSpreadCm = 0.0f;
	float LastMaxFootLiftCm = 0.0f;
	float LastHandToGripErrorCm = 0.0f;
	float BaseVisualScale = 1.0f;

	TArray<FName> OrderedBoneNames;
	TMap<FName, FTransform> BaseBoneTransforms;
	FHumanoidGaitState GaitState;
	bool bHasHeadBone = false;
};
