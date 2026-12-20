#include "FrontierPlayerController.h"
#include "Frontier.h"
#include "FrontierAudio.h"
#include "FrontierAtlasWorld.h"
#include "FrontierChallengeManager.h"
#include "FrontierCharacter.h"
#include "FrontierDroneActor.h"
#include "FrontierEnemyActor.h"
#include "FrontierExplosiveBarrel.h"
#include "FrontierGameMode.h"
#include "FrontierPortraitStudio.h"
#include "FrontierPropManager.h"
#include "FrontierJumpShot.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "FrontierSaveGame.h"
#include "FrontierSlateUI.h"

#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/GameUserSettings.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetMathLibrary.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/DateTime.h"
#include "UnrealClient.h"
#include "Widgets/SWeakWidget.h"
#if !UE_BUILD_SHIPPING
#include "FrontierJumpShotCheck.h"
#endif

AFrontierPlayerController::AFrontierPlayerController()
{
	bAutoManageActiveCameraTarget = false;
	bShowMouseCursor = true;
}

void AFrontierPlayerController::BeginPlay()
{
	Super::BeginPlay();

	AudioSynth = NewObject<UFrontierAudioSynth>(this);
	if (AudioSynth)
	{
		AudioSynth->Initialize();
	}

	ChallengeManager = NewObject<UFrontierChallengeManager>(this);
	if (ChallengeManager)
	{
		ChallengeManager->Initialize(GetWorld(), AudioSynth);
	}

	PropManager = NewObject<UFrontierPropManager>(this);
	if (PropManager)
	{
		PropManager->Initialize(GetWorld(), AudioSynth);
	}

	LoadProfileFromDisk();
	ApplyVideoSettings();

	EnsureMenuCamera();
	MountOverlayUI();

	ConsoleCommand(TEXT("DisableAllScreenMessages"));

	if (FSlateApplication::IsInitialized() && !FApp::IsUnattended())
	{
		AppActivationHandle = FSlateApplication::Get().OnApplicationActivationStateChanged().AddUObject(
			this, &AFrontierPlayerController::HandleApplicationActivationChanged);
	}

	EnterMainMenu();
#if !UE_BUILD_SHIPPING
	if (FApp::IsUnattended() && FParse::Param(FCommandLine::Get(),TEXT("JiahaoShotCheck")))
		FrontierShotCheck::Start(this);
#endif
}

void AFrontierPlayerController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (AppActivationHandle.IsValid() && FSlateApplication::IsInitialized())
	{
		FSlateApplication::Get().OnApplicationActivationStateChanged().Remove(AppActivationHandle);
		AppActivationHandle.Reset();
	}

	if (ChallengeManager)
	{
		ChallengeManager->ClearAllEnemies();
	}
	CachedTargetMarkers.Reset();
	UnmountOverlayUI();
	Super::EndPlay(EndPlayReason);
}

void AFrontierPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();

	if (!InputComponent)
	{
		return;
	}

	{
		FInputKeyBinding& EscBind = InputComponent->BindKey(EKeys::Escape, IE_Pressed, this, &AFrontierPlayerController::HandleEscapePressed);
		EscBind.bExecuteWhenPaused = true;
		FInputKeyBinding& EnterBind = InputComponent->BindKey(EKeys::Enter, IE_Pressed, this, &AFrontierPlayerController::HandleEnterPressed);
		EnterBind.bExecuteWhenPaused = true;
	}

	InputComponent->BindKey(EKeys::SpaceBar, IE_Pressed, this, &AFrontierPlayerController::HandleJumpPressed);
	InputComponent->BindKey(EKeys::SpaceBar, IE_Released, this, &AFrontierPlayerController::HandleJumpReleased);
	InputComponent->BindKey(EKeys::LeftMouseButton, IE_Pressed, this, &AFrontierPlayerController::HandleFirePressed);
	InputComponent->BindKey(EKeys::LeftMouseButton, IE_Released, this, &AFrontierPlayerController::HandleFireReleased);
	InputComponent->BindKey(EKeys::RightMouseButton, IE_Pressed, this, &AFrontierPlayerController::HandleAimPressed);
	InputComponent->BindKey(EKeys::RightMouseButton, IE_Released, this, &AFrontierPlayerController::HandleAimReleased);
	InputComponent->BindKey(EKeys::R, IE_Pressed, this, &AFrontierPlayerController::HandleReloadPressed);
	InputComponent->BindKey(EKeys::Five, IE_Pressed, this, &AFrontierPlayerController::HandleWeaponDirect5);
	InputComponent->BindKey(EKeys::Six, IE_Pressed, this, &AFrontierPlayerController::HandleWeaponDirect6);
	InputComponent->BindKey(EKeys::Seven, IE_Pressed, this, &AFrontierPlayerController::HandleWeaponDirect7);
	InputComponent->BindKey(EKeys::Eight, IE_Pressed, this, &AFrontierPlayerController::HandleWeaponDirect8);
	InputComponent->BindKey(EKeys::Nine, IE_Pressed, this, &AFrontierPlayerController::HandleWeaponDirect9);
	InputComponent->BindKey(EKeys::Zero, IE_Pressed, this, &AFrontierPlayerController::HandleWeaponDirect0);
	InputComponent->BindKey(EKeys::B, IE_Pressed, this, &AFrontierPlayerController::HandleCycleKnifeSkinKey);
	InputComponent->BindKey(EKeys::T, IE_Pressed, this, &AFrontierPlayerController::HandleThumbsDownKey);
	InputComponent->BindKey(EKeys::E, IE_Pressed, this, &AFrontierPlayerController::HandleInteractKey);
	InputComponent->BindKey(EKeys::Q, IE_Pressed, this, &AFrontierPlayerController::HandleGrappleKey);

	{
		FInputKeyBinding& B1 = InputComponent->BindKey(EKeys::F1, IE_Pressed, this, &AFrontierPlayerController::HandleQualityPerformance);
		B1.bExecuteWhenPaused = true;
		FInputKeyBinding& B2 = InputComponent->BindKey(EKeys::F2, IE_Pressed, this, &AFrontierPlayerController::HandleQualityBalanced);
		B2.bExecuteWhenPaused = true;
		FInputKeyBinding& B3 = InputComponent->BindKey(EKeys::F3, IE_Pressed, this, &AFrontierPlayerController::HandleQualityFine);
		B3.bExecuteWhenPaused = true;
		FInputKeyBinding& B4 = InputComponent->BindKey(EKeys::F4, IE_Pressed, this, &AFrontierPlayerController::ToggleFpsDisplay);
		B4.bExecuteWhenPaused = true;
		FInputKeyBinding& BV = InputComponent->BindKey(EKeys::V, IE_Pressed, this, &AFrontierPlayerController::ToggleVSync);
		BV.bExecuteWhenPaused = true;
		FInputKeyBinding& BM = InputComponent->BindKey(EKeys::M, IE_Pressed, this, &AFrontierPlayerController::ToggleMute);
		BM.bExecuteWhenPaused = true;
		FInputKeyBinding& B11 = InputComponent->BindKey(EKeys::F11, IE_Pressed, this, &AFrontierPlayerController::ToggleFullscreen);
		B11.bExecuteWhenPaused = true;
		FInputKeyBinding& BF6 = InputComponent->BindKey(EKeys::F6, IE_Pressed, this, &AFrontierPlayerController::HandlePortraitToggleKey);
		BF6.bExecuteWhenPaused = true;
		FInputKeyBinding& BTab = InputComponent->BindKey(EKeys::Tab, IE_Pressed, this, &AFrontierPlayerController::HandlePortraitTabKey);
		BTab.bExecuteWhenPaused = true;
		FInputKeyBinding& BG = InputComponent->BindKey(EKeys::G, IE_Pressed, this, &AFrontierPlayerController::HandlePortraitKitKey);
		BG.bExecuteWhenPaused = true;
		FInputKeyBinding& BP = InputComponent->BindKey(EKeys::P, IE_Pressed, this, &AFrontierPlayerController::HandlePortraitStillKey);
		BP.bExecuteWhenPaused = true;
		FInputKeyBinding& BH = InputComponent->BindKey(EKeys::H, IE_Pressed, this, &AFrontierPlayerController::HandlePortraitHideKey);
		BH.bExecuteWhenPaused = true;
		FInputKeyBinding& BOne = InputComponent->BindKey(EKeys::One, IE_Pressed, this, &AFrontierPlayerController::HandlePortraitPreset1);
		BOne.bExecuteWhenPaused = true;
		FInputKeyBinding& BTwo = InputComponent->BindKey(EKeys::Two, IE_Pressed, this, &AFrontierPlayerController::HandlePortraitPreset2);
		BTwo.bExecuteWhenPaused = true;
		FInputKeyBinding& BThree = InputComponent->BindKey(EKeys::Three, IE_Pressed, this, &AFrontierPlayerController::HandlePortraitPreset3);
		BThree.bExecuteWhenPaused = true;
		FInputKeyBinding& BFour = InputComponent->BindKey(EKeys::Four, IE_Pressed, this, &AFrontierPlayerController::HandlePortraitPreset4);
		BFour.bExecuteWhenPaused = true;
		InputComponent->BindKey(EKeys::NumPadFour, IE_Pressed, this, &AFrontierPlayerController::PlayJumpShot);
		FInputKeyBinding& BWheelUp = InputComponent->BindKey(EKeys::MouseScrollUp, IE_Pressed, this, &AFrontierPlayerController::HandleMouseWheelUp);
		BWheelUp.bExecuteWhenPaused = true;
		FInputKeyBinding& BWheelDown = InputComponent->BindKey(EKeys::MouseScrollDown, IE_Pressed, this, &AFrontierPlayerController::HandleMouseWheelDown);
		BWheelDown.bExecuteWhenPaused = true;
		FInputKeyBinding& BF7 = InputComponent->BindKey(EKeys::F7, IE_Pressed, this, &AFrontierPlayerController::HandleAtlasToggleKey);
		BF7.bExecuteWhenPaused = true;
		FInputKeyBinding& BF8 = InputComponent->BindKey(EKeys::F8, IE_Pressed, this, &AFrontierPlayerController::HandleEnemyWaveKey);
		BF8.bExecuteWhenPaused = true;
		FInputKeyBinding& BF = InputComponent->BindKey(EKeys::F, IE_Pressed, this, &AFrontierPlayerController::HandleAtlasFlyToggleKey);
		BF.bExecuteWhenPaused = true;
		FInputKeyBinding& BLeft = InputComponent->BindKey(EKeys::Left, IE_Pressed, this, &AFrontierPlayerController::HandleAtlasLeftKey);
		BLeft.bExecuteWhenPaused = true;
		FInputKeyBinding& BRight = InputComponent->BindKey(EKeys::Right, IE_Pressed, this, &AFrontierPlayerController::HandleAtlasRightKey);
		BRight.bExecuteWhenPaused = true;
		FInputKeyBinding& BUp = InputComponent->BindKey(EKeys::Up, IE_Pressed, this, &AFrontierPlayerController::HandleAtlasUpKey);
		BUp.bExecuteWhenPaused = true;
		FInputKeyBinding& BDown = InputComponent->BindKey(EKeys::Down, IE_Pressed, this, &AFrontierPlayerController::HandleAtlasDownKey);
		BDown.bExecuteWhenPaused = true;
	}
}

void AFrontierPlayerController::PlayerTick(float DeltaTime)
{
	Super::PlayerTick(DeltaTime);

	if (DeltaTime > SMALL_NUMBER)
	{
		const float InstFps = 1.0f / DeltaTime;
		SmoothedFps = FMath::Lerp(SmoothedFps, InstFps, 0.12f);
	}

	if (PlayMode == EFrontierPlayMode::PortraitStudio)
	{
		if (PortraitStudioActor)
		{
			if (!PortraitStudioActor->IsShowingReferenceArt())
			{
				if (IsInputKeyDown(EKeys::LeftMouseButton))
				{
					float MouseDX = 0.0f;
					float MouseDY = 0.0f;
					GetInputMouseDelta(MouseDX, MouseDY);
					if (!FMath::IsNearlyZero(MouseDX) || !FMath::IsNearlyZero(MouseDY))
					{
						PortraitStudioActor->OrbitByPixels(MouseDX * 14.0f, MouseDY * 14.0f);
					}
				}
				const float KeyYaw =
					(IsInputKeyDown(EKeys::D) || IsInputKeyDown(EKeys::Right) ? 1.0f : 0.0f) -
					(IsInputKeyDown(EKeys::A) || IsInputKeyDown(EKeys::Left) ? 1.0f : 0.0f);
				const float KeyPitch =
					(IsInputKeyDown(EKeys::W) || IsInputKeyDown(EKeys::Up) ? 1.0f : 0.0f) -
					(IsInputKeyDown(EKeys::S) || IsInputKeyDown(EKeys::Down) ? 1.0f : 0.0f);
				if (!FMath::IsNearlyZero(KeyYaw) || !FMath::IsNearlyZero(KeyPitch))
				{
					const float DtOrb = FMath::Clamp(DeltaTime, 0.0f, 0.1f);
					PortraitStudioActor->OrbitByDegrees(KeyYaw * 95.0f * DtOrb, KeyPitch * 55.0f * DtOrb);
				}
				if (IsInputKeyDown(EKeys::E))
				{
					PortraitStudioActor->ZoomByWheel(1.0f * FMath::Clamp(DeltaTime, 0.0f, 0.1f) * 6.0f);
				}
				else if (IsInputKeyDown(EKeys::Q))
				{
					PortraitStudioActor->ZoomByWheel(-1.0f * FMath::Clamp(DeltaTime, 0.0f, 0.1f) * 6.0f);
				}
			}
			PortraitStudioActor->TickStudio(DeltaTime);
		}
		return;
	}

	if (PlayMode == EFrontierPlayMode::AtlasSelect)
	{
		if (AtlasWorldActor)
		{
			AtlasWorldActor->TickOverviewDrift(DeltaTime);
		}
		return;
	}

	if (PlayMode == EFrontierPlayMode::AtlasFly)
	{
		if (AtlasWorldActor)
		{
			float MouseDX = 0.0f;
			float MouseDY = 0.0f;
			GetInputMouseDelta(MouseDX, MouseDY);
			const float Forward = (IsInputKeyDown(EKeys::W) ? 1.0f : 0.0f) - (IsInputKeyDown(EKeys::S) ? 1.0f : 0.0f);
			const float Right = (IsInputKeyDown(EKeys::D) ? 1.0f : 0.0f) - (IsInputKeyDown(EKeys::A) ? 1.0f : 0.0f);
			const float Up = (IsInputKeyDown(EKeys::SpaceBar) ? 1.0f : 0.0f) - (IsInputKeyDown(EKeys::LeftControl) ? 1.0f : 0.0f);
			const bool bFast = IsInputKeyDown(EKeys::LeftShift) || IsInputKeyDown(EKeys::RightShift);
			AtlasWorldActor->TickFlyCamera(DeltaTime, Forward, Right, Up, bFast, MouseDX * LookSensitivity, MouseDY * LookSensitivity);
		}
		return;
	}

	if (PlayMode == EFrontierPlayMode::AtlasWalk)
	{
		AFrontierCharacter* Char = Cast<AFrontierCharacter>(GetPawn());
		if (!IsLookInputIgnored())
		{
			float MouseDX = 0.0f;
			float MouseDY = 0.0f;
			GetInputMouseDelta(MouseDX, MouseDY);
			if (!FMath::IsNearlyZero(MouseDX) || !FMath::IsNearlyZero(MouseDY))
			{
				ApplyLookInputDegrees(MouseDX * LookSensitivity, MouseDY * LookSensitivity);
			}
		}
		if (!IsMoveInputIgnored() && Char)
		{
			const float Forward = (IsInputKeyDown(EKeys::W) ? 1.0f : 0.0f) - (IsInputKeyDown(EKeys::S) ? 1.0f : 0.0f);
			const float Right = (IsInputKeyDown(EKeys::D) ? 1.0f : 0.0f) - (IsInputKeyDown(EKeys::A) ? 1.0f : 0.0f);
			if (!FMath::IsNearlyZero(Forward) || !FMath::IsNearlyZero(Right))
			{
				Char->ApplyMoveInput(Forward, Right);
			}
			Char->SetKeyboardMovementModifiers(
				IsInputKeyDown(EKeys::LeftShift) || IsInputKeyDown(EKeys::RightShift),
				IsInputKeyDown(EKeys::C) || IsInputKeyDown(EKeys::LeftControl));
		}
		return;
	}

	if (PlayMode == EFrontierPlayMode::MainMenu && IsValid(MenuCameraActor))
	{
		MenuCameraDriftTime += FMath::Clamp(DeltaTime, 0.0f, 0.1f);
		const FVector BaseEye(-1480.0f, -340.0f, 235.0f);
		const FVector DriftOffset(
			FMath::Sin(MenuCameraDriftTime * 0.21f) * 14.0f,
			FMath::Sin(MenuCameraDriftTime * 0.28f) * 28.0f,
			FMath::Sin(MenuCameraDriftTime * 0.41f) * 8.0f);
		const FVector DriftEye = BaseEye + DriftOffset;
		const FVector Target(1650.0f, 160.0f, 260.0f);
		MenuCameraActor->SetActorLocationAndRotation(DriftEye, UKismetMathLibrary::FindLookAtRotation(DriftEye, Target));
		return;
	}

	if (!IsFrontierPlayingMode(PlayMode) || IsPaused())
	{
		return;
	}

	AFrontierCharacter* Char = Cast<AFrontierCharacter>(GetPawn());

	if (IsJumpShotActive())
	{
		float DX = 0.f, DY = 0.f;
		GetInputMouseDelta(DX, DY);
		// Keep the challenge clock running, but leave the real pawn and view direction alone.
		const bool bDone = JumpShot->Advance(DeltaTime, DX * LookSensitivity, DY * LookSensitivity);
		const bool bMoving = IsInputKeyDown(EKeys::W) || IsInputKeyDown(EKeys::A) ||
			IsInputKeyDown(EKeys::S) || IsInputKeyDown(EKeys::D);
		if (bDone || bMoving) StopJumpShot();
		const FVector JumpPlayerLoc = Char ? Char->GetActorLocation() : FVector(-1750.0f, 0.0f, 91.0f);
		if (ChallengeManager && ChallengeManager->TickRun(DeltaTime, bMuted, JumpPlayerLoc, Char, false) && PlayMode == EFrontierPlayMode::Challenge)
			FinishChallenge();
		return;
	}

	// Keep RMB aim & LMB auto-fire state synced if focus changed while held
	if (bMouseAimHeld && !FApp::IsUnattended() && !IsInputKeyDown(EKeys::RightMouseButton))
	{
		bMouseAimHeld = false;
	}
	if (bMouseFireHeld && !FApp::IsUnattended() && !IsInputKeyDown(EKeys::LeftMouseButton))
	{
		bMouseFireHeld = false;
	}
	const bool bAimingNow = bMouseAimHeld || bScriptAimHeld;
	if (bMouseFireHeld && FrontierArsenal::GetWeaponSpec(EquippedWeaponId).bAutomatic)
	{
		FireWeaponShot();
	}

	// Mouse look (halved when ADS scoped for precision aim)
	if (!IsLookInputIgnored())
	{
		float MouseDX = 0.0f;
		float MouseDY = 0.0f;
		GetInputMouseDelta(MouseDX, MouseDY);
		if (!FMath::IsNearlyZero(MouseDX) || !FMath::IsNearlyZero(MouseDY))
		{
			const float ZoomScale = FMath::Lerp(1.0f, 0.42f, GetScopeZoomAlpha());
			ApplyLookInputDegrees(MouseDX * LookSensitivity * ZoomScale, MouseDY * LookSensitivity * ZoomScale);
		}
	}

	// Continuous movement keys
	if (!IsMoveInputIgnored() && Char)
	{
		const float Forward =
			(IsInputKeyDown(EKeys::W) || IsInputKeyDown(EKeys::Up) ? 1.0f : 0.0f) -
			(IsInputKeyDown(EKeys::S) || IsInputKeyDown(EKeys::Down) ? 1.0f : 0.0f);
		const float Right =
			(IsInputKeyDown(EKeys::D) || IsInputKeyDown(EKeys::Right) ? 1.0f : 0.0f) -
			(IsInputKeyDown(EKeys::A) || IsInputKeyDown(EKeys::Left) ? 1.0f : 0.0f);

		if (!FMath::IsNearlyZero(Forward) || !FMath::IsNearlyZero(Right))
		{
			Char->ApplyMoveInput(Forward, Right);
		}

		const bool bSprinting = IsInputKeyDown(EKeys::LeftShift) || IsInputKeyDown(EKeys::RightShift);
		const bool bCrouching = IsInputKeyDown(EKeys::C) || IsInputKeyDown(EKeys::LeftControl);
		Char->SetKeyboardMovementModifiers(bSprinting, bCrouching);
	}

	// Tick challenge targets, weapon reload/cooldown & outer-plaza props
	bool bJustFinished = false;
	const FVector PlayerLoc = Char ? Char->GetActorLocation() : FVector(-1750.0f, 0.0f, 91.0f);
	if (ChallengeManager)
	{
		bJustFinished = ChallengeManager->TickRun(DeltaTime, bMuted, PlayerLoc, Char, !IsJumpShotActive());
	}
	if (PropManager)
	{
		PropManager->TickProps(DeltaTime, Char, this, bMuted);
	}

	if (Char)
	{
		if (Char->ConsumeJustSlid() && AudioSynth)
		{
			AudioSynth->PlayCue(GetWorld(), EFrontierSfxCue::Slide, bMuted);
		}
		if (Char->ConsumeJustDoubleJumped() && AudioSynth)
		{
			AudioSynth->PlayCue(GetWorld(), EFrontierSfxCue::Launch, bMuted);
		}
		if (Char->ConsumeJustBrokeShield() && AudioSynth)
		{
			AudioSynth->PlayCue(GetWorld(), EFrontierSfxCue::ShieldBreak, bMuted);
		}
		if (Char->ConsumeJustRechargedShield() && AudioSynth)
		{
			AudioSynth->PlayCue(GetWorld(), EFrontierSfxCue::ShieldRecharge, bMuted);
		}
		if (Char->ConsumeJustLanded() && AudioSynth)
		{
			AudioSynth->PlayCue(GetWorld(), EFrontierSfxCue::FootLand, bMuted);
		}
		bool bStepSprinting = false;
		bool bStepCrouching = false;
		if (Char->ConsumeJustStepped(bStepSprinting, bStepCrouching) && AudioSynth)
		{
			AudioSynth->PlayFootstepCue(GetWorld(), bStepSprinting, bStepCrouching, bMuted);
		}
		Char->ConsumeJustKnifeDrawLocked();
		const float ReloadRem = ChallengeManager ? ChallengeManager->GetReloadRemaining() : 0.0f;
		const float ReloadTotal = ChallengeManager ? ChallengeManager->GetActiveReloadDuration() : 1.35f;
		Char->UpdateViewmodel(DeltaTime, true, bAimingNow, ReloadRem, ReloadTotal);
	}

	if (ChallengeManager && (PlayMode == EFrontierPlayMode::Challenge || ChallengeManager->GetAliveEnemyCount() > 0))
	{
		ChallengeManager->CollectScreenMarkers(this, Char, CachedTargetMarkers);
	}
	else
	{
		CachedTargetMarkers.Reset();
	}

	// Round 29: Live sniper scope target acquisition lock & peripheral high-speed kinetic streaks
	if (Char)
	{
		const bool bHighSpeedMove = Char->IsSliding() || Char->IsGrappling();
		const float TargetSpeedAlpha = bHighSpeedMove ? 1.0f : 0.0f;
		const float BlendRate = bHighSpeedMove ? 14.0f : 8.0f;
		SpeedLinesAlpha = FMath::Lerp(SpeedLinesAlpha, TargetSpeedAlpha, 1.0f - FMath::Exp(-BlendRate * FMath::Clamp(DeltaTime, 0.0f, 0.1f)));
		if (ChallengeManager && Char->GetSniperScopeOverlayAlpha() > 0.35f)
		{
			ChallengeManager->EvaluateAimTargetLock(Char, bScopeTargetLocked, bScopeHeadshotLocked);
		}
		else
		{
			bScopeTargetLocked = false;
			bScopeHeadshotLocked = false;
		}
	}
	else
	{
		SpeedLinesAlpha = 0.0f;
		bScopeTargetLocked = false;
		bScopeHeadshotLocked = false;
	}

	if (bJustFinished && PlayMode == EFrontierPlayMode::Challenge)
	{
		FinishChallenge();
	}
}

bool AFrontierPlayerController::IsJumpShotActive() const
{
	return IsValid(JumpShot) && JumpShot->IsPlaying();
}

float AFrontierPlayerController::GetJumpShotProgress() const
{
	return IsJumpShotActive() ? JumpShot->Progress() : 0.f;
}

void AFrontierPlayerController::PlayJumpShot()
{
	if (PlayMode == EFrontierPlayMode::MainMenu) EnterPlazaRoam();
	if (!IsFrontierPlayingMode(PlayMode) || IsPaused()) return;
	AFrontierCharacter* Char = Cast<AFrontierCharacter>(GetPawn());
	if (!Char || !Char->IsGroundedOnFloor()) return;
	if (!IsValid(JumpShot))
	{
		FActorSpawnParameters Params;
		Params.ObjectFlags |= RF_Transient;
		Params.Owner = Char;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		JumpShot = GetWorld()->SpawnActor<AFrontierJumpShot>(Params);
	}
	FVector Feet = Char->GetActorLocation();
	Feet.Z -= Char->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const float Gap = Char->GetFootToGroundGapCm();
	if (FMath::Abs(Gap) < 12.f) Feet.Z -= Gap;
	if (!JumpShot || !JumpShot->Start(Feet, GetControlRotation().Yaw)) return;

	Char->StopGrapplePull();
	Char->GetCharacterMovement()->StopMovementImmediately();
	Char->SetKeyboardMovementModifiers(false, false);
	Char->CancelHandGesture();
	Char->ResetViewmodelState(false);
	bMouseAimHeld = bScriptAimHeld = bMouseFireHeld = false;
	CachedTargetMarkers.Reset();
	SetViewTarget(JumpShot);
	UE_LOG(LogFrontier, Log, TEXT("Jiahao jump shot started at %s"), *Feet.ToString());
}

void AFrontierPlayerController::StopJumpShot()
{
	if (!IsJumpShotActive()) return;
	JumpShot->Stop();
	if (AFrontierCharacter* Char = Cast<AFrontierCharacter>(GetPawn()))
	{
		Char->ResetViewmodelState(true);
		SetViewTarget(Char);
	}
	UE_LOG(LogFrontier, Log, TEXT("Jiahao jump shot finished, returned to player"));
}

void AFrontierPlayerController::EnsureMenuCamera()
{
	if (MenuCameraActor && IsValid(MenuCameraActor))
	{
		return;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	const FVector Eye(-1480.0f, -340.0f, 235.0f);
	const FVector Target(1650.0f, 160.0f, 260.0f);
	const FRotator LookRot = UKismetMathLibrary::FindLookAtRotation(Eye, Target);

	FActorSpawnParameters Params;
	Params.ObjectFlags |= RF_Transient;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	MenuCameraActor = World->SpawnActor<ACameraActor>(Eye, LookRot, Params);
	if (MenuCameraActor)
	{
		if (UCameraComponent* Cam = MenuCameraActor->GetCameraComponent())
		{
			Cam->SetFieldOfView(68.0f);
			Cam->bConstrainAspectRatio = false;
		}
	}
}

void AFrontierPlayerController::EnsurePortraitStudio()
{
	if (PortraitStudioActor && IsValid(PortraitStudioActor))
	{
		return;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	// Stand on open plaza street (-1391, -434) facing the golden sunset & Copper Sun Saloon behind him.
	FVector StandLoc(-1391.0f, -434.0f, 0.0f);
	FHitResult Hit;
	FCollisionQueryParams TraceParams(SCENE_QUERY_STAT(PortraitFloor), true);
	if (World->LineTraceSingleByChannel(Hit, StandLoc + FVector(0, 0, 120), StandLoc - FVector(0, 0, 300), ECC_WorldStatic, TraceParams) && Hit.bBlockingHit)
	{
		StandLoc.Z = Hit.ImpactPoint.Z;
	}

	FActorSpawnParameters Params;
	Params.ObjectFlags |= RF_Transient;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	PortraitStudioActor = World->SpawnActor<AFrontierPortraitStudio>(StandLoc, FRotator(0.0f, 46.0f, 0.0f), Params);
	if (PortraitStudioActor)
	{
		PortraitStudioActor->SetStudioActive(false);
	}
}

void AFrontierPlayerController::EnsureAtlasWorld()
{
	if (AtlasWorldActor && IsValid(AtlasWorldActor))
	{
		return;
	}
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	FActorSpawnParameters Params;
	Params.ObjectFlags |= RF_Transient;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AtlasWorldActor = World->SpawnActor<AFrontierAtlasWorld>(AFrontierAtlasWorld::AtlasWorldOrigin, FRotator::ZeroRotator, Params);
	if (AtlasWorldActor)
	{
		AtlasWorldActor->EnsureCatalogLoaded();
	}
}

void AFrontierPlayerController::SetPlazaActorsHiddenForAtlas(bool bHide)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	if (bHide)
	{
		HiddenPlazaActors.Reset();
		for (TActorIterator<AStaticMeshActor> It(World); It; ++It)
		{
			AStaticMeshActor* SMA = *It;
			if (IsValid(SMA) && !SMA->IsHidden())
			{
				SMA->SetActorHiddenInGame(true);
				HiddenPlazaActors.Add(SMA);
			}
		}
	}
	else
	{
		for (const TWeakObjectPtr<AActor>& WeakActor : HiddenPlazaActors)
		{
			if (AActor* A = WeakActor.Get())
			{
				A->SetActorHiddenInGame(false);
			}
		}
		HiddenPlazaActors.Reset();
	}
	if (PropManager)
	{
		PropManager->SetPropsHidden(bHide);
	}
	if (ChallengeManager)
	{
		ChallengeManager->SetEnemiesHidden(bHide);
	}
}

void AFrontierPlayerController::MarkAtlasVisited(const FString& MapId, int32 CampaignStageIdx)
{
	bool bDirty = false;
	if (!MapId.IsEmpty() && !VisitedAtlasMaps.Contains(MapId))
	{
		VisitedAtlasMaps.Add(MapId);
		bDirty = true;
	}
	if (CampaignStageIdx > 0 && !CompletedCampaignStages.Contains(CampaignStageIdx))
	{
		// Stage 1 is cleared by winning Saint City Plaza Challenge; exploring Atlas maps records visited progress.
		bDirty = true;
	}
	if (bDirty)
	{
		SaveProfileToDisk();
	}
}

void AFrontierPlayerController::MountOverlayUI()
{
	if (OverlayWidget.IsValid() || !GEngine || !GEngine->GameViewport)
	{
		return;
	}

	OverlayWidget = SNew(SFrontierOverlayWidget)
		.OwnerController(this);

	ViewportWidgetContainer = SNew(SWeakWidget)
		.PossiblyNullContent(OverlayWidget.ToSharedRef());

	GEngine->GameViewport->AddViewportWidgetContent(ViewportWidgetContainer.ToSharedRef(), 100);
}

void AFrontierPlayerController::UnmountOverlayUI()
{
	if (ViewportWidgetContainer.IsValid() && GEngine && GEngine->GameViewport)
	{
		GEngine->GameViewport->RemoveViewportWidgetContent(ViewportWidgetContainer.ToSharedRef());
	}
	ViewportWidgetContainer.Reset();
	OverlayWidget.Reset();
}

void AFrontierPlayerController::ApplyInputModeForState(EFrontierPlayMode NextMode)
{
	PlayMode = NextMode;
	bMouseAimHeld = false;
	bScriptAimHeld = false;
	bMouseFireHeld = false;

	ResetIgnoreMoveInput();
	ResetIgnoreLookInput();

	if (IsFrontierPlayingMode(NextMode) || NextMode == EFrontierPlayMode::AtlasWalk || NextMode == EFrontierPlayMode::AtlasFly)
	{
		SetPause(false);
		bShowMouseCursor = false;
		bEnableClickEvents = false;
		bEnableMouseOverEvents = false;

		FInputModeGameOnly GameModeInput;
		GameModeInput.SetConsumeCaptureMouseDown(false);
		SetInputMode(GameModeInput);

		if (FSlateApplication::IsInitialized())
		{
			FSlateApplication::Get().SetAllUserFocusToGameViewport();
		}
	}
	else
	{
		SetIgnoreMoveInput(true);
		SetIgnoreLookInput(true);
		bShowMouseCursor = true;
		bEnableClickEvents = true;
		bEnableMouseOverEvents = true;

		FInputModeGameAndUI UiInput;
		UiInput.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		UiInput.SetHideCursorDuringCapture(false);
		SetInputMode(UiInput);

		SetPause(NextMode == EFrontierPlayMode::Paused);
	}

	if (OverlayWidget.IsValid())
	{
		OverlayWidget->RefreshState();
	}
}

void AFrontierPlayerController::StartRunInternal(bool bChallengeMode, bool bEnemyWaves)
{
	StopJumpShot();
	SetPause(false);
	bWasChallengeMode = bChallengeMode;
	bWasEnemyWaveMode = bChallengeMode && bEnemyWaves;
	bWonLastChallenge = false;
	bSetNewBestRecord = false;
	CachedTargetMarkers.Reset();

	if (ChallengeManager)
	{
		ChallengeManager->SetActiveWeapon(EquippedWeaponId);
		if (bWasEnemyWaveMode)
		{
			ChallengeManager->StartEnemyWaveRun();
		}
		else
		{
			ChallengeManager->StartRun(bChallengeMode);
		}
	}

	if (AFrontierCharacter* Char = Cast<AFrontierCharacter>(GetPawn()))
	{
		if (PropManager)
		{
			PropManager->ResetProps(Char);
		}
		Char->ResetToStreetSpawn();
		Char->ResetArenaVitals();
		Char->SetEquippedWeapon(EquippedWeaponId);
		Char->SetKnifeSkin(EquippedKnifeSkinId);
		Char->ResetViewmodelState(true);
		// Slight upward glance on bird challenge start; level horizon on enemy waves
		if (bChallengeMode && !bWasEnemyWaveMode)
		{
			SetControlRotation(FRotator(7.0f, 0.0f, 0.0f));
		}
		SetViewTargetWithBlend(Char, 0.0f);
	}

	ApplyInputModeForState(bChallengeMode ? EFrontierPlayMode::Challenge : EFrontierPlayMode::Roam);
	UE_LOG(LogFrontier, Log, TEXT("State -> %s (EnemyWaves=%d, MouseCursor=%d, Paused=%d)"),
		bChallengeMode ? TEXT("Challenge") : TEXT("Roam"), bWasEnemyWaveMode ? 1 : 0, bShowMouseCursor ? 1 : 0, IsPaused() ? 1 : 0);
}

void AFrontierPlayerController::EnterMainMenu()
{
	StopJumpShot();
	EnsureMenuCamera();
	SetPause(false);
	CachedTargetMarkers.Reset();

	if (ChallengeManager)
	{
		ChallengeManager->StartRun(false);
	}
	if (AFrontierCharacter* Char = Cast<AFrontierCharacter>(GetPawn()))
	{
		if (PropManager)
		{
			PropManager->ResetProps(Char);
		}
		Char->ResetToStreetSpawn();
		Char->ResetViewmodelState(false);
	}
	if (MenuCameraActor)
	{
		SetViewTargetWithBlend(MenuCameraActor, 0.0f);
	}

	ApplyInputModeForState(EFrontierPlayMode::MainMenu);
	UE_LOG(LogFrontier, Log, TEXT("State -> MainMenu (MouseCursor=%d, Paused=%d)"), bShowMouseCursor ? 1 : 0, IsPaused() ? 1 : 0);
}

void AFrontierPlayerController::EnterPlazaRoam()
{
	StartRunInternal(false);
}

void AFrontierPlayerController::EnterPlazaChallenge()
{
	StartRunInternal(true, false);
}

void AFrontierPlayerController::EnterEnemyWaveChallenge()
{
	StartRunInternal(true, true);
}

void AFrontierPlayerController::PausePlaza()
{
	StopJumpShot();
	if (!IsFrontierPlayingMode(PlayMode))
	{
		return;
	}

	if (AFrontierCharacter* Char = Cast<AFrontierCharacter>(GetPawn()))
	{
		Char->SetSprinting(false);
		Char->SetCrouchHeld(false);
		Char->SetKeyboardMovementModifiers(false, false);
	}

	ApplyInputModeForState(EFrontierPlayMode::Paused);
	UE_LOG(LogFrontier, Log, TEXT("State -> Paused (MouseCursor=%d, Paused=%d)"), bShowMouseCursor ? 1 : 0, IsPaused() ? 1 : 0);
}

void AFrontierPlayerController::ResumePlaza()
{
	if (PlayMode != EFrontierPlayMode::Paused)
	{
		return;
	}

	if (APawn* ControlledPawn = GetPawn())
	{
		SetViewTargetWithBlend(ControlledPawn, 0.0f);
	}

	ApplyInputModeForState(bWasChallengeMode ? EFrontierPlayMode::Challenge : EFrontierPlayMode::Roam);
	UE_LOG(LogFrontier, Log, TEXT("State -> %s (Resumed)"), bWasChallengeMode ? TEXT("Challenge") : TEXT("Roam"));
}

void AFrontierPlayerController::RestartCurrentMode()
{
	StartRunInternal(bWasChallengeMode, bWasEnemyWaveMode);
}

void AFrontierPlayerController::FinishChallenge()
{
	StopJumpShot();
	const float RunElapsed = ChallengeManager ? ChallengeManager->GetElapsedSec() : 0.0f;
	bWonLastChallenge = ChallengeManager && ChallengeManager->DidWin();
	bSetNewBestRecord = false;

	if (bWonLastChallenge && !bWasEnemyWaveMode)
	{
		if (!CompletedCampaignStages.Contains(1))
		{
			CompletedCampaignStages.Add(1);
		}
		if (BestChallengeTimeSec <= 0.0f || RunElapsed < BestChallengeTimeSec)
		{
			BestChallengeTimeSec = RunElapsed;
			bSetNewBestRecord = true;
		}
		SaveProfileToDisk();
	}

	if (AudioSynth)
	{
		AudioSynth->StopKnifeDrawAudio();
		AudioSynth->StopBoltAudio();
		AudioSynth->PlayCue(GetWorld(), EFrontierSfxCue::End, bMuted);
		if (bWonLastChallenge)
		{
			AudioSynth->PlayJiahaoVoice(GetWorld(), EFrontierSfxCue::VoiceWipe, bMuted);
		}
	}
	if (AFrontierCharacter* Char = Cast<AFrontierCharacter>(GetPawn()))
	{
		Char->ResetViewmodelState(false);
	}

	CachedTargetMarkers.Reset();
	ApplyInputModeForState(EFrontierPlayMode::Finished);
	UE_LOG(LogFrontier, Log, TEXT("State -> Finished (Won=%d, Cleared=%d/9, Time=%.2fs, Best=%.2fs)"),
		bWonLastChallenge ? 1 : 0, GetChallengeCleared(), RunElapsed, BestChallengeTimeSec);
}

void AFrontierPlayerController::TogglePause()
{
	if (IsFrontierPlayingMode(PlayMode))
	{
		PausePlaza();
	}
	else if (PlayMode == EFrontierPlayMode::Paused)
	{
		ResumePlaza();
	}
	else if (PlayMode == EFrontierPlayMode::Finished)
	{
		EnterMainMenu();
	}
	else if (PlayMode == EFrontierPlayMode::PortraitStudio)
	{
		if (PortraitStudioActor && PortraitStudioActor->IsShowingReferenceArt())
		{
			PortraitStudioActor->ToggleReferenceArt();
			if (OverlayWidget.IsValid()) OverlayWidget->RefreshState();
		}
		else
		{
			ClosePortraitStudio();
		}
	}
	else if (PlayMode == EFrontierPlayMode::AtlasWalk || PlayMode == EFrontierPlayMode::AtlasFly)
	{
		ReturnToAtlasSelect();
	}
	else if (PlayMode == EFrontierPlayMode::AtlasSelect)
	{
		CloseAtlasBrowser();
	}
}

void AFrontierPlayerController::OpenAtlasBrowser()
{
	StopJumpShot();
	if (IsFrontierAtlasMode(PlayMode) || PlayMode == EFrontierPlayMode::PortraitStudio)
	{
		return;
	}
	EnsureAtlasWorld();
	SetPause(false);
	bAtlasHudHidden = false;

	if (AFrontierCharacter* Char = Cast<AFrontierCharacter>(GetPawn()))
	{
		Char->ResetViewmodelState(false);
	}
	SetPlazaActorsHiddenForAtlas(true);

	if (AtlasWorldActor)
	{
		AtlasWorldActor->LoadMapByCategoryAndSlot(AtlasWorldActor->GetCurrentCategory(), AtlasWorldActor->GetCurrentSlot());
		if (const FFrontierAtlasMapSpec* Spec = AtlasWorldActor->GetCurrentSpec())
		{
			MarkAtlasVisited(Spec->Id, Spec->CampaignStageIndex);
		}
		SetViewTargetWithBlend(AtlasWorldActor, 0.0f);
	}

	ApplyInputModeForState(EFrontierPlayMode::AtlasSelect);
	UE_LOG(LogFrontier, Log, TEXT("State -> AtlasSelect (20-map F7 browser)"));
}

void AFrontierPlayerController::CloseAtlasBrowser()
{
	if (!IsFrontierAtlasMode(PlayMode))
	{
		return;
	}
	if (AtlasWorldActor)
	{
		AtlasWorldActor->ClearLoadedMap();
	}
	SetPlazaActorsHiddenForAtlas(false);

	if (AFrontierCharacter* Char = Cast<AFrontierCharacter>(GetPawn()))
	{
		Char->SetGravityMultiplier(1.0f);
		if (const AFrontierGameMode* GM = GetWorld() ? Cast<AFrontierGameMode>(GetWorld()->GetAuthGameMode()) : nullptr)
		{
			Char->SnapToGroundAndReset(GM->GetStreetSpawnReference(), GM->GetStreetSpawnRotation());
		}
	}
	EnterMainMenu();
}

void AFrontierPlayerController::ToggleAtlasBrowser()
{
	if (IsFrontierAtlasMode(PlayMode))
	{
		CloseAtlasBrowser();
	}
	else if (PlayMode == EFrontierPlayMode::MainMenu)
	{
		OpenAtlasBrowser();
	}
}

void AFrontierPlayerController::SelectAtlasMap(int32 CategoryIndex, int32 SlotIndex)
{
	if (!IsFrontierAtlasMode(PlayMode) || !AtlasWorldActor)
	{
		return;
	}
	if (AtlasWorldActor->LoadMapByCategoryAndSlot(CategoryIndex, SlotIndex))
	{
		if (const FFrontierAtlasMapSpec* Spec = AtlasWorldActor->GetCurrentSpec())
		{
			MarkAtlasVisited(Spec->Id, Spec->CampaignStageIndex);
		}
		SetViewTargetWithBlend(AtlasWorldActor, 0.0f);
		ApplyInputModeForState(EFrontierPlayMode::AtlasSelect);
	}
}

void AFrontierPlayerController::EnterAtlasWalkMode()
{
	if (!IsFrontierAtlasMode(PlayMode) || !AtlasWorldActor)
	{
		return;
	}
	bAtlasHudHidden = false;
	if (AFrontierCharacter* Char = Cast<AFrontierCharacter>(GetPawn()))
	{
		Char->SetGravityMultiplier(AtlasWorldActor->GetCurrentGravityMult());
		Char->SnapToGroundAndReset(AtlasWorldActor->GetCurrentSpawnWorld(), FRotator::ZeroRotator);
		Char->ResetViewmodelState(false);
		SetViewTargetWithBlend(Char, 0.0f);
	}
	ApplyInputModeForState(EFrontierPlayMode::AtlasWalk);
	UE_LOG(LogFrontier, Log, TEXT("State -> AtlasWalk"));
}

void AFrontierPlayerController::EnterAtlasFlyMode()
{
	if (!IsFrontierAtlasMode(PlayMode) || !AtlasWorldActor)
	{
		return;
	}
	bAtlasHudHidden = false;
	if (PlayMode == EFrontierPlayMode::AtlasWalk)
	{
		if (const AFrontierCharacter* Char = Cast<AFrontierCharacter>(GetPawn()))
		{
			if (const UCameraComponent* Cam = Char->GetFirstPersonCamera())
			{
				AtlasWorldActor->SyncFlyCameraFromWorldTransform(Cam->GetComponentLocation(), GetControlRotation());
			}
		}
	}
	SetViewTargetWithBlend(AtlasWorldActor, 0.0f);
	ApplyInputModeForState(EFrontierPlayMode::AtlasFly);
	UE_LOG(LogFrontier, Log, TEXT("State -> AtlasFly"));
}

void AFrontierPlayerController::ReturnToAtlasSelect()
{
	if (!IsFrontierAtlasMode(PlayMode) || !AtlasWorldActor)
	{
		return;
	}
	bAtlasHudHidden = false;
	AtlasWorldActor->ResetOverviewCamera();
	SetViewTargetWithBlend(AtlasWorldActor, 0.0f);
	ApplyInputModeForState(EFrontierPlayMode::AtlasSelect);
}

void AFrontierPlayerController::OpenPortraitStudio()
{
	StopJumpShot();
	if (PlayMode == EFrontierPlayMode::PortraitStudio)
	{
		return;
	}

	EnsurePortraitStudio();
	ModeBeforeStudio = PlayMode;
	bWasPausedBeforeStudio = IsPaused();

	// Keep world ticking so Jiahao breathing & sunset clouds animate, while freezing challenge timer via PlayMode.
	SetPause(false);
	if (AFrontierCharacter* Char = Cast<AFrontierCharacter>(GetPawn()))
	{
		Char->SetSprinting(false);
		Char->SetCrouchHeld(false);
		Char->SetKeyboardMovementModifiers(false, false);
		Char->ResetViewmodelState(false);
	}

	if (PortraitStudioActor)
	{
		PortraitStudioActor->SetStudioActive(true);
		SetViewTargetWithBlend(PortraitStudioActor, 0.0f);
	}
	if (ChallengeManager)
	{
		ChallengeManager->SetEnemiesHidden(true);
	}

	ApplyInputModeForState(EFrontierPlayMode::PortraitStudio);
	UE_LOG(LogFrontier, Log, TEXT("State -> PortraitStudio (Jiahao 3D F6)"));
}

void AFrontierPlayerController::ClosePortraitStudio()
{
	if (PlayMode != EFrontierPlayMode::PortraitStudio)
	{
		return;
	}

	if (PortraitStudioActor)
	{
		PortraitStudioActor->SetStudioActive(false);
	}
	if (ChallengeManager && !IsFrontierAtlasMode(ModeBeforeStudio))
	{
		ChallengeManager->SetEnemiesHidden(false);
	}

	if (IsFrontierPlayingMode(ModeBeforeStudio) || ModeBeforeStudio == EFrontierPlayMode::Paused)
	{
		if (AFrontierCharacter* Char = Cast<AFrontierCharacter>(GetPawn()))
		{
			Char->ResetViewmodelState(IsFrontierPlayingMode(ModeBeforeStudio));
			SetViewTargetWithBlend(Char, 0.0f);
		}
	}
	else if (MenuCameraActor)
	{
		SetViewTargetWithBlend(MenuCameraActor, 0.0f);
	}

	ApplyInputModeForState(ModeBeforeStudio);
	if (bWasPausedBeforeStudio && ModeBeforeStudio == EFrontierPlayMode::Paused)
	{
		SetPause(true);
	}
	UE_LOG(LogFrontier, Log, TEXT("Closed PortraitStudio -> restored mode %d"), static_cast<int32>(ModeBeforeStudio));
}

void AFrontierPlayerController::TogglePortraitStudio()
{
	if (PlayMode == EFrontierPlayMode::PortraitStudio)
	{
		ClosePortraitStudio();
	}
	else
	{
		OpenPortraitStudio();
	}
}

void AFrontierPlayerController::ExecutePortraitAction(const FString& ActionId)
{
	if (PlayMode != EFrontierPlayMode::PortraitStudio || !PortraitStudioActor)
	{
		return;
	}

	if (ActionId == TEXT("exit"))
	{
		ClosePortraitStudio();
		return;
	}
	if (ActionId == TEXT("art"))
	{
		PortraitStudioActor->ToggleReferenceArt();
	}
	else if (ActionId == TEXT("kit"))
	{
		PortraitStudioActor->ToggleTravelKit();
	}
	else if (ActionId == TEXT("spin"))
	{
		PortraitStudioActor->ToggleAutoSpin();
	}
	else if (ActionId == TEXT("quality"))
	{
		SetQualityPreset((QualityLevel + 1) % 3);
	}
	else if (ActionId == TEXT("reset"))
	{
		PortraitStudioActor->ResetCurrentPreset();
	}
	else if (ActionId.IsNumeric())
	{
		PortraitStudioActor->SelectPreset(FCString::Atoi(*ActionId), false);
	}

	if (OverlayWidget.IsValid())
	{
		OverlayWidget->RefreshState();
	}
}

void AFrontierPlayerController::ExecuteMenuAction(int32 ActionIndex)
{
	if (PlayMode == EFrontierPlayMode::MainMenu)
	{
		if (ActionIndex == 0)
		{
			EnterPlazaChallenge();
		}
		else if (ActionIndex == 1)
		{
			EnterPlazaRoam();
		}
		else
		{
			UKismetSystemLibrary::QuitGame(this, this, EQuitPreference::Quit, false);
		}
	}
	else if (PlayMode == EFrontierPlayMode::Paused)
	{
		if (ActionIndex == 0)
		{
			ResumePlaza();
		}
		else if (ActionIndex == 1)
		{
			RestartCurrentMode();
		}
		else
		{
			EnterMainMenu();
		}
	}
	else if (PlayMode == EFrontierPlayMode::Finished)
	{
		if (ActionIndex == 0)
		{
			StartRunInternal(true, bWasEnemyWaveMode);
		}
		else if (ActionIndex == 1)
		{
			EnterPlazaRoam();
		}
		else
		{
			EnterMainMenu();
		}
	}
}

bool AFrontierPlayerController::FireWeaponShot()
{
	if (!IsFrontierPlayingMode(PlayMode) || IsPaused() || !ChallengeManager)
	{
		return false;
	}
	AFrontierCharacter* Char = Cast<AFrontierCharacter>(GetPawn());
	if (!Char)
	{
		return false;
	}

	bool bJustCompleted = false;
	const bool bFired = ChallengeManager->TryShoot(Char, bMuted, bJustCompleted);
	if (bFired)
	{
		Char->TriggerWeaponRecoil();
		if (bJustCompleted && PlayMode == EFrontierPlayMode::Challenge)
		{
			FinishChallenge();
		}
	}
	return bFired;
}

bool AFrontierPlayerController::FireMeleeHeavyStrike()
{
	if (!IsFrontierPlayingMode(PlayMode) || IsPaused() || !ChallengeManager || !IsActiveWeaponMelee())
	{
		return false;
	}
	AFrontierCharacter* Char = Cast<AFrontierCharacter>(GetPawn());
	if (!Char)
	{
		return false;
	}

	bool bJustCompleted = false;
	const bool bFired = ChallengeManager->TryShoot(Char, bMuted, bJustCompleted, /*bHeavyMelee=*/true);
	if (bFired)
	{
		Char->TriggerMeleeHeavySwing();
		if (bJustCompleted && PlayMode == EFrontierPlayMode::Challenge)
		{
			FinishChallenge();
		}
	}
	return bFired;
}

bool AFrontierPlayerController::TriggerReloadInput()
{
	if (!IsFrontierPlayingMode(PlayMode) || IsPaused() || !ChallengeManager)
	{
		return false;
	}
	return ChallengeManager->TryReload(bMuted);
}

void AFrontierPlayerController::SelectWeaponById(EFrontierWeaponId WeaponId)
{
	if (IsJumpShotActive())
	{
		return;
	}
	EquippedWeaponId = WeaponId;
	if (!FrontierArsenal::GetWeaponSpec(WeaponId).bIsMelee)
	{
		LastFirearmId = WeaponId;
	}
	bMouseAimHeld = false;
	bMouseFireHeld = false;
	if (ChallengeManager)
	{
		ChallengeManager->SetActiveWeapon(WeaponId);
	}
	int32 DrawVariant = 0;
	if (AFrontierCharacter* Char = Cast<AFrontierCharacter>(GetPawn()))
	{
		// Keep knife skin synced first without overwriting the snap draw flourish triggered by SetEquippedWeapon(Knife)
		Char->SetKnifeSkin(EquippedKnifeSkinId, /*bTriggerDrawFlourish=*/false);
		Char->SetEquippedWeapon(WeaponId);
		DrawVariant = Char->GetKnifeDrawVariant();
	}
	if (AudioSynth && IsFrontierPlayingMode(PlayMode))
	{
		if (WeaponId == EFrontierWeaponId::Knife)
		{
			AudioSynth->PlayKnifeDrawCue(GetWorld(), EquippedKnifeSkinId, DrawVariant, bMuted);
		}
		else
		{
			AudioSynth->StopKnifeDrawAudio();
			AudioSynth->PlayCue(GetWorld(), EFrontierSfxCue::Switch, bMuted);
		}
	}
	UE_LOG(LogFrontier, Log, TEXT("Equipped weapon -> %s"), FrontierArsenal::GetWeaponSpec(WeaponId).CodeName);
}

void AFrontierPlayerController::SelectKnifeSkinById(EFrontierKnifeSkinId SkinId)
{
	EquippedKnifeSkinId = SkinId;
	if (EquippedWeaponId != EFrontierWeaponId::Knife)
	{
		// Switching from firearm into knife with the selected skin plays V13.4 snap draw + real cold-steel foley once
		SelectWeaponById(EFrontierWeaponId::Knife);
	}
	else
	{
		int32 DrawVariant = 0;
		if (AFrontierCharacter* Char = Cast<AFrontierCharacter>(GetPawn()))
		{
			Char->SetKnifeSkin(SkinId, /*bTriggerDrawFlourish=*/true);
			DrawVariant = Char->GetKnifeDrawVariant();
		}
		if (AudioSynth && IsFrontierPlayingMode(PlayMode))
		{
			AudioSynth->PlayKnifeDrawCue(GetWorld(), SkinId, DrawVariant, bMuted);
		}
	}
	UE_LOG(LogFrontier, Log, TEXT("Equipped V1 knife skin -> %s"), FrontierArsenal::GetKnifeSpec(SkinId).CodeName);
}

void AFrontierPlayerController::CycleWeapon(int32 Delta)
{
	if (!IsFrontierPlayingMode(PlayMode) || IsPaused() || IsJumpShotActive())
	{
		return;
	}
	SelectWeaponById(FrontierArsenal::GetNextWeapon(EquippedWeaponId, Delta));
}

void AFrontierPlayerController::CycleFirearm(int32 Delta)
{
	if (!IsFrontierPlayingMode(PlayMode) || IsPaused() || IsJumpShotActive())
	{
		return;
	}
	SelectWeaponById(FrontierArsenal::GetNextFirearm(EquippedWeaponId, Delta));
}

void AFrontierPlayerController::CycleKnifeSkin(int32 Delta)
{
	if (!IsFrontierPlayingMode(PlayMode) || IsPaused() || IsJumpShotActive())
	{
		return;
	}
	SelectKnifeSkinById(FrontierArsenal::GetNextKnifeSkin(EquippedKnifeSkinId, Delta));
}

void AFrontierPlayerController::TriggerThumbsDownGesture()
{
	if (!IsFrontierPlayingMode(PlayMode) || IsPaused() || IsJumpShotActive())
	{
		return;
	}
	bMouseAimHeld = false;
	bMouseFireHeld = false;
	if (AFrontierCharacter* Char = Cast<AFrontierCharacter>(GetPawn()))
	{
		Char->TriggerHandGesture(EFrontierHandGesture::ThumbsDown);
	}
	if (AudioSynth)
	{
		AudioSynth->PlayCue(GetWorld(), EFrontierSfxCue::Switch, bMuted);
	}
	UE_LOG(LogFrontier, Log, TEXT("Triggered first-person ThumbsDown gesture (fp_hand_right_thumb)"));
}

void AFrontierPlayerController::TriggerInspectGesture()
{
	if (!IsFrontierPlayingMode(PlayMode) || IsPaused() || IsJumpShotActive())
	{
		return;
	}
	if (AFrontierCharacter* Char = Cast<AFrontierCharacter>(GetPawn()))
	{
		Char->TriggerHandGesture(EFrontierHandGesture::Inspect);
		if (AudioSynth && EquippedWeaponId == EFrontierWeaponId::Knife)
		{
			AudioSynth->StopKnifeDrawAudio();
			AudioSynth->PlayCue(GetWorld(), EFrontierSfxCue::KnifeInspect, bMuted);
		}
	}
}

EFrontierHandGesture AFrontierPlayerController::GetActiveHandGesture() const
{
	const AFrontierCharacter* Char = Cast<AFrontierCharacter>(GetPawn());
	return Char ? Char->GetActiveHandGesture() : EFrontierHandGesture::None;
}

FString AFrontierPlayerController::GetActiveWeaponDisplayName() const
{
	if (EquippedWeaponId == EFrontierWeaponId::Knife)
	{
		return FString(FrontierArsenal::GetKnifeSpec(EquippedKnifeSkinId).DisplayName);
	}
	return FString(FrontierArsenal::GetWeaponSpec(EquippedWeaponId).DisplayName);
}

int32 AFrontierPlayerController::GetActiveWeaponMaxAmmo() const
{
	return ChallengeManager ? ChallengeManager->GetMaxMagazine() : FrontierArsenal::GetWeaponSpec(EquippedWeaponId).MagazineSize;
}

bool AFrontierPlayerController::IsActiveWeaponMelee() const
{
	return FrontierArsenal::GetWeaponSpec(EquippedWeaponId).bIsMelee;
}

float AFrontierPlayerController::GetSniperScopeOverlayAlpha() const
{
	const AFrontierCharacter* Char = Cast<AFrontierCharacter>(GetPawn());
	return Char ? Char->GetSniperScopeOverlayAlpha() : 0.0f;
}

float AFrontierPlayerController::GetGatlingHeatAlpha() const
{
	const AFrontierCharacter* Char = Cast<AFrontierCharacter>(GetPawn());
	return Char ? Char->GetGatlingHeatAlpha() : 0.0f;
}

bool AFrontierPlayerController::TriggerPlazaInteract()
{
	if (!IsFrontierPlayingMode(PlayMode) || IsPaused() || IsJumpShotActive() || !PropManager)
	{
		return false;
	}
	AFrontierCharacter* Char = Cast<AFrontierCharacter>(GetPawn());
	return PropManager->TryInteractFocused(Char, this, bMuted);
}

bool AFrontierPlayerController::TriggerPlazaGrapple()
{
	if (!IsFrontierPlayingMode(PlayMode) || IsPaused() || IsJumpShotActive() || !PropManager)
	{
		return false;
	}
	AFrontierCharacter* Char = Cast<AFrontierCharacter>(GetPawn());
	return PropManager->TryGrappleFocused(Char, this, bMuted);
}

FString AFrontierPlayerController::GetPropInteractPrompt() const
{
	return PropManager ? PropManager->GetInteractPromptText() : FString();
}

FString AFrontierPlayerController::GetPropToastText() const
{
	return PropManager ? PropManager->GetToastText() : FString();
}

FString AFrontierPlayerController::GetActiveBuffsSummary() const
{
	if (!IsFrontierPlayingMode(PlayMode) || IsJumpShotActive() || GetSniperScopeOverlayAlpha() > 0.55f)
	{
		return FString();
	}
	TArray<FString> Parts;
	if (PropManager && PropManager->GetSpeedBoostRemaining() > 0.1f)
	{
		Parts.Add(FString::Printf(TEXT("疾行 %.0fs"), FMath::CeilToFloat(PropManager->GetSpeedBoostRemaining())));
	}
	if (PropManager && PropManager->GetLowGravityRemaining() > 0.1f)
	{
		Parts.Add(FString::Printf(TEXT("轻盈 %.0fs"), FMath::CeilToFloat(PropManager->GetLowGravityRemaining())));
	}
	if (ChallengeManager && ChallengeManager->GetTemporaryReloadRemaining() > 0.1f)
	{
		Parts.Add(FString::Printf(TEXT("快换弹 %.0fs"), FMath::CeilToFloat(ChallengeManager->GetTemporaryReloadRemaining())));
	}
	return FString::Join(Parts, TEXT("   ·   "));
}

void AFrontierPlayerController::HandleShrineTriggered(bool bMountainBossShrine)
{
	if (ChallengeManager)
	{
		ChallengeManager->SpawnShrineEncounter(bMountainBossShrine);
	}
	if (AudioSynth)
	{
		AudioSynth->PlayCue(GetWorld(), EFrontierSfxCue::NextWave, bMuted);
	}
	UE_LOG(LogFrontier, Log, TEXT("Plaza Shrine summoned encounter: %s"), bMountainBossShrine ? TEXT("Mountain(Boss+Loader)") : TEXT("Blood(Goblin+Raider+Trooper)"));
}

void AFrontierPlayerController::SetScriptAiming(bool bInAiming)
{
	bScriptAimHeld = bInAiming;
}

bool AFrontierPlayerController::AimAtFirstArmedBarrel()
{
	AFrontierCharacter* Char = Cast<AFrontierCharacter>(GetPawn());
	if (!Char || !ChallengeManager)
	{
		return false;
	}
	AFrontierExplosiveBarrel* Barrel = ChallengeManager->GetFirstArmedBarrel();
	if (!Barrel)
	{
		return false;
	}
	const FVector Eye = Char->GetFirstPersonCamera()
		? Char->GetFirstPersonCamera()->GetComponentLocation()
		: (Char->GetActorLocation() + FVector(0.0f, 0.0f, AFrontierCharacter::StandingEyeOffsetZ));
	FRotator AimRot = (Barrel->GetHitCenterWorld() - Eye).Rotation();
	AimRot.Roll = 0.0f;
	SetControlRotation(AimRot);
	return true;
}

bool AFrontierPlayerController::AimAtFirstActiveDrone()
{
	AFrontierCharacter* Char = Cast<AFrontierCharacter>(GetPawn());
	if (!Char || !ChallengeManager)
	{
		return false;
	}
	AFrontierDroneActor* Drone = ChallengeManager->GetFirstActiveDrone();
	if (!Drone)
	{
		return false;
	}
	UCameraComponent* Cam = Char->GetFirstPersonCamera();
	if (!Cam)
	{
		return false;
	}
	const FRotator LookRot = UKismetMathLibrary::FindLookAtRotation(Cam->GetComponentLocation(), Drone->GetTargetCenterWorld());
	SetControlRotation(FRotator(LookRot.Pitch, LookRot.Yaw, 0.0f));
	return true;
}

bool AFrontierPlayerController::AimAtFirstActiveEnemy(bool bAimHead)
{
	AFrontierCharacter* Char = Cast<AFrontierCharacter>(GetPawn());
	if (!Char || !ChallengeManager)
	{
		return false;
	}
	AFrontierEnemyActor* Enemy = ChallengeManager->GetFirstAliveEnemy();
	if (!Enemy)
	{
		return false;
	}
	UCameraComponent* Cam = Char->GetFirstPersonCamera();
	if (!Cam)
	{
		return false;
	}
	const FVector AimTarget = bAimHead ? Enemy->GetHeadTargetWorld() : Enemy->GetBodyTargetWorld();
	const FRotator LookRot = UKismetMathLibrary::FindLookAtRotation(Cam->GetComponentLocation(), AimTarget);
	SetControlRotation(FRotator(LookRot.Pitch, LookRot.Yaw, 0.0f));
	return true;
}

void AFrontierPlayerController::ApplyLookInputDegrees(float YawDeltaDeg, float PitchDeltaDeg)
{
	if ((!IsFrontierPlayingMode(PlayMode) && PlayMode != EFrontierPlayMode::AtlasWalk) || IsLookInputIgnored())
	{
		return;
	}

	FRotator Rot = GetControlRotation();
	Rot.Yaw = FRotator::NormalizeAxis(Rot.Yaw + YawDeltaDeg);
	const float CurrentPitch = FRotator::NormalizeAxis(Rot.Pitch);
	Rot.Pitch = FMath::Clamp(CurrentPitch + PitchDeltaDeg, -88.0f, 88.0f);
	Rot.Roll = 0.0f;
	SetControlRotation(Rot);
}

void AFrontierPlayerController::ApplyVideoSettings()
{
	if (UGameUserSettings* Settings = GEngine ? GEngine->GetGameUserSettings() : nullptr)
	{
		Settings->SetOverallScalabilityLevel(FMath::Clamp(QualityLevel, 0, 2) + 1);
		Settings->SetVSyncEnabled(bVSyncEnabled);
		Settings->ApplyNonResolutionSettings();
	}
}

void AFrontierPlayerController::SetQualityPreset(int32 LevelIndex)
{
	QualityLevel = FMath::Clamp(LevelIndex, 0, 2);
	ApplyVideoSettings();
	SaveProfileToDisk();
	if (OverlayWidget.IsValid())
	{
		OverlayWidget->RefreshState();
	}
}

void AFrontierPlayerController::CycleQualityPreset()
{
	SetQualityPreset((QualityLevel + 1) % 3);
}

void AFrontierPlayerController::SetLookSensitivity(float InSensitivity)
{
	LookSensitivity = FMath::Clamp(InSensitivity, 0.35f, 2.5f);
	SaveProfileToDisk();
	if (OverlayWidget.IsValid())
	{
		OverlayWidget->RefreshState();
	}
}

void AFrontierPlayerController::CycleLookSensitivity()
{
	static constexpr float Presets[4] = { 0.75f, 1.00f, 1.35f, 1.75f };
	int32 NextIdx = 1;
	for (int32 i = 0; i < 4; ++i)
	{
		if (LookSensitivity < Presets[i] - 0.05f)
		{
			NextIdx = i;
			break;
		}
		if (i == 3)
		{
			NextIdx = 0;
		}
	}
	SetLookSensitivity(Presets[NextIdx]);
}

void AFrontierPlayerController::ToggleFpsDisplay()
{
	bShowFps = !bShowFps;
	SaveProfileToDisk();
	if (OverlayWidget.IsValid())
	{
		OverlayWidget->RefreshState();
	}
}

void AFrontierPlayerController::ToggleVSync()
{
	bVSyncEnabled = !bVSyncEnabled;
	ApplyVideoSettings();
	SaveProfileToDisk();
	if (OverlayWidget.IsValid())
	{
		OverlayWidget->RefreshState();
	}
}

void AFrontierPlayerController::ToggleMute()
{
	bMuted = !bMuted;
	SaveProfileToDisk();
	if (OverlayWidget.IsValid())
	{
		OverlayWidget->RefreshState();
	}
}

void AFrontierPlayerController::ToggleFullscreen()
{
	if (UGameUserSettings* Settings = GEngine ? GEngine->GetGameUserSettings() : nullptr)
	{
		const EWindowMode::Type Current = Settings->GetFullscreenMode();
		const EWindowMode::Type Next = (Current == EWindowMode::Windowed)
			? EWindowMode::WindowedFullscreen
			: EWindowMode::Windowed;
		Settings->SetFullscreenMode(Next);
		Settings->ApplyResolutionSettings(false);
	}
}

bool AFrontierPlayerController::SaveProfileToDisk()
{
	UFrontierProfileSaveGame* SaveObj = Cast<UFrontierProfileSaveGame>(
		UGameplayStatics::CreateSaveGameObject(UFrontierProfileSaveGame::StaticClass()));
	if (!SaveObj)
	{
		return false;
	}
	SaveObj->QualityLevel = QualityLevel;
	SaveObj->bVSync = bVSyncEnabled;
	SaveObj->bShowFps = bShowFps;
	SaveObj->bMuted = bMuted;
	SaveObj->LookSensitivity = LookSensitivity;
	SaveObj->BestPlazaChallengeSec = BestChallengeTimeSec;
	SaveObj->CompletedCampaignStages = CompletedCampaignStages;
	SaveObj->VisitedAtlasMaps = VisitedAtlasMaps;
	return UGameplayStatics::SaveGameToSlot(SaveObj, UFrontierProfileSaveGame::ProfileSlotName, 0);
}

bool AFrontierPlayerController::LoadProfileFromDisk()
{
	if (!UGameplayStatics::DoesSaveGameExist(UFrontierProfileSaveGame::ProfileSlotName, 0))
	{
		return false;
	}
	UFrontierProfileSaveGame* Loaded = Cast<UFrontierProfileSaveGame>(
		UGameplayStatics::LoadGameFromSlot(UFrontierProfileSaveGame::ProfileSlotName, 0));
	if (!Loaded)
	{
		return false;
	}
	QualityLevel = FMath::Clamp(Loaded->QualityLevel, 0, 2);
	bVSyncEnabled = Loaded->bVSync;
	bShowFps = Loaded->bShowFps;
	bMuted = Loaded->bMuted;
	LookSensitivity = FMath::Clamp(Loaded->LookSensitivity > 0.05f ? Loaded->LookSensitivity : 1.0f, 0.35f, 2.5f);
	BestChallengeTimeSec = FMath::Clamp(Loaded->BestPlazaChallengeSec, 0.0f, UFrontierChallengeManager::TimeLimitSec);
	CompletedCampaignStages = Loaded->CompletedCampaignStages;
	VisitedAtlasMaps = Loaded->VisitedAtlasMaps;
	return true;
}

bool AFrontierPlayerController::SaveCurrentRunToSlot(int32 SlotIndex, const FString& Label)
{
	if (SlotIndex < 0 || SlotIndex >= UFrontierProfileSaveGame::MaxRunSlots)
	{
		return false;
	}
	UFrontierRunSaveGame* RunSave = Cast<UFrontierRunSaveGame>(
		UGameplayStatics::CreateSaveGameObject(UFrontierRunSaveGame::StaticClass()));
	if (!RunSave)
	{
		return false;
	}

	RunSave->SlotIndex = SlotIndex;
	RunSave->Label = Label.IsEmpty() ? FString::Printf(TEXT("槽位 %d"), SlotIndex + 1) : Label;
	RunSave->SavedAtIso = FDateTime::Now().ToString(TEXT("%Y-%m-%d %H:%M"));
	RunSave->ModeId = bWasChallengeMode ? TEXT("challenge") : TEXT("roam");
	RunSave->MapId = TEXT("plaza");
	RunSave->Wave = GetChallengeWaveIndex();
	RunSave->Cleared = GetChallengeCleared();
	RunSave->Attempts = GetChallengeAttempts();
	RunSave->Magazine = GetChallengeAmmo();
	RunSave->ElapsedSec = GetChallengeElapsedSec();

	if (const AFrontierCharacter* Char = Cast<AFrontierCharacter>(GetPawn()))
	{
		RunSave->PlayerLocation = Char->GetActorLocation();
		RunSave->PlayerYaw = GetControlRotation().Yaw;
	}

	return UGameplayStatics::SaveGameToSlot(RunSave, UFrontierRunSaveGame::GetRunSlotName(SlotIndex), 0);
}

bool AFrontierPlayerController::LoadRunFromSlot(int32 SlotIndex)
{
	if (SlotIndex < 0 || SlotIndex >= UFrontierProfileSaveGame::MaxRunSlots)
	{
		return false;
	}
	const FString SlotName = UFrontierRunSaveGame::GetRunSlotName(SlotIndex);
	if (!UGameplayStatics::DoesSaveGameExist(SlotName, 0))
	{
		return false;
	}
	UFrontierRunSaveGame* Loaded = Cast<UFrontierRunSaveGame>(UGameplayStatics::LoadGameFromSlot(SlotName, 0));
	if (!Loaded)
	{
		return false;
	}

	const bool bChallenge = Loaded->ModeId.Equals(TEXT("challenge"), ESearchCase::IgnoreCase);
	StartRunInternal(bChallenge);

	if (ChallengeManager)
	{
		ChallengeManager->RestoreState(bChallenge, Loaded->Wave, Loaded->Cleared, Loaded->Attempts, Loaded->Magazine, Loaded->ElapsedSec);
	}
	if (AFrontierCharacter* Char = Cast<AFrontierCharacter>(GetPawn()))
	{
		Char->SetActorLocation(Loaded->PlayerLocation, false, nullptr, ETeleportType::TeleportPhysics);
		SetControlRotation(FRotator(0.0f, Loaded->PlayerYaw, 0.0f));
	}
	return true;
}

TArray<FFrontierRunSaveSummary> AFrontierPlayerController::ListRunSaveSlots() const
{
	TArray<FFrontierRunSaveSummary> Result;
	Result.Reserve(UFrontierProfileSaveGame::MaxRunSlots);
	for (int32 i = 0; i < UFrontierProfileSaveGame::MaxRunSlots; ++i)
	{
		FFrontierRunSaveSummary Summary;
		Summary.SlotIndex = i;
		const FString SlotName = UFrontierRunSaveGame::GetRunSlotName(i);
		if (UGameplayStatics::DoesSaveGameExist(SlotName, 0))
		{
			if (const UFrontierRunSaveGame* Loaded = Cast<UFrontierRunSaveGame>(UGameplayStatics::LoadGameFromSlot(SlotName, 0)))
			{
				Summary.bOccupied = true;
				Summary.Label = Loaded->Label;
				Summary.SavedAtIso = Loaded->SavedAtIso;
				Summary.ModeId = Loaded->ModeId;
				Summary.MapId = Loaded->MapId;
				Summary.Wave = Loaded->Wave;
				Summary.Cleared = Loaded->Cleared;
				Summary.ElapsedSec = Loaded->ElapsedSec;
			}
		}
		Result.Add(Summary);
	}
	return Result;
}

void AFrontierPlayerController::CaptureViewportScreenshot(const FString& FilePath, bool bIncludeUI)
{
	FScreenshotRequest::RequestScreenshot(FilePath, bIncludeUI, false, false, FIntRect(), true);
}

int32 AFrontierPlayerController::GetChallengeCleared() const
{
	return ChallengeManager ? ChallengeManager->GetCleared() : 0;
}

int32 AFrontierPlayerController::GetChallengeAttempts() const
{
	return ChallengeManager ? ChallengeManager->GetAttempts() : 0;
}

int32 AFrontierPlayerController::GetChallengeWaveIndex() const
{
	return ChallengeManager ? ChallengeManager->GetWaveIndex() : 0;
}

int32 AFrontierPlayerController::GetChallengeAmmo() const
{
	return ChallengeManager ? ChallengeManager->GetMagazine() : UFrontierChallengeManager::MagazineCapacity;
}

int32 AFrontierPlayerController::GetStoredWeaponAmmo(EFrontierWeaponId WeaponId) const
{
	return ChallengeManager
		? ChallengeManager->GetStoredWeaponAmmo(WeaponId)
		: FrontierArsenal::GetWeaponSpec(WeaponId).MagazineSize;
}

float AFrontierPlayerController::GetChallengeElapsedSec() const
{
	return ChallengeManager ? ChallengeManager->GetElapsedSec() : 0.0f;
}

float AFrontierPlayerController::GetScopeZoomAlpha() const
{
	const AFrontierCharacter* Char = Cast<AFrontierCharacter>(GetPawn());
	return Char ? Char->GetScopeZoomAlpha() : 0.0f;
}

bool AFrontierPlayerController::IsHoldingScopeBreath() const
{
	const AFrontierCharacter* Char = Cast<AFrontierCharacter>(GetPawn());
	return Char && Char->IsHoldingScopeBreath();
}

bool AFrontierPlayerController::IsEnemyWaveTrack() const
{
	return ChallengeManager && ChallengeManager->IsEnemyWaveTrack();
}

int32 AFrontierPlayerController::GetChallengeTotalTargets() const
{
	return ChallengeManager ? ChallengeManager->GetTotalTargets() : UFrontierChallengeManager::TotalTargets;
}

int32 AFrontierPlayerController::GetChallengeTotalWaves() const
{
	return ChallengeManager ? ChallengeManager->GetTotalWaves() : 3;
}

float AFrontierPlayerController::GetChallengeTimeLimitSec() const
{
	return ChallengeManager ? ChallengeManager->GetActiveTimeLimitSec() : UFrontierChallengeManager::TimeLimitSec;
}

int32 AFrontierPlayerController::GetAliveEnemyCount() const
{
	return ChallengeManager ? ChallengeManager->GetAliveEnemyCount() : 0;
}

bool AFrontierPlayerController::HasActiveBoss() const
{
	return ChallengeManager && ChallengeManager->GetActiveBossEnemy() != nullptr;
}

FString AFrontierPlayerController::GetActiveBossName() const
{
	const AFrontierEnemyActor* Boss = ChallengeManager ? ChallengeManager->GetActiveBossEnemy() : nullptr;
	if (!Boss)
	{
		return FString();
	}
	return Boss->IsEnraged()
		? FString::Printf(TEXT("%s  [狂暴]"), *Boss->GetEnemyDisplayName())
		: Boss->GetEnemyDisplayName();
}

float AFrontierPlayerController::GetActiveBossHealthFraction() const
{
	const AFrontierEnemyActor* Boss = ChallengeManager ? ChallengeManager->GetActiveBossEnemy() : nullptr;
	return Boss ? Boss->GetHealthFraction() : 0.0f;
}

bool AFrontierPlayerController::IsActiveBossEnraged() const
{
	const AFrontierEnemyActor* Boss = ChallengeManager ? ChallengeManager->GetActiveBossEnemy() : nullptr;
	return Boss && Boss->IsEnraged();
}

float AFrontierPlayerController::GetPlayerHealthFraction() const
{
	const AFrontierCharacter* Char = Cast<AFrontierCharacter>(GetPawn());
	return Char ? Char->GetHealthFraction() : 1.0f;
}

float AFrontierPlayerController::GetPlayerShieldFraction() const
{
	const AFrontierCharacter* Char = Cast<AFrontierCharacter>(GetPawn());
	return Char ? Char->GetShieldFraction() : 1.0f;
}

int32 AFrontierPlayerController::GetPlayerHealthInt() const
{
	const AFrontierCharacter* Char = Cast<AFrontierCharacter>(GetPawn());
	return Char ? FMath::CeilToInt(Char->GetCurrentHealth()) : 100;
}

int32 AFrontierPlayerController::GetPlayerShieldInt() const
{
	const AFrontierCharacter* Char = Cast<AFrontierCharacter>(GetPawn());
	return Char ? FMath::CeilToInt(Char->GetCurrentShield()) : 50;
}

float AFrontierPlayerController::GetPlayerHitFlashAlpha() const
{
	const AFrontierCharacter* Char = Cast<AFrontierCharacter>(GetPawn());
	return Char ? Char->GetHitFlashAlpha() : 0.0f;
}

float AFrontierPlayerController::GetPlayerShieldBreakFlashAlpha() const
{
	const AFrontierCharacter* Char = Cast<AFrontierCharacter>(GetPawn());
	return Char ? Char->GetShieldBreakFlashAlpha() : 0.0f;
}

bool AFrontierPlayerController::ShouldShowVitalsHud() const
{
	if (!IsFrontierPlayingMode(PlayMode) || IsJumpShotActive() || GetSniperScopeOverlayAlpha() > 0.55f)
	{
		return false;
	}
	if (IsEnemyWaveTrack() || GetAliveEnemyCount() > 0)
	{
		return true;
	}
	const AFrontierCharacter* Char = Cast<AFrontierCharacter>(GetPawn());
	return Char && (Char->GetCurrentHealth() < Char->GetMaxHealth() - 0.5f || Char->GetCurrentShield() < Char->GetMaxShield() - 0.5f);
}

FString AFrontierPlayerController::GetCombatBannerText() const
{
	return ChallengeManager ? ChallengeManager->GetCombatBannerText() : FString();
}

bool AFrontierPlayerController::IsCombatBannerVisible() const
{
	return !IsJumpShotActive() && ChallengeManager && ChallengeManager->IsCombatBannerVisible();
}

bool AFrontierPlayerController::WasDefeatedByHealth() const
{
	return ChallengeManager && ChallengeManager->WasDefeatedByHealth();
}

int32 AFrontierPlayerController::GetKillStreakCount() const
{
	return ChallengeManager ? ChallengeManager->GetKillStreakCount() : 0;
}

float AFrontierPlayerController::GetKillStreakWindowFraction() const
{
	return ChallengeManager ? ChallengeManager->GetKillStreakWindowFraction() : 0.0f;
}

FString AFrontierPlayerController::GetRunRankTitle() const
{
	return ChallengeManager ? ChallengeManager->GetRunRankTitle() : FString();
}

bool AFrontierPlayerController::ShouldShowTacticalRadar() const
{
	return IsFrontierPlayingMode(PlayMode) && !IsJumpShotActive() && GetSniperScopeOverlayAlpha() < 0.55f;
}

float AFrontierPlayerController::GetDirectionalHitAlpha() const
{
	const AFrontierCharacter* Char = Cast<AFrontierCharacter>(GetPawn());
	return Char ? Char->GetDirectionalHitAlpha() : 0.0f;
}

float AFrontierPlayerController::GetDirectionalHitAngleRad() const
{
	const AFrontierCharacter* Char = Cast<AFrontierCharacter>(GetPawn());
	if (!Char)
	{
		return 0.0f;
	}
	const FVector Delta = Char->GetLastDamageSourceWorld() - Char->GetActorLocation();
	const float YawRad = FMath::DegreesToRadians(GetControlRotation().Yaw);
	const float CosYaw = FMath::Cos(YawRad);
	const float SinYaw = FMath::Sin(YawRad);
	const float FwdDot = Delta.X * CosYaw + Delta.Y * SinYaw;
	const float RightDot = -Delta.X * SinYaw + Delta.Y * CosYaw;
	return FMath::Atan2(RightDot, FwdDot);
}

FString AFrontierPlayerController::GetQualityDisplayLabel() const
{
	switch (QualityLevel)
	{
	case 0: return TEXT("性能");
	case 2: return TEXT("精细");
	default: return TEXT("均衡");
	}
}

FString AFrontierPlayerController::GetSettingsSummaryString() const
{
	return FString::Printf(
		TEXT("%s   ·   %s   ·   %s"),
		*GetQualityDisplayLabel(),
		bVSyncEnabled ? TEXT("同步开") : TEXT("同步关"),
		bMuted ? TEXT("静音") : TEXT("声音开"));
}

void AFrontierPlayerController::HandleApplicationActivationChanged(bool bIsActive)
{
	if (!bIsActive && IsFrontierPlayingMode(PlayMode))
	{
		PausePlaza();
	}
}

void AFrontierPlayerController::HandleEscapePressed()
{
	if (IsJumpShotActive()) { StopJumpShot(); return; }
	TogglePause();
}

void AFrontierPlayerController::HandleEnterPressed()
{
	if (PlayMode == EFrontierPlayMode::PortraitStudio)
	{
		return;
	}
	if (PlayMode == EFrontierPlayMode::AtlasSelect)
	{
		EnterAtlasWalkMode();
		return;
	}
	if (IsFrontierAtlasMode(PlayMode))
	{
		return;
	}
	if (!IsFrontierPlayingMode(PlayMode))
	{
		ExecuteMenuAction(0);
	}
}

void AFrontierPlayerController::HandleJumpPressed()
{
	if (IsJumpShotActive()) { StopJumpShot(); return; }
	if (PlayMode == EFrontierPlayMode::PortraitStudio)
	{
		ExecutePortraitAction(TEXT("spin"));
		return;
	}
	if (!IsFrontierPlayingMode(PlayMode) && PlayMode != EFrontierPlayMode::AtlasWalk)
	{
		return;
	}
	if (AFrontierCharacter* Char = Cast<AFrontierCharacter>(GetPawn()))
	{
		Char->TriggerJumpInput();
	}
}

void AFrontierPlayerController::HandleJumpReleased()
{
	if (AFrontierCharacter* Char = Cast<AFrontierCharacter>(GetPawn()))
	{
		Char->ReleaseJumpInput();
	}
}

void AFrontierPlayerController::HandleFirePressed()
{
	if (IsJumpShotActive()) return;
	if (IsFrontierPlayingMode(PlayMode) && !IsPaused())
	{
		bMouseFireHeld = true;
		FireWeaponShot();
	}
}

void AFrontierPlayerController::HandleFireReleased()
{
	bMouseFireHeld = false;
}

void AFrontierPlayerController::HandleAimPressed()
{
	if (IsJumpShotActive()) return;
	if (IsFrontierPlayingMode(PlayMode) && !IsPaused())
	{
		if (IsActiveWeaponMelee())
		{
			FireMeleeHeavyStrike();
			return;
		}
		bMouseAimHeld = true;
	}
}

void AFrontierPlayerController::HandleAimReleased()
{
	bMouseAimHeld = false;
}

void AFrontierPlayerController::HandleWeaponDirect5()
{
	if (IsFrontierPlayingMode(PlayMode) && !IsPaused() && !IsJumpShotActive()) SelectWeaponById(EFrontierWeaponId::Revolver);
}

void AFrontierPlayerController::HandleWeaponDirect6()
{
	if (IsFrontierPlayingMode(PlayMode) && !IsPaused() && !IsJumpShotActive()) SelectWeaponById(EFrontierWeaponId::Winchester);
}

void AFrontierPlayerController::HandleWeaponDirect7()
{
	if (IsFrontierPlayingMode(PlayMode) && !IsPaused() && !IsJumpShotActive()) SelectWeaponById(EFrontierWeaponId::CoachShotgun);
}

void AFrontierPlayerController::HandleWeaponDirect8()
{
	if (IsFrontierPlayingMode(PlayMode) && !IsPaused() && !IsJumpShotActive()) SelectWeaponById(EFrontierWeaponId::Gatling);
}

void AFrontierPlayerController::HandleWeaponDirect9()
{
	if (IsFrontierPlayingMode(PlayMode) && !IsPaused() && !IsJumpShotActive()) SelectWeaponById(EFrontierWeaponId::RailRifle);
}

void AFrontierPlayerController::HandleWeaponDirect0()
{
	if (IsFrontierPlayingMode(PlayMode) && !IsPaused() && !IsJumpShotActive()) SelectWeaponById(EFrontierWeaponId::PlungerDetonator);
}

void AFrontierPlayerController::HandleCycleKnifeSkinKey()
{
	CycleKnifeSkin(1);
}

void AFrontierPlayerController::HandleThumbsDownKey()
{
	TriggerThumbsDownGesture();
}

void AFrontierPlayerController::HandleInteractKey()
{
	TriggerPlazaInteract();
}

void AFrontierPlayerController::HandleGrappleKey()
{
	TriggerPlazaGrapple();
}

void AFrontierPlayerController::HandleEnemyWaveKey()
{
	if (PlayMode == EFrontierPlayMode::MainMenu || IsFrontierPlayingMode(PlayMode) || PlayMode == EFrontierPlayMode::Paused || PlayMode == EFrontierPlayMode::Finished)
	{
		EnterEnemyWaveChallenge();
	}
}

void AFrontierPlayerController::HandleReloadPressed()
{
	if (IsJumpShotActive()) return;
	if (PlayMode == EFrontierPlayMode::PortraitStudio && PortraitStudioActor)
	{
		PortraitStudioActor->ResetCurrentPreset();
		return;
	}
	if (PlayMode == EFrontierPlayMode::AtlasFly && AtlasWorldActor)
	{
		AtlasWorldActor->ResetOverviewCamera();
		return;
	}
	if (PlayMode == EFrontierPlayMode::AtlasWalk && AtlasWorldActor)
	{
		if (AFrontierCharacter* Char = Cast<AFrontierCharacter>(GetPawn()))
		{
			Char->SnapToGroundAndReset(AtlasWorldActor->GetCurrentSpawnWorld(), FRotator::ZeroRotator);
		}
		return;
	}
	TriggerReloadInput();
}

void AFrontierPlayerController::HandleQualityPerformance()
{
	SetQualityPreset(0);
}

void AFrontierPlayerController::HandleQualityBalanced()
{
	SetQualityPreset(1);
}

void AFrontierPlayerController::HandleQualityFine()
{
	SetQualityPreset(2);
}

void AFrontierPlayerController::HandlePortraitToggleKey()
{
	TogglePortraitStudio();
}

void AFrontierPlayerController::HandlePortraitTabKey()
{
	if (PlayMode == EFrontierPlayMode::PortraitStudio)
	{
		ExecutePortraitAction(TEXT("art"));
	}
}

void AFrontierPlayerController::HandlePortraitKitKey()
{
	if (PlayMode == EFrontierPlayMode::PortraitStudio)
	{
		ExecutePortraitAction(TEXT("kit"));
	}
}

void AFrontierPlayerController::HandlePortraitStillKey()
{
	if (PlayMode == EFrontierPlayMode::PortraitStudio && PortraitStudioActor)
	{
		PortraitStudioActor->ToggleStill();
		if (OverlayWidget.IsValid()) OverlayWidget->RefreshState();
	}
}

void AFrontierPlayerController::HandlePortraitHideKey()
{
	if (PlayMode == EFrontierPlayMode::PortraitStudio && PortraitStudioActor)
	{
		PortraitStudioActor->ToggleHudHidden();
		if (OverlayWidget.IsValid()) OverlayWidget->RefreshState();
	}
	else if (PlayMode == EFrontierPlayMode::AtlasWalk || PlayMode == EFrontierPlayMode::AtlasFly)
	{
		bAtlasHudHidden = !bAtlasHudHidden;
		if (OverlayWidget.IsValid()) OverlayWidget->RefreshState();
	}
}

void AFrontierPlayerController::HandlePortraitPreset1()
{
	if (PlayMode == EFrontierPlayMode::PortraitStudio)
	{
		ExecutePortraitAction(TEXT("0"));
	}
	else if (IsFrontierPlayingMode(PlayMode) && !IsPaused() && !IsJumpShotActive())
	{
		SelectWeaponById(EquippedWeaponId == EFrontierWeaponId::Knife ? LastFirearmId : EFrontierWeaponId::AWM);
	}
}

void AFrontierPlayerController::HandlePortraitPreset2()
{
	if (PlayMode == EFrontierPlayMode::PortraitStudio)
	{
		ExecutePortraitAction(TEXT("1"));
	}
	else if (IsFrontierPlayingMode(PlayMode) && !IsPaused() && !IsJumpShotActive())
	{
		CycleFirearm(1);
	}
}

void AFrontierPlayerController::HandlePortraitPreset3()
{
	if (PlayMode == EFrontierPlayMode::PortraitStudio)
	{
		ExecutePortraitAction(TEXT("2"));
	}
	else if (IsFrontierPlayingMode(PlayMode) && !IsPaused() && !IsJumpShotActive())
	{
		if (EquippedWeaponId == EFrontierWeaponId::Knife)
		{
			CycleKnifeSkin(1);
		}
		else
		{
			SelectWeaponById(EFrontierWeaponId::Knife);
		}
	}
}

void AFrontierPlayerController::HandlePortraitPreset4()
{
	if (PlayMode == EFrontierPlayMode::PortraitStudio) ExecutePortraitAction(TEXT("3"));
	else PlayJumpShot();
}

void AFrontierPlayerController::HandleMouseWheelUp()
{
	if (IsJumpShotActive()) { JumpShot->Zoom(-1.f); return; }
	if (PlayMode == EFrontierPlayMode::PortraitStudio && PortraitStudioActor)
	{
		PortraitStudioActor->ZoomByWheel(1.0f);
		return;
	}
	if (IsFrontierPlayingMode(PlayMode) && !IsPaused())
	{
		CycleWeapon(-1);
	}
}

void AFrontierPlayerController::HandleMouseWheelDown()
{
	if (IsJumpShotActive()) { JumpShot->Zoom(1.f); return; }
	if (PlayMode == EFrontierPlayMode::PortraitStudio && PortraitStudioActor)
	{
		PortraitStudioActor->ZoomByWheel(-1.0f);
		return;
	}
	if (IsFrontierPlayingMode(PlayMode) && !IsPaused())
	{
		CycleWeapon(1);
	}
}

void AFrontierPlayerController::HandleAtlasToggleKey()
{
	ToggleAtlasBrowser();
}

void AFrontierPlayerController::HandleAtlasFlyToggleKey()
{
	if (PlayMode == EFrontierPlayMode::AtlasSelect || PlayMode == EFrontierPlayMode::AtlasWalk)
	{
		EnterAtlasFlyMode();
	}
	else if (PlayMode == EFrontierPlayMode::AtlasFly)
	{
		EnterAtlasWalkMode();
	}
	else if (IsFrontierPlayingMode(PlayMode) && !IsPaused() && !IsJumpShotActive())
	{
		TriggerInspectGesture();
	}
}

void AFrontierPlayerController::HandleAtlasLeftKey()
{
	if (PlayMode == EFrontierPlayMode::AtlasSelect && AtlasWorldActor)
	{
		SelectAtlasMap(AtlasWorldActor->GetCurrentCategory() - 1, 0);
	}
}

void AFrontierPlayerController::HandleAtlasRightKey()
{
	if (PlayMode == EFrontierPlayMode::AtlasSelect && AtlasWorldActor)
	{
		SelectAtlasMap(AtlasWorldActor->GetCurrentCategory() + 1, 0);
	}
}

void AFrontierPlayerController::HandleAtlasUpKey()
{
	if (PlayMode == EFrontierPlayMode::AtlasSelect && AtlasWorldActor)
	{
		SelectAtlasMap(AtlasWorldActor->GetCurrentCategory(), AtlasWorldActor->GetCurrentSlot() - 1);
	}
}

void AFrontierPlayerController::HandleAtlasDownKey()
{
	if (PlayMode == EFrontierPlayMode::AtlasSelect && AtlasWorldActor)
	{
		SelectAtlasMap(AtlasWorldActor->GetCurrentCategory(), AtlasWorldActor->GetCurrentSlot() + 1);
	}
}
