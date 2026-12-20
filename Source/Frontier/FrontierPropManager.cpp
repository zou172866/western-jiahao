#include "FrontierPropManager.h"
#include "Frontier.h"
#include "FrontierAudio.h"
#include "FrontierChallengeManager.h"
#include "FrontierCharacter.h"
#include "FrontierCombatVfx.h"
#include "FrontierGameMode.h"
#include "FrontierPlayerController.h"

#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"

namespace FrontierPropAssets
{
	static const TCHAR* VaultCoinMesh = TEXT("/Game/Frontier/Models/Props/vault_coin/StaticMeshes/vault_coin.vault_coin");
	static const TCHAR* BottleMesh = TEXT("/Game/Frontier/Models/Props/sarsaparilla_bottle/StaticMeshes/sarsaparilla_bottle.sarsaparilla_bottle");
}

void UFrontierPropManager::Initialize(UWorld* InWorld, UFrontierAudioSynth* InAudio)
{
	CachedWorld = InWorld;
	AudioSynth = InAudio;
	EnsurePropsSpawned();
}

AFrontierInteractableActor* UFrontierPropManager::SpawnOneProp(
	EFrontierPropKind Kind,
	const FString& DisplayName,
	const FString& PromptVerb,
	const FVector& Loc,
	const FRotator& Rot,
	float Scale,
	bool bSnapToFloor)
{
	UWorld* World = CachedWorld.Get();
	if (!World)
	{
		return nullptr;
	}
	FActorSpawnParameters Params;
	Params.ObjectFlags |= RF_Transient;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	AFrontierInteractableActor* Actor = World->SpawnActor<AFrontierInteractableActor>(Loc, Rot, Params);
	if (Actor)
	{
		Actor->InitializeProp(Kind, DisplayName, PromptVerb, Loc, Rot, Scale, bSnapToFloor);
		Actor->SetActorHiddenInGame(bPropsHiddenForAtlas);
		Props.Add(Actor);
	}
	return Actor;
}

void UFrontierPropManager::EnsurePropsSpawned()
{
	UWorld* World = CachedWorld.Get();
	if (!World)
	{
		return;
	}
	if (Props.Num() > 0)
	{
		bool bAllValid = true;
		for (const TObjectPtr<AFrontierInteractableActor>& P : Props)
		{
			if (!IsValid(P))
			{
				bAllValid = false;
				break;
			}
		}
		if (bAllValid)
		{
			return;
		}
	}

	Props.Reset();

	// West outer-plaza test bay (-Y side, unobstructed open dirt clear of PlayerStart_Street -> Compass -> Saloon)
	if (AFrontierInteractableActor* PadW = SpawnOneProp(
		EFrontierPropKind::JumpPad, TEXT("西侧弹射跳板"), TEXT("踩踏弹射"),
		FVector(-720.0f, -760.0f, 0.0f), FRotator(0.0f, 35.0f, 0.0f), 1.0f, true))
	{
		PadW->SetLaunchVelocity(FVector(460.0f, 380.0f, 1280.0f));
	}

	SpawnOneProp(
		EFrontierPropKind::LootChest, TEXT("秘藏宝箱"), TEXT("开启补给"),
		FVector(-620.0f, -1120.0f, 0.0f), FRotator(0.0f, 82.0f, 0.0f), 1.25f, true);

	SpawnOneProp(
		EFrontierPropKind::SupplyCrate, TEXT("军需补给箱"), TEXT("拆箱装填"),
		FVector(-1080.0f, -840.0f, 0.0f), FRotator(0.0f, 32.0f, 0.0f), 1.0f, true);

	SpawnOneProp(
		EFrontierPropKind::SlotMachine, TEXT("边疆老虎机"), TEXT("拉杆试运"),
		FVector(-320.0f, -1140.0f, 0.0f), FRotator(0.0f, 88.0f, 0.0f), 1.0f, true);

	SpawnOneProp(
		EFrontierPropKind::UpgradeForge, TEXT("工坊锻造台"), TEXT("打磨试装"),
		FVector(-10.0f, -1180.0f, 0.0f), FRotator(0.0f, 95.0f, 0.0f), 1.0f, true);

	// East outer-plaza ritual & traversal bay (+Y side, clear of Covered Wagon at (+1050, +1050))
	if (AFrontierInteractableActor* PadE = SpawnOneProp(
		EFrontierPropKind::JumpPad, TEXT("东侧弹射跳板"), TEXT("踩踏弹射"),
		FVector(-760.0f, 960.0f, 0.0f), FRotator(0.0f, -35.0f, 0.0f), 1.0f, true))
	{
		PadE->SetLaunchVelocity(FVector(460.0f, -380.0f, 1280.0f));
	}

	SpawnOneProp(
		EFrontierPropKind::ShrineBlood, TEXT("鲜血祭坛"), TEXT("唤起战潮"),
		FVector(-420.0f, 1120.0f, 0.0f), FRotator(0.0f, -90.0f, 0.0f), 1.0f, true);

	SpawnOneProp(
		EFrontierPropKind::ShrineMountain, TEXT("山岳祭坛"), TEXT("挑战重甲"),
		FVector(120.0f, 1160.0f, 0.0f), FRotator(0.0f, -104.0f, 0.0f), 1.0f, true);

	SpawnOneProp(
		EFrontierPropKind::VaultPortal, TEXT("秘藏传送门"), TEXT("跃回街口"),
		FVector(780.0f, -1280.0f, 0.0f), FRotator(0.0f, 132.0f, 0.0f), 0.92f, true);

	// 4 Elevated Grapple Anchors framing vertical traversal across the plaza
	SpawnOneProp(EFrontierPropKind::GrappleAnchor, TEXT("西北飞索锚点"), TEXT("抓钩牵引"), FVector(-700.0f, -1250.0f, 620.0f), FRotator::ZeroRotator, 1.85f, false);
	SpawnOneProp(EFrontierPropKind::GrappleAnchor, TEXT("东北飞索锚点"), TEXT("抓钩牵引"), FVector(-700.0f, 1250.0f, 620.0f), FRotator::ZeroRotator, 1.85f, false);
	SpawnOneProp(EFrontierPropKind::GrappleAnchor, TEXT("西南飞索锚点"), TEXT("抓钩牵引"), FVector(820.0f, -1100.0f, 680.0f), FRotator::ZeroRotator, 1.85f, false);
	SpawnOneProp(EFrontierPropKind::GrappleAnchor, TEXT("东南飞索锚点"), TEXT("抓钩牵引"), FVector(820.0f, 920.0f, 680.0f), FRotator::ZeroRotator, 1.85f, false);

	UE_LOG(LogFrontier, Log, TEXT("Spawned %d interactive Saint City outer-plaza props (MaxFloorGap=%.2f cm)"),
		Props.Num(), GetMaxGroundFloorGapCm());

	SpawnAtmosphereSetDressing();
}

AActor* UFrontierPropManager::SpawnWorldDecor(
	const TCHAR* AssetPath,
	const FVector& Loc,
	const FRotator& Rot,
	float Scale,
	bool bAddWarmLanternLight)
{
	UWorld* World = CachedWorld.Get();
	if (!World || !AssetPath)
	{
		return nullptr;
	}
	UStaticMesh* LoadedMesh = LoadObject<UStaticMesh>(nullptr, AssetPath);
	if (!LoadedMesh)
	{
		UE_LOG(LogFrontier, Warning, TEXT("Atmosphere decor missing asset: %s"), AssetPath);
		return nullptr;
	}

	FVector SpawnLoc = Loc;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(FrontierDecorFloor), true);
	FHitResult Hit;
	const FVector TraceStart(Loc.X, Loc.Y, 120.0f);
	const FVector TraceEnd(Loc.X, Loc.Y, -320.0f);
	if (World->LineTraceSingleByChannel(Hit, TraceStart, TraceEnd, ECC_WorldStatic, Params) && Hit.bBlockingHit)
	{
		SpawnLoc.Z = Hit.ImpactPoint.Z;
	}

	FActorSpawnParameters SpawnParams;
	SpawnParams.ObjectFlags |= RF_Transient;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	AStaticMeshActor* Decor = World->SpawnActor<AStaticMeshActor>(SpawnLoc, Rot, SpawnParams);
	if (!Decor)
	{
		return nullptr;
	}
	Decor->SetMobility(EComponentMobility::Movable);
	if (UStaticMeshComponent* MeshComp = Decor->GetStaticMeshComponent())
	{
		MeshComp->SetStaticMesh(LoadedMesh);
		MeshComp->SetWorldScale3D(FVector(Scale));
		MeshComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		MeshComp->SetCastShadow(true);

		// Snap lowest mesh vertex cleanly onto ground plane (0 cm floor gap)
		const FBoxSphereBounds LocalBounds = LoadedMesh->GetBounds();
		const float MinLocalZ = LocalBounds.Origin.Z - LocalBounds.BoxExtent.Z;
		if (FMath::Abs(MinLocalZ) > 0.5f)
		{
			SpawnLoc.Z -= MinLocalZ * Scale;
			Decor->SetActorLocation(SpawnLoc);
		}

		if (bAddWarmLanternLight)
		{
			UPointLightComponent* WarmLight = NewObject<UPointLightComponent>(Decor, TEXT("LanternGlow"));
			WarmLight->SetupAttachment(MeshComp);
			WarmLight->SetRelativeLocation(FVector(0.0f, 0.0f, 65.0f));
			WarmLight->SetIntensityUnits(ELightUnits::Lumens);
			WarmLight->SetLightColor(FLinearColor(1.0f, 0.66f, 0.24f));
			WarmLight->SetIntensity(520.0f);
			WarmLight->SetAttenuationRadius(520.0f);
			WarmLight->SetCastShadows(false);
			WarmLight->RegisterComponent();
		}
	}
	Decor->SetActorHiddenInGame(bPropsHiddenForAtlas);
	AtmosphereProps.Add(Decor);
	return Decor;
}

void UFrontierPropManager::SpawnAtmosphereSetDressing()
{
	if (AtmosphereProps.Num() > 0)
	{
		bool bAllValid = true;
		for (const TObjectPtr<AActor>& A : AtmosphereProps)
		{
			if (!IsValid(A))
			{
				bAllValid = false;
				break;
			}
		}
		if (bAllValid)
		{
			return;
		}
	}
	AtmosphereProps.Reset();

	static const TCHAR* LanternMesh = TEXT("/Game/Frontier/Models/World/kerosene_lantern/StaticMeshes/kerosene_lantern.kerosene_lantern");
	static const TCHAR* WantedBoardMesh = TEXT("/Game/Frontier/Models/World/wanted_board/StaticMeshes/wanted_board.wanted_board");
	static const TCHAR* CactusMesh = TEXT("/Game/Frontier/Models/World/saguaro_cactus/StaticMeshes/saguaro_cactus.saguaro_cactus");
	static const TCHAR* WheelMesh = TEXT("/Game/Frontier/Models/World/wagon_wheel/StaticMeshes/wagon_wheel.wagon_wheel");
	static const TCHAR* CannonMesh = TEXT("/Game/Frontier/Models/World/cannon_artillery/StaticMeshes/cannon_artillery.cannon_artillery");

	// 4 warm glowing kerosene lanterns framing West supply/forge bay & East ritual shrines
	SpawnWorldDecor(LanternMesh, FVector(-890.0f, -1080.0f, 0.0f), FRotator(0.0f, 18.0f, 0.0f), 1.35f, true);
	SpawnWorldDecor(LanternMesh, FVector(-170.0f, -1160.0f, 0.0f), FRotator(0.0f, -24.0f, 0.0f), 1.35f, true);
	SpawnWorldDecor(LanternMesh, FVector(-580.0f, 1130.0f, 0.0f), FRotator(0.0f, 112.0f, 0.0f), 1.35f, true);
	SpawnWorldDecor(LanternMesh, FVector(280.0f, 1150.0f, 0.0f), FRotator(0.0f, -140.0f, 0.0f), 1.35f, true);

	// Iconic Wild West storytelling accents along unobstructed outer plaza perimeter
	SpawnWorldDecor(WantedBoardMesh, FVector(-1280.0f, -740.0f, 0.0f), FRotator(0.0f, 38.0f, 0.0f), 1.05f, false);
	SpawnWorldDecor(CannonMesh, FVector(-1420.0f, -520.0f, 0.0f), FRotator(0.0f, 24.0f, 0.0f), 0.95f, false);
	SpawnWorldDecor(CactusMesh, FVector(-1360.0f, -1040.0f, 0.0f), FRotator(0.0f, 15.0f, 0.0f), 1.05f, false);
	SpawnWorldDecor(CactusMesh, FVector(-1220.0f, 1080.0f, 0.0f), FRotator(0.0f, -45.0f, 0.0f), 1.05f, false);
	SpawnWorldDecor(WheelMesh, FVector(-940.0f, 1120.0f, 0.0f), FRotator(14.0f, -72.0f, 0.0f), 1.05f, false);

	UE_LOG(LogFrontier, Log, TEXT("Spawned %d RF_Transient outer-rim World atmosphere props"), AtmosphereProps.Num());
}

void UFrontierPropManager::SetPropsHidden(bool bHide)
{
	bPropsHiddenForAtlas = bHide;
	for (AFrontierInteractableActor* Prop : Props)
	{
		if (IsValid(Prop))
		{
			Prop->SetActorHiddenInGame(bHide);
			if (Prop->GetPropKind() != EFrontierPropKind::JumpPad && Prop->GetPropKind() != EFrontierPropKind::GrappleAnchor)
			{
				Prop->SetActorEnableCollision(!bHide);
			}
		}
	}
	for (AActor* Decor : AtmosphereProps)
	{
		if (IsValid(Decor))
		{
			Decor->SetActorHiddenInGame(bHide);
		}
	}
}

void UFrontierPropManager::ResetProps(AFrontierCharacter* Char)
{
	SpeedBoostRemaining = 0.0f;
	LowGravityRemaining = 0.0f;
	ToastRemaining = 0.0f;
	ToastMessage.Reset();
	ActiveInteractPrompt.Reset();
	bHasGrappleLock = false;
	FocusedInteractable = nullptr;
	FocusedGrappleAnchor = nullptr;

	if (Char)
	{
		Char->SetTemporarySpeedMultiplier(1.0f);
		Char->SetGravityMultiplier(1.0f);
		Char->StopGrapplePull();
	}
	for (AFrontierInteractableActor* Prop : Props)
	{
		if (IsValid(Prop))
		{
			Prop->ResetPropState();
		}
	}
}

void UFrontierPropManager::ShowToast(const FString& Message, float DurationSec)
{
	ToastMessage = Message;
	ToastRemaining = FMath::Max(0.5f, DurationSec);
}

void UFrontierPropManager::TickProps(float DeltaSeconds, AFrontierCharacter* Char, AFrontierPlayerController* PC, bool bMuted)
{
	const float Dt = FMath::Clamp(DeltaSeconds, 0.0f, 0.1f);
	if (ToastRemaining > 0.0f)
	{
		ToastRemaining = FMath::Max(0.0f, ToastRemaining - Dt);
	}

	if (SpeedBoostRemaining > 0.0f)
	{
		SpeedBoostRemaining = FMath::Max(0.0f, SpeedBoostRemaining - Dt);
		if (Char)
		{
			Char->SetTemporarySpeedMultiplier(SpeedBoostRemaining > 0.0f ? 1.28f : 1.0f);
		}
	}

	if (LowGravityRemaining > 0.0f)
	{
		LowGravityRemaining = FMath::Max(0.0f, LowGravityRemaining - Dt);
		if (Char)
		{
			Char->SetGravityMultiplier(LowGravityRemaining > 0.0f ? 0.48f : 1.0f);
		}
	}

	FocusedInteractable = nullptr;
	FocusedGrappleAnchor = nullptr;
	ActiveInteractPrompt.Reset();
	bHasGrappleLock = false;
	GrappleLockLabel.Reset();

	if (bPropsHiddenForAtlas)
	{
		return;
	}

	for (AFrontierInteractableActor* Prop : Props)
	{
		if (IsValid(Prop))
		{
			Prop->TickProp(Dt);
		}
	}

	if (!Char || !PC)
	{
		return;
	}

	const FVector PlayerLoc = Char->GetActorLocation();
	const float HalfHeight = Char->GetCapsuleComponent() ? Char->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 91.0f;
	const FVector FeetLoc = PlayerLoc - FVector(0.0f, 0.0f, HalfHeight);

	UCameraComponent* Cam = Char->GetFirstPersonCamera();
	const FVector Eye = Cam ? Cam->GetComponentLocation() : (PlayerLoc + FVector(0.0f, 0.0f, 75.0f));
	const FVector LookDir = PC->GetControlRotation().Vector().GetSafeNormal();

	float BestInteractScore = 1e9f;
	float BestGrappleScore = -1.0f;

	for (AFrontierInteractableActor* Prop : Props)
	{
		if (!IsValid(Prop) || Prop->IsHidden())
		{
			continue;
		}
		const EFrontierPropKind Kind = Prop->GetPropKind();
		const FVector PropLoc = Prop->GetActorLocation();

		if (Kind == EFrontierPropKind::JumpPad)
		{
			const float Dist2D = FVector::Dist2D(FeetLoc, PropLoc);
			const float DeltaZ = FMath::Abs(FeetLoc.Z - PropLoc.Z);
			if (Dist2D <= 135.0f && DeltaZ <= 95.0f && !Prop->IsOnCooldown())
			{
				Prop->StartCooldown(0.65f);
				Prop->TriggerFeedback();
				Char->ApplyJumpPadLaunch(Prop->GetLaunchVelocity());
				JumpPadLaunches += 1;
				ShowToast(FString::Printf(TEXT("%s · 弹射起飞！"), *Prop->GetDisplayName()), 1.8f);
				if (UWorld* World = CachedWorld.Get())
				{
					if (AFrontierCombatVfx::SpawnShockwaveRing(World, PropLoc + FVector(0.0f, 0.0f, 18.0f), 145.0f, FLinearColor(0.24f, 0.88f, 1.0f, 1.0f), 0.34f))
					{
						++PropVfxSpawnedCount;
					}
					AFrontierCombatVfx::SpawnImpactSpark(World, PropLoc + FVector(0.0f, 0.0f, 42.0f), FLinearColor(0.32f, 0.92f, 1.0f, 1.0f), 28.0f, 0.22f);
				}
				if (AudioSynth)
				{
					AudioSynth->PlayCue(CachedWorld.Get(), EFrontierSfxCue::Launch, bMuted);
					AudioSynth->PlayJiahaoVoice(CachedWorld.Get(), EFrontierSfxCue::VoiceJet, bMuted);
				}
			}
			continue;
		}

		if (Kind == EFrontierPropKind::GrappleAnchor)
		{
			const FVector ToAnchor = PropLoc - Eye;
			const float Dist = ToAnchor.Size();
			if (Dist >= 260.0f && Dist <= 3600.0f)
			{
				const float Dot = FVector::DotProduct(ToAnchor / Dist, LookDir);
				if (Dot >= 0.80f)
				{
					const float Score = Dot - (Dist / 12000.0f);
					if (Score > BestGrappleScore)
					{
						FVector2D ScreenPos;
						if (PC->ProjectWorldLocationToScreen(PropLoc, ScreenPos, true))
						{
							BestGrappleScore = Score;
							FocusedGrappleAnchor = Prop;
							bHasGrappleLock = true;
							GrappleLockScreenPos = ScreenPos;
							GrappleLockLabel = Prop->GetDisplayName();
						}
					}
				}
			}
			continue;
		}

		// Ground interactable proximity check
		const FVector FocusPos = Prop->GetInteractionFocusWorld();
		const float Dist = FVector::Dist(PlayerLoc, FocusPos);
		const float MaxDist = (Kind == EFrontierPropKind::VaultPortal) ? 440.0f : 360.0f;
		if (Dist <= MaxDist)
		{
			const FVector ToProp = (FocusPos - Eye).GetSafeNormal();
			const float LookDot = FVector::DotProduct(ToProp, LookDir);
			// Prefer props in front of camera, while allowing close proximity interaction
			if (LookDot >= 0.25f || Dist <= 210.0f)
			{
				const float Score = Dist - FMath::Max(0.0f, LookDot) * 140.0f;
				if (Score < BestInteractScore)
				{
					BestInteractScore = Score;
					FocusedInteractable = Prop;
					ActiveInteractPrompt = Prop->GetInteractPrompt();
				}
			}
		}
	}
}

bool UFrontierPropManager::TryInteractFocused(AFrontierCharacter* Char, AFrontierPlayerController* PC, bool bMuted)
{
	if (!FocusedInteractable.IsValid())
	{
		return false;
	}
	return TryInteractProp(FocusedInteractable.Get(), Char, PC, bMuted);
}

bool UFrontierPropManager::TryInteractProp(AFrontierInteractableActor* Prop, AFrontierCharacter* Char, AFrontierPlayerController* PC, bool bMuted)
{
	if (!IsValid(Prop) || !Char || !PC || Prop->IsOnCooldown())
	{
		return false;
	}

	const EFrontierPropKind Kind = Prop->GetPropKind();
	UFrontierChallengeManager* Challenge = PC->GetChallengeManager();
	TotalInteractions += 1;
	Char->TriggerHandGesture(EFrontierHandGesture::Interact);

	EFrontierSfxCue ChosenCue = EFrontierSfxCue::Interact;
	FLinearColor BurstColor(1.0f, 0.78f, 0.24f, 1.0f);
	float BurstRadiusCm = 130.0f;

	switch (Kind)
	{
	case EFrontierPropKind::LootChest:
	{
		Prop->StartCooldown(3.0f);
		Prop->TriggerFeedback(FrontierPropAssets::VaultCoinMesh);
		if (Challenge)
		{
			Challenge->RefillCurrentMagazine();
		}
		SpeedBoostRemaining = 6.0f;
		Char->SetTemporarySpeedMultiplier(1.28f);
		Char->RestoreArenaVitals(100.0f, 50.0f);
		ChosenCue = EFrontierSfxCue::PickupCoin;
		BurstColor = FLinearColor(1.0f, 0.82f, 0.22f, 1.0f);
		ShowToast(TEXT("秘藏宝箱开启 · 护盾/生命回满 + 弹匣满装 + 6秒疾行！"));
		break;
	}
	case EFrontierPropKind::SupplyCrate:
	{
		Prop->StartCooldown(2.5f);
		Prop->TriggerFeedback(FrontierPropAssets::BottleMesh);
		if (Challenge)
		{
			Challenge->RefillCurrentMagazine();
			Challenge->SetTemporaryReloadScale(0.55f, 8.0f);
		}
		Char->RestoreArenaVitals(45.0f, 50.0f);
		ChosenCue = EFrontierSfxCue::PickupHeal;
		BurstColor = FLinearColor(0.26f, 0.94f, 0.58f, 1.0f);
		ShowToast(TEXT("军需补给箱 · 护盾回满 + 45生命 + 弹药满装！"));
		break;
	}
	case EFrontierPropKind::SlotMachine:
	{
		Prop->StartCooldown(2.0f);
		Prop->TriggerFeedback(FrontierPropAssets::VaultCoinMesh);
		ChosenCue = EFrontierSfxCue::PickupCoin;
		BurstColor = FLinearColor(1.0f, 0.76f, 0.18f, 1.0f);
		const int32 Roll = (SlotSpinCounter++) % 4;
		if (Roll == 0)
		{
			LowGravityRemaining = 8.0f;
			Char->SetGravityMultiplier(0.48f);
			ShowToast(TEXT("边疆老虎机 [低重力] · 8秒月球腾跃！"));
		}
		else if (Roll == 1)
		{
			const EFrontierWeaponId NextGun = FrontierArsenal::GetNextFirearm(PC->GetEquippedWeaponId(), 1);
			PC->SelectWeaponById(NextGun);
			if (Challenge) Challenge->RefillCurrentMagazine();
			ShowToast(FString::Printf(TEXT("边疆老虎机 [随机武器] · 切出 %s！"), *PC->GetActiveWeaponDisplayName()));
		}
		else if (Roll == 2)
		{
			PC->CycleKnifeSkin(1);
			ShowToast(FString::Printf(TEXT("边疆老虎机 [落日刀皮] · 切出 %s！"), *PC->GetActiveWeaponDisplayName()));
		}
		else
		{
			if (Challenge) Challenge->RefillCurrentMagazine();
			SpeedBoostRemaining = 7.0f;
			Char->SetTemporarySpeedMultiplier(1.28f);
			ShowToast(TEXT("边疆老虎机 [金泉狂喜] · 满弹 + 疾行！"));
		}
		break;
	}
	case EFrontierPropKind::UpgradeForge:
	{
		Prop->StartCooldown(1.8f);
		Prop->TriggerFeedback();
		BurstColor = FLinearColor(1.0f, 0.48f, 0.14f, 1.0f);
		const int32 Step = (ForgeUseCounter++) % 2;
		if (Step == 0)
		{
			if (Challenge)
			{
				Challenge->RefillCurrentMagazine();
				Challenge->SetTemporaryReloadScale(0.45f, 10.0f);
			}
			ShowToast(TEXT("工坊锻造台 · 本局10秒极速换弹打磨（无成长存档）"));
		}
		else
		{
			PC->CycleKnifeSkin(1);
			ShowToast(FString::Printf(TEXT("工坊锻造台 · 刀皮试装：%s"), *PC->GetActiveWeaponDisplayName()));
		}
		break;
	}
	case EFrontierPropKind::ShrineBlood:
	{
		Prop->StartCooldown(3.0f);
		Prop->TriggerFeedback(FrontierPropAssets::VaultCoinMesh);
		if (Challenge)
		{
			Challenge->RefillCurrentMagazine();
		}
		PC->HandleShrineTriggered(false);
		ChosenCue = EFrontierSfxCue::WaveFanfare;
		BurstColor = FLinearColor(1.0f, 0.24f, 0.12f, 1.0f);
		BurstRadiusCm = 210.0f;
		ShowToast(TEXT("鲜血祭坛共鸣 · 战潮试炼已激活！"));
		break;
	}
	case EFrontierPropKind::ShrineMountain:
	{
		Prop->StartCooldown(3.0f);
		Prop->TriggerFeedback(FrontierPropAssets::BottleMesh);
		if (Challenge)
		{
			Challenge->RefillCurrentMagazine();
			Challenge->SetTemporaryReloadScale(0.55f, 10.0f);
		}
		PC->HandleShrineTriggered(true);
		ChosenCue = EFrontierSfxCue::WaveFanfare;
		BurstColor = FLinearColor(1.0f, 0.56f, 0.14f, 1.0f);
		BurstRadiusCm = 230.0f;
		ShowToast(TEXT("山岳祭坛共鸣 · 重甲/Boss 试炼已就绪！"));
		break;
	}
	case EFrontierPropKind::VaultPortal:
	{
		Prop->StartCooldown(1.5f);
		Prop->TriggerFeedback();
		UWorld* WarpWorld = CachedWorld.Get();
		if (const AFrontierGameMode* GM = WarpWorld ? Cast<AFrontierGameMode>(WarpWorld->GetAuthGameMode()) : nullptr)
		{
			Char->SnapToGroundAndReset(GM->GetStreetSpawnReference(), GM->GetStreetSpawnRotation());
		}
		else
		{
			Char->ResetToStreetSpawn();
		}
		Char->RestoreArenaVitals(0.0f, 25.0f);
		Char->TriggerCameraFovPunch(6.5f);
		ChosenCue = EFrontierSfxCue::Grapple;
		BurstColor = FLinearColor(0.32f, 0.84f, 1.0f, 1.0f);
		BurstRadiusCm = 190.0f;
		if (WarpWorld)
		{
			if (AFrontierCombatVfx::SpawnShockwaveRing(WarpWorld, Char->GetActorLocation(), 165.0f, BurstColor, 0.38f))
			{
				++PropVfxSpawnedCount;
			}
		}
		ShowToast(TEXT("秘藏传送门 · 已跃迁回圣城街口 · 护盾 +25！"));
		break;
	}
	default:
		return false;
	}

	if (UWorld* World = CachedWorld.Get())
	{
		const FVector PropLoc = Prop->GetActorLocation();
		if (AFrontierCombatVfx::SpawnShockwaveRing(World, PropLoc + FVector(0.0f, 0.0f, 20.0f), BurstRadiusCm, BurstColor, 0.36f))
		{
			++PropVfxSpawnedCount;
		}
		AFrontierCombatVfx::SpawnImpactSpark(World, Prop->GetInteractionFocusWorld(), BurstColor, 26.0f, 0.22f);
	}
	if (AudioSynth)
	{
		AudioSynth->PlayCue(CachedWorld.Get(), ChosenCue, bMuted);
	}
	UE_LOG(LogFrontier, Log, TEXT("Interacted with plaza prop: %s (Total=%d)"), *Prop->GetDisplayName(), TotalInteractions);
	return true;
}

bool UFrontierPropManager::TryGrappleFocused(AFrontierCharacter* Char, AFrontierPlayerController* PC, bool bMuted)
{
	if (!Char || !PC || !FocusedGrappleAnchor.IsValid())
	{
		return false;
	}
	AFrontierInteractableActor* Anchor = FocusedGrappleAnchor.Get();
	const FVector TargetWorld = Anchor->GetActorLocation();
	Anchor->TriggerFeedback();
	Char->StartGrapplePull(TargetWorld);
	GrappleUses += 1;
	ShowToast(FString::Printf(TEXT("飞索抓钩 · 牵引至 %s！"), *Anchor->GetDisplayName()), 1.8f);
	if (UWorld* World = CachedWorld.Get())
	{
		if (AFrontierCombatVfx::SpawnImpactSpark(World, TargetWorld, FLinearColor(0.24f, 0.90f, 1.0f, 1.0f), 32.0f, 0.24f))
		{
			++PropVfxSpawnedCount;
		}
	}
	if (AudioSynth)
	{
		AudioSynth->PlayCue(CachedWorld.Get(), EFrontierSfxCue::Grapple, bMuted);
		AudioSynth->PlayJiahaoVoice(CachedWorld.Get(), EFrontierSfxCue::VoiceJet, bMuted);
	}
	UE_LOG(LogFrontier, Log, TEXT("Grapple launched toward %s at %s"), *Anchor->GetDisplayName(), *TargetWorld.ToString());
	return true;
}

AFrontierInteractableActor* UFrontierPropManager::FindPropByKind(EFrontierPropKind Kind) const
{
	for (AFrontierInteractableActor* Prop : Props)
	{
		if (IsValid(Prop) && Prop->GetPropKind() == Kind)
		{
			return Prop;
		}
	}
	return nullptr;
}

bool UFrontierPropManager::AreAllPropsLoaded() const
{
	if (Props.Num() == 0)
	{
		return false;
	}
	for (const TObjectPtr<AFrontierInteractableActor>& Prop : Props)
	{
		if (!IsValid(Prop) || !Prop->HasLoadedMesh())
		{
			return false;
		}
	}
	return true;
}

float UFrontierPropManager::GetMaxGroundFloorGapCm() const
{
	float MaxGap = 0.0f;
	for (const TObjectPtr<AFrontierInteractableActor>& Prop : Props)
	{
		if (IsValid(Prop) && Prop->GetPropKind() != EFrontierPropKind::GrappleAnchor)
		{
			MaxGap = FMath::Max(MaxGap, Prop->GetFloorSnapGapCm());
		}
	}
	return MaxGap;
}
