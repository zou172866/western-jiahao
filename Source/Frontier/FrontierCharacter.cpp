#include "FrontierCharacter.h"
#include "Frontier.h"
#include "FrontierCombatVfx.h"

#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Controller.h"
#include "ProceduralMeshComponent.h"
#include "UObject/ConstructorHelpers.h"

AFrontierCharacter::AFrontierCharacter()
{
	PrimaryActorTick.bCanEverTick = true;

	UCapsuleComponent* Capsule = GetCapsuleComponent();
	Capsule->InitCapsuleSize(CapsuleRadiusCm, StandingHalfHeightCm);
	Capsule->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);

	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = true;
	bUseControllerRotationRoll = false;

	FirstPersonCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FirstPersonCamera"));
	FirstPersonCamera->SetupAttachment(Capsule);
	FirstPersonCamera->SetRelativeLocation(FVector(0.0f, 0.0f, StandingEyeOffsetZ));
	FirstPersonCamera->bUsePawnControlRotation = true;
	FirstPersonCamera->SetFieldOfView(DefaultFovDeg);

	MuzzleFlashLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("MuzzleFlashLight"));
	MuzzleFlashLight->SetupAttachment(FirstPersonCamera);
	MuzzleFlashLight->SetRelativeLocation(FVector(58.0f, 16.0f, -8.0f));
	MuzzleFlashLight->SetIntensityUnits(ELightUnits::Candelas);
	MuzzleFlashLight->SetIntensity(0.0f);
	MuzzleFlashLight->SetAttenuationRadius(460.0f);
	MuzzleFlashLight->SetCastShadows(false);
	MuzzleFlashLight->SetVisibility(false);

	GrappleCableMesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("GrappleCableMesh"));
	GrappleCableMesh->SetupAttachment(GetRootComponent());
	GrappleCableMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	GrappleCableMesh->SetCastShadow(false);
	GrappleCableMesh->SetCanEverAffectNavigation(false);
	GrappleCableMesh->SetVisibility(false);

	// First-person AWM + gloved hands viewmodel attached to camera (matching native/view.gd)
	WeaponPivot = CreateDefaultSubobject<USceneComponent>(TEXT("WeaponPivot"));
	WeaponPivot->SetupAttachment(FirstPersonCamera);
	WeaponPivot->SetRelativeLocation(FVector(24.0f, 16.2f, -13.4f));
	WeaponPivot->SetRelativeRotation(FRotator(1.6f, -7.9f, 0.0f));
	WeaponPivot->SetRelativeScale3D(FVector(0.104f));

	RifleMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("RifleMesh"));
	RifleMesh->SetupAttachment(WeaponPivot);
	RifleMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	RifleMesh->SetCastShadow(false);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> AwmAsset(
		TEXT("/Game/Frontier/Models/AWM/awm_clean/StaticMeshes/awm_clean.awm_clean"));
	if (AwmAsset.Succeeded())
	{
		RifleMesh->SetStaticMesh(AwmAsset.Object);
	}

	PlungerMesh = CreateDefaultSubobject<UPoseableMeshComponent>(TEXT("PlungerMesh"));
	PlungerMesh->SetupAttachment(WeaponPivot);
	PlungerMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	PlungerMesh->SetCastShadow(false);
	PlungerMesh->SetVisibility(false);

	KnifePivot = CreateDefaultSubobject<USceneComponent>(TEXT("KnifePivot"));
	KnifePivot->SetupAttachment(WeaponPivot);

	KnifeMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("KnifeMesh"));
	KnifeMesh->SetupAttachment(KnifePivot);
	KnifeMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	KnifeMesh->SetCastShadow(false);
	KnifeMesh->SetVisibility(false);

	C4HoldMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("C4HoldMesh"));
	C4HoldMesh->SetupAttachment(WeaponPivot);
	C4HoldMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	C4HoldMesh->SetCastShadow(false);
	C4HoldMesh->SetVisibility(false);

	LeftHandMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("LeftHandMesh"));
	LeftHandMesh->SetupAttachment(WeaponPivot);
	LeftHandMesh->SetRelativeLocation(FVector(88.6f, 1.9f, -5.2f));
	LeftHandMesh->SetRelativeRotation(FRotator(-6.7f, -3.4f, 5.7f));
	LeftHandMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	LeftHandMesh->SetCastShadow(false);

	static ConstructorHelpers::FObjectFinder<USkeletalMesh> LeftHandAsset(
		TEXT("/Game/Frontier/Models/HandLeft/fp_hand_left/SkeletalMeshes/fp_hand_left.fp_hand_left"));
	if (LeftHandAsset.Succeeded())
	{
		LeftHandMesh->SetSkeletalMeshAsset(LeftHandAsset.Object);
	}

	RightHandMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("RightHandMesh"));
	RightHandMesh->SetupAttachment(WeaponPivot);
	RightHandMesh->SetRelativeLocation(FVector(-22.5f, 5.8f, -13.1f));
	RightHandMesh->SetRelativeRotation(FRotator(2.6f, -9.7f, -32.5f));
	RightHandMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	RightHandMesh->SetCastShadow(false);

	static ConstructorHelpers::FObjectFinder<USkeletalMesh> RightHandAsset(
		TEXT("/Game/Frontier/Models/HandRight/fp_hand_right/SkeletalMeshes/fp_hand_right.fp_hand_right"));
	if (RightHandAsset.Succeeded())
	{
		RightHandMesh->SetSkeletalMeshAsset(RightHandAsset.Object);
	}

	if (USkeletalMeshComponent* CharacterMesh = GetMesh())
	{
		CharacterMesh->SetHiddenInGame(true);
		CharacterMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}

	UCharacterMovementComponent* Move = GetCharacterMovement();
	Move->bOrientRotationToMovement = false;
	Move->MaxWalkSpeed = WalkSpeedCm;
	Move->MaxWalkSpeedCrouched = CrouchSpeedCm;
	Move->JumpZVelocity = JumpSpeedCm;
	Move->GravityScale = GravityScaleValue;
	Move->MaxStepHeight = StepHeightCm;
	Move->SetWalkableFloorAngle(48.0f);
	Move->SetCrouchedHalfHeight(CrouchedHalfHeightCm);
	Move->GetNavAgentPropertiesRef().bCanCrouch = true;
	Move->bCanWalkOffLedgesWhenCrouching = true;
	Move->GroundFriction = 8.0f;
	Move->BrakingDecelerationWalking = 2400.0f;
	Move->MaxAcceleration = 3200.0f;
	Move->AirControl = 0.58f;
	Move->AirControlBoostMultiplier = 2.0f;
	Move->AirControlBoostVelocityThreshold = 120.0f;
	Move->PerchRadiusThreshold = 10.0f;
	Move->PerchAdditionalHeight = 20.0f;
	Move->bMaintainHorizontalGroundVelocity = true;
	Move->bUseFlatBaseForFloorChecks = true;

	BaseEyeHeight = StandingEyeOffsetZ;
	CrouchedEyeHeight = CrouchedEyeOffsetZ;
}

void AFrontierCharacter::BeginPlay()
{
	Super::BeginPlay();

	if (!bHasCachedSpawn)
	{
		CachedSpawnReference = GetActorLocation();
		CachedSpawnRotation = GetActorRotation();
		CachedSpawnRotation.Pitch = 0.0f;
		CachedSpawnRotation.Roll = 0.0f;
		bHasCachedSpawn = true;
	}

	EnsureArsenalAssetsLoaded();
	ApplyLoadoutVisuals();
	SnapToGroundAndReset(CachedSpawnReference, CachedSpawnRotation);
	ResetViewmodelState(false);
}

void AFrontierCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	UCharacterMovementComponent* Move = GetCharacterMovement();
	const bool bGrounded = Move && Move->IsMovingOnGround();

	if (bGrappling && Move)
	{
		GrappleRemainingSec -= DeltaSeconds;
		const FVector ToTarget = GrappleTargetWorld - GetActorLocation();
		const float Dist = ToTarget.Size();
		if (Dist <= 195.0f || GrappleRemainingSec <= 0.0f)
		{
			const FVector ExitDir = ToTarget.GetSafeNormal();
			StopGrapplePull();
			Move->Velocity = ExitDir * 680.0f + FVector(0.0f, 0.0f, 340.0f);
			Move->SetMovementMode(MOVE_Falling);
		}
		else
		{
			const FVector PullDir = ToTarget / Dist;
			Move->SetMovementMode(MOVE_Falling);
			Move->Velocity = PullDir * 1950.0f + FVector(0.0f, 0.0f, 155.0f);
			UpdateGrappleCableMesh();
		}
	}

	if (SlideCooldownRemaining > 0.0f)
	{
		SlideCooldownRemaining = FMath::Max(0.0f, SlideCooldownRemaining - DeltaSeconds);
	}

	if (bGrounded)
	{
		CoyoteTimeRemaining = CoyoteDurationSec;
		AirJumpsRemaining = 1;
		if (AirMomentumBoostRemaining > 0.0f)
		{
			AirMomentumBoostRemaining = 0.0f;
			if (Move)
			{
				Move->AirControl = 0.58f;
			}
		}
	}
	else
	{
		CoyoteTimeRemaining = FMath::Max(0.0f, CoyoteTimeRemaining - DeltaSeconds);
		if (AirMomentumBoostRemaining > 0.0f)
		{
			AirMomentumBoostRemaining = FMath::Max(0.0f, AirMomentumBoostRemaining - DeltaSeconds);
			if (Move)
			{
				Move->AirControl = (AirMomentumBoostRemaining > 0.0f) ? 0.74f : 0.58f;
			}
		}
		if (bSliding)
		{
			bSliding = false;
			SlideRemainingSec = 0.0f;
		}
	}

	if (bSliding && Move)
	{
		SlideRemainingSec -= DeltaSeconds;
		if (SlideRemainingSec <= 0.0f)
		{
			bSliding = false;
			SlideRemainingSec = 0.0f;
		}
		else
		{
			const float T = FMath::Clamp(SlideRemainingSec / SlideDurationSec, 0.0f, 1.0f);
			const float CurSlideSpeed = FMath::Lerp(560.0f, SlideSpeedCm, T) * TemporarySpeedMultiplier;
			Move->Velocity.X = SlideDirection.X * CurSlideSpeed;
			Move->Velocity.Y = SlideDirection.Y * CurSlideSpeed;
		}
	}

	if (JumpBufferRemaining > 0.0f)
	{
		if (CoyoteTimeRemaining > 0.0f && Move)
		{
			const bool bWasSlideJump = bSliding;
			if (bSliding)
			{
				bSliding = false;
				SlideRemainingSec = 0.0f;
			}
			if (bIsCrouched)
			{
				UnCrouch();
			}
			if (bWasSlideJump)
			{
				Move->Velocity.X = SlideDirection.X * 980.0f;
				Move->Velocity.Y = SlideDirection.Y * 980.0f;
				AirMomentumBoostRemaining = 1.10f;
				Move->AirControl = 0.74f;
			}
			Move->Velocity.Z = JumpSpeedCm;
			Move->SetMovementMode(MOVE_Falling);
			CoyoteTimeRemaining = 0.0f;
			JumpBufferRemaining = 0.0f;
		}
		else if (!bGrounded && !bGrappling && AirJumpsRemaining > 0 && Move)
		{
			--AirJumpsRemaining;
			if (bIsCrouched)
			{
				UnCrouch();
			}
			Move->Velocity.Z = DoubleJumpSpeedCm;
			Move->SetMovementMode(MOVE_Falling);
			JumpBufferRemaining = 0.0f;
			bJustDoubleJumped = true;
			TriggerCameraFovPunch(3.5f);
			if (UWorld* World = GetWorld())
			{
				const FVector FeetLoc = GetActorLocation() - FVector(0.0f, 0.0f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight() - 8.0f);
				AFrontierCombatVfx::SpawnImpactSpark(World, FeetLoc, FLinearColor(0.32f, 0.88f, 1.0f, 1.0f), 28.0f, 0.22f);
				AFrontierCombatVfx::SpawnShockwaveRing(World, FeetLoc, 105.0f, FLinearColor(0.32f, 0.88f, 1.0f, 1.0f), 0.28f);
			}
		}
		else
		{
			JumpBufferRemaining = FMath::Max(0.0f, JumpBufferRemaining - DeltaSeconds);
		}
	}

	const bool bWantCrouch = bCrouchHeld || bKeyboardCrouchHeld;
	if (bWantCrouch && !bWasCrouchRequested)
	{
		const bool bFastEnough = (bSprintHeld || bKeyboardSprintHeld) || (GetVelocity().Size2D() >= 520.0f);
		if (bGrounded && bFastEnough)
		{
			TriggerFrontierSlide();
		}
	}
	bWasCrouchRequested = bWantCrouch;

	if ((bWantCrouch || bSliding) && !bIsCrouched)
	{
		Crouch();
	}
	else if (!bWantCrouch && !bSliding && bIsCrouched)
	{
		UnCrouch();
	}

	UpdateMovementSpeed();

	const float DtClamped = FMath::Clamp(DeltaSeconds, 0.0f, 0.1f);
	if (!bWasGroundedLastTick && bGrounded && PrevVelocityZ < -420.0f)
	{
		const float ImpactStrength = FMath::Clamp((-PrevVelocityZ - 420.0f) / 900.0f, 0.25f, 1.0f);
		LandDipAlpha = FMath::Max(LandDipAlpha, ImpactStrength);
		TriggerCameraShake(ImpactStrength * 0.24f);
	}
	bWasGroundedLastTick = bGrounded;
	PrevVelocityZ = Move ? Move->Velocity.Z : 0.0f;

	SlideRollAlpha = FMath::Lerp(SlideRollAlpha, bSliding ? 1.0f : 0.0f, 1.0f - FMath::Exp(-14.0f * DtClamped));
	const float TargetOffsetZ = bSliding
		? (CrouchedEyeOffsetZ - 11.0f)
		: (bIsCrouched ? CrouchedEyeOffsetZ : StandingEyeOffsetZ);
	const float BlendAlpha = 1.0f - FMath::Exp(-18.0f * DtClamped);
	CurrentCameraOffsetZ = FMath::Lerp(CurrentCameraOffsetZ, TargetOffsetZ, BlendAlpha);

	HitFlashAlpha = FMath::Max(0.0f, HitFlashAlpha - DtClamped * 2.4f);
	ShieldBreakFlashAlpha = FMath::Max(0.0f, ShieldBreakFlashAlpha - DtClamped * 1.35f);
	DirectionalHitRemaining = FMath::Max(0.0f, DirectionalHitRemaining - DtClamped);
	TimeSinceDamageSec += DtClamped;
	if (TimeSinceDamageSec >= ShieldRegenDelaySec && CurrentHealth > 0.0f && CurrentShield < MaxArenaShield)
	{
		const float PrevShield = CurrentShield;
		CurrentShield = FMath::Min(MaxArenaShield, CurrentShield + ShieldRegenRatePerSec * DtClamped);
		if (PrevShield < MaxArenaShield && CurrentShield >= MaxArenaShield)
		{
			bJustRechargedShield = true;
		}
	}
	CameraShakePhase += DtClamped * 54.0f;
	CameraShakeIntensity = FMath::Max(0.0f, CameraShakeIntensity - DtClamped * 3.8f);
	if (FirstPersonCamera)
	{
		FVector ShakeOffset = FVector::ZeroVector;
		if (CameraShakeIntensity > 0.01f)
		{
			const float Amp = FMath::Min(3.4f, CameraShakeIntensity * 3.2f);
			ShakeOffset.Y = FMath::Sin(CameraShakePhase) * Amp;
			ShakeOffset.Z = FMath::Cos(CameraShakePhase * 1.37f) * Amp * 0.85f;
		}
		FirstPersonCamera->SetRelativeLocation(FVector(0.0f, ShakeOffset.Y, CurrentCameraOffsetZ + ShakeOffset.Z));
	}

	if (GetActorLocation().Z < CachedSpawnReference.Z - 2500.0f)
	{
		UE_LOG(LogFrontier, Warning, TEXT("Character fell below map floor threshold, resetting to active spawn."));
		ResetToStreetSpawn();
	}
}

void AFrontierCharacter::OnStartCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust)
{
	Super::OnStartCrouch(HalfHeightAdjust, ScaledHalfHeightAdjust);
	CurrentCameraOffsetZ += ScaledHalfHeightAdjust;
	UpdateMovementSpeed();
}

void AFrontierCharacter::OnEndCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust)
{
	Super::OnEndCrouch(HalfHeightAdjust, ScaledHalfHeightAdjust);
	CurrentCameraOffsetZ -= ScaledHalfHeightAdjust;
	UpdateMovementSpeed();
}

void AFrontierCharacter::ApplyMoveInput(float ForwardValue, float RightValue)
{
	if (!Controller)
	{
		return;
	}

	const FRotator YawOnly(0.0f, Controller->GetControlRotation().Yaw, 0.0f);
	const FVector ForwardDir = FRotationMatrix(YawOnly).GetUnitAxis(EAxis::X);
	const FVector RightDir = FRotationMatrix(YawOnly).GetUnitAxis(EAxis::Y);

	FVector MoveDir = ForwardDir * ForwardValue + RightDir * RightValue;
	const float Len = MoveDir.Size2D();
	if (Len > 1.0f)
	{
		MoveDir /= Len;
	}

	if (!MoveDir.IsNearlyZero())
	{
		AddMovementInput(MoveDir, 1.0f);
	}
}

void AFrontierCharacter::SetSprinting(bool bInSprinting)
{
	bSprintHeld = bInSprinting;
	UpdateMovementSpeed();
}

void AFrontierCharacter::SetCrouchHeld(bool bInCrouchHeld)
{
	bCrouchHeld = bInCrouchHeld;
	if (bCrouchHeld || bKeyboardCrouchHeld)
	{
		Crouch();
	}
	else
	{
		UnCrouch();
	}
	UpdateMovementSpeed();
}

void AFrontierCharacter::SetKeyboardMovementModifiers(bool bInKeyboardSprint, bool bInKeyboardCrouch)
{
	bKeyboardSprintHeld = bInKeyboardSprint;
	bKeyboardCrouchHeld = bInKeyboardCrouch;
	if (bCrouchHeld || bKeyboardCrouchHeld)
	{
		Crouch();
	}
	else if (bIsCrouched)
	{
		UnCrouch();
	}
	UpdateMovementSpeed();
}

void AFrontierCharacter::TriggerJumpInput()
{
	if (bGrappling)
	{
		StopGrapplePull();
		if (UCharacterMovementComponent* Move = GetCharacterMovement())
		{
			Move->Velocity.Z = FMath::Max(Move->Velocity.Z, JumpSpeedCm * 0.85f);
			Move->SetMovementMode(MOVE_Falling);
		}
		return;
	}
	JumpBufferRemaining = JumpBufferDurationSec;
}

void AFrontierCharacter::ReleaseJumpInput()
{
	StopJumping();
}

void AFrontierCharacter::EnsureArsenalAssetsLoaded()
{
	if (bArsenalAssetsLoaded)
	{
		return;
	}
	bArsenalAssetsLoaded = true;

	for (int32 i = 0; i < FrontierArsenal::FirearmCount; ++i)
	{
		const EFrontierWeaponId Id = static_cast<EFrontierWeaponId>(i);
		const FFrontierWeaponSpec& Spec = FrontierArsenal::GetWeaponSpec(Id);
		if (!Spec.MeshAssetPath)
		{
			continue;
		}
		if (Spec.bIsSkeletalWeapon)
		{
			PlungerSkeletalMesh = LoadObject<USkeletalMesh>(nullptr, Spec.MeshAssetPath);
			if (PlungerMesh && PlungerSkeletalMesh)
			{
				PlungerMesh->SetSkinnedAssetAndUpdate(PlungerSkeletalMesh);
				BasePlungerHandleTransform = PlungerMesh->GetBoneTransformByName(FName(TEXT("Handle")), EBoneSpaces::ComponentSpace);
				bCapturedPlungerBaseHandle = true;
			}
		}
		else
		{
			if (UStaticMesh* LoadedMesh = LoadObject<UStaticMesh>(nullptr, Spec.MeshAssetPath))
			{
				FirearmStaticMeshes.Add(Id, LoadedMesh);
			}
		}
	}

	for (int32 i = 0; i < FrontierArsenal::KnifeSkinCount; ++i)
	{
		const EFrontierKnifeSkinId SkinId = static_cast<EFrontierKnifeSkinId>(i);
		const FFrontierKnifeSpec& KSpec = FrontierArsenal::GetKnifeSpec(SkinId);
		if (KSpec.MeshAssetPath)
		{
			if (UStaticMesh* LoadedKnife = LoadObject<UStaticMesh>(nullptr, KSpec.MeshAssetPath))
			{
				KnifeStaticMeshes.Add(SkinId, LoadedKnife);
			}
		}
	}

	DynamiteC4StaticMesh = LoadObject<UStaticMesh>(nullptr, FrontierArsenal::GetDynamiteC4AssetPath());
	if (C4HoldMesh && DynamiteC4StaticMesh)
	{
		C4HoldMesh->SetStaticMesh(DynamiteC4StaticMesh);
	}

	CachedLeftHandMeshes.SetNum(3);
	CachedLeftHandMeshes[static_cast<int32>(EFrontierLeftHandPose::Grip)] =
		LoadObject<USkeletalMesh>(nullptr, FrontierArsenal::GetLeftHandAssetPath(EFrontierLeftHandPose::Grip));
	CachedLeftHandMeshes[static_cast<int32>(EFrontierLeftHandPose::Open)] =
		LoadObject<USkeletalMesh>(nullptr, FrontierArsenal::GetLeftHandAssetPath(EFrontierLeftHandPose::Open));
	CachedLeftHandMeshes[static_cast<int32>(EFrontierLeftHandPose::Plunger)] =
		LoadObject<USkeletalMesh>(nullptr, FrontierArsenal::GetLeftHandAssetPath(EFrontierLeftHandPose::Plunger));

	CachedRightHandMeshes.SetNum(4);
	CachedRightHandMeshes[static_cast<int32>(EFrontierRightHandPose::Grip)] =
		LoadObject<USkeletalMesh>(nullptr, FrontierArsenal::GetRightHandAssetPath(EFrontierRightHandPose::Grip));
	CachedRightHandMeshes[static_cast<int32>(EFrontierRightHandPose::Open)] =
		LoadObject<USkeletalMesh>(nullptr, FrontierArsenal::GetRightHandAssetPath(EFrontierRightHandPose::Open));
	CachedRightHandMeshes[static_cast<int32>(EFrontierRightHandPose::Knife)] =
		LoadObject<USkeletalMesh>(nullptr, FrontierArsenal::GetRightHandAssetPath(EFrontierRightHandPose::Knife));
	CachedRightHandMeshes[static_cast<int32>(EFrontierRightHandPose::Thumb)] =
		LoadObject<USkeletalMesh>(nullptr, FrontierArsenal::GetRightHandAssetPath(EFrontierRightHandPose::Thumb));
}

void AFrontierCharacter::ApplyHandMeshes(EFrontierLeftHandPose LeftPose, EFrontierRightHandPose RightPose)
{
	EnsureArsenalAssetsLoaded();

	const int32 LeftIdx = FMath::Clamp(static_cast<int32>(LeftPose), 0, CachedLeftHandMeshes.Num() - 1);
	if (LeftHandMesh && CachedLeftHandMeshes.IsValidIndex(LeftIdx) && CachedLeftHandMeshes[LeftIdx])
	{
		if (LeftHandMesh->GetSkeletalMeshAsset() != CachedLeftHandMeshes[LeftIdx])
		{
			LeftHandMesh->SetSkeletalMeshAsset(CachedLeftHandMeshes[LeftIdx]);
		}
	}

	const int32 RightIdx = FMath::Clamp(static_cast<int32>(RightPose), 0, CachedRightHandMeshes.Num() - 1);
	if (RightHandMesh && CachedRightHandMeshes.IsValidIndex(RightIdx) && CachedRightHandMeshes[RightIdx])
	{
		if (RightHandMesh->GetSkeletalMeshAsset() != CachedRightHandMeshes[RightIdx])
		{
			RightHandMesh->SetSkeletalMeshAsset(CachedRightHandMeshes[RightIdx]);
		}
	}
}

void AFrontierCharacter::ApplyLoadoutVisuals()
{
	EnsureArsenalAssetsLoaded();
	const FFrontierWeaponSpec& Spec = FrontierArsenal::GetWeaponSpec(EquippedWeaponId);

	if (ActiveGesture == EFrontierHandGesture::ThumbsDown)
	{
		if (RifleMesh) RifleMesh->SetVisibility(false);
		if (PlungerMesh) PlungerMesh->SetVisibility(false);
		if (KnifeMesh) KnifeMesh->SetVisibility(false);
		if (C4HoldMesh) C4HoldMesh->SetVisibility(false);
		ApplyHandMeshes(EFrontierLeftHandPose::Open, EFrontierRightHandPose::Thumb);
		if (LeftHandMesh) LeftHandMesh->SetVisibility(true);
		if (RightHandMesh) RightHandMesh->SetVisibility(true);
		return;
	}

	const bool bShowRifle = !Spec.bIsSkeletalWeapon && !Spec.bIsMelee;
	const bool bShowPlunger = Spec.bIsSkeletalWeapon;
	const bool bShowKnife = Spec.bIsMelee;

	if (RifleMesh)
	{
		if (bShowRifle)
		{
			if (TObjectPtr<UStaticMesh>* FoundMesh = FirearmStaticMeshes.Find(EquippedWeaponId))
			{
				if (*FoundMesh)
				{
					RifleMesh->SetStaticMesh(*FoundMesh);
				}
			}
			RifleMesh->SetRelativeLocation(Spec.MeshLocalLocation);
			RifleMesh->SetRelativeRotation(Spec.MeshLocalRotation);
			RifleMesh->SetRelativeScale3D(Spec.MeshLocalScale);
		}
		RifleMesh->SetVisibility(bShowRifle);
	}

	if (PlungerMesh)
	{
		if (bShowPlunger && PlungerSkeletalMesh)
		{
			if (PlungerMesh->GetSkinnedAsset() != PlungerSkeletalMesh)
			{
				PlungerMesh->SetSkinnedAssetAndUpdate(PlungerSkeletalMesh);
				BasePlungerHandleTransform = PlungerMesh->GetBoneTransformByName(FName(TEXT("Handle")), EBoneSpaces::ComponentSpace);
				bCapturedPlungerBaseHandle = true;
			}
			PlungerMesh->SetRelativeLocation(Spec.MeshLocalLocation);
			PlungerMesh->SetRelativeRotation(Spec.MeshLocalRotation);
			PlungerMesh->SetRelativeScale3D(Spec.MeshLocalScale);
		}
		PlungerMesh->SetVisibility(bShowPlunger);
	}

	if (C4HoldMesh)
	{
		if (bShowPlunger && DynamiteC4StaticMesh)
		{
			C4HoldMesh->SetRelativeLocation(FVector(104.0f, 16.0f, -34.0f));
			C4HoldMesh->SetRelativeRotation(FRotator(18.0f, -26.0f, 14.0f));
			C4HoldMesh->SetRelativeScale3D(FVector(2.25f));
		}
		C4HoldMesh->SetVisibility(bShowPlunger);
	}

	if (KnifePivot && KnifeMesh)
	{
		if (bShowKnife)
		{
			const FFrontierKnifeSpec& KSpec = FrontierArsenal::GetKnifeSpec(EquippedKnifeSkinId);
			if (TObjectPtr<UStaticMesh>* FoundKnife = KnifeStaticMeshes.Find(EquippedKnifeSkinId))
			{
				if (*FoundKnife)
				{
					KnifeMesh->SetStaticMesh(*FoundKnife);
				}
			}
			KnifePivot->SetRelativeLocation(Spec.MeshLocalLocation);
			KnifePivot->SetRelativeRotation(Spec.MeshLocalRotation);
			KnifeMesh->SetRelativeLocation(KSpec.LocalLocation);
			KnifeMesh->SetRelativeRotation(KSpec.LocalRotation);
			KnifeMesh->SetRelativeScale3D(KSpec.LocalScale);
		}
		KnifeMesh->SetVisibility(bShowKnife);
	}

	const EFrontierLeftHandPose TargetLeftPose = (ActiveGesture == EFrontierHandGesture::Inspect || ActiveGesture == EFrontierHandGesture::Interact)
		? EFrontierLeftHandPose::Open
		: Spec.LeftHandPose;
	const EFrontierRightHandPose TargetRightPose = (ActiveGesture == EFrontierHandGesture::Interact && !bShowKnife)
		? EFrontierRightHandPose::Open
		: Spec.RightHandPose;
	ApplyHandMeshes(TargetLeftPose, TargetRightPose);

	if (LeftHandMesh)
	{
		LeftHandMesh->SetRelativeLocation(Spec.LeftHandLocation);
		LeftHandMesh->SetRelativeRotation(Spec.LeftHandRotation);
		LeftHandMesh->SetVisibility(Spec.bShowLeftHand);
	}
	if (RightHandMesh)
	{
		RightHandMesh->SetRelativeLocation(Spec.RightHandLocation);
		RightHandMesh->SetRelativeRotation(Spec.RightHandRotation);
		RightHandMesh->SetVisibility(Spec.bShowRightHand);
	}
}

void AFrontierCharacter::SetEquippedWeapon(EFrontierWeaponId InWeaponId)
{
	if (EquippedWeaponId == InWeaponId && ActiveGesture == EFrontierHandGesture::None)
	{
		ApplyLoadoutVisuals();
		return;
	}
	EquippedWeaponId = InWeaponId;
	ActiveGesture = EFrontierHandGesture::None;
	GestureElapsed = 0.0f;
	GestureDuration = 0.0f;
	ScopeZoomAlpha = 0.0f;
	RecoilKick = 0.0f;
	LeverCycleAlpha = 0.0f;
	GatlingHeatAlpha = 0.0f;
	MeleeSwingAlpha = 0.0f;
	bMeleeHeavySwing = false;
	MeleeComboStep = 0;
	MeleeComboResetTimer = 0.0f;
	PlungerDepressAlpha = 0.0f;
	SwitchDrawRemaining = 0.22f;
	ApplyLoadoutVisuals();
}

void AFrontierCharacter::SetKnifeSkin(EFrontierKnifeSkinId InSkinId)
{
	EquippedKnifeSkinId = InSkinId;
	if (EquippedWeaponId == EFrontierWeaponId::Knife)
	{
		SwitchDrawRemaining = 0.16f;
		ApplyLoadoutVisuals();
	}
}

void AFrontierCharacter::TriggerHandGesture(EFrontierHandGesture InGesture)
{
	if (InGesture == EFrontierHandGesture::None)
	{
		CancelHandGesture();
		return;
	}
	ActiveGesture = InGesture;
	GestureElapsed = 0.0f;
	switch (InGesture)
	{
	case EFrontierHandGesture::ThumbsDown:
		GestureDuration = 1.45f;
		ScopeZoomAlpha = 0.0f;
		break;
	case EFrontierHandGesture::Inspect:
		GestureDuration = 1.35f;
		break;
	case EFrontierHandGesture::Interact:
		GestureDuration = 0.55f;
		break;
	default:
		GestureDuration = 0.0f;
		break;
	}
	ApplyLoadoutVisuals();
}

void AFrontierCharacter::CancelHandGesture()
{
	if (ActiveGesture != EFrontierHandGesture::None)
	{
		ActiveGesture = EFrontierHandGesture::None;
		GestureElapsed = 0.0f;
		GestureDuration = 0.0f;
		ApplyLoadoutVisuals();
	}
}

float AFrontierCharacter::GetSniperScopeOverlayAlpha() const
{
	const FFrontierWeaponSpec& Spec = FrontierArsenal::GetWeaponSpec(EquippedWeaponId);
	return (Spec.bHasSniperScope && ActiveGesture != EFrontierHandGesture::ThumbsDown) ? ScopeZoomAlpha : 0.0f;
}

bool AFrontierCharacter::HasLoadedActiveWeaponMesh() const
{
	const FFrontierWeaponSpec& Spec = FrontierArsenal::GetWeaponSpec(EquippedWeaponId);
	if (Spec.bIsMelee)
	{
		return KnifeMesh && KnifeMesh->GetStaticMesh() != nullptr;
	}
	if (Spec.bIsSkeletalWeapon)
	{
		return PlungerMesh && PlungerMesh->GetSkinnedAsset() != nullptr;
	}
	return RifleMesh && RifleMesh->GetStaticMesh() != nullptr;
}

FString AFrontierCharacter::GetActiveWeaponMeshName() const
{
	const FFrontierWeaponSpec& Spec = FrontierArsenal::GetWeaponSpec(EquippedWeaponId);
	if (Spec.bIsMelee)
	{
		return (KnifeMesh && KnifeMesh->GetStaticMesh()) ? KnifeMesh->GetStaticMesh()->GetName() : TEXT("");
	}
	if (Spec.bIsSkeletalWeapon)
	{
		return (PlungerMesh && PlungerMesh->GetSkinnedAsset()) ? PlungerMesh->GetSkinnedAsset()->GetName() : TEXT("");
	}
	return (RifleMesh && RifleMesh->GetStaticMesh()) ? RifleMesh->GetStaticMesh()->GetName() : TEXT("");
}

FString AFrontierCharacter::GetActiveLeftHandMeshName() const
{
	return (LeftHandMesh && LeftHandMesh->GetSkeletalMeshAsset()) ? LeftHandMesh->GetSkeletalMeshAsset()->GetName() : TEXT("");
}

FString AFrontierCharacter::GetActiveRightHandMeshName() const
{
	return (RightHandMesh && RightHandMesh->GetSkeletalMeshAsset()) ? RightHandMesh->GetSkeletalMeshAsset()->GetName() : TEXT("");
}

FVector AFrontierCharacter::GetMuzzleWorldLocation() const
{
	const FVector EyeLoc = FirstPersonCamera
		? FirstPersonCamera->GetComponentLocation()
		: (GetActorLocation() + FVector(0.0f, 0.0f, StandingEyeOffsetZ));
	const FRotator EyeRot = GetController() ? GetControlRotation() : (FirstPersonCamera ? FirstPersonCamera->GetComponentRotation() : GetActorRotation());
	const FRotationMatrix RotMat(EyeRot);
	const FVector Fwd = RotMat.GetScaledAxis(EAxis::X);
	const FVector Right = RotMat.GetScaledAxis(EAxis::Y);
	const FVector Up = RotMat.GetScaledAxis(EAxis::Z);
	return EyeLoc + Fwd * 96.0f + Right * 14.0f - Up * 9.0f;
}

void AFrontierCharacter::TriggerCameraFovPunch(float Degrees)
{
	CameraFovPunchDeg = FMath::Clamp(CameraFovPunchDeg + Degrees, -4.0f, 10.0f);
}

void AFrontierCharacter::TriggerCameraShake(float Strength)
{
	CameraShakeIntensity = FMath::Clamp(FMath::Max(CameraShakeIntensity, Strength), 0.0f, 1.35f);
}

float AFrontierCharacter::GetActiveFovDeg() const
{
	return FirstPersonCamera ? FirstPersonCamera->FieldOfView : DefaultFovDeg;
}

void AFrontierCharacter::ResetArenaVitals()
{
	CurrentHealth = MaxArenaHealth;
	CurrentShield = MaxArenaShield;
	TimeSinceDamageSec = 99.0f;
	HitFlashAlpha = 0.0f;
	ShieldBreakFlashAlpha = 0.0f;
	DirectionalHitRemaining = 0.0f;
	LastDamageSourceWorld = FVector::ZeroVector;
	bJustBrokeShield = false;
	bJustRechargedShield = false;
}

bool AFrontierCharacter::ApplyArenaDamageFrom(float Amount, const FVector& SourceWorldLocation)
{
	LastDamageSourceWorld = SourceWorldLocation;
	DirectionalHitRemaining = 0.85f;
	return ApplyArenaDamage(Amount);
}

bool AFrontierCharacter::ApplyArenaDamage(float Amount)
{
	if (Amount <= 0.0f || CurrentHealth <= 0.0f)
	{
		return CurrentHealth <= 0.0f;
	}
	TimeSinceDamageSec = 0.0f;
	HitFlashAlpha = 1.0f;
	TriggerCameraFovPunch(-1.8f);
	TriggerCameraShake(0.45f);

	float Remaining = Amount;
	if (CurrentShield > 0.0f)
	{
		const float Absorbed = FMath::Min(CurrentShield, Remaining);
		CurrentShield -= Absorbed;
		Remaining -= Absorbed;
		if (CurrentShield <= 0.0f)
		{
			bJustBrokeShield = true;
			ShieldBreakFlashAlpha = 1.0f;
			TriggerCameraShake(0.70f);
		}
	}
	if (Remaining > 0.0f)
	{
		CurrentHealth = FMath::Max(0.0f, CurrentHealth - Remaining);
	}
	return CurrentHealth <= 0.0f;
}

void AFrontierCharacter::RestoreArenaVitals(float HealthAmount, float ShieldAmount)
{
	if (HealthAmount > 0.0f)
	{
		CurrentHealth = FMath::Clamp(CurrentHealth + HealthAmount, 0.0f, MaxArenaHealth);
	}
	if (ShieldAmount > 0.0f)
	{
		CurrentShield = FMath::Clamp(CurrentShield + ShieldAmount, 0.0f, MaxArenaShield);
	}
}

void AFrontierCharacter::TriggerWeaponRecoil()
{
	const FFrontierWeaponSpec& Spec = FrontierArsenal::GetWeaponSpec(EquippedWeaponId);
	if (ActiveGesture == EFrontierHandGesture::ThumbsDown)
	{
		CancelHandGesture();
	}
	RecoilKick = FMath::Clamp(Spec.RecoilScale, 0.35f, 1.5f);
	if (Spec.bIsMelee)
	{
		MeleeSwingAlpha = 1.0f;
		bMeleeHeavySwing = false;
		MeleeComboStep = (MeleeComboResetTimer > 0.0f) ? ((MeleeComboStep + 1) % 3) : 0;
		MeleeComboResetTimer = 1.25f;
		TriggerCameraFovPunch(1.4f);
	}
	else if (Spec.bIsSkeletalWeapon)
	{
		PlungerDepressAlpha = 1.0f;
		MuzzleFlashRemaining = 0.11f;
		TriggerCameraFovPunch(4.2f);
		if (MuzzleFlashLight)
		{
			MuzzleFlashLight->SetLightColor(FLinearColor(1.0f, 0.42f, 0.10f));
			MuzzleFlashLight->SetIntensity(95.0f);
			MuzzleFlashLight->SetVisibility(true);
		}
	}
	else
	{
		MuzzleFlashRemaining = 0.075f;
		TriggerCameraFovPunch(Spec.RecoilScale * 1.85f);
		if (EquippedWeaponId == EFrontierWeaponId::Winchester)
		{
			LeverCycleAlpha = 1.0f;
		}
		else if (EquippedWeaponId == EFrontierWeaponId::Gatling)
		{
			GatlingHeatAlpha = FMath::Clamp(GatlingHeatAlpha + 0.14f, 0.0f, 1.0f);
		}
		if (MuzzleFlashLight)
		{
			const FLinearColor FlashCol = (EquippedWeaponId == EFrontierWeaponId::RailRifle)
				? FLinearColor(0.35f, 0.90f, 1.0f)
				: FLinearColor(1.0f, 0.72f, 0.28f);
			MuzzleFlashLight->SetLightColor(FlashCol);
			MuzzleFlashLight->SetIntensity(65.0f * FMath::Clamp(Spec.RecoilScale, 0.5f, 1.4f));
			MuzzleFlashLight->SetVisibility(true);
		}
	}
}

void AFrontierCharacter::TriggerMeleeHeavySwing()
{
	if (EquippedWeaponId != EFrontierWeaponId::Knife)
	{
		return;
	}
	if (ActiveGesture == EFrontierHandGesture::ThumbsDown)
	{
		CancelHandGesture();
	}
	MeleeSwingAlpha = 1.0f;
	bMeleeHeavySwing = true;
	RecoilKick = 0.82f;
	TriggerCameraFovPunch(3.2f);
	if (UCharacterMovementComponent* Move = GetCharacterMovement())
	{
		const float Yaw = Controller ? Controller->GetControlRotation().Yaw : GetActorRotation().Yaw;
		const FVector Fwd = FRotationMatrix(FRotator(0.0f, Yaw, 0.0f)).GetUnitAxis(EAxis::X);
		Move->Velocity.X = Fwd.X * FMath::Max(Move->Velocity.Size2D(), 540.0f);
		Move->Velocity.Y = Fwd.Y * FMath::Max(Move->Velocity.Size2D(), 540.0f);
	}
}

void AFrontierCharacter::ResetViewmodelState(bool bShowWeapon)
{
	ScopeZoomAlpha = 0.0f;
	RecoilKick = 0.0f;
	LeverCycleAlpha = 0.0f;
	GatlingHeatAlpha = 0.0f;
	GaitWeight = 0.0f;
	MeleeSwingAlpha = 0.0f;
	bMeleeHeavySwing = false;
	MeleeComboStep = 0;
	MeleeComboResetTimer = 0.0f;
	PlungerDepressAlpha = 0.0f;
	SwitchDrawRemaining = 0.0f;
	MuzzleFlashRemaining = 0.0f;
	CameraFovPunchDeg = 0.0f;
	LandDipAlpha = 0.0f;
	SprintTiltAlpha = 0.0f;
	if (MuzzleFlashLight)
	{
		MuzzleFlashLight->SetIntensity(0.0f);
		MuzzleFlashLight->SetVisibility(false);
	}
	ActiveGesture = EFrontierHandGesture::None;
	GestureElapsed = 0.0f;
	GestureDuration = 0.0f;
	ApplyLoadoutVisuals();
	if (FirstPersonCamera)
	{
		FirstPersonCamera->SetFieldOfView(DefaultFovDeg);
	}
	if (WeaponPivot)
	{
		WeaponPivot->SetVisibility(bShowWeapon, false);
		if (!bShowWeapon)
		{
			if (RifleMesh) RifleMesh->SetVisibility(false);
			if (PlungerMesh) PlungerMesh->SetVisibility(false);
			if (KnifeMesh) KnifeMesh->SetVisibility(false);
			if (C4HoldMesh) C4HoldMesh->SetVisibility(false);
			if (LeftHandMesh) LeftHandMesh->SetVisibility(false);
			if (RightHandMesh) RightHandMesh->SetVisibility(false);
		}
	}
	UpdateViewmodel(0.0f, bShowWeapon, false, 0.0f, 1.35f);
}

void AFrontierCharacter::UpdateViewmodel(float DeltaSeconds, bool bShowWeapon, bool bAiming, float ReloadRemainingSec, float ReloadTotalSec)
{
	const float Dt = FMath::Clamp(DeltaSeconds, 0.0f, 0.1f);
	const float SpeedMeters = GetVelocity().Size2D() * 0.01f;
	const FFrontierWeaponSpec& Spec = FrontierArsenal::GetWeaponSpec(EquippedWeaponId);

	if (ActiveGesture != EFrontierHandGesture::None)
	{
		GestureElapsed += Dt;
		if (GestureElapsed >= GestureDuration)
		{
			ActiveGesture = EFrontierHandGesture::None;
			GestureElapsed = 0.0f;
			GestureDuration = 0.0f;
			ApplyLoadoutVisuals();
		}
	}

	SwitchDrawRemaining = FMath::Max(0.0f, SwitchDrawRemaining - Dt);
	GaitWeight = FMath::Lerp(GaitWeight, FMath::Clamp(SpeedMeters / 7.0f, 0.0f, 1.0f), 1.0f - FMath::Exp(-Dt * 12.0f));
	GaitPhase += Dt * (1.7f + SpeedMeters * 1.36f);

	const bool bAllowAim = bShowWeapon && bAiming && !Spec.bIsMelee && (ActiveGesture != EFrontierHandGesture::ThumbsDown);
	ScopeZoomAlpha = FMath::Lerp(ScopeZoomAlpha, bAllowAim ? 1.0f : 0.0f, 1.0f - FMath::Exp(-Dt * 19.0f));
	bHoldingScopeBreath = (GetSniperScopeOverlayAlpha() > 0.65f) && (bSprintHeld || bKeyboardSprintHeld);
	SteadyAimAlpha = FMath::Lerp(SteadyAimAlpha, bHoldingScopeBreath ? 1.0f : 0.0f, 1.0f - FMath::Exp(-Dt * 10.0f));
	if (bHoldingScopeBreath)
	{
		GaitWeight *= FMath::Exp(-Dt * 14.0f);
	}
	RecoilKick *= FMath::Exp(-Dt * 11.0f);
	LeverCycleAlpha = FMath::Max(0.0f, LeverCycleAlpha - Dt * 2.75f);
	GatlingHeatAlpha = FMath::Max(0.0f, GatlingHeatAlpha - Dt * 0.52f);
	MeleeSwingAlpha = FMath::Max(0.0f, MeleeSwingAlpha - Dt * (bMeleeHeavySwing ? 2.4f : 3.4f));
	if (MeleeComboResetTimer > 0.0f)
	{
		MeleeComboResetTimer = FMath::Max(0.0f, MeleeComboResetTimer - Dt);
		if (MeleeComboResetTimer <= 0.0f)
		{
			MeleeComboStep = 0;
		}
	}
	PlungerDepressAlpha = FMath::Max(0.0f, PlungerDepressAlpha - Dt * 2.5f);
	CameraFovPunchDeg *= FMath::Exp(-Dt * 14.0f);
	LandDipAlpha *= FMath::Exp(-Dt * 11.5f);

	const bool bTacticalSprintPose =
		bShowWeapon &&
		(bSprintHeld || bKeyboardSprintHeld) &&
		!bAiming &&
		!bSliding &&
		!bIsCrouched &&
		ReloadRemainingSec <= 0.0f &&
		RecoilKick < 0.18f &&
		MeleeSwingAlpha < 0.05f &&
		ActiveGesture == EFrontierHandGesture::None &&
		SpeedMeters > 3.6f;
	SprintTiltAlpha = FMath::Lerp(SprintTiltAlpha, bTacticalSprintPose ? 1.0f : 0.0f, 1.0f - FMath::Exp(-Dt * 11.0f));

	if (MuzzleFlashRemaining > 0.0f)
	{
		MuzzleFlashRemaining = FMath::Max(0.0f, MuzzleFlashRemaining - Dt);
		if (MuzzleFlashLight)
		{
			const float Alpha = FMath::Clamp(MuzzleFlashRemaining / 0.075f, 0.0f, 1.0f);
			MuzzleFlashLight->SetIntensity(65.0f * Alpha * Alpha);
			MuzzleFlashLight->SetVisibility(MuzzleFlashRemaining > 0.0f);
		}
	}

	const float SafeReloadTotal = FMath::Max(0.25f, ReloadTotalSec);
	const float Dip = FMath::Sin(PI * FMath::Clamp(ReloadRemainingSec / SafeReloadTotal, 0.0f, 1.0f));
	const float DrawDip = FMath::Sin(PI * 0.5f * FMath::Clamp(SwitchDrawRemaining / 0.22f, 0.0f, 1.0f));

	if (FirstPersonCamera)
	{
		const float SlideFovSurge = 4.5f * SlideRollAlpha * (1.0f - ScopeZoomAlpha);
		const float SprintFovWiden = 2.2f * SprintTiltAlpha * (1.0f - ScopeZoomAlpha);
		const float TargetFov = FMath::Lerp(DefaultFovDeg, Spec.AdsFovDeg, ScopeZoomAlpha) - 3.5f * SteadyAimAlpha + SlideFovSurge + SprintFovWiden + CameraFovPunchDeg;
		FirstPersonCamera->SetFieldOfView(TargetFov);
	}

	if (WeaponPivot)
	{
		const bool bHiddenByScope = Spec.bHasSniperScope && (ScopeZoomAlpha >= 0.85f);
		const bool bVisible = bShowWeapon && !bHiddenByScope;
		WeaponPivot->SetVisibility(bVisible, false);

		const bool bThumbsDown = (ActiveGesture == EFrontierHandGesture::ThumbsDown);
		const bool bShowRifle = bVisible && !bThumbsDown && !Spec.bIsSkeletalWeapon && !Spec.bIsMelee;
		const bool bShowPlunger = bVisible && !bThumbsDown && Spec.bIsSkeletalWeapon;
		const bool bShowKnife = bVisible && !bThumbsDown && Spec.bIsMelee;

		if (RifleMesh) RifleMesh->SetVisibility(bShowRifle);
		if (PlungerMesh) PlungerMesh->SetVisibility(bShowPlunger);
		if (C4HoldMesh) C4HoldMesh->SetVisibility(bShowPlunger);
		if (KnifeMesh) KnifeMesh->SetVisibility(bShowKnife);
		if (LeftHandMesh) LeftHandMesh->SetVisibility(bVisible && (bThumbsDown || Spec.bShowLeftHand));
		if (RightHandMesh) RightHandMesh->SetVisibility(bVisible && (bThumbsDown || Spec.bShowRightHand));

		const float SwayRight = FMath::Sin(GaitPhase) * 0.6f * GaitWeight;
		const float SwayUp = FMath::Cos(GaitPhase * 2.0f) * 0.35f * GaitWeight + 0.082f * FMath::Sin(GaitPhase);
		const bool bIsGatling = (EquippedWeaponId == EFrontierWeaponId::Gatling);
		const bool bIsPunchFlip = (EquippedWeaponId == EFrontierWeaponId::Revolver || EquippedWeaponId == EFrontierWeaponId::CoachShotgun);
		const bool bIsRailGun = (EquippedWeaponId == EFrontierWeaponId::RailRifle);
		const float KickBack = RecoilKick * (bIsRailGun ? 3.1f : (bIsGatling ? 1.15f : 1.75f));
		const float LeverFlick = (EquippedWeaponId == EFrontierWeaponId::Winchester && LeverCycleAlpha > 0.0f)
			? FMath::Sin(PI * FMath::Clamp(LeverCycleAlpha, 0.0f, 1.0f))
			: 0.0f;
		const float GatlingRumble = bIsGatling ? (FMath::Sin(GaitPhase * (28.0f + 16.0f * GatlingHeatAlpha) + RecoilKick * 16.0f) * (RecoilKick + 0.25f * GatlingHeatAlpha) * 2.2f) : 0.0f;
		const float RecoilPitchDeg = RecoilKick * (bIsPunchFlip ? 10.8f : (bIsRailGun ? 3.2f : 5.3f)) + 5.5f * LeverFlick;

		// ADS shifts non-scoped guns slightly inward/upward; scoped weapons tuck down as scope vignette opens
		const float AdsShiftY = Spec.bHasSniperScope ? 0.0f : (-5.8f * ScopeZoomAlpha);
		const float AdsShiftZ = Spec.bHasSniperScope ? (-13.6f * ScopeZoomAlpha) : (2.4f * ScopeZoomAlpha);
		const float AdsShiftX = Spec.bHasSniperScope ? 0.0f : (-2.0f * ScopeZoomAlpha);

		float InspectPitch = 0.0f;
		float InspectYaw = 0.0f;
		float InspectRoll = 0.0f;
		if (ActiveGesture == EFrontierHandGesture::Inspect && GestureDuration > SMALL_NUMBER)
		{
			const float U = FMath::Clamp(GestureElapsed / GestureDuration, 0.0f, 1.0f);
			const float Env = FMath::Sin(PI * U);
			InspectPitch = 8.0f * Env;
			InspectYaw = -26.0f * Env;
			InspectRoll = 22.0f * Env;
		}

		const float DrawRollDeg = (EquippedWeaponId == EFrontierWeaponId::Revolver || EquippedWeaponId == EFrontierWeaponId::Knife)
			? (24.0f * DrawDip)
			: (-10.0f * DrawDip);
		const FVector LocalPos(
			22.2f + AdsShiftX - KickBack,
			14.8f + AdsShiftY - 2.2f * SprintTiltAlpha + SwayRight + GatlingRumble * 0.25f,
			-11.6f - 8.2f * Dip - 9.0f * DrawDip - 4.2f * LandDipAlpha - 2.0f * SprintTiltAlpha + AdsShiftZ + SwayUp + FMath::Abs(GatlingRumble) * 0.15f);
		const FRotator LocalRot(
			1.6f + RecoilPitchDeg - 16.0f * Dip - 18.0f * DrawDip - 6.5f * LandDipAlpha - 4.5f * SprintTiltAlpha + InspectPitch,
			-7.9f + 14.0f * SprintTiltAlpha + InspectYaw,
			-17.8f * Dip + InspectRoll + DrawRollDeg + 14.0f * LeverFlick - 10.5f * SlideRollAlpha - 11.0f * SprintTiltAlpha + GatlingRumble);

		WeaponPivot->SetRelativeLocation(LocalPos);
		WeaponPivot->SetRelativeRotation(LocalRot);

		// Drive 2-bone Plunger Detonator Handle depression
		if (bShowPlunger && PlungerMesh && bCapturedPlungerBaseHandle)
		{
			FTransform HandleXform = BasePlungerHandleTransform;
			const float PressCurve = FMath::Sin(PI * FMath::Clamp(PlungerDepressAlpha, 0.0f, 1.0f));
			HandleXform.AddToTranslation(FVector(0.0f, 0.0f, -11.5f * PressCurve));
			PlungerMesh->SetBoneTransformByName(FName(TEXT("Handle")), HandleXform, EBoneSpaces::ComponentSpace);
		}

		// Drive Knife alternating 1-2-3 combo slashes & per-skin unique F inspect flourishes
		if (bShowKnife && KnifePivot)
		{
			const float SwingU = 1.0f - MeleeSwingAlpha;
			const float SlashArc = (MeleeSwingAlpha > 0.0f) ? FMath::Sin(PI * SwingU) : 0.0f;
			float SpinYaw = 0.0f;
			float SpinPitch = 0.0f;
			float SpinRoll = 0.0f;
			FVector InspectFloatOffset = FVector::ZeroVector;
			if (ActiveGesture == EFrontierHandGesture::Inspect && GestureDuration > SMALL_NUMBER)
			{
				const float U = FMath::Clamp(GestureElapsed / GestureDuration, 0.0f, 1.0f);
				const float SmoothU = FMath::SmoothStep(0.08f, 0.92f, U);
				const float Env = FMath::Sin(PI * U);
				switch (EquippedKnifeSkinId)
				{
				case EFrontierKnifeSkinId::Butterfly:
				case EFrontierKnifeSkinId::Karambit:
					SpinYaw = 720.0f * SmoothU;
					SpinRoll = 360.0f * SmoothU;
					break;
				case EFrontierKnifeSkinId::Katana:
					SpinPitch = 28.0f * Env;
					SpinYaw = 180.0f * SmoothU;
					break;
				case EFrontierKnifeSkinId::Kunai:
					SpinRoll = 1080.0f * SmoothU;
					break;
				default: // Phase / Scythe harmonic flourish
					SpinYaw = 360.0f * SmoothU;
					SpinPitch = 18.0f * Env;
					InspectFloatOffset = FVector(0.0f, 0.0f, 18.0f * Env);
					break;
				}
			}
			else if (bMeleeHeavySwing && MeleeSwingAlpha > 0.0f)
			{
				SpinYaw = 360.0f * SwingU;
			}
			else if (!bMeleeHeavySwing && MeleeSwingAlpha > 0.0f && MeleeComboStep == 2)
			{
				SpinYaw = 360.0f * SwingU;
			}

			FVector SwingOffset = FVector::ZeroVector;
			FRotator SwingRot = FRotator::ZeroRotator;
			if (bMeleeHeavySwing)
			{
				SwingOffset = FVector(46.0f * SlashArc, -95.0f * SlashArc, 14.0f * SlashArc);
				SwingRot = FRotator(-48.0f * SlashArc, -64.0f * SlashArc + SpinYaw, -38.0f * SlashArc);
			}
			else if (MeleeComboStep == 1)
			{
				SwingOffset = FVector(38.0f * SlashArc, 58.0f * SlashArc, 10.0f * SlashArc);
				SwingRot = FRotator(-32.0f * SlashArc, 62.0f * SlashArc + SpinYaw, 34.0f * SlashArc);
			}
			else if (MeleeComboStep == 2)
			{
				SwingOffset = FVector(44.0f * SlashArc, -42.0f * SlashArc, 22.0f * SlashArc);
				SwingRot = FRotator(-56.0f * SlashArc, -35.0f * SlashArc + SpinYaw, -24.0f * SlashArc);
			}
			else
			{
				SwingOffset = FVector(34.0f * SlashArc, -76.0f * SlashArc, -18.0f * SlashArc);
				SwingRot = FRotator(-48.0f * SlashArc, -64.0f * SlashArc + SpinYaw, -38.0f * SlashArc);
			}
			SwingRot.Pitch += SpinPitch;
			SwingRot.Roll += SpinRoll;

			KnifePivot->SetRelativeLocation(Spec.MeshLocalLocation + SwingOffset + InspectFloatOffset);
			KnifePivot->SetRelativeRotation(Spec.MeshLocalRotation + SwingRot);
			if (RightHandMesh)
			{
				const float HandYawMul = (MeleeComboStep == 1 && !bMeleeHeavySwing) ? 42.0f : -44.0f;
				RightHandMesh->SetRelativeLocation(Spec.RightHandLocation + SwingOffset * 0.72f);
				RightHandMesh->SetRelativeRotation(Spec.RightHandRotation + FRotator(-32.0f * SlashArc, HandYawMul * SlashArc, -24.0f * SlashArc));
			}
		}

		// Drive Thumbs-Down (倒赞) gesture with fp_hand_right_thumb + fp_hand_left_open.
		// Forearm enters horizontally from the right edge while wrist pronates so the thumb points DOWN (-Z).
		if (bThumbsDown && RightHandMesh && LeftHandMesh && GestureDuration > SMALL_NUMBER)
		{
			const float U = FMath::Clamp(GestureElapsed / GestureDuration, 0.0f, 1.0f);
			const float Raise = FMath::SmoothStep(0.0f, 0.16f, U) * (1.0f - FMath::SmoothStep(0.82f, 1.0f, U));
			const float Twist = FMath::SmoothStep(0.14f, 0.36f, U) * (1.0f - FMath::SmoothStep(0.84f, 1.0f, U));
			const float DoubleJab = (U > 0.38f && U < 0.80f) ? FMath::Abs(FMath::Sin((U - 0.38f) / 0.42f * 2.0f * PI)) : 0.0f;

			RightHandMesh->SetRelativeLocation(FVector(
				108.0f + 18.0f * Raise,
				68.0f - 14.0f * Raise,
				-70.0f + 56.0f * Raise - 16.0f * DoubleJab));
			RightHandMesh->SetRelativeRotation(FRotator(
				10.0f * Twist - 14.0f * DoubleJab,
				-62.0f * Twist,
				-118.0f * Twist));

			LeftHandMesh->SetRelativeLocation(FVector(88.0f, -172.0f, -62.0f + 22.0f * Raise));
			LeftHandMesh->SetRelativeRotation(FRotator(6.0f, 20.0f, 12.0f));
		}
	}
}

void AFrontierCharacter::UpdateMovementSpeed()
{
	UCharacterMovementComponent* Move = GetCharacterMovement();
	if (!Move)
	{
		return;
	}
	Move->MaxWalkSpeedCrouched = (bSliding ? SlideSpeedCm : CrouchSpeedCm) * TemporarySpeedMultiplier;
	const bool bWantSprint = (bSprintHeld || bKeyboardSprintHeld) && !bIsCrouched;
	Move->MaxWalkSpeed = (bWantSprint ? SprintSpeedCm : WalkSpeedCm) * TemporarySpeedMultiplier;
}

bool AFrontierCharacter::TriggerFrontierSlide()
{
	UCharacterMovementComponent* Move = GetCharacterMovement();
	if (!Move || !Move->IsMovingOnGround() || bSliding || bGrappling || SlideCooldownRemaining > 0.0f)
	{
		return false;
	}
	FVector Dir(Move->Velocity.X, Move->Velocity.Y, 0.0f);
	if (Dir.SizeSquared() < 14400.0f)
	{
		const float Yaw = Controller ? Controller->GetControlRotation().Yaw : GetActorRotation().Yaw;
		Dir = FRotationMatrix(FRotator(0.0f, Yaw, 0.0f)).GetUnitAxis(EAxis::X);
	}
	SlideDirection = Dir.GetSafeNormal();
	bSliding = true;
	SlideRemainingSec = SlideDurationSec;
	SlideCooldownRemaining = SlideDurationSec + SlideCooldownSec;
	bJustSlid = true;
	Crouch();
	Move->Velocity.X = SlideDirection.X * SlideSpeedCm * TemporarySpeedMultiplier;
	Move->Velocity.Y = SlideDirection.Y * SlideSpeedCm * TemporarySpeedMultiplier;
	TriggerCameraFovPunch(6.5f);
	UpdateMovementSpeed();
	return true;
}

bool AFrontierCharacter::IsGrappleCableVisible() const
{
	return bGrappling && GrappleCableMesh && GrappleCableMesh->IsVisible();
}

bool AFrontierCharacter::ConsumeJustSlid()
{
	if (bJustSlid)
	{
		bJustSlid = false;
		return true;
	}
	return false;
}

bool AFrontierCharacter::ConsumeJustDoubleJumped()
{
	if (bJustDoubleJumped)
	{
		bJustDoubleJumped = false;
		return true;
	}
	return false;
}

bool AFrontierCharacter::ConsumeJustBrokeShield()
{
	if (bJustBrokeShield)
	{
		bJustBrokeShield = false;
		return true;
	}
	return false;
}

bool AFrontierCharacter::ConsumeJustRechargedShield()
{
	if (bJustRechargedShield)
	{
		bJustRechargedShield = false;
		return true;
	}
	return false;
}

void AFrontierCharacter::UpdateGrappleCableMesh()
{
	if (!GrappleCableMesh || !bGrappling)
	{
		return;
	}
	const FVector EyeLoc = FirstPersonCamera
		? FirstPersonCamera->GetComponentLocation()
		: (GetActorLocation() + FVector(0.0f, 0.0f, StandingEyeOffsetZ));
	const FRotator EyeRot = Controller ? GetControlRotation() : GetActorRotation();
	const FRotationMatrix RotMat(EyeRot);
	const FVector Fwd = RotMat.GetScaledAxis(EAxis::X);
	const FVector Right = RotMat.GetScaledAxis(EAxis::Y);
	const FVector Up = RotMat.GetScaledAxis(EAxis::Z);

	const FVector StartWorld = EyeLoc + Fwd * 20.0f - Right * 24.0f - Up * 24.0f;
	const FTransform ActorToWorld = GetActorTransform();
	const FVector LocalStart = ActorToWorld.InverseTransformPosition(StartWorld);
	const FVector LocalEnd = ActorToWorld.InverseTransformPosition(GrappleTargetWorld);
	const FVector Span = LocalEnd - LocalStart;
	const float Len = Span.Size();
	if (Len < 12.0f)
	{
		GrappleCableMesh->SetVisibility(false);
		return;
	}

	const FVector Axis = Span / Len;
	FVector SideA = FVector::CrossProduct(FVector::UpVector, Axis);
	if (SideA.SizeSquared() < 0.01f)
	{
		SideA = FVector::CrossProduct(FVector::ForwardVector, Axis);
	}
	SideA.Normalize();
	const FVector SideB = FVector::CrossProduct(Axis, SideA).GetSafeNormal();
	const float RNear = 0.55f;
	const float RFar = 1.55f;
	const FVector Offsets[4] = { SideA, SideB, -SideA, -SideB };

	GrappleVerts.Reset(8);
	GrappleNormals.Reset(8);
	GrappleColors.Reset(8);

	const FLinearColor NearCol(0.24f, 0.88f, 1.0f, 1.0f);
	const FLinearColor FarCol(1.0f, 0.72f, 0.22f, 1.0f);
	for (int32 i = 0; i < 4; ++i)
	{
		GrappleVerts.Add(LocalStart + Offsets[i] * RNear);
		GrappleNormals.Add(Offsets[i]);
		GrappleColors.Add(NearCol);
	}
	for (int32 i = 0; i < 4; ++i)
	{
		GrappleVerts.Add(LocalEnd + Offsets[i] * RFar);
		GrappleNormals.Add(Offsets[i]);
		GrappleColors.Add(FarCol);
	}

	if (!bGrappleMeshInitialized)
	{
		GrappleTris.Reset(24);
		for (int32 i = 0; i < 4; ++i)
		{
			const int32 Next = (i + 1) % 4;
			GrappleTris.Add(i); GrappleTris.Add(Next); GrappleTris.Add(4 + Next);
			GrappleTris.Add(i); GrappleTris.Add(4 + Next); GrappleTris.Add(4 + i);
		}
		GrappleCableMesh->CreateMeshSection_LinearColor(0, GrappleVerts, GrappleTris, GrappleNormals, GrappleUVs, GrappleColors, GrappleTangents, false);
		if (UMaterialInterface* Mat = AFrontierCombatVfx::ResolveVfxMaterial())
		{
			GrappleCableMesh->SetMaterial(0, Mat);
		}
		bGrappleMeshInitialized = true;
	}
	else
	{
		GrappleCableMesh->UpdateMeshSection_LinearColor(0, GrappleVerts, GrappleNormals, GrappleUVs, GrappleColors, GrappleTangents);
	}
	GrappleCableMesh->SetVisibility(true);
}

bool AFrontierCharacter::TraceFloorBelow(const FVector& Origin, float TraceDownCm, float& OutFloorZ) const
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}

	FCollisionQueryParams Params(SCENE_QUERY_STAT(FrontierFloorTrace), true, this);
	FHitResult Hit;
	const FVector Start = Origin + FVector(0.0f, 0.0f, 90.0f);
	const FVector End = Origin - FVector(0.0f, 0.0f, TraceDownCm);

	if (World->LineTraceSingleByChannel(Hit, Start, End, ECC_WorldStatic, Params) && Hit.bBlockingHit)
	{
		OutFloorZ = Hit.ImpactPoint.Z;
		return true;
	}
	if (World->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, Params) && Hit.bBlockingHit)
	{
		OutFloorZ = Hit.ImpactPoint.Z;
		return true;
	}
	return false;
}

void AFrontierCharacter::SnapToGroundAndReset(const FVector& ReferenceLocation, const FRotator& FacingRotation)
{
	CachedSpawnReference = ReferenceLocation;
	CachedSpawnRotation = FRotator(0.0f, FacingRotation.Yaw, 0.0f);
	bHasCachedSpawn = true;

	bSprintHeld = false;
	bCrouchHeld = false;
	bKeyboardSprintHeld = false;
	bKeyboardCrouchHeld = false;
	bGrappling = false;
	bGrappleMeshInitialized = false;
	GrappleRemainingSec = 0.0f;
	bSliding = false;
	SlideRemainingSec = 0.0f;
	SlideCooldownRemaining = 0.0f;
	SlideRollAlpha = 0.0f;
	bWasCrouchRequested = false;
	AirJumpsRemaining = 1;
	bJustSlid = false;
	bJustDoubleJumped = false;
	if (GrappleCableMesh)
	{
		GrappleCableMesh->SetVisibility(false);
		GrappleCableMesh->ClearAllMeshSections();
	}
	TemporarySpeedMultiplier = 1.0f;
	if (bIsCrouched)
	{
		UnCrouch();
	}

	CoyoteTimeRemaining = 0.0f;
	JumpBufferRemaining = 0.0f;
	CurrentCameraOffsetZ = StandingEyeOffsetZ;

	if (FirstPersonCamera)
	{
		FirstPersonCamera->SetRelativeLocation(FVector(0.0f, 0.0f, StandingEyeOffsetZ));
		FirstPersonCamera->SetFieldOfView(DefaultFovDeg);
	}

	FVector TargetLoc = ReferenceLocation;
	float FloorZ = 0.0f;
	if (TraceFloorBelow(ReferenceLocation, 600.0f, FloorZ))
	{
		const float HalfHeight = GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
		TargetLoc.Z = FloorZ + HalfHeight + 0.5f;
	}

	SetActorLocationAndRotation(TargetLoc, CachedSpawnRotation, false, nullptr, ETeleportType::TeleportPhysics);

	if (UCharacterMovementComponent* Move = GetCharacterMovement())
	{
		Move->StopMovementImmediately();
		Move->SetMovementMode(MOVE_Walking);
		Move->FindFloor(GetCapsuleComponent()->GetComponentLocation(), Move->CurrentFloor, false);
		if (Move->CurrentFloor.bBlockingHit)
		{
			Move->AdjustFloorHeight();
		}
	}

	if (Controller)
	{
		Controller->SetControlRotation(CachedSpawnRotation);
	}

	UpdateMovementSpeed();
	UE_LOG(LogFrontier, Log, TEXT("FrontierCharacter snapped to ground at %s (FloorZ=%.2f, Gap=%.2f cm)"),
		*GetActorLocation().ToString(), FloorZ, GetFootToGroundGapCm());
}

void AFrontierCharacter::ResetToStreetSpawn()
{
	SnapToGroundAndReset(CachedSpawnReference, CachedSpawnRotation);
}

void AFrontierCharacter::SetGravityMultiplier(float Multiplier)
{
	if (UCharacterMovementComponent* Move = GetCharacterMovement())
	{
		Move->GravityScale = GravityScaleValue * FMath::Clamp(Multiplier, 0.15f, 2.0f);
	}
}

void AFrontierCharacter::SetTemporarySpeedMultiplier(float Multiplier)
{
	TemporarySpeedMultiplier = FMath::Clamp(Multiplier, 0.5f, 2.0f);
	UpdateMovementSpeed();
}

void AFrontierCharacter::ApplyJumpPadLaunch(const FVector& LaunchVelocity)
{
	StopGrapplePull();
	bSliding = false;
	SlideRemainingSec = 0.0f;
	if (bIsCrouched)
	{
		UnCrouch();
	}
	CoyoteTimeRemaining = 0.0f;
	JumpBufferRemaining = 0.0f;
	AirJumpsRemaining = 1;
	AirMomentumBoostRemaining = 1.35f;
	if (UCharacterMovementComponent* Move = GetCharacterMovement())
	{
		Move->AirControl = 0.74f;
	}
	TriggerCameraFovPunch(6.0f);
	LaunchCharacter(LaunchVelocity, true, true);
}

float AFrontierCharacter::GetCurrentAirControl() const
{
	const UCharacterMovementComponent* Move = GetCharacterMovement();
	return Move ? Move->AirControl : 0.0f;
}

void AFrontierCharacter::StartGrapplePull(const FVector& TargetWorldLocation)
{
	bSliding = false;
	SlideRemainingSec = 0.0f;
	if (bIsCrouched)
	{
		UnCrouch();
	}
	bGrappling = true;
	GrappleTargetWorld = TargetWorldLocation;
	GrappleRemainingSec = 1.15f;
	CoyoteTimeRemaining = 0.0f;
	JumpBufferRemaining = 0.0f;
	AirJumpsRemaining = 1;
	TriggerCameraFovPunch(5.2f);
	if (UCharacterMovementComponent* Move = GetCharacterMovement())
	{
		Move->SetMovementMode(MOVE_Falling);
	}
	UpdateGrappleCableMesh();
}

void AFrontierCharacter::StopGrapplePull()
{
	bGrappling = false;
	bGrappleMeshInitialized = false;
	GrappleRemainingSec = 0.0f;
	if (GrappleCableMesh)
	{
		GrappleCableMesh->SetVisibility(false);
		GrappleCableMesh->ClearAllMeshSections();
	}
}

bool AFrontierCharacter::IsGroundedOnFloor() const
{
	const UCharacterMovementComponent* Move = GetCharacterMovement();
	return Move && Move->IsMovingOnGround();
}

float AFrontierCharacter::GetFootToGroundGapCm() const
{
	const float HalfHeight = GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const FVector Loc = GetActorLocation();
	const float FootZ = Loc.Z - HalfHeight;
	float FloorZ = 0.0f;
	if (TraceFloorBelow(Loc, 600.0f, FloorZ))
	{
		return FootZ - FloorZ;
	}
	return 9999.0f;
}

float AFrontierCharacter::GetEyeWorldZCm() const
{
	return FirstPersonCamera ? FirstPersonCamera->GetComponentLocation().Z : (GetActorLocation().Z + StandingEyeOffsetZ);
}

float AFrontierCharacter::GetCurrentWalkSpeedCm() const
{
	const UCharacterMovementComponent* Move = GetCharacterMovement();
	return Move ? Move->MaxWalkSpeed : 0.0f;
}
