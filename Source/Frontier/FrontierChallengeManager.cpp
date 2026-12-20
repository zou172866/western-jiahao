#include "FrontierChallengeManager.h"
#include "Frontier.h"
#include "FrontierAudio.h"
#include "FrontierCharacter.h"
#include "FrontierCombatVfx.h"
#include "FrontierDroneActor.h"
#include "FrontierEnemyActor.h"
#include "FrontierExplosiveBarrel.h"
#include "FrontierPickupOrb.h"
#include "FrontierProjectileActor.h"

#include "Camera/CameraComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"

void UFrontierChallengeManager::Initialize(UWorld* World, UFrontierAudioSynth* InAudio)
{
	CachedWorld = World;
	AudioSynth = InAudio;
	EnsureDronesSpawned();
	EnsureBarrelsSpawned();
	// Pre-cache emissive VFX material on startup to avoid first-shot LoadObject hitch
	AFrontierCombatVfx::ResolveVfxMaterial();
}

void UFrontierChallengeManager::EnsureBarrelsSpawned()
{
	UWorld* World = CachedWorld.Get();
	if (!World)
	{
		return;
	}
	if (Barrels.Num() == 4)
	{
		bool bAllValid = true;
		for (const TObjectPtr<AFrontierExplosiveBarrel>& B : Barrels)
		{
			if (!IsValid(B))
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

	Barrels.Reset();
	struct FBarrelPlacement { FVector Loc; float Yaw; };
	const FBarrelPlacement Spots[4] = {
		{ FVector(-460.0f, -490.0f, 0.0f),   35.0f },
		{ FVector(-460.0f,  490.0f, 0.0f),  -35.0f },
		{ FVector( 460.0f, -490.0f, 0.0f),  145.0f },
		{ FVector( 460.0f,  490.0f, 0.0f), -145.0f },
	};
	FActorSpawnParameters Params;
	Params.ObjectFlags |= RF_Transient;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	for (int32 i = 0; i < 4; ++i)
	{
		if (AFrontierExplosiveBarrel* B = World->SpawnActor<AFrontierExplosiveBarrel>(Spots[i].Loc, FRotator::ZeroRotator, Params))
		{
			B->InitializeBarrel(Spots[i].Loc, Spots[i].Yaw);
			B->SetHiddenForAtlas(bEnemiesHiddenForAtlas);
			Barrels.Add(B);
		}
	}
}

int32 UFrontierChallengeManager::GetArmedBarrelCount() const
{
	int32 Count = 0;
	for (const TObjectPtr<AFrontierExplosiveBarrel>& B : Barrels)
	{
		if (IsValid(B) && B->IsArmed())
		{
			++Count;
		}
	}
	return Count;
}

AFrontierExplosiveBarrel* UFrontierChallengeManager::GetFirstArmedBarrel() const
{
	for (const TObjectPtr<AFrontierExplosiveBarrel>& B : Barrels)
	{
		if (IsValid(B) && B->IsArmed())
		{
			return B;
		}
	}
	return nullptr;
}

void UFrontierChallengeManager::DetonateBarrel(AFrontierExplosiveBarrel* Barrel, bool bMuted, bool& OutJustCompleted)
{
	if (!IsValid(Barrel) || !Barrel->IsArmed())
	{
		return;
	}
	const FVector BlastCenter = Barrel->GetHitCenterWorld();
	constexpr float BlastRadiusCm = 480.0f;
	constexpr float BlastDamage = 260.0f;

	Barrel->TriggerDetonated();
	++BarrelDetonationsCount;

	UWorld* World = CachedWorld.Get();
	if (AudioSynth)
	{
		AudioSynth->PlayCue(World, EFrontierSfxCue::Explode, bMuted);
	}
	if (World)
	{
		if (AFrontierCombatVfx::SpawnExplosion(World, BlastCenter, BlastRadiusCm, FLinearColor(1.0f, 0.28f, 0.04f, 1.0f), 0.48f))
		{
			++VfxSpawnCount;
		}
		if (AFrontierCombatVfx::SpawnImpactSpark(World, BlastCenter + FVector(0.0f, 0.0f, 28.0f), FLinearColor(1.0f, 0.82f, 0.22f, 1.0f), 54.0f, 0.26f))
		{
			++VfxSpawnCount;
		}
	}

	const int32 Goal = GetTotalTargets();
	int32 HitEnemies = 0;
	int32 KilledEnemies = 0;
	for (AFrontierEnemyActor* Enemy : Enemies)
	{
		if (!IsValid(Enemy) || !Enemy->IsEnemyAlive())
		{
			continue;
		}
		const float Dist = FVector::Dist(BlastCenter, Enemy->GetBodyTargetWorld());
		if (Dist <= BlastRadiusCm + Enemy->GetBodyHitRadiusCm())
		{
			++HitEnemies;
			const float Falloff = FMath::Lerp(1.0f, 0.65f, FMath::Clamp(Dist / BlastRadiusCm, 0.0f, 1.0f));
			const float FinalDmg = BlastDamage * Falloff;
			const int32 DisplayDmg = FMath::RoundToInt(FinalDmg);
			RunTotalDamage += FinalDmg;
			const FVector BlastPushDir = (Enemy->GetBodyTargetWorld() - BlastCenter).GetSafeNormal2D();
			Enemy->ApplyKnockbackImpulse(BlastPushDir * 960.0f);
			const bool bKilled = Enemy->ApplyDamage(FinalDmg, false);
			if (bKilled)
			{
				++KilledEnemies;
				MaybeSpawnEnemyDrop(Enemy, nullptr);
				PushKillFeed(TEXT("炸药桶"), Enemy->GetEnemyDisplayName(), false, true, Enemy->IsBossEnemy());
				if (World && AFrontierCombatVfx::SpawnShockwaveRing(
					World,
					Enemy->GetActorLocation() + FVector(0.0f, 0.0f, 22.0f),
					Enemy->IsBossEnemy() ? 240.0f : 125.0f,
					FLinearColor(1.0f, 0.44f, 0.12f, 1.0f),
					0.34f))
				{
					++VfxSpawnCount;
					++DeathBurstsSpawnedCount;
				}
				if (bChallengeMode && IsEnemyWaveTrack())
				{
					Cleared = FMath::Min(Goal, Cleared + 1);
				}
			}
			FFrontierDamagePopup Pop;
			Pop.WorldLocation = Enemy->GetBodyTargetWorld() + FVector(0.0f, 0.0f, 26.0f);
			const int32 SIdx = PopupScatterCounter++;
			Pop.ScreenJitterPx = FVector2D(static_cast<float>((SIdx % 5) - 2) * 18.0f, -static_cast<float>(SIdx % 3) * 11.0f);
			Pop.DamageAmount = DisplayDmg;
			Pop.bIsHeadshot = false;
			Pop.bIsKill = bKilled;
			Pop.AgeSec = 0.0f;
			Pop.LifeSec = 1.05f;
			DamagePopups.Add(Pop);
		}
	}

	if (HitEnemies > 0)
	{
		HitMarkerRemaining = 0.30f;
		bLastHitCritical = true;
		ShowCombatBanner(FString::Printf(TEXT("炸药引爆！  ·  范围重创 %d 目标！"), HitEnemies), 2.3f, false);
	}
	if (KilledEnemies > 0)
	{
		RegisterArenaKills(KilledEnemies);
		if (bChallengeMode && IsEnemyWaveTrack())
		{
			if (Cleared >= Goal)
			{
				OutJustCompleted = true;
			}
			else if (!GetFirstAliveEnemy() && WaveIndex < EnemyWaveTotalWaves - 1)
			{
				WaveDelayRemaining = WaveDelaySec;
			}
		}
		else
		{
			CheckShrineTrialCompletion(nullptr, bMuted);
		}
	}

	// Chain-reaction blast for any nearby armed TNT bundles
	for (AFrontierExplosiveBarrel* Other : Barrels)
	{
		if (IsValid(Other) && Other != Barrel && Other->IsArmed())
		{
			if (FVector::Dist(BlastCenter, Other->GetHitCenterWorld()) <= BlastRadiusCm)
			{
				DetonateBarrel(Other, bMuted, OutJustCompleted);
			}
		}
	}
}

void UFrontierChallengeManager::EnsureDronesSpawned()
{
	UWorld* World = CachedWorld.Get();
	if (!World)
	{
		return;
	}

	if (Drones.Num() == TargetsPerWave)
	{
		bool bAllValid = true;
		for (const TObjectPtr<AFrontierDroneActor>& D : Drones)
		{
			if (!IsValid(D))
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

	Drones.Reset();
	FActorSpawnParameters Params;
	Params.ObjectFlags |= RF_Transient;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	for (int32 i = 0; i < TargetsPerWave; ++i)
	{
		AFrontierDroneActor* Drone = World->SpawnActor<AFrontierDroneActor>(FVector::ZeroVector, FRotator::ZeroRotator, Params);
		if (Drone)
		{
			Drone->SetDroneActive(false);
			Drones.Add(Drone);
		}
	}
}

void UFrontierChallengeManager::ClearAllProjectiles()
{
	for (AFrontierProjectileActor* Bolt : Projectiles)
	{
		if (IsValid(Bolt))
		{
			Bolt->Destroy();
		}
	}
	Projectiles.Reset();
}

void UFrontierChallengeManager::ClearAllPickups()
{
	for (AFrontierPickupOrb* Orb : Pickups)
	{
		if (IsValid(Orb))
		{
			Orb->Destroy();
		}
	}
	Pickups.Reset();
}

void UFrontierChallengeManager::MaybeSpawnEnemyDrop(AFrontierEnemyActor* KilledEnemy, const AFrontierCharacter* PlayerChar)
{
	UWorld* World = CachedWorld.Get();
	if (!World || !IsValid(KilledEnemy))
	{
		return;
	}
	const bool bEliteOrBoss = KilledEnemy->IsBossEnemy() || KilledEnemy->GetMaxHP() >= 200.0f;
	const int32 Roll = DropRollCounter++;
	if (!bEliteOrBoss && (Roll % 2) != 0)
	{
		return;
	}
	const bool bNeedHealth = PlayerChar && PlayerChar->GetCurrentHealth() < 85.0f;
	const EFrontierPickupKind DropKind = (bNeedHealth || (Roll % 3) == 0)
		? EFrontierPickupKind::SarsaparillaHeal
		: EFrontierPickupKind::VaultCoinAmmo;
	if (AFrontierPickupOrb* Orb = AFrontierPickupOrb::SpawnDrop(World, DropKind, KilledEnemy->GetActorLocation()))
	{
		Orb->SetActorHiddenInGame(bEnemiesHiddenForAtlas);
		Pickups.Add(Orb);
		++PickupsSpawnedCount;
	}
}

FVector UFrontierChallengeManager::GetFirstActivePickupLocation() const
{
	for (const TObjectPtr<AFrontierPickupOrb>& Orb : Pickups)
	{
		if (IsValid(Orb))
		{
			return Orb->GetActorLocation();
		}
	}
	return FVector::ZeroVector;
}

FVector UFrontierChallengeManager::GetFirstActiveProjectileLocation() const
{
	for (const TObjectPtr<AFrontierProjectileActor>& Bolt : Projectiles)
	{
		if (IsValid(Bolt))
		{
			return Bolt->GetActorLocation();
		}
	}
	return FVector::ZeroVector;
}

void UFrontierChallengeManager::ClearAllEnemies()
{
	bActiveShrineTrial = false;
	bActiveShrineWasBoss = false;
	ClearAllProjectiles();
	ClearAllPickups();
	for (AFrontierEnemyActor* Enemy : Enemies)
	{
		if (IsValid(Enemy))
		{
			Enemy->Destroy();
		}
	}
	Enemies.Reset();
}

void UFrontierChallengeManager::SetEnemiesHidden(bool bHide)
{
	bEnemiesHiddenForAtlas = bHide;
	for (AFrontierEnemyActor* Enemy : Enemies)
	{
		if (IsValid(Enemy) && Enemy->IsEnemyActive())
		{
			Enemy->SetActorHiddenInGame(bHide);
		}
	}
	for (AFrontierProjectileActor* Bolt : Projectiles)
	{
		if (IsValid(Bolt))
		{
			Bolt->SetActorHiddenInGame(bHide);
		}
	}
	for (AFrontierExplosiveBarrel* Barrel : Barrels)
	{
		if (IsValid(Barrel))
		{
			Barrel->SetHiddenForAtlas(bHide);
		}
	}
	for (AFrontierPickupOrb* Orb : Pickups)
	{
		if (IsValid(Orb))
		{
			Orb->SetActorHiddenInGame(bHide);
		}
	}
}

void UFrontierChallengeManager::ShowCombatBanner(const FString& Text, float DurationSec, bool bHighPriority)
{
	if (!bHighPriority && bBannerIsHighPriority && CombatBannerRemaining > 0.0f)
	{
		return;
	}
	CombatBannerText = Text;
	CombatBannerRemaining = FMath::Max(0.2f, DurationSec);
	bBannerIsHighPriority = bHighPriority;
}

void UFrontierChallengeManager::RegisterArenaKills(int32 KillsAdded)
{
	if (KillsAdded <= 0)
	{
		return;
	}
	KillStreakCount += KillsAdded;
	RunMaxKillStreak = FMath::Max(RunMaxKillStreak, KillStreakCount);
	KillStreakWindowSec = 4.6f;
	if (KillStreakCount == 2)
	{
		ShowCombatBanner(TEXT("双杀连破！  ·  DOUBLE KILL"), 2.2f, false);
	}
	else if (KillStreakCount == 3)
	{
		ShowCombatBanner(TEXT("三连击破！  ·  TRIPLE KILL"), 2.4f, false);
	}
	else if (KillStreakCount == 4)
	{
		ShowCombatBanner(TEXT("四杀狂潮！  ·  QUADRA KILL"), 2.6f, false);
	}
	else if (KillStreakCount >= 5)
	{
		ShowCombatBanner(FString::Printf(TEXT("荒野无双！  ·  %d 连破！"), KillStreakCount), 2.8f, false);
	}
}

FString UFrontierChallengeManager::GetActiveWeaponShortTag() const
{
	switch (ActiveWeaponId)
	{
	case EFrontierWeaponId::AWM:              return TEXT("AWM");
	case EFrontierWeaponId::Revolver:         return TEXT("左轮");
	case EFrontierWeaponId::Winchester:       return TEXT("连珠");
	case EFrontierWeaponId::CoachShotgun:     return TEXT("霰弹");
	case EFrontierWeaponId::Gatling:          return TEXT("加特林");
	case EFrontierWeaponId::RailRifle:        return TEXT("磁轨");
	case EFrontierWeaponId::PlungerDetonator: return TEXT("C4");
	case EFrontierWeaponId::Knife:            return TEXT("军刀");
	default:                                  return TEXT("武器");
	}
}

void UFrontierChallengeManager::PushKillFeed(const FString& WeaponTag, const FString& VictimName, bool bHeadshot, bool bExplosive, bool bBoss)
{
	FFrontierKillFeedEntry Entry;
	Entry.WeaponTag = WeaponTag;
	Entry.VictimName = VictimName;
	Entry.bHeadshot = bHeadshot;
	Entry.bExplosive = bExplosive;
	Entry.bBoss = bBoss;
	Entry.AgeSec = 0.0f;
	Entry.LifeSec = bBoss ? 5.2f : 4.2f;
	KillFeed.Insert(Entry, 0);
	while (KillFeed.Num() > 4)
	{
		KillFeed.Pop();
	}
}

AFrontierEnemyActor* UFrontierChallengeManager::SpawnSingleEnemy(uint8 KindValue, const FVector& SpawnLoc, int32 SlotIdx)
{
	UWorld* World = CachedWorld.Get();
	if (!World)
	{
		return nullptr;
	}
	FActorSpawnParameters Params;
	Params.ObjectFlags |= RF_Transient;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AFrontierEnemyActor* Enemy = World->SpawnActor<AFrontierEnemyActor>(SpawnLoc, FRotator(0.0f, 180.0f, 0.0f), Params);
	if (Enemy)
	{
		Enemy->InitializeEnemy(static_cast<EFrontierEnemyKind>(KindValue), SpawnLoc, SlotIdx);
		if (bEnemiesHiddenForAtlas)
		{
			Enemy->SetActorHiddenInGame(true);
		}
		Enemies.Add(Enemy);
	}
	return Enemy;
}

void UFrontierChallengeManager::SpawnEnemyWave(int32 InWaveIndex)
{
	ClearAllEnemies();

	struct FWaveSpawnEntry
	{
		EFrontierEnemyKind Kind;
		FVector Location;
	};

	TArray<FWaveSpawnEntry> Spawns;
	if (InWaveIndex == 0)
	{
		// Wave 1 (4 enemies): V2 16-bone Goblin x2 + Raider + Trooper
		Spawns.Add({ EFrontierEnemyKind::Goblin,  FVector( 340.0f, -460.0f, 30.0f) });
		Spawns.Add({ EFrontierEnemyKind::Goblin,  FVector( 560.0f,  420.0f, 30.0f) });
		Spawns.Add({ EFrontierEnemyKind::Raider,  FVector( 920.0f, -240.0f, 30.0f) });
		Spawns.Add({ EFrontierEnemyKind::Trooper, FVector(1040.0f,  260.0f, 30.0f) });
	}
	else if (InWaveIndex == 1)
	{
		// Wave 2 (5 enemies): V2 16-bone Loader + Stalker + Weaver + Aerial Archon + Pulsar
		Spawns.Add({ EFrontierEnemyKind::Loader,  FVector( 780.0f,    0.0f, 30.0f) });
		Spawns.Add({ EFrontierEnemyKind::Stalker, FVector( 420.0f, -540.0f, 30.0f) });
		Spawns.Add({ EFrontierEnemyKind::Weaver,  FVector( 680.0f,  520.0f, 30.0f) });
		Spawns.Add({ EFrontierEnemyKind::Archon,  FVector( 520.0f, -380.0f, 430.0f) });
		Spawns.Add({ EFrontierEnemyKind::Pulsar,  FVector( 860.0f,  360.0f, 460.0f) });
	}
	else if (InWaveIndex == 2)
	{
		// Wave 3 (6 enemies): Reaper + Bastion + Juggernaut + Prism + Tesseract + Leviathan
		Spawns.Add({ EFrontierEnemyKind::Reaper,     FVector( 380.0f, -520.0f, 30.0f) });
		Spawns.Add({ EFrontierEnemyKind::Bastion,    FVector( 840.0f, -260.0f, 30.0f) });
		Spawns.Add({ EFrontierEnemyKind::Juggernaut, FVector( 880.0f,  300.0f, 30.0f) });
		Spawns.Add({ EFrontierEnemyKind::Prism,      FVector( 540.0f,  520.0f, 30.0f) });
		Spawns.Add({ EFrontierEnemyKind::Tesseract,  FVector( 480.0f,    0.0f, 390.0f) });
		Spawns.Add({ EFrontierEnemyKind::Leviathan,  FVector( 960.0f, -120.0f, 520.0f) });
	}
	else
	{
		// Wave 4 (3 enemies): Final Boss + Escort Goblin & Loader
		Spawns.Add({ EFrontierEnemyKind::Boss,   FVector( 860.0f,    0.0f, 30.0f) });
		Spawns.Add({ EFrontierEnemyKind::Goblin, FVector( 440.0f, -440.0f, 30.0f) });
		Spawns.Add({ EFrontierEnemyKind::Loader, FVector( 620.0f,  460.0f, 30.0f) });
	}

	for (int32 i = 0; i < Spawns.Num(); ++i)
	{
		SpawnSingleEnemy(static_cast<uint8>(Spawns[i].Kind), Spawns[i].Location, i);
	}
	static const TCHAR* WaveTitles[4] = {
		TEXT("第一波  ·  矿坑哥布林先锋"),
		TEXT("第二波  ·  蒸汽机甲与苍穹巡航"),
		TEXT("第三波  ·  铁壁巨像与超立方重甲"),
		TEXT("最终波  ·  铜日统领降临圣城！")
	};
	const int32 ClampedIdx = FMath::Clamp(InWaveIndex, 0, 3);
	ShowCombatBanner(WaveTitles[ClampedIdx], ClampedIdx == 3 ? 3.2f : 2.4f, ClampedIdx == 3);
	UE_LOG(LogFrontier, Log, TEXT("Spawned Enemy Wave %d/%d (%d enemies)"), InWaveIndex + 1, EnemyWaveTotalWaves, Spawns.Num());
}

void UFrontierChallengeManager::CheckShrineTrialCompletion(AFrontierCharacter* PlayerChar, bool bMuted)
{
	if (!bActiveShrineTrial || bChallengeMode || GetFirstAliveEnemy() != nullptr)
	{
		return;
	}
	bActiveShrineTrial = false;
	++ShrineTrialsCompletedCount;
	UWorld* World = CachedWorld.Get();
	if (AudioSynth)
	{
		AudioSynth->PlayCue(World, EFrontierSfxCue::ShrineVictory, bMuted);
	}
	if (PlayerChar)
	{
		PlayerChar->RestoreArenaVitals(100.0f, 50.0f);
		if (World)
		{
			AFrontierCombatVfx::SpawnShockwaveRing(
				World,
				PlayerChar->GetActorLocation() + FVector(0.0f, 0.0f, 16.0f),
				260.0f,
				FLinearColor(1.0f, 0.84f, 0.24f, 1.0f),
				0.48f);
			++VfxSpawnCount;
		}
	}
	ShowCombatBanner(
		bActiveShrineWasBoss
			? TEXT("山岳祭坛凯旋！  ·  铜日统领伏诛 · 生命护盾回满")
			: TEXT("血色祭坛凯旋！  ·  荒野清剿完成 · 生命护盾回满"),
		3.6f,
		true);
	bActiveShrineWasBoss = false;
}

void UFrontierChallengeManager::SpawnShrineEncounter(bool bMountainBoss)
{
	ClearAllEnemies();
	bActiveShrineTrial = true;
	bActiveShrineWasBoss = bMountainBoss;
	if (bMountainBoss)
	{
		SpawnSingleEnemy(static_cast<uint8>(EFrontierEnemyKind::Boss),   FVector(620.0f,  260.0f, 30.0f), 0);
		SpawnSingleEnemy(static_cast<uint8>(EFrontierEnemyKind::Loader), FVector(420.0f, -260.0f, 30.0f), 1);
		UE_LOG(LogFrontier, Log, TEXT("Mountain Shrine summoned Boss + Loader in Saint City Plaza"));
	}
	else
	{
		SpawnSingleEnemy(static_cast<uint8>(EFrontierEnemyKind::Goblin),  FVector(360.0f, -340.0f, 30.0f), 0);
		SpawnSingleEnemy(static_cast<uint8>(EFrontierEnemyKind::Raider),  FVector(580.0f,  120.0f, 30.0f), 1);
		SpawnSingleEnemy(static_cast<uint8>(EFrontierEnemyKind::Trooper), FVector(520.0f,  440.0f, 30.0f), 2);
		UE_LOG(LogFrontier, Log, TEXT("Blood Shrine summoned Goblin + Raider + Trooper in Saint City Plaza"));
	}
}

void UFrontierChallengeManager::StartRun(bool bInChallengeMode)
{
	EnsureDronesSpawned();
	EnsureBarrelsSpawned();
	for (AFrontierExplosiveBarrel* Barrel : Barrels)
	{
		if (IsValid(Barrel))
		{
			Barrel->ResetBarrel();
		}
	}
	ClearAllEnemies();

	ChallengeTrack = EFrontierChallengeTrack::ClockworkBirds;
	bChallengeMode = bInChallengeMode;
	ElapsedSec = 0.0f;
	Cleared = 0;
	Attempts = 0;
	LastShotHeadshots = 0;
	WeaponMagazines.Reset();
	for (int32 i = 0; i < FrontierArsenal::FirearmCount; ++i)
	{
		const EFrontierWeaponId WId = static_cast<EFrontierWeaponId>(i);
		WeaponMagazines.Add(WId, FrontierArsenal::GetWeaponSpec(WId).MagazineSize);
	}
	const FFrontierWeaponSpec& ActiveSpec = FrontierArsenal::GetWeaponSpec(ActiveWeaponId);
	Magazine = ActiveSpec.bIsMelee ? 0 : WeaponMagazines.FindRef(ActiveWeaponId);
	WaveIndex = 0;
	WaveDelayRemaining = 0.0f;
	CooldownRemaining = 0.0f;
	AwmBoltDelayRemaining = 0.0f;
	ReloadRemaining = 0.0f;
	ActiveReloadTotal = FMath::Max(0.25f, ActiveSpec.ReloadDurationSec);
	TemporaryReloadScale = 1.0f;
	TemporaryReloadRemaining = 0.0f;
	FlashRemaining = 0.0f;
	HitMarkerRemaining = 0.0f;
	bLastHitCritical = false;
	bDefeatedByPlayerHealth = false;
	bBannerIsHighPriority = false;
	KillStreakCount = 0;
	RunHeadshots = 0;
	RunMaxKillStreak = 0;
	RunIntercepts = 0;
	RunAirborneTrickshots = 0;
	RunRailMultiHits = 0;
	RunTotalDamage = 0.0f;
	RunDamageTaken = 0.0f;
	KillStreakWindowSec = 0.0f;
	CombatBannerRemaining = 0.0f;
	CombatBannerText.Reset();
	DamagePopups.Reset();
	KillFeed.Reset();

	for (AFrontierDroneActor* Drone : Drones)
	{
		if (IsValid(Drone))
		{
			Drone->SetDroneActive(bChallengeMode);
		}
	}
	UpdateAllDronePoses();
}

void UFrontierChallengeManager::StartEnemyWaveRun()
{
	EnsureDronesSpawned();
	EnsureBarrelsSpawned();
	for (AFrontierExplosiveBarrel* Barrel : Barrels)
	{
		if (IsValid(Barrel))
		{
			Barrel->ResetBarrel();
		}
	}
	for (AFrontierDroneActor* Drone : Drones)
	{
		if (IsValid(Drone))
		{
			Drone->SetDroneActive(false);
		}
	}

	ChallengeTrack = EFrontierChallengeTrack::EnemyWaves;
	bChallengeMode = true;
	ElapsedSec = 0.0f;
	Cleared = 0;
	Attempts = 0;
	LastShotHeadshots = 0;
	WeaponMagazines.Reset();
	for (int32 i = 0; i < FrontierArsenal::FirearmCount; ++i)
	{
		const EFrontierWeaponId WId = static_cast<EFrontierWeaponId>(i);
		WeaponMagazines.Add(WId, FrontierArsenal::GetWeaponSpec(WId).MagazineSize);
	}
	const FFrontierWeaponSpec& ActiveSpec = FrontierArsenal::GetWeaponSpec(ActiveWeaponId);
	Magazine = ActiveSpec.bIsMelee ? 0 : WeaponMagazines.FindRef(ActiveWeaponId);
	WaveIndex = 0;
	WaveDelayRemaining = 0.0f;
	CooldownRemaining = 0.0f;
	AwmBoltDelayRemaining = 0.0f;
	ReloadRemaining = 0.0f;
	ActiveReloadTotal = FMath::Max(0.25f, ActiveSpec.ReloadDurationSec);
	TemporaryReloadScale = 1.0f;
	TemporaryReloadRemaining = 0.0f;
	FlashRemaining = 0.0f;
	HitMarkerRemaining = 0.0f;
	bLastHitCritical = false;
	bDefeatedByPlayerHealth = false;
	bBannerIsHighPriority = false;
	KillStreakCount = 0;
	RunHeadshots = 0;
	RunMaxKillStreak = 0;
	RunIntercepts = 0;
	RunAirborneTrickshots = 0;
	RunRailMultiHits = 0;
	RunTotalDamage = 0.0f;
	RunDamageTaken = 0.0f;
	KillStreakWindowSec = 0.0f;
	CombatBannerRemaining = 0.0f;
	CombatBannerText.Reset();
	DamagePopups.Reset();
	KillFeed.Reset();

	SpawnEnemyWave(0);
}

void UFrontierChallengeManager::RestoreState(
	bool bInChallengeMode,
	int32 InWave,
	int32 InCleared,
	int32 InAttempts,
	int32 InMagazine,
	float InElapsed)
{
	EnsureDronesSpawned();

	bChallengeMode = bInChallengeMode;
	WaveIndex = FMath::Clamp(InWave, 0, 2);
	Cleared = FMath::Clamp(InCleared, 0, TotalTargets);
	Attempts = FMath::Max(0, InAttempts);
	const int32 ActiveCap = FMath::Max(1, GetMaxMagazine());
	Magazine = FMath::Clamp(InMagazine, 0, ActiveCap);
	WeaponMagazines.Add(ActiveWeaponId, Magazine);
	ElapsedSec = FMath::Clamp(InElapsed, 0.0f, TimeLimitSec);
	WaveDelayRemaining = 0.0f;
	CooldownRemaining = 0.0f;
	AwmBoltDelayRemaining = 0.0f;
	ReloadRemaining = 0.0f;
	FlashRemaining = 0.0f;
	HitMarkerRemaining = 0.0f;
	bLastHitCritical = false;
	bDefeatedByPlayerHealth = false;
	bBannerIsHighPriority = false;
	KillStreakCount = 0;
	RunHeadshots = 0;
	RunMaxKillStreak = 0;
	RunIntercepts = 0;
	RunAirborneTrickshots = 0;
	RunRailMultiHits = 0;
	RunTotalDamage = 0.0f;
	RunDamageTaken = 0.0f;
	KillStreakWindowSec = 0.0f;
	CombatBannerRemaining = 0.0f;
	CombatBannerText.Reset();
	DamagePopups.Reset();
	KillFeed.Reset();

	const int32 ClearedInWave = bChallengeMode ? (Cleared - WaveIndex * TargetsPerWave) : TargetsPerWave;
	for (int32 i = 0; i < Drones.Num(); ++i)
	{
		if (IsValid(Drones[i]))
		{
			Drones[i]->SetDroneActive(bChallengeMode && (i >= ClearedInWave) && Cleared < TotalTargets);
		}
	}
	UpdateAllDronePoses();
}

void UFrontierChallengeManager::UpdateAllDronePoses()
{
	for (int32 i = 0; i < Drones.Num(); ++i)
	{
		if (IsValid(Drones[i]))
		{
			Drones[i]->UpdateFlightPose(ElapsedSec, WaveIndex, i);
		}
	}
}

void UFrontierChallengeManager::SetActiveWeapon(EFrontierWeaponId InWeaponId)
{
	if (ActiveWeaponId == InWeaponId)
	{
		return;
	}
	const FFrontierWeaponSpec& OldSpec = FrontierArsenal::GetWeaponSpec(ActiveWeaponId);
	if (!OldSpec.bIsMelee)
	{
		WeaponMagazines.Add(ActiveWeaponId, Magazine);
	}

	ActiveWeaponId = InWeaponId;
	ReloadRemaining = 0.0f;
	AwmBoltDelayRemaining = 0.0f;
	if (AudioSynth)
	{
		AudioSynth->StopBoltAudio();
	}

	const FFrontierWeaponSpec& NewSpec = FrontierArsenal::GetWeaponSpec(ActiveWeaponId);
	CooldownRemaining = NewSpec.bIsMelee ? 0.0f : 0.14f;
	ActiveReloadTotal = FMath::Max(0.25f, NewSpec.ReloadDurationSec * TemporaryReloadScale);
	if (NewSpec.bIsMelee)
	{
		Magazine = 0;
	}
	else
	{
		int32* Stored = WeaponMagazines.Find(ActiveWeaponId);
		Magazine = Stored ? FMath::Clamp(*Stored, 0, NewSpec.MagazineSize) : NewSpec.MagazineSize;
		WeaponMagazines.Add(ActiveWeaponId, Magazine);
	}
}

int32 UFrontierChallengeManager::GetMaxMagazine() const
{
	return FrontierArsenal::GetWeaponSpec(ActiveWeaponId).MagazineSize;
}

int32 UFrontierChallengeManager::GetStoredWeaponAmmo(EFrontierWeaponId WeaponId) const
{
	const FFrontierWeaponSpec& Spec = FrontierArsenal::GetWeaponSpec(WeaponId);
	if (Spec.bIsMelee)
	{
		return -1;
	}
	if (WeaponId == ActiveWeaponId)
	{
		return Magazine;
	}
	if (const int32* Found = WeaponMagazines.Find(WeaponId))
	{
		return FMath::Clamp(*Found, 0, Spec.MagazineSize);
	}
	return Spec.MagazineSize;
}

float UFrontierChallengeManager::GetActiveReloadDuration() const
{
	return FMath::Max(0.25f, ActiveReloadTotal);
}

void UFrontierChallengeManager::RefillCurrentMagazine()
{
	const FFrontierWeaponSpec& Spec = FrontierArsenal::GetWeaponSpec(ActiveWeaponId);
	ReloadRemaining = 0.0f;
	if (!Spec.bIsMelee)
	{
		Magazine = Spec.MagazineSize;
		WeaponMagazines.Add(ActiveWeaponId, Magazine);
	}
}

void UFrontierChallengeManager::SetTemporaryReloadScale(float InScale, float DurationSec)
{
	TemporaryReloadScale = FMath::Clamp(InScale, 0.35f, 1.0f);
	TemporaryReloadRemaining = FMath::Max(0.0f, DurationSec);
}

bool UFrontierChallengeManager::TickRun(
	float DeltaSeconds,
	bool bMuted,
	const FVector& PlayerLocation,
	AFrontierCharacter* PlayerChar,
	bool bPlayerVulnerable)
{
	if (CombatBannerRemaining > 0.0f)
	{
		CombatBannerRemaining = FMath::Max(0.0f, CombatBannerRemaining - DeltaSeconds);
		if (CombatBannerRemaining <= 0.0f)
		{
			bBannerIsHighPriority = false;
		}
	}
	if (KillStreakWindowSec > 0.0f)
	{
		KillStreakWindowSec = FMath::Max(0.0f, KillStreakWindowSec - DeltaSeconds);
		if (KillStreakWindowSec <= 0.0f)
		{
			KillStreakCount = 0;
		}
	}
	CooldownRemaining = FMath::Max(0.0f, CooldownRemaining - DeltaSeconds);
	FlashRemaining = FMath::Max(0.0f, FlashRemaining - DeltaSeconds);
	HitMarkerRemaining = FMath::Max(0.0f, HitMarkerRemaining - DeltaSeconds);

	for (int32 i = DamagePopups.Num() - 1; i >= 0; --i)
	{
		DamagePopups[i].AgeSec += DeltaSeconds;
		if (DamagePopups[i].AgeSec >= DamagePopups[i].LifeSec)
		{
			DamagePopups.RemoveAtSwap(i);
		}
	}
	for (int32 i = KillFeed.Num() - 1; i >= 0; --i)
	{
		KillFeed[i].AgeSec += DeltaSeconds;
		if (KillFeed[i].AgeSec >= KillFeed[i].LifeSec)
		{
			KillFeed.RemoveAt(i);
		}
	}

	if (TemporaryReloadRemaining > 0.0f)
	{
		TemporaryReloadRemaining = FMath::Max(0.0f, TemporaryReloadRemaining - DeltaSeconds);
		if (TemporaryReloadRemaining <= 0.0f)
		{
			TemporaryReloadScale = 1.0f;
		}
	}

	if (AwmBoltDelayRemaining > 0.0f)
	{
		AwmBoltDelayRemaining = FMath::Max(0.0f, AwmBoltDelayRemaining - DeltaSeconds);
		if (AwmBoltDelayRemaining <= 0.0f && ActiveWeaponId == EFrontierWeaponId::AWM && ReloadRemaining <= 0.0f)
		{
			if (AudioSynth)
			{
				AudioSynth->PlayCue(CachedWorld.Get(), EFrontierSfxCue::AwmBolt, bMuted);
			}
		}
	}

	if (ReloadRemaining > 0.0f)
	{
		ReloadRemaining = FMath::Max(0.0f, ReloadRemaining - DeltaSeconds);
		if (ReloadRemaining <= 0.0f)
		{
			const FFrontierWeaponSpec& Spec = FrontierArsenal::GetWeaponSpec(ActiveWeaponId);
			Magazine = Spec.MagazineSize;
			WeaponMagazines.Add(ActiveWeaponId, Magazine);
			++ReloadCompletionsCount;
			if (AudioSynth)
			{
				AudioSynth->PlayCue(CachedWorld.Get(), EFrontierSfxCue::Switch, bMuted);
			}
		}
	}

	// Tick active plaza explosive TNT barrels (ember flicker & respawn)
	for (AFrontierExplosiveBarrel* Barrel : Barrels)
	{
		if (IsValid(Barrel))
		{
			Barrel->TickBarrel(DeltaSeconds);
		}
	}

	// Tick active plaza enemies (combat AI, Boss Phase 2 enrage, melee lunges & plasma projectiles)
	UWorld* World = CachedWorld.Get();
	const bool bAllowEnemyAttacks = bPlayerVulnerable && !bEnemiesHiddenForAtlas;
	bool bPlayerDiedThisTick = false;

	for (int32 idx = 0; idx < Enemies.Num(); ++idx)
	{
		AFrontierEnemyActor* Enemy = Enemies[idx];
		if (!IsValid(Enemy) || !Enemy->IsEnemyActive())
		{
			continue;
		}
		FVector FlankSep = FVector::ZeroVector;
		if (Enemy->IsEnemyAlive())
		{
			const FVector MyLoc = Enemy->GetActorLocation();
			for (int32 j = 0; j < Enemies.Num(); ++j)
			{
				if (j == idx || !IsValid(Enemies[j]) || !Enemies[j]->IsEnemyAlive())
				{
					continue;
				}
				const FVector Diff2D(MyLoc.X - Enemies[j]->GetActorLocation().X, MyLoc.Y - Enemies[j]->GetActorLocation().Y, 0.0f);
				const float Dist2D = Diff2D.Size();
				if (Dist2D > 1.0f && Dist2D < 185.0f)
				{
					FlankSep += (Diff2D / Dist2D) * ((185.0f - Dist2D) / 185.0f);
				}
			}
			FlankSep = FlankSep.GetClampedToMaxSize2D(1.0f);
		}
		FFrontierEnemyAttackEvent AttackEv;
		Enemy->TickEnemy(DeltaSeconds, PlayerLocation, bAllowEnemyAttacks, &AttackEv, FlankSep);

		if (Enemy->ConsumeJustEnraged())
		{
			ShowCombatBanner(TEXT("铜日统领 · 狂暴阶段！小心五连火球弹幕！"), 3.6f, true);
			if (PlayerChar)
			{
				PlayerChar->TriggerCameraShake(1.0f);
			}
			if (AudioSynth)
			{
				AudioSynth->PlayCue(World, EFrontierSfxCue::NextWave, bMuted);
			}
			if (World)
			{
				AFrontierCombatVfx::SpawnExplosion(World, Enemy->GetBodyTargetWorld(), 360.0f, FLinearColor(1.0f, 0.20f, 0.05f, 1.0f), 0.45f);
				++VfxSpawnCount;
			}
		}

		if (AttackEv.bTelegraphStarted && bAllowEnemyAttacks && World)
		{
			const float GlintScale = Enemy->IsBossEnemy() ? 38.0f : 24.0f;
			if (AFrontierCombatVfx::SpawnImpactSpark(World, AttackEv.Origin, AttackEv.Color, GlintScale, 0.28f))
			{
				++VfxSpawnCount;
				++TelegraphGlintsSpawnedCount;
			}
		}

		if (AttackEv.bTriggered && bAllowEnemyAttacks)
		{
			if (AttackEv.bShockwaveSlam)
			{
				++BossSlamsTriggeredCount;
				ShowCombatBanner(TEXT("铜日统领震地冲击！  ·  起跳规避！"), 2.1f, false);
				if (AudioSynth)
				{
					AudioSynth->PlayCue(World, EFrontierSfxCue::BossSlam, bMuted);
				}
				if (World)
				{
					if (AFrontierCombatVfx::SpawnShockwaveRing(World, AttackEv.Origin, AttackEv.SlamRadiusCm, AttackEv.Color, 0.44f))
					{
						++VfxSpawnCount;
					}
				}
				if (PlayerChar)
				{
					PlayerChar->TriggerCameraShake(0.85f);
					const float PlayerDist2D = FVector::Dist2D(PlayerLocation, AttackEv.Origin);
					const float PlayerHeightDelta = PlayerLocation.Z - AttackEv.Origin.Z;
					// Grounded / low-altitude players inside the shockwave ring take damage & radial knockback; jumping clears it!
					if (PlayerDist2D <= AttackEv.SlamRadiusCm && PlayerHeightDelta < 135.0f)
					{
						const bool bFatal = PlayerChar->ApplyArenaDamageFrom(AttackEv.Damage, AttackEv.Origin);
						++PlayerDamageEventsCount;
						RunDamageTaken += AttackEv.Damage;
						const FVector KnockDir = (PlayerLocation - AttackEv.Origin).GetSafeNormal2D();
						PlayerChar->LaunchCharacter(KnockDir * 680.0f + FVector(0.0f, 0.0f, 340.0f), true, true);
						if (AudioSynth)
						{
							AudioSynth->PlayCue(World, EFrontierSfxCue::PlayerHit, bMuted);
						}
						if (bFatal)
						{
							bPlayerDiedThisTick = true;
						}
					}
				}
			}
			else if (AttackEv.bMelee)
			{
				if (PlayerChar)
				{
					const bool bFatal = PlayerChar->ApplyArenaDamageFrom(AttackEv.Damage, AttackEv.Origin);
					++PlayerDamageEventsCount;
					RunDamageTaken += AttackEv.Damage;
					if (AudioSynth)
					{
						AudioSynth->PlayCue(World, EFrontierSfxCue::PlayerHit, bMuted);
					}
					if (World)
					{
						AFrontierCombatVfx::SpawnImpactSpark(World, PlayerLocation + FVector(0.0f, 0.0f, 22.0f), AttackEv.Color, 32.0f, 0.22f);
						++VfxSpawnCount;
					}
					if (bFatal)
					{
						bPlayerDiedThisTick = true;
					}
				}
			}
			else if (World)
			{
				const int32 Count = FMath::Clamp(AttackEv.BurstCount, 1, 7);
				const FVector BaseDir = AttackEv.Direction.GetSafeNormal();
				const FVector RightAxis = FVector::CrossProduct(FVector::UpVector, BaseDir).GetSafeNormal();
				for (int32 b = 0; b < Count; ++b)
				{
					FVector Dir = BaseDir;
					if (Count > 1 && AttackEv.SpreadDeg > SMALL_NUMBER)
					{
						const float Frac = (static_cast<float>(b) / static_cast<float>(Count - 1)) * 2.0f - 1.0f;
						const float YawRad = FMath::DegreesToRadians(Frac * AttackEv.SpreadDeg * 0.5f);
						Dir = (BaseDir * FMath::Cos(YawRad) + RightAxis * FMath::Sin(YawRad)).GetSafeNormal();
					}
					const float BoltRadius = Enemy->IsBossEnemy() ? 15.0f : 11.0f;
					if (AFrontierProjectileActor* Bolt = AFrontierProjectileActor::SpawnBolt(
						World,
						AttackEv.Origin + Dir * 45.0f,
						Dir * AttackEv.BoltSpeedCm,
						AttackEv.Damage,
						AttackEv.Color,
						BoltRadius,
						3.4f))
					{
						Projectiles.Add(Bolt);
						++ProjectilesSpawnedCount;
					}
				}
			}
		}
	}

	// Tick active combat drop pickups (magnetic auto-collect)
	for (int32 i = Pickups.Num() - 1; i >= 0; --i)
	{
		AFrontierPickupOrb* Orb = Pickups[i];
		if (!IsValid(Orb))
		{
			Pickups.RemoveAtSwap(i);
			continue;
		}
		bool bCollected = false;
		const bool bAlive = Orb->TickPickup(DeltaSeconds, PlayerLocation, bAllowEnemyAttacks && PlayerChar != nullptr, bCollected);
		if (bCollected && PlayerChar)
		{
			++PickupsCollectedCount;
			if (Orb->GetPickupKind() == EFrontierPickupKind::SarsaparillaHeal)
			{
				if (AudioSynth)
				{
					AudioSynth->PlayCue(World, EFrontierSfxCue::PickupHeal, bMuted);
				}
				PlayerChar->RestoreArenaVitals(25.0f, 25.0f);
				ShowCombatBanner(TEXT("拾取秘藏沙士  ·  +25 生命  +25 护盾"), 1.9f, false);
				if (World)
				{
					AFrontierCombatVfx::SpawnImpactSpark(World, PlayerLocation + FVector(0.0f, 0.0f, 35.0f), FLinearColor(0.24f, 0.96f, 0.56f, 1.0f), 26.0f, 0.20f);
				}
			}
			else
			{
				if (AudioSynth)
				{
					AudioSynth->PlayCue(World, EFrontierSfxCue::PickupCoin, bMuted);
				}
				RefillCurrentMagazine();
				PlayerChar->RestoreArenaVitals(0.0f, 30.0f);
				ShowCombatBanner(TEXT("拾取秘藏金币  ·  弹匣回满  +30 护盾"), 1.9f, false);
				if (World)
				{
					AFrontierCombatVfx::SpawnImpactSpark(World, PlayerLocation + FVector(0.0f, 0.0f, 35.0f), FLinearColor(1.0f, 0.78f, 0.22f, 1.0f), 26.0f, 0.20f);
				}
			}
		}
		if (!bAlive)
		{
			Pickups.RemoveAtSwap(i);
		}
	}

	// Tick active enemy projectiles
	for (int32 i = Projectiles.Num() - 1; i >= 0; --i)
	{
		AFrontierProjectileActor* Bolt = Projectiles[i];
		if (!IsValid(Bolt))
		{
			Projectiles.RemoveAtSwap(i);
			continue;
		}
		float BoltDamage = 0.0f;
		const bool bAlive = Bolt->TickBolt(DeltaSeconds, PlayerLocation, bAllowEnemyAttacks && PlayerChar != nullptr, BoltDamage);
		if (BoltDamage > 0.0f && PlayerChar)
		{
			const bool bFatal = PlayerChar->ApplyArenaDamageFrom(BoltDamage, Bolt->GetOriginWorld());
			++PlayerDamageEventsCount;
			RunDamageTaken += BoltDamage;
			if (AudioSynth)
			{
				AudioSynth->PlayCue(World, EFrontierSfxCue::PlayerHit, bMuted);
			}
			if (bFatal)
			{
				bPlayerDiedThisTick = true;
			}
		}
		if (!bAlive)
		{
			Projectiles.RemoveAtSwap(i);
		}
	}

	if (bPlayerDiedThisTick && PlayerChar)
	{
		if (bChallengeMode && IsEnemyWaveTrack())
		{
			bDefeatedByPlayerHealth = true;
			ClearAllProjectiles();
			return true;
		}
		// In Plaza Roam (Shrine encounters), surge shield back to full so exploration stays relaxed
		PlayerChar->ResetArenaVitals();
		ClearAllProjectiles();
		ShowCombatBanner(TEXT("护盾过载脱离 · 生命与护盾已回满"), 2.8f);
	}

	if (!bChallengeMode)
	{
		return false;
	}

	ElapsedSec += DeltaSeconds;

	if (WaveDelayRemaining > 0.0f)
	{
		WaveDelayRemaining = FMath::Max(0.0f, WaveDelayRemaining - DeltaSeconds);
		if (WaveDelayRemaining <= 0.0f)
		{
			if (IsEnemyWaveTrack())
			{
				WaveIndex = FMath::Min(EnemyWaveTotalWaves - 1, WaveIndex + 1);
				SpawnEnemyWave(WaveIndex);
			}
			else
			{
				WaveIndex = FMath::Min(2, WaveIndex + 1);
				for (AFrontierDroneActor* Drone : Drones)
				{
					if (IsValid(Drone))
					{
						Drone->SetDroneActive(true);
					}
				}
			}
			if (AudioSynth)
			{
				AudioSynth->PlayCue(CachedWorld.Get(), IsEnemyWaveTrack() ? EFrontierSfxCue::WaveFanfare : EFrontierSfxCue::NextWave, bMuted);
			}
		}
	}

	if (!IsEnemyWaveTrack())
	{
		UpdateAllDronePoses();
	}

	const float ActiveLimit = GetActiveTimeLimitSec();
	const int32 ActiveGoal = GetTotalTargets();
	if (ElapsedSec >= ActiveLimit || Cleared >= ActiveGoal)
	{
		ElapsedSec = FMath::Min(ElapsedSec, ActiveLimit);
		return true;
	}

	return false;
}

bool UFrontierChallengeManager::TryReload(bool bMuted)
{
	const FFrontierWeaponSpec& Spec = FrontierArsenal::GetWeaponSpec(ActiveWeaponId);
	if (Spec.bIsMelee || Spec.MagazineSize <= 0)
	{
		return false;
	}
	if (Magazine < Spec.MagazineSize && ReloadRemaining <= 0.0f)
	{
		ActiveReloadTotal = FMath::Max(0.25f, Spec.ReloadDurationSec * TemporaryReloadScale);
		ReloadRemaining = ActiveReloadTotal;
		AwmBoltDelayRemaining = 0.0f;
		if (AudioSynth)
		{
			EFrontierSfxCue ReloadCue = EFrontierSfxCue::ReloadRifle;
			if (ActiveWeaponId == EFrontierWeaponId::AWM)
			{
				ReloadCue = EFrontierSfxCue::AwmBolt;
			}
			else if (ActiveWeaponId == EFrontierWeaponId::Revolver)
			{
				ReloadCue = EFrontierSfxCue::ReloadPistol;
			}
			else if (ActiveWeaponId == EFrontierWeaponId::PlungerDetonator)
			{
				ReloadCue = EFrontierSfxCue::C4Click;
			}
			AudioSynth->PlayCue(CachedWorld.Get(), ReloadCue, bMuted);
		}
		return true;
	}
	return false;
}

bool UFrontierChallengeManager::HasClearPath(const FVector& Eye, const FVector& Target, const AActor* IgnoreActor) const
{
	UWorld* World = CachedWorld.Get();
	if (!World)
	{
		return true;
	}

	FCollisionQueryParams Params(SCENE_QUERY_STAT(FrontierShotLOS), true);
	if (IgnoreActor)
	{
		Params.AddIgnoredActor(IgnoreActor);
	}
	FHitResult Hit;
	return !World->LineTraceSingleByChannel(Hit, Eye, Target, ECC_WorldStatic, Params);
}

bool UFrontierChallengeManager::TryShoot(AFrontierCharacter* Shooter, bool bMuted, bool& OutJustCompleted, bool bHeavyMelee)
{
	OutJustCompleted = false;
	if (!Shooter || CooldownRemaining > 0.0f || ReloadRemaining > 0.0f || WaveDelayRemaining > 0.0f)
	{
		return false;
	}

	const FFrontierWeaponSpec& Spec = FrontierArsenal::GetWeaponSpec(ActiveWeaponId);
	const bool bIsHeavyKnife = Spec.bIsMelee && bHeavyMelee;
	if (!Spec.bIsMelee)
	{
		if (Magazine <= 0)
		{
			if (AudioSynth)
			{
				AudioSynth->PlayCue(CachedWorld.Get(), EFrontierSfxCue::EmptyClick, bMuted);
			}
			TryReload(bMuted);
			return false;
		}
		Magazine -= 1;
		WeaponMagazines.Add(ActiveWeaponId, Magazine);
	}

	Attempts += 1;
	CooldownRemaining = bIsHeavyKnife ? (Spec.ShotCooldownSec * 1.52f) : Spec.ShotCooldownSec;
	FlashRemaining = Spec.bIsExplosive ? 0.18f : (bIsHeavyKnife ? 0.14f : (Spec.bIsMelee ? 0.08f : 0.11f));
	if (bIsHeavyKnife)
	{
		++HeavyMeleeStrikesCount;
	}

	if (AudioSynth)
	{
		EFrontierSfxCue Cue = EFrontierSfxCue::Shot;
		switch (ActiveWeaponId)
		{
		case EFrontierWeaponId::Knife:            Cue = bIsHeavyKnife ? EFrontierSfxCue::SlashHeavy : EFrontierSfxCue::Slash; break;
		case EFrontierWeaponId::PlungerDetonator: Cue = EFrontierSfxCue::Explode; break;
		case EFrontierWeaponId::Revolver:         Cue = EFrontierSfxCue::ShotRevolver; break;
		case EFrontierWeaponId::Winchester:       Cue = EFrontierSfxCue::ShotWinchester; break;
		case EFrontierWeaponId::CoachShotgun:     Cue = EFrontierSfxCue::ShotShotgun; break;
		case EFrontierWeaponId::Gatling:          Cue = EFrontierSfxCue::ShotGatling; break;
		case EFrontierWeaponId::RailRifle:        Cue = EFrontierSfxCue::ShotRailRifle; break;
		case EFrontierWeaponId::AWM:
		default:                                  Cue = EFrontierSfxCue::Shot; break;
		}
		AudioSynth->PlayCue(CachedWorld.Get(), Cue, bMuted);
	}
	if (ActiveWeaponId == EFrontierWeaponId::AWM && Magazine > 0)
	{
		// Schedule real Tikka T3 bolt-action cycle ~160ms after AWM .338 report (cancelled on 3-1 quick-switch)
		AwmBoltDelayRemaining = 0.16f;
	}

	UCameraComponent* Cam = Shooter->GetFirstPersonCamera();
	if (!Cam)
	{
		return true;
	}

	const FVector Eye = Cam->GetComponentLocation();
	const FVector MuzzlePos = Shooter->GetMuzzleWorldLocation();
	const AController* Ctrl = Shooter->GetController();
	const FVector AimDir = Ctrl ? Ctrl->GetControlRotation().Vector().GetSafeNormal() : Cam->GetForwardVector().GetSafeNormal();
	UWorld* World = CachedWorld.Get();

	LastShotHeadshots = 0;
	TArray<AFrontierDroneActor*> HitDrones;
	TArray<AFrontierExplosiveBarrel*> HitBarrels;
	TArray<AFrontierProjectileActor*> HitBolts;
	struct FEnemyHitEvent
	{
		AFrontierEnemyActor* Enemy = nullptr;
		float Damage = 0.0f;
		bool bHeadshot = false;
		FVector HitPoint = FVector::ZeroVector;
	};
	TArray<FEnemyHitEvent> EnemyHits;

	auto RecordEnemyHit = [&](AFrontierEnemyActor* Enemy, float Dmg, bool bHead, const FVector& Pt)
	{
		for (FEnemyHitEvent& Ev : EnemyHits)
		{
			if (Ev.Enemy == Enemy)
			{
				Ev.Damage += Dmg;
				Ev.bHeadshot = Ev.bHeadshot || bHead;
				if (bHead)
				{
					Ev.HitPoint = Pt;
				}
				return;
			}
		}
		EnemyHits.Add({ Enemy, Dmg, bHead, Pt });
	};

	if (Spec.bIsMelee)
	{
		const float MeleeRangeCm = bIsHeavyKnife ? (Spec.MaxRangeCm + 95.0f) : Spec.MaxRangeCm;
		const float MeleeDamage = bIsHeavyKnife ? (Spec.Damage * 1.75f) : Spec.Damage;
		// Glowing slash glint in front of camera (dual golden-crimson X-slash on RMB heavy cleave!)
		if (World)
		{
			const FVector RightVec = FVector::CrossProduct(FVector::UpVector, AimDir).GetSafeNormal();
			const FVector SlashA = Eye + AimDir * 115.0f + RightVec * 58.0f + FVector(0.0f, 0.0f, 18.0f);
			const FVector SlashB = Eye + AimDir * 125.0f - RightVec * 62.0f - FVector(0.0f, 0.0f, 26.0f);
			if (AFrontierCombatVfx::SpawnTracer(World, SlashA, SlashB, bIsHeavyKnife ? FLinearColor(1.0f, 0.78f, 0.20f, 1.0f) : FLinearColor(1.0f, 0.28f, 0.12f, 1.0f), bIsHeavyKnife ? 1.45f : 0.95f, bIsHeavyKnife ? 0.19f : 0.13f))
			{
				++VfxSpawnCount;
			}
			if (bIsHeavyKnife)
			{
				const FVector SlashC = Eye + AimDir * 115.0f - RightVec * 58.0f + FVector(0.0f, 0.0f, 18.0f);
				const FVector SlashD = Eye + AimDir * 125.0f + RightVec * 62.0f - FVector(0.0f, 0.0f, 26.0f);
				if (AFrontierCombatVfx::SpawnTracer(World, SlashC, SlashD, FLinearColor(1.0f, 0.24f, 0.10f, 1.0f), 1.35f, 0.19f))
				{
					++VfxSpawnCount;
				}
			}
		}
		for (AFrontierDroneActor* Drone : Drones)
		{
			if (!IsValid(Drone) || !Drone->IsDroneActive())
			{
				continue;
			}
			const FVector Diff = Drone->GetTargetCenterWorld() - Eye;
			const float Dist = Diff.Size();
			if (Dist <= MeleeRangeCm && (Dist <= 210.0f || FVector::DotProduct(Diff.GetSafeNormal(), AimDir) >= 0.50f))
			{
				HitDrones.AddUnique(Drone);
			}
		}
		for (AFrontierEnemyActor* Enemy : Enemies)
		{
			if (!IsValid(Enemy) || !Enemy->IsEnemyAlive())
			{
				continue;
			}
			const FVector BodyPos = Enemy->GetBodyTargetWorld();
			const FVector Diff = BodyPos - Eye;
			const float Dist = Diff.Size();
			if (Dist <= MeleeRangeCm + Enemy->GetBodyHitRadiusCm() && (Dist <= 240.0f || FVector::DotProduct(Diff.GetSafeNormal(), AimDir) >= 0.42f))
			{
				RecordEnemyHit(Enemy, MeleeDamage, false, BodyPos);
			}
		}
		for (AFrontierExplosiveBarrel* Barrel : Barrels)
		{
			if (IsValid(Barrel) && Barrel->IsArmed())
			{
				const FVector ToBarrel = Barrel->GetHitCenterWorld() - Eye;
				const float Dist = ToBarrel.Size();
				if (Dist <= MeleeRangeCm + Barrel->GetHitRadiusCm() && (Dist <= 240.0f || FVector::DotProduct(ToBarrel / FMath::Max(1.0f, Dist), AimDir) >= 0.42f))
				{
					HitBarrels.AddUnique(Barrel);
				}
			}
		}
		// High-Noon Melee Deflection: slash incoming enemy fireballs & plasma bolts out of mid-air!
		for (AFrontierProjectileActor* Bolt : Projectiles)
		{
			if (IsValid(Bolt))
			{
				const FVector ToBolt = Bolt->GetActorLocation() - Eye;
				const float Dist = ToBolt.Size();
				if (Dist <= MeleeRangeCm + 65.0f && (Dist <= 280.0f || FVector::DotProduct(ToBolt / FMath::Max(1.0f, Dist), AimDir) >= 0.35f))
				{
					HitBolts.AddUnique(Bolt);
				}
			}
		}
	}
	else if (Spec.bIsExplosive)
	{
		// Plunger Detonator C4 blast: detonate at aimed world surface OR airburst near aimed drone/enemy along ray
		FVector BlastCenter = Eye + AimDir * FMath::Min(Spec.MaxRangeCm, 2600.0f);
		if (World)
		{
			FCollisionQueryParams Params(SCENE_QUERY_STAT(FrontierC4Trace), true, Shooter);
			FHitResult Hit;
			if (World->LineTraceSingleByChannel(Hit, Eye, Eye + AimDir * Spec.MaxRangeCm, ECC_WorldStatic, Params) && Hit.bBlockingHit)
			{
				BlastCenter = Hit.ImpactPoint;
			}
		}
		float NearestRayTarget = Spec.MaxRangeCm;
		for (AFrontierDroneActor* Drone : Drones)
		{
			if (!IsValid(Drone) || !Drone->IsDroneActive())
			{
				continue;
			}
			const FVector Center = Drone->GetTargetCenterWorld();
			const FVector Diff = Center - Eye;
			const float Along = FVector::DotProduct(Diff, AimDir);
			if (Along > 0.0f && Along < NearestRayTarget)
			{
				const FVector Perp = Diff - Along * AimDir;
				if (Perp.Size() < Spec.BlastRadiusCm * 0.65f && HasClearPath(Eye, Center, Shooter))
				{
					NearestRayTarget = Along;
					BlastCenter = Center;
				}
			}
		}
		for (AFrontierEnemyActor* Enemy : Enemies)
		{
			if (!IsValid(Enemy) || !Enemy->IsEnemyAlive())
			{
				continue;
			}
			const FVector Center = Enemy->GetBodyTargetWorld();
			const FVector Diff = Center - Eye;
			const float Along = FVector::DotProduct(Diff, AimDir);
			if (Along > 0.0f && Along < NearestRayTarget)
			{
				const FVector Perp = Diff - Along * AimDir;
				if (Perp.Size() < Spec.BlastRadiusCm * 0.65f && HasClearPath(Eye, Center, Shooter))
				{
					NearestRayTarget = Along;
					BlastCenter = Center;
				}
			}
		}
		if (World)
		{
			if (AFrontierCombatVfx::SpawnExplosion(World, BlastCenter, Spec.BlastRadiusCm, FLinearColor(1.0f, 0.34f, 0.04f, 1.0f), 0.38f))
			{
				++VfxSpawnCount;
			}
		}
		for (AFrontierDroneActor* Drone : Drones)
		{
			if (!IsValid(Drone) || !Drone->IsDroneActive())
			{
				continue;
			}
			const FVector Center = Drone->GetTargetCenterWorld();
			if (FVector::Dist(Center, BlastCenter) <= Spec.BlastRadiusCm && HasClearPath(Eye, Center, Shooter))
			{
				HitDrones.AddUnique(Drone);
			}
		}
		for (AFrontierEnemyActor* Enemy : Enemies)
		{
			if (!IsValid(Enemy) || !Enemy->IsEnemyAlive())
			{
				continue;
			}
			const FVector Center = Enemy->GetBodyTargetWorld();
			if (FVector::Dist(Center, BlastCenter) <= Spec.BlastRadiusCm + Enemy->GetBodyHitRadiusCm())
			{
				RecordEnemyHit(Enemy, Spec.Damage, false, Center);
			}
		}
		for (AFrontierExplosiveBarrel* Barrel : Barrels)
		{
			if (IsValid(Barrel) && Barrel->IsArmed() && FVector::Dist(Barrel->GetHitCenterWorld(), BlastCenter) <= Spec.BlastRadiusCm + Barrel->GetHitRadiusCm())
			{
				HitBarrels.AddUnique(Barrel);
			}
		}
		for (AFrontierProjectileActor* Bolt : Projectiles)
		{
			if (IsValid(Bolt) && FVector::Dist(Bolt->GetActorLocation(), BlastCenter) <= Spec.BlastRadiusCm)
			{
				HitBolts.AddUnique(Bolt);
			}
		}
	}
	else
	{
		// Standard firearm hitscan (supports multi-pellet shotgun, piercing RailRifle, 3D tracers & Enemy Head/Body hits)
		const int32 Pellets = FMath::Max(1, Spec.PelletCount);
		const FVector RightAxis = FVector::CrossProduct(FVector::UpVector, AimDir).GetSafeNormal();
		const FVector UpAxis = FVector::CrossProduct(AimDir, RightAxis).GetSafeNormal();
		FRandomStream SpreadRng(++ShotSeed);

		const bool bIsRail = (ActiveWeaponId == EFrontierWeaponId::RailRifle);
		const FLinearColor TracerColor = bIsRail
			? FLinearColor(0.08f, 0.85f, 1.0f, 1.0f)
			: (ActiveWeaponId == EFrontierWeaponId::AWM
				? FLinearColor(1.0f, 0.62f, 0.14f, 1.0f)
				: FLinearColor(1.0f, 0.46f, 0.08f, 1.0f));
		const float TracerRadius = bIsRail ? 1.55f : (ActiveWeaponId == EFrontierWeaponId::AWM ? 0.92f : 0.62f);
		const float TracerLife = bIsRail ? 0.24f : 0.14f;

		// Eject spinning brass shell casing(s) on ballistic firearms, or cyan vent spark on RailRifle
		if (World)
		{
			const FVector EjectOrigin = Eye + AimDir * 44.0f + RightAxis * 19.0f - UpAxis * 10.0f;
			if (bIsRail)
			{
				if (AFrontierCombatVfx::SpawnImpactSpark(World, MuzzlePos + RightAxis * 8.0f, FLinearColor(0.18f, 0.90f, 1.0f, 1.0f), 16.0f, 0.14f))
				{
					++VfxSpawnCount;
				}
			}
			else if (ActiveWeaponId != EFrontierWeaponId::Gatling || (Attempts % 2) == 0)
			{
				const int32 ShellCount = (ActiveWeaponId == EFrontierWeaponId::CoachShotgun) ? 2 : 1;
				for (int32 s = 0; s < ShellCount; ++s)
				{
					const FVector ShellVel = RightAxis * (155.0f + s * 42.0f) + UpAxis * (115.0f + s * 28.0f) - AimDir * 28.0f;
					const FLinearColor ShellCol = (ActiveWeaponId == EFrontierWeaponId::CoachShotgun)
						? FLinearColor(0.95f, 0.24f, 0.12f, 1.0f)
						: FLinearColor(1.0f, 0.78f, 0.26f, 1.0f);
					if (AFrontierCombatVfx::SpawnShellEject(World, EjectOrigin + RightAxis * (s * 4.0f), ShellVel, ShellCol, 0.42f))
					{
						++VfxSpawnCount;
						++ShellEjectsSpawnedCount;
					}
				}
			}
		}

		for (int32 p = 0; p < Pellets; ++p)
		{
			FVector RayDir = AimDir;
			if (Spec.SpreadDeg > SMALL_NUMBER && !(Pellets > 1 && p == 0))
			{
				const float MaxRad = FMath::DegreesToRadians(Spec.SpreadDeg);
				float YawRad = 0.0f;
				float PitchRad = 0.0f;
				if (Pellets > 1)
				{
					const float Angle = (2.0f * PI * static_cast<float>(p - 1)) / static_cast<float>(Pellets - 1);
					const float Radius = MaxRad * 0.72f;
					YawRad = FMath::Cos(Angle) * Radius;
					PitchRad = FMath::Sin(Angle) * Radius;
				}
				else
				{
					YawRad = SpreadRng.FRandRange(-MaxRad, MaxRad);
					PitchRad = SpreadRng.FRandRange(-MaxRad, MaxRad);
				}
				RayDir = (AimDir + RightAxis * YawRad + UpAxis * PitchRad).GetSafeNormal();
			}

			const bool bPiercing = bIsRail;
			float NearestDist = Spec.MaxRangeCm;
			AFrontierDroneActor* BestDrone = nullptr;
			AFrontierEnemyActor* BestEnemy = nullptr;
			AFrontierExplosiveBarrel* BestBarrel = nullptr;
			bool bBestEnemyHeadshot = false;
			FVector BestEnemyHitPt = FVector::ZeroVector;

			for (AFrontierDroneActor* Drone : Drones)
			{
				if (!IsValid(Drone) || !Drone->IsDroneActive() || HitDrones.Contains(Drone))
				{
					continue;
				}
				const FVector Center = Drone->GetTargetCenterWorld();
				const FVector Diff = Center - Eye;
				const float Along = FVector::DotProduct(Diff, RayDir);
				if (Along <= 0.0f || (!bPiercing && Along >= NearestDist) || Along >= Spec.MaxRangeCm)
				{
					continue;
				}
				const FVector Perp = Diff - Along * RayDir;
				if (Perp.SizeSquared() < HitRadiusCm * HitRadiusCm && HasClearPath(Eye, Center, Shooter))
				{
					if (bPiercing)
					{
						HitDrones.AddUnique(Drone);
					}
					else
					{
						NearestDist = Along;
						BestDrone = Drone;
						BestEnemy = nullptr;
					}
				}
			}

			for (AFrontierEnemyActor* Enemy : Enemies)
			{
				if (!IsValid(Enemy) || !Enemy->IsEnemyAlive())
				{
					continue;
				}
				const FVector HeadPos = Enemy->GetHeadTargetWorld();
				const FVector HeadDiff = HeadPos - Eye;
				const float HeadAlong = FVector::DotProduct(HeadDiff, RayDir);
				const float HeadR = Enemy->GetHeadHitRadiusCm();
				bool bHitThis = false;
				bool bHeadHit = false;
				float HitAlong = Spec.MaxRangeCm;
				FVector HitPt = HeadPos;

				if (HeadAlong > 0.0f && HeadAlong < Spec.MaxRangeCm)
				{
					const FVector HeadPerp = HeadDiff - HeadAlong * RayDir;
					if (HeadPerp.SizeSquared() <= HeadR * HeadR && HasClearPath(Eye, HeadPos, Shooter))
					{
						bHitThis = true;
						bHeadHit = true;
						HitAlong = HeadAlong;
						HitPt = HeadPos;
					}
				}

				if (!bHitThis)
				{
					const FVector BodyPos = Enemy->GetBodyTargetWorld();
					const FVector BodyDiff = BodyPos - Eye;
					const float BodyAlong = FVector::DotProduct(BodyDiff, RayDir);
					const float BodyR = Enemy->GetBodyHitRadiusCm();
					if (BodyAlong > 0.0f && BodyAlong < Spec.MaxRangeCm)
					{
						const FVector ClosestPt = Eye + RayDir * BodyAlong;
						const float DistXY = FVector::Dist2D(ClosestPt, BodyPos);
						const float HalfBodyH = FMath::Max(BodyR, AFrontierEnemyActor::GetEnemySpec(Enemy->GetEnemyKind()).BodyHeightCm * 0.52f);
						if (DistXY <= BodyR && FMath::Abs(ClosestPt.Z - BodyPos.Z) <= HalfBodyH && HasClearPath(Eye, BodyPos, Shooter))
						{
							bHitThis = true;
							bHeadHit = false;
							HitAlong = BodyAlong;
							HitPt = ClosestPt;
						}
					}
				}

				if (bHitThis && (bPiercing || HitAlong < NearestDist))
				{
					if (bPiercing)
					{
						RecordEnemyHit(Enemy, Spec.Damage, bHeadHit, HitPt);
					}
					else
					{
						NearestDist = HitAlong;
						BestEnemy = Enemy;
						bBestEnemyHeadshot = bHeadHit;
						BestEnemyHitPt = HitPt;
						BestDrone = nullptr;
						BestBarrel = nullptr;
					}
				}
			}

			for (AFrontierExplosiveBarrel* Barrel : Barrels)
			{
				if (!IsValid(Barrel) || !Barrel->IsArmed())
				{
					continue;
				}
				const FVector BCenter = Barrel->GetHitCenterWorld();
				const FVector BDiff = BCenter - Eye;
				const float BAlong = FVector::DotProduct(BDiff, RayDir);
				const float BRad = Barrel->GetHitRadiusCm();
				if (BAlong <= 0.0f || (!bPiercing && BAlong >= NearestDist) || BAlong >= Spec.MaxRangeCm)
				{
					continue;
				}
				const FVector BPerp = BDiff - BAlong * RayDir;
				if (BPerp.SizeSquared() <= BRad * BRad && HasClearPath(Eye, BCenter, Shooter))
				{
					if (bPiercing)
					{
						HitBarrels.AddUnique(Barrel);
					}
					else
					{
						NearestDist = BAlong;
						BestBarrel = Barrel;
						BestDrone = nullptr;
						BestEnemy = nullptr;
					}
				}
			}

			// High-Noon Gunfighter Intercept: shoot glowing enemy plasma bolts/fireballs mid-air!
			for (AFrontierProjectileActor* Bolt : Projectiles)
			{
				if (!IsValid(Bolt) || HitBolts.Contains(Bolt))
				{
					continue;
				}
				const FVector BoltLoc = Bolt->GetActorLocation();
				const FVector BDiff = BoltLoc - Eye;
				const float BAlong = FVector::DotProduct(BDiff, RayDir);
				if (BAlong <= 0.0f || BAlong >= Spec.MaxRangeCm)
				{
					continue;
				}
				const FVector BPerp = BDiff - BAlong * RayDir;
				if (BPerp.SizeSquared() <= 54.0f * 54.0f)
				{
					HitBolts.AddUnique(Bolt);
				}
			}

			FVector TracerEnd = Eye + RayDir * FMath::Min(Spec.MaxRangeCm, 5200.0f);
			if (BestBarrel)
			{
				HitBarrels.AddUnique(BestBarrel);
				TracerEnd = BestBarrel->GetHitCenterWorld();
			}
			else if (BestDrone)
			{
				HitDrones.AddUnique(BestDrone);
				TracerEnd = BestDrone->GetTargetCenterWorld();
			}
			else if (BestEnemy)
			{
				RecordEnemyHit(BestEnemy, Spec.Damage, bBestEnemyHeadshot, BestEnemyHitPt);
				TracerEnd = BestEnemyHitPt;
			}
			else if (World)
			{
				FCollisionQueryParams TraceP(SCENE_QUERY_STAT(FrontierTracerTrace), true, Shooter);
				FHitResult WTag;
				if (World->LineTraceSingleByChannel(WTag, Eye, TracerEnd, ECC_WorldStatic, TraceP) && WTag.bBlockingHit)
				{
					TracerEnd = WTag.ImpactPoint;
				}
			}

			// Spawn visible 3D tracer beam (cap shotgun pellets to 4 visible beams to keep frame rate crisp)
			if (World && (Pellets <= 1 || p < 4))
			{
				if (AFrontierCombatVfx::SpawnTracer(World, MuzzlePos, TracerEnd, TracerColor, TracerRadius, TracerLife))
				{
					++VfxSpawnCount;
				}
			}
		}
	}

	bool bAnyHit = false;
	bool bAnyCrit = false;
	bool bAnyKill = false;
	const bool bAirborneTrickshot = Shooter && !Shooter->IsGroundedOnFloor() && !Spec.bIsMelee;
	const int32 Goal = GetTotalTargets();

	if (HitBolts.Num() > 0)
	{
		bAnyHit = true;
		bAnyCrit = true;
		int32 InterceptedNow = 0;
		for (AFrontierProjectileActor* Bolt : HitBolts)
		{
			if (IsValid(Bolt))
			{
				const FVector BoltLoc = Bolt->GetActorLocation();
				Projectiles.Remove(Bolt);
				Bolt->Destroy();
				++InterceptedNow;
				++ProjectilesInterceptedCount;
				++RunIntercepts;
				if (World)
				{
					if (AFrontierCombatVfx::SpawnImpactSpark(World, BoltLoc, FLinearColor(0.24f, 0.94f, 1.0f, 1.0f), 32.0f, 0.22f))
					{
						++VfxSpawnCount;
					}
					if (AFrontierCombatVfx::SpawnShockwaveRing(World, BoltLoc, 78.0f, FLinearColor(1.0f, 0.84f, 0.26f, 1.0f), 0.26f))
					{
						++VfxSpawnCount;
					}
				}
			}
		}
		if (InterceptedNow > 0)
		{
			if (Shooter)
			{
				Shooter->RestoreArenaVitals(0.0f, 8.0f * static_cast<float>(InterceptedNow));
				Shooter->TriggerCameraFovPunch(1.5f);
			}
			ShowCombatBanner(
				FString::Printf(TEXT("弹幕拦截！  ·  击碎 %d 枚弹丸 · 护盾 +%d"), InterceptedNow, InterceptedNow * 8),
				2.0f,
				false);
		}
	}

	if (HitBarrels.Num() > 0)
	{
		bAnyHit = true;
		if (Shooter)
		{
			Shooter->TriggerCameraShake(1.1f);
		}
		for (AFrontierExplosiveBarrel* Barrel : HitBarrels)
		{
			DetonateBarrel(Barrel, bMuted, OutJustCompleted);
		}
	}

	if (HitDrones.Num() > 0)
	{
		bAnyHit = true;
		bAnyKill = true;
		int32 DronesKilledNow = 0;
		for (AFrontierDroneActor* HitDrone : HitDrones)
		{
			if (IsValid(HitDrone) && HitDrone->IsDroneActive())
			{
				const FVector DronePos = HitDrone->GetTargetCenterWorld();
				HitDrone->SetDroneActive(false);
				++DronesKilledNow;
				if (bAirborneTrickshot)
				{
					++AirborneTrickshotsCount;
					++RunAirborneTrickshots;
					bAnyCrit = true;
				}
				const FString BirdWepTag = bAirborneTrickshot
					? FString::Printf(TEXT("%s·凌空"), *GetActiveWeaponShortTag())
					: GetActiveWeaponShortTag();
				PushKillFeed(BirdWepTag, TEXT("发条机械鸟"), false, Spec.bIsExplosive, false);
				if (World && AFrontierCombatVfx::SpawnImpactSpark(World, DronePos, FLinearColor(1.0f, 0.78f, 0.25f, 1.0f), 42.0f, 0.22f))
				{
					++VfxSpawnCount;
				}
				if (!IsEnemyWaveTrack())
				{
					Cleared = FMath::Min(Goal, Cleared + 1);
				}
			}
		}
		RegisterArenaKills(DronesKilledNow);
		if (bAirborneTrickshot && DronesKilledNow > 0)
		{
			ShowCombatBanner(TEXT("凌空狙鸟！  ·  空中神枪精准击落!"), 2.2f, false);
		}
		if (!IsEnemyWaveTrack())
		{
			if (Cleared >= Goal)
			{
				OutJustCompleted = true;
			}
			else if (!GetFirstActiveDrone())
			{
				WaveDelayRemaining = WaveDelaySec;
			}
		}
	}

	if (EnemyHits.Num() > 0)
	{
		bAnyHit = true;
		int32 EnemiesKilledNow = 0;
		for (const FEnemyHitEvent& Ev : EnemyHits)
		{
			if (IsValid(Ev.Enemy) && Ev.Enemy->IsEnemyAlive())
			{
				if (Ev.bHeadshot)
				{
					LastShotHeadshots += 1;
					RunHeadshots += 1;
					bAnyCrit = true;
				}
				// Revolver Deadeye signature: 2.35x precision headshot bonus (136 dmg one-taps Troopers & Weavers!)
				// CoachShotgun Point-Blank signature: 1.30x devastation bonus within 550 cm close-quarters!
				float EffectiveBaseDmg = (Ev.bHeadshot && ActiveWeaponId == EFrontierWeaponId::Revolver)
					? (Ev.Damage * 1.175f)
					: Ev.Damage;
				const bool bPointBlankShotgun = (ActiveWeaponId == EFrontierWeaponId::CoachShotgun
					&& FVector::Dist(Eye, Ev.Enemy->GetBodyTargetWorld()) <= 550.0f);
				if (bPointBlankShotgun)
				{
					EffectiveBaseDmg *= 1.30f;
					++PointBlankShotgunHitsCount;
					bAnyCrit = true;
				}
				if (bAirborneTrickshot)
				{
					EffectiveBaseDmg *= 1.25f;
					++AirborneTrickshotsCount;
					++RunAirborneTrickshots;
					bAnyCrit = true;
				}
				const int32 DisplayDmg = FMath::RoundToInt(EffectiveBaseDmg * (Ev.bHeadshot ? 2.0f : 1.0f));
				RunTotalDamage += static_cast<float>(DisplayDmg);
				const FVector PushDir = (Ev.Enemy->GetActorLocation() - Eye).GetSafeNormal2D();
				const float KnockSpeed = Spec.bIsExplosive ? 820.0f
					: (bIsHeavyKnife ? 760.0f
						: (ActiveWeaponId == EFrontierWeaponId::CoachShotgun ? (bPointBlankShotgun ? 720.0f : 580.0f)
							: (ActiveWeaponId == EFrontierWeaponId::RailRifle ? 480.0f
								: (Spec.bIsMelee ? 460.0f : 240.0f))));
				Ev.Enemy->ApplyKnockbackImpulse(PushDir * KnockSpeed);
				if (bIsHeavyKnife)
				{
					bAnyCrit = true;
				}
				const bool bKilled = Ev.Enemy->ApplyDamage(EffectiveBaseDmg, Ev.bHeadshot);
				if (bKilled)
				{
					bAnyKill = true;
					++EnemiesKilledNow;
					MaybeSpawnEnemyDrop(Ev.Enemy, Shooter);
					const FString FeedWepTag = bIsHeavyKnife
						? TEXT("军刀·重斩")
						: (bPointBlankShotgun
							? TEXT("霰弹·近轰")
							: (bAirborneTrickshot
								? FString::Printf(TEXT("%s·凌空"), *GetActiveWeaponShortTag())
								: GetActiveWeaponShortTag()));
					PushKillFeed(FeedWepTag, Ev.Enemy->GetEnemyDisplayName(), Ev.bHeadshot, Spec.bIsExplosive, Ev.Enemy->IsBossEnemy());
					if (bAirborneTrickshot && Shooter)
					{
						Shooter->RestoreArenaVitals(0.0f, 10.0f);
					}
					if (World)
					{
						const FLinearColor RingCol = Ev.Enemy->IsBossEnemy()
							? FLinearColor(1.0f, 0.28f, 0.08f, 1.0f)
							: (bAirborneTrickshot
								? FLinearColor(0.20f, 0.90f, 1.0f, 1.0f)
								: (Ev.bHeadshot
									? FLinearColor(1.0f, 0.88f, 0.22f, 1.0f)
									: FLinearColor(1.0f, 0.56f, 0.16f, 1.0f)));
						const float RingRadius = Ev.Enemy->IsBossEnemy() ? 260.0f : ((Ev.bHeadshot || bAirborneTrickshot) ? 145.0f : 115.0f);
						if (AFrontierCombatVfx::SpawnShockwaveRing(World, Ev.Enemy->GetActorLocation() + FVector(0.0f, 0.0f, 22.0f), RingRadius, RingCol, 0.34f))
						{
							++VfxSpawnCount;
							++DeathBurstsSpawnedCount;
						}
					}
				}
				const FVector SparkPos = Ev.HitPoint.IsNearlyZero() ? Ev.Enemy->GetBodyTargetWorld() : Ev.HitPoint;
				if (World)
				{
					const FLinearColor SparkCol = Ev.bHeadshot
						? FLinearColor(1.0f, 0.88f, 0.24f, 1.0f)
						: (bPointBlankShotgun
							? FLinearColor(1.0f, 0.68f, 0.14f, 1.0f)
							: FLinearColor(1.0f, 0.48f, 0.16f, 1.0f));
					if (AFrontierCombatVfx::SpawnImpactSpark(World, SparkPos, SparkCol, (Ev.bHeadshot || bPointBlankShotgun) ? 38.0f : 22.0f, 0.20f))
					{
						++VfxSpawnCount;
					}
				}
				FFrontierDamagePopup Pop;
				Pop.WorldLocation = SparkPos + FVector(0.0f, 0.0f, Ev.bHeadshot ? 24.0f : 12.0f);
				const int32 SIdx = PopupScatterCounter++;
				Pop.ScreenJitterPx = FVector2D(static_cast<float>((SIdx % 5) - 2) * 20.0f, -static_cast<float>(SIdx % 3) * 12.0f);
				Pop.DamageAmount = DisplayDmg;
				Pop.bIsHeadshot = Ev.bHeadshot;
				Pop.bIsKill = bKilled;
				Pop.AgeSec = 0.0f;
				Pop.LifeSec = bKilled ? 1.05f : 0.82f;
				DamagePopups.Add(Pop);
				if (DamagePopups.Num() > 24)
				{
					DamagePopups.RemoveAt(0);
				}

				if (bKilled && bChallengeMode && IsEnemyWaveTrack())
				{
					Cleared = FMath::Min(Goal, Cleared + 1);
				}
			}
		}
		RegisterArenaKills(EnemiesKilledNow);
		if (bAirborneTrickshot && EnemiesKilledNow > 0)
		{
			ShowCombatBanner(TEXT("凌空绝杀！  ·  空中精准击破 · 护盾 +10"), 2.4f, false);
		}
		if (ActiveWeaponId == EFrontierWeaponId::RailRifle && EnemyHits.Num() >= 2)
		{
			++RailMultiHitsCount;
			++RunRailMultiHits;
			bAnyCrit = true;
			if (Shooter)
			{
				Shooter->TriggerCameraShake(0.60f);
			}
			if (World)
			{
				for (const FEnemyHitEvent& Ev : EnemyHits)
				{
					if (IsValid(Ev.Enemy))
					{
						const FVector RingOrigin = Ev.HitPoint.IsNearlyZero() ? Ev.Enemy->GetBodyTargetWorld() : Ev.HitPoint;
						if (AFrontierCombatVfx::SpawnShockwaveRing(World, RingOrigin, 150.0f, FLinearColor(0.08f, 0.90f, 1.0f, 1.0f), 0.32f))
						{
							++VfxSpawnCount;
						}
					}
				}
			}
			ShowCombatBanner(
				EnemiesKilledNow >= 2
					? FString::Printf(TEXT("贯穿多杀！  ·  磁轨一枪击破 %d 敌!"), EnemiesKilledNow)
					: FString::Printf(TEXT("贯穿破甲！  ·  磁轨一枪洞穿 %d 敌!"), EnemyHits.Num()),
				2.8f,
				true);
		}
		if (bChallengeMode && IsEnemyWaveTrack())
		{
			if (Cleared >= Goal)
			{
				OutJustCompleted = true;
			}
			else if (!GetFirstAliveEnemy() && WaveIndex < EnemyWaveTotalWaves - 1)
			{
				WaveDelayRemaining = WaveDelaySec;
			}
		}
		else if (EnemiesKilledNow > 0)
		{
			CheckShrineTrialCompletion(Shooter, bMuted);
		}
	}

	if (bAnyHit)
	{
		HitMarkerRemaining = bAnyCrit ? 0.28f : 0.22f;
		bLastHitCritical = bAnyCrit || bAnyKill;
		if (AudioSynth)
		{
			bool bHitArmoredTarget = (HitDrones.Num() > 0 || HitBolts.Num() > 0);
			if (!bHitArmoredTarget)
			{
				for (const FEnemyHitEvent& Ev : EnemyHits)
				{
					if (!IsValid(Ev.Enemy))
					{
						continue;
					}
					const EFrontierEnemyKind Kind = Ev.Enemy->GetEnemyKind();
					if (Kind == EFrontierEnemyKind::Loader ||
						Kind == EFrontierEnemyKind::Trooper ||
						Kind == EFrontierEnemyKind::Juggernaut ||
						Kind == EFrontierEnemyKind::Bastion ||
						Kind == EFrontierEnemyKind::Prism ||
						Kind == EFrontierEnemyKind::Boss ||
						Kind == EFrontierEnemyKind::Archon ||
						Kind == EFrontierEnemyKind::Leviathan ||
						Kind == EFrontierEnemyKind::Pulsar ||
						Kind == EFrontierEnemyKind::Tesseract)
					{
						bHitArmoredTarget = true;
						break;
					}
				}
			}

			if (Spec.bIsMelee)
			{
				AudioSynth->PlayCue(World, EFrontierSfxCue::HitMelee, bMuted);
				if (bAnyCrit)
				{
					AudioSynth->PlayCue(World, EFrontierSfxCue::HeadshotCrit, bMuted);
				}
			}
			else if (bAnyCrit)
			{
				AudioSynth->PlayCue(World, EFrontierSfxCue::HeadshotCrit, bMuted);
			}
			else
			{
				AudioSynth->PlayCue(World, bHitArmoredTarget ? EFrontierSfxCue::HitArmor : EFrontierSfxCue::Hit, bMuted);
			}

			if (bAnyKill && EnemyHits.Num() > 0)
			{
				AudioSynth->PlayCue(World, EFrontierSfxCue::EnemyDeath, bMuted);
				if (bAnyCrit || KillStreakCount >= 2)
				{
					AudioSynth->PlayJiahaoVoice(World, EFrontierSfxCue::VoiceKill, bMuted);
				}
			}
		}
	}

	if (!Spec.bIsMelee && Magazine <= 0 && (!bChallengeMode || Cleared < Goal))
	{
		TryReload(bMuted);
	}

	return true;
}

FString UFrontierChallengeManager::GetRunRankTitle() const
{
	if (!DidWin())
	{
		return FString();
	}
	if (IsEnemyWaveTrack())
	{
		if (ElapsedSec <= 95.0f || (RunHeadshots >= 6 && RunDamageTaken <= 80.0f))
		{
			return TEXT("S 级 · 黄金神枪手");
		}
		if (ElapsedSec <= 135.0f || RunHeadshots >= 3)
		{
			return TEXT("A 级 · 边疆悍将");
		}
		return TEXT("B 级 · 圣城游侠");
	}
	if (ElapsedSec <= 16.0f)
	{
		return TEXT("S 级 · 黄金神枪手");
	}
	if (ElapsedSec <= 28.0f)
	{
		return TEXT("A 级 · 边疆悍将");
	}
	return TEXT("B 级 · 圣城游侠");
}

void UFrontierChallengeManager::EvaluateAimTargetLock(AFrontierCharacter* Shooter, bool& OutTargetLocked, bool& OutHeadshotLocked) const
{
	OutTargetLocked = false;
	OutHeadshotLocked = false;
	if (!Shooter)
	{
		return;
	}
	UCameraComponent* Cam = Shooter->GetFirstPersonCamera();
	if (!Cam)
	{
		return;
	}
	const FVector Eye = Cam->GetComponentLocation();
	const AController* Ctrl = Shooter->GetController();
	const FVector RayDir = Ctrl ? Ctrl->GetControlRotation().Vector().GetSafeNormal() : Cam->GetForwardVector().GetSafeNormal();
	const float MaxRange = FrontierArsenal::GetWeaponSpec(ActiveWeaponId).MaxRangeCm;

	for (AFrontierEnemyActor* Enemy : Enemies)
	{
		if (!IsValid(Enemy) || !Enemy->IsEnemyAlive())
		{
			continue;
		}
		const FVector HeadPos = Enemy->GetHeadTargetWorld();
		const FVector HeadDiff = HeadPos - Eye;
		const float HeadAlong = FVector::DotProduct(HeadDiff, RayDir);
		const float HeadR = Enemy->GetHeadHitRadiusCm();
		if (HeadAlong > 0.0f && HeadAlong < MaxRange)
		{
			const FVector HeadPerp = HeadDiff - HeadAlong * RayDir;
			if (HeadPerp.SizeSquared() <= HeadR * HeadR)
			{
				OutTargetLocked = true;
				OutHeadshotLocked = true;
				return;
			}
		}
		const FVector BodyPos = Enemy->GetBodyTargetWorld();
		const FVector BodyDiff = BodyPos - Eye;
		const float BodyAlong = FVector::DotProduct(BodyDiff, RayDir);
		const float BodyR = Enemy->GetBodyHitRadiusCm();
		if (BodyAlong > 0.0f && BodyAlong < MaxRange)
		{
			const FVector ClosestPt = Eye + RayDir * BodyAlong;
			const float HalfBodyH = FMath::Max(BodyR, AFrontierEnemyActor::GetEnemySpec(Enemy->GetEnemyKind()).BodyHeightCm * 0.52f);
			if (FVector::Dist2D(ClosestPt, BodyPos) <= BodyR && FMath::Abs(ClosestPt.Z - BodyPos.Z) <= HalfBodyH)
			{
				OutTargetLocked = true;
			}
		}
	}

	if (!OutTargetLocked && bChallengeMode && !IsEnemyWaveTrack())
	{
		for (AFrontierDroneActor* Drone : Drones)
		{
			if (!IsValid(Drone) || !Drone->IsDroneActive())
			{
				continue;
			}
			const FVector Center = Drone->GetTargetCenterWorld();
			const FVector Diff = Center - Eye;
			const float Along = FVector::DotProduct(Diff, RayDir);
			if (Along > 0.0f && Along < MaxRange)
			{
				const FVector Perp = Diff - Along * RayDir;
				if (Perp.SizeSquared() <= HitRadiusCm * HitRadiusCm)
				{
					OutTargetLocked = true;
					return;
				}
			}
		}
	}
}

void UFrontierChallengeManager::CollectScreenMarkers(
	APlayerController* PC,
	AFrontierCharacter* Shooter,
	TArray<FFrontierDroneScreenMarker>& OutMarkers) const
{
	OutMarkers.Reset();
	if (!PC || !Shooter)
	{
		return;
	}

	UCameraComponent* Cam = Shooter->GetFirstPersonCamera();
	if (!Cam)
	{
		return;
	}
	const FVector Eye = Cam->GetComponentLocation();
	const FVector Forward = Cam->GetForwardVector();

	if (bChallengeMode && !IsEnemyWaveTrack())
	{
		for (AFrontierDroneActor* Drone : Drones)
		{
			if (!IsValid(Drone) || !Drone->IsDroneActive())
			{
				continue;
			}
			const FVector TargetWorld = Drone->GetTargetCenterWorld();
			if (FVector::DotProduct(TargetWorld - Eye, Forward) <= 0.0f)
			{
				continue;
			}
			if (!HasClearPath(Eye, TargetWorld, Shooter))
			{
				continue;
			}
			FVector2D ScreenPos;
			if (PC->ProjectWorldLocationToScreen(TargetWorld + FVector(0.0f, 0.0f, 68.0f), ScreenPos, true))
			{
				FFrontierDroneScreenMarker Marker;
				Marker.ScreenPos = ScreenPos;
				Marker.bVisible = true;
				Marker.bIsEnemy = false;
				OutMarkers.Add(Marker);
			}
		}
	}

	for (AFrontierEnemyActor* Enemy : Enemies)
	{
		if (!IsValid(Enemy) || !Enemy->IsEnemyAlive() || Enemy->IsHidden())
		{
			continue;
		}
		const FVector Anchor = Enemy->GetMarkerAnchorWorld();
		if (FVector::DotProduct(Anchor - Eye, Forward) <= 0.0f)
		{
			continue;
		}
		FVector2D ScreenPos;
		if (PC->ProjectWorldLocationToScreen(Anchor, ScreenPos, true))
		{
			FFrontierDroneScreenMarker Marker;
			Marker.ScreenPos = ScreenPos;
			Marker.bVisible = true;
			Marker.bIsEnemy = true;
			Marker.bIsBoss = Enemy->IsBossEnemy();
			Marker.HealthFraction = Enemy->GetHealthFraction();
			Marker.bTelegraphing = Enemy->IsTelegraphingAttack();
			OutMarkers.Add(Marker);
		}
	}
}

AFrontierEnemyActor* UFrontierChallengeManager::GetFirstAliveEnemy() const
{
	for (AFrontierEnemyActor* Enemy : Enemies)
	{
		if (IsValid(Enemy) && Enemy->IsEnemyAlive())
		{
			return Enemy;
		}
	}
	return nullptr;
}

AFrontierEnemyActor* UFrontierChallengeManager::GetActiveBossEnemy() const
{
	for (AFrontierEnemyActor* Enemy : Enemies)
	{
		if (IsValid(Enemy) && Enemy->IsEnemyAlive() && Enemy->IsBossEnemy())
		{
			return Enemy;
		}
	}
	return nullptr;
}

int32 UFrontierChallengeManager::GetAliveEnemyCount() const
{
	int32 Count = 0;
	for (AFrontierEnemyActor* Enemy : Enemies)
	{
		if (IsValid(Enemy) && Enemy->IsEnemyAlive())
		{
			++Count;
		}
	}
	return Count;
}

TArray<AFrontierEnemyActor*> UFrontierChallengeManager::GetActiveEnemiesList() const
{
	TArray<AFrontierEnemyActor*> Result;
	for (AFrontierEnemyActor* Enemy : Enemies)
	{
		if (IsValid(Enemy) && Enemy->IsEnemyActive())
		{
			Result.Add(Enemy);
		}
	}
	return Result;
}

AFrontierDroneActor* UFrontierChallengeManager::GetActiveDrone(int32 Index) const
{
	if (Drones.IsValidIndex(Index) && IsValid(Drones[Index]) && Drones[Index]->IsDroneActive())
	{
		return Drones[Index];
	}
	return nullptr;
}

AFrontierDroneActor* UFrontierChallengeManager::GetFirstActiveDrone() const
{
	for (AFrontierDroneActor* Drone : Drones)
	{
		if (IsValid(Drone) && Drone->IsDroneActive())
		{
			return Drone;
		}
	}
	return nullptr;
}
