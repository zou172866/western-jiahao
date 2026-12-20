#pragma once

#include "CoreMinimal.h"
#include "FrontierArsenal.h"
#include "GameFramework/Character.h"
#include "ProceduralMeshComponent.h"
#include "FrontierCharacter.generated.h"

class UCameraComponent;
class UPointLightComponent;
class UPoseableMeshComponent;
class UProceduralMeshComponent;
class USceneComponent;
class USkeletalMesh;
class USkeletalMeshComponent;
class UStaticMesh;
class UStaticMeshComponent;

UCLASS()
class FRONTIER_API AFrontierCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	AFrontierCharacter();

	// Physics constants matching native/player.gd (1 m = 100 cm).
	static constexpr float StandingHeightCm = 182.0f;
	static constexpr float StandingHalfHeightCm = 91.0f;
	static constexpr float CrouchedHeightCm = 124.0f;
	static constexpr float CrouchedHalfHeightCm = 62.0f;
	static constexpr float CapsuleRadiusCm = 42.0f;
	static constexpr float StandingEyeHeightCm = 166.0f;
	static constexpr float CrouchedEyeHeightCm = 116.0f;
	static constexpr float StandingEyeOffsetZ = StandingEyeHeightCm - StandingHalfHeightCm; // +75 cm
	static constexpr float CrouchedEyeOffsetZ = CrouchedEyeHeightCm - CrouchedHalfHeightCm; // +54 cm
	static constexpr float WalkSpeedCm = 660.0f;
	static constexpr float SprintSpeedCm = 891.0f;
	static constexpr float CrouchSpeedCm = 370.0f;
	static constexpr float SlideSpeedCm = 1220.0f;
	static constexpr float SlideDurationSec = 0.68f;
	static constexpr float SlideCooldownSec = 0.55f;
	static constexpr float JumpSpeedCm = 940.0f;
	static constexpr float DoubleJumpSpeedCm = 860.0f;
	static constexpr float GravityScaleValue = 2.5f; // 2450 cm/s^2
	static constexpr float StepHeightCm = 48.0f;
	static constexpr float DefaultFovDeg = 76.0f;
	static constexpr float ScopedFovDeg = 33.0f;
	static constexpr float CoyoteDurationSec = 0.09f;
	static constexpr float JumpBufferDurationSec = 0.12f;
	static constexpr float MaxArenaHealth = 100.0f;
	static constexpr float MaxArenaShield = 50.0f;
	static constexpr float ShieldRegenDelaySec = 3.4f;
	static constexpr float ShieldRegenRatePerSec = 15.0f;

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void OnStartCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust) override;
	virtual void OnEndCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust) override;

	UFUNCTION(BlueprintCallable, Category = "Frontier|Movement")
	void ApplyMoveInput(float ForwardValue, float RightValue);

	UFUNCTION(BlueprintCallable, Category = "Frontier|Movement")
	void SetSprinting(bool bInSprinting);

	UFUNCTION(BlueprintCallable, Category = "Frontier|Movement")
	void SetCrouchHeld(bool bInCrouchHeld);

	void SetKeyboardMovementModifiers(bool bInKeyboardSprint, bool bInKeyboardCrouch);

	UFUNCTION(BlueprintCallable, Category = "Frontier|Movement")
	void TriggerJumpInput();

	UFUNCTION(BlueprintCallable, Category = "Frontier|Movement")
	void ReleaseJumpInput();

	UFUNCTION(BlueprintCallable, Category = "Frontier|Movement")
	void SnapToGroundAndReset(const FVector& ReferenceLocation, const FRotator& FacingRotation);

	UFUNCTION(BlueprintCallable, Category = "Frontier|Movement")
	void ResetToStreetSpawn();

	void SetGravityMultiplier(float Multiplier);
	void SetTemporarySpeedMultiplier(float Multiplier);

	// Phase 2: Plaza JumpPad launch & Grapple Anchor pull
	UFUNCTION(BlueprintCallable, Category = "Frontier|Movement")
	void ApplyJumpPadLaunch(const FVector& LaunchVelocity);

	UFUNCTION(BlueprintCallable, Category = "Frontier|Movement")
	void StartGrapplePull(const FVector& TargetWorldLocation);

	UFUNCTION(BlueprintCallable, Category = "Frontier|Movement")
	void StopGrapplePull();

	UFUNCTION(BlueprintPure, Category = "Frontier|Movement")
	bool IsGrappling() const { return bGrappling; }

	// Round 3: Frontier Slide, Air Double-Jump & Live 3D Grapple Tether Cable
	UFUNCTION(BlueprintCallable, Category = "Frontier|Movement")
	bool TriggerFrontierSlide();

	UFUNCTION(BlueprintPure, Category = "Frontier|Movement")
	bool IsSliding() const { return bSliding; }

	UFUNCTION(BlueprintPure, Category = "Frontier|Movement")
	int32 GetAirJumpsRemaining() const { return AirJumpsRemaining; }

	UFUNCTION(BlueprintPure, Category = "Frontier|Movement")
	bool IsGrappleCableVisible() const;

	bool ConsumeJustSlid();
	bool ConsumeJustDoubleJumped();
	bool ConsumeJustBrokeShield();
	bool ConsumeJustRechargedShield();
	bool ConsumeJustStepped(bool& OutSprinting, bool& OutCrouching);
	bool ConsumeJustLanded();
	bool ConsumeJustKnifeDrawLocked();

	// Stage 2 + Phase 1 multi-weapon, V1 knife & hand gesture viewmodel control
	void UpdateViewmodel(float DeltaSeconds, bool bShowWeapon, bool bAiming, float ReloadRemainingSec, float ReloadTotalSec = 1.35f);
	void TriggerWeaponRecoil();
	void TriggerMeleeHeavySwing();
	void ResetViewmodelState(bool bShowWeapon);
	float GetScopeZoomAlpha() const { return ScopeZoomAlpha; }
	float GetSniperScopeOverlayAlpha() const;

	UFUNCTION(BlueprintPure, Category = "Frontier|Arsenal")
	bool IsHoldingScopeBreath() const { return bHoldingScopeBreath; }

	UFUNCTION(BlueprintCallable, Category = "Frontier|Arsenal")
	void SetEquippedWeapon(EFrontierWeaponId InWeaponId);

	UFUNCTION(BlueprintCallable, Category = "Frontier|Arsenal")
	void SetKnifeSkin(EFrontierKnifeSkinId InSkinId, bool bTriggerDrawFlourish = true);

	UFUNCTION(BlueprintCallable, Category = "Frontier|Arsenal")
	void StartKnifeDrawFlourish(bool bTossStyle = false);

	UFUNCTION(BlueprintCallable, Category = "Frontier|Arsenal")
	void CancelKnifeDraw();

	UFUNCTION(BlueprintPure, Category = "Frontier|Arsenal")
	bool IsKnifeDrawActive() const { return KnifeDrawTimer > 0.0f && EquippedWeaponId == EFrontierWeaponId::Knife; }

	UFUNCTION(BlueprintPure, Category = "Frontier|Arsenal")
	float GetKnifeDrawProgress() const;

	UFUNCTION(BlueprintPure, Category = "Frontier|Arsenal")
	bool IsKnifeOpenHandVisible() const;

	UFUNCTION(BlueprintPure, Category = "Frontier|Arsenal")
	int32 GetKnifeDrawVariant() const { return KnifeDrawVariant; }

	UFUNCTION(BlueprintPure, Category = "Frontier|Arsenal")
	int32 GetInspectChainCount() const { return InspectChainCount; }

	UFUNCTION(BlueprintCallable, Category = "Frontier|Arsenal")
	void TriggerHandGesture(EFrontierHandGesture InGesture);

	UFUNCTION(BlueprintCallable, Category = "Frontier|Arsenal")
	void CancelHandGesture();

	UFUNCTION(BlueprintPure, Category = "Frontier|Arsenal")
	EFrontierWeaponId GetEquippedWeaponId() const { return EquippedWeaponId; }

	UFUNCTION(BlueprintPure, Category = "Frontier|Arsenal")
	EFrontierKnifeSkinId GetKnifeSkinId() const { return EquippedKnifeSkinId; }

	UFUNCTION(BlueprintPure, Category = "Frontier|Arsenal")
	EFrontierHandGesture GetActiveHandGesture() const { return ActiveGesture; }

	UFUNCTION(BlueprintPure, Category = "Frontier|Arsenal")
	bool HasLoadedActiveWeaponMesh() const;

	UFUNCTION(BlueprintPure, Category = "Frontier|Arsenal")
	FString GetActiveWeaponMeshName() const;

	UFUNCTION(BlueprintPure, Category = "Frontier|Arsenal")
	FString GetActiveLeftHandMeshName() const;

	UFUNCTION(BlueprintPure, Category = "Frontier|Arsenal")
	FString GetActiveRightHandMeshName() const;

	UFUNCTION(BlueprintPure, Category = "Frontier|Arsenal")
	float GetPlungerDepressAlpha() const { return PlungerDepressAlpha; }

	UFUNCTION(BlueprintPure, Category = "Frontier|Arsenal")
	int32 GetMeleeComboStep() const { return MeleeComboStep; }

	UFUNCTION(BlueprintPure, Category = "Frontier|Arsenal")
	bool IsMeleeHeavySwinging() const { return bMeleeHeavySwing && MeleeSwingAlpha > 0.05f; }

	UFUNCTION(BlueprintPure, Category = "Frontier|Arsenal")
	float GetGatlingHeatAlpha() const { return GatlingHeatAlpha; }

	UFUNCTION(BlueprintPure, Category = "Frontier|Arsenal")
	float GetLeverCycleAlpha() const { return LeverCycleAlpha; }

	FVector GetMuzzleWorldLocation() const;
	void TriggerCameraFovPunch(float Degrees);

	UFUNCTION(BlueprintCallable, Category = "Frontier|Camera")
	void TriggerCameraShake(float Strength);

	UFUNCTION(BlueprintPure, Category = "Frontier|Camera")
	float GetCameraShakeIntensity() const { return CameraShakeIntensity; }

	UFUNCTION(BlueprintPure, Category = "Frontier|Movement")
	float GetLandDipAlpha() const { return LandDipAlpha; }

	UFUNCTION(BlueprintPure, Category = "Frontier|Movement")
	float GetSprintTiltAlpha() const { return SprintTiltAlpha; }

	UFUNCTION(BlueprintPure, Category = "Frontier|Camera")
	float GetActiveFovDeg() const;

	// Round 2: Per-run Arena Vitals (non-progression, resets cleanly on every mode start)
	UFUNCTION(BlueprintCallable, Category = "Frontier|Combat")
	void ResetArenaVitals();

	/** Applies damage to shield first, then health; returns true if health reached 0. */
	UFUNCTION(BlueprintCallable, Category = "Frontier|Combat")
	bool ApplyArenaDamage(float Amount);

	UFUNCTION(BlueprintCallable, Category = "Frontier|Combat")
	bool ApplyArenaDamageFrom(float Amount, const FVector& SourceWorldLocation);

	UFUNCTION(BlueprintPure, Category = "Frontier|Combat")
	float GetDirectionalHitAlpha() const { return FMath::Clamp(DirectionalHitRemaining / 0.85f, 0.0f, 1.0f); }

	FVector GetLastDamageSourceWorld() const { return LastDamageSourceWorld; }

	UFUNCTION(BlueprintCallable, Category = "Frontier|Combat")
	void RestoreArenaVitals(float HealthAmount, float ShieldAmount);

	UFUNCTION(BlueprintPure, Category = "Frontier|Combat")
	float GetCurrentHealth() const { return CurrentHealth; }

	UFUNCTION(BlueprintPure, Category = "Frontier|Combat")
	float GetMaxHealth() const { return MaxArenaHealth; }

	UFUNCTION(BlueprintPure, Category = "Frontier|Combat")
	float GetCurrentShield() const { return CurrentShield; }

	UFUNCTION(BlueprintPure, Category = "Frontier|Combat")
	float GetMaxShield() const { return MaxArenaShield; }

	UFUNCTION(BlueprintPure, Category = "Frontier|Combat")
	float GetHealthFraction() const { return FMath::Clamp(CurrentHealth / MaxArenaHealth, 0.0f, 1.0f); }

	UFUNCTION(BlueprintPure, Category = "Frontier|Combat")
	float GetShieldFraction() const { return FMath::Clamp(CurrentShield / MaxArenaShield, 0.0f, 1.0f); }

	UFUNCTION(BlueprintPure, Category = "Frontier|Combat")
	float GetHitFlashAlpha() const { return HitFlashAlpha; }

	UFUNCTION(BlueprintPure, Category = "Frontier|Combat")
	float GetShieldBreakFlashAlpha() const { return ShieldBreakFlashAlpha; }

	UFUNCTION(BlueprintPure, Category = "Frontier|Movement")
	float GetCurrentAirControl() const;

	UFUNCTION(BlueprintPure, Category = "Frontier|Diagnostics")
	bool IsGroundedOnFloor() const;

	UFUNCTION(BlueprintPure, Category = "Frontier|Diagnostics")
	float GetFootToGroundGapCm() const;

	UFUNCTION(BlueprintPure, Category = "Frontier|Diagnostics")
	float GetEyeWorldZCm() const;

	UFUNCTION(BlueprintPure, Category = "Frontier|Diagnostics")
	float GetCurrentWalkSpeedCm() const;

	UCameraComponent* GetFirstPersonCamera() const { return FirstPersonCamera; }

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Frontier|Camera")
	TObjectPtr<UCameraComponent> FirstPersonCamera;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Frontier|Movement")
	TObjectPtr<UProceduralMeshComponent> GrappleCableMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Frontier|Weapon")
	TObjectPtr<UPointLightComponent> MuzzleFlashLight;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Frontier|Weapon")
	TObjectPtr<USceneComponent> WeaponPivot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Frontier|Weapon")
	TObjectPtr<UStaticMeshComponent> RifleMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Frontier|Weapon")
	TObjectPtr<UPoseableMeshComponent> PlungerMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Frontier|Weapon")
	TObjectPtr<USceneComponent> KnifePivot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Frontier|Weapon")
	TObjectPtr<UStaticMeshComponent> KnifeMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Frontier|Weapon")
	TObjectPtr<UStaticMeshComponent> C4HoldMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Frontier|Weapon")
	TObjectPtr<USkeletalMeshComponent> LeftHandMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Frontier|Weapon")
	TObjectPtr<USkeletalMeshComponent> RightHandMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Frontier|Weapon")
	TObjectPtr<USkeletalMeshComponent> KnifeOpenHandMesh;

private:
	FVector GetKnifeMecCenterInPivot(EFrontierKnifeSkinId SkinId) const;
	FVector GetKnifeBroadsideAxisInPivot(EFrontierKnifeSkinId SkinId) const;
	void EnsureArsenalAssetsLoaded();
	void ApplyLoadoutVisuals();
	void ApplyHandMeshes(EFrontierLeftHandPose LeftPose, EFrontierRightHandPose RightPose);
	void UpdateMovementSpeed();
	void UpdateGrappleCableMesh();
	bool TraceFloorBelow(const FVector& Origin, float TraceDownCm, float& OutFloorZ) const;

	UPROPERTY(Transient)
	TMap<EFrontierWeaponId, TObjectPtr<UStaticMesh>> FirearmStaticMeshes;

	UPROPERTY(Transient)
	TObjectPtr<USkeletalMesh> PlungerSkeletalMesh;

	UPROPERTY(Transient)
	TMap<EFrontierKnifeSkinId, TObjectPtr<UStaticMesh>> KnifeStaticMeshes;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMesh> DynamiteC4StaticMesh;

	UPROPERTY(Transient)
	TArray<TObjectPtr<USkeletalMesh>> CachedLeftHandMeshes;

	UPROPERTY(Transient)
	TArray<TObjectPtr<USkeletalMesh>> CachedRightHandMeshes;

	bool bArsenalAssetsLoaded = false;
	EFrontierWeaponId EquippedWeaponId = EFrontierWeaponId::AWM;
	EFrontierKnifeSkinId EquippedKnifeSkinId = EFrontierKnifeSkinId::Butterfly;
	EFrontierHandGesture ActiveGesture = EFrontierHandGesture::None;
	float GestureElapsed = 0.0f;
	float GestureDuration = 0.0f;
	int32 InspectChainCount = 0;
	float SwitchDrawRemaining = 0.0f;
	float KnifeDrawTimer = 0.0f;
	float KnifeDrawDuration = 1.80f;
	float KnifeDrawLockSec = 1.58f;
	int32 KnifeDrawSeq = 0;
	int32 KnifeDrawVariant = 0;
	bool bKnifeDrawTossStyle = false;
	bool bKnifeDrawLockPunched = true;
	bool bJustKnifeDrawLocked = false;
	float KnifeLockRollKickDeg = 0.0f;
	int32 LastFootstepHalfCycle = 0;
	bool bJustStepped = false;
	bool bJustSteppedSprinting = false;
	bool bJustSteppedCrouching = false;
	bool bJustLanded = false;
	float MeleeSwingAlpha = 0.0f;
	bool bMeleeHeavySwing = false;
	int32 MeleeComboStep = 0;
	float MeleeComboResetTimer = 0.0f;
	float PlungerDepressAlpha = 0.0f;
	bool bCapturedPlungerBaseHandle = false;
	FTransform BasePlungerHandleTransform = FTransform::Identity;

	FVector CachedSpawnReference = FVector(-1750.0f, 0.0f, 163.0f);
	FRotator CachedSpawnRotation = FRotator::ZeroRotator;
	bool bHasCachedSpawn = false;

	bool bSprintHeld = false;
	bool bCrouchHeld = false;
	bool bKeyboardSprintHeld = false;
	bool bKeyboardCrouchHeld = false;
	float CoyoteTimeRemaining = 0.0f;
	float JumpBufferRemaining = 0.0f;
	float CurrentCameraOffsetZ = StandingEyeOffsetZ;
	float TemporarySpeedMultiplier = 1.0f;
	bool bGrappling = false;
	bool bGrappleMeshInitialized = false;
	FVector GrappleTargetWorld = FVector::ZeroVector;
	float GrappleRemainingSec = 0.0f;
	TArray<FVector> GrappleVerts;
	TArray<int32> GrappleTris;
	TArray<FVector> GrappleNormals;
	TArray<FVector2D> GrappleUVs;
	TArray<FLinearColor> GrappleColors;
	TArray<FProcMeshTangent> GrappleTangents;
	bool bSliding = false;
	FVector SlideDirection = FVector::ForwardVector;
	float SlideRemainingSec = 0.0f;
	float SlideCooldownRemaining = 0.0f;
	float SlideRollAlpha = 0.0f;
	bool bWasCrouchRequested = false;
	int32 AirJumpsRemaining = 1;
	bool bJustSlid = false;
	bool bJustDoubleJumped = false;
	bool bJustBrokeShield = false;
	bool bJustRechargedShield = false;

	// Viewmodel sway, ADS zoom, and recoil matching native/view.gd
	float ScopeZoomAlpha = 0.0f;
	float SteadyAimAlpha = 0.0f;
	bool bHoldingScopeBreath = false;
	float RecoilKick = 0.0f;
	float LeverCycleAlpha = 0.0f;
	float GatlingHeatAlpha = 0.0f;
	float GaitPhase = 0.0f;
	float GaitWeight = 0.0f;
	float MuzzleFlashRemaining = 0.0f;
	float CameraFovPunchDeg = 0.0f;
	float CameraShakeIntensity = 0.0f;
	float CameraShakePhase = 0.0f;
	bool bWasGroundedLastTick = true;
	float PrevVelocityZ = 0.0f;
	float LandDipAlpha = 0.0f;
	float SprintTiltAlpha = 0.0f;

	float CurrentHealth = MaxArenaHealth;
	float CurrentShield = MaxArenaShield;
	float TimeSinceDamageSec = 99.0f;
	float HitFlashAlpha = 0.0f;
	float ShieldBreakFlashAlpha = 0.0f;
	float AirMomentumBoostRemaining = 0.0f;
	FVector LastDamageSourceWorld = FVector::ZeroVector;
	float DirectionalHitRemaining = 0.0f;
};
