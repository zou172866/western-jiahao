#include "FrontierPickupOrb.h"
#include "Frontier.h"

#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"

AFrontierPickupOrb::AFrontierPickupOrb()
{
	PrimaryActorTick.bCanEverTick = false;

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	MeshComp = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PickupMesh"));
	MeshComp->SetupAttachment(Root);
	MeshComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	MeshComp->SetCastShadow(false);

	GlowLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("GlowLight"));
	GlowLight->SetupAttachment(Root);
	GlowLight->SetIntensityUnits(ELightUnits::Candelas);
	GlowLight->SetIntensity(360.0f);
	GlowLight->SetAttenuationRadius(260.0f);
	GlowLight->SetCastShadows(false);
}

AFrontierPickupOrb* AFrontierPickupOrb::SpawnDrop(UWorld* World, EFrontierPickupKind InKind, const FVector& WorldLocation)
{
	if (!World)
	{
		return nullptr;
	}

	static TWeakObjectPtr<UStaticMesh> CachedBottleMesh;
	static TWeakObjectPtr<UStaticMesh> CachedCoinMesh;

	UStaticMesh* Mesh = nullptr;
	if (InKind == EFrontierPickupKind::SarsaparillaHeal)
	{
		Mesh = CachedBottleMesh.Get();
		if (!Mesh)
		{
			Mesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Frontier/Models/Props/sarsaparilla_bottle/StaticMeshes/sarsaparilla_bottle.sarsaparilla_bottle"));
			CachedBottleMesh = Mesh;
		}
	}
	else
	{
		Mesh = CachedCoinMesh.Get();
		if (!Mesh)
		{
			Mesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Frontier/Models/Props/vault_coin/StaticMeshes/vault_coin.vault_coin"));
			CachedCoinMesh = Mesh;
		}
	}

	FVector SpawnLoc = WorldLocation;
	FCollisionQueryParams TraceParams(SCENE_QUERY_STAT(FrontierPickupFloor), true);
	FHitResult Hit;
	if (World->LineTraceSingleByChannel(
		Hit,
		FVector(WorldLocation.X, WorldLocation.Y, WorldLocation.Z + 120.0f),
		FVector(WorldLocation.X, WorldLocation.Y, WorldLocation.Z - 420.0f),
		ECC_WorldStatic,
		TraceParams) && Hit.bBlockingHit)
	{
		SpawnLoc.Z = Hit.ImpactPoint.Z + 48.0f;
	}
	else
	{
		SpawnLoc.Z = FMath::Max(48.0f, SpawnLoc.Z);
	}

	FActorSpawnParameters Params;
	Params.ObjectFlags |= RF_Transient;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	AFrontierPickupOrb* Orb = World->SpawnActor<AFrontierPickupOrb>(SpawnLoc, FRotator::ZeroRotator, Params);
	if (!Orb)
	{
		return nullptr;
	}
	Orb->PickupKind = InKind;
	Orb->BaseLocation = SpawnLoc;
	if (Orb->MeshComp && Mesh)
	{
		Orb->MeshComp->SetStaticMesh(Mesh);
		const float Scale = (InKind == EFrontierPickupKind::SarsaparillaHeal) ? 2.4f : 2.6f;
		Orb->MeshComp->SetRelativeScale3D(FVector(Scale));
	}
	if (Orb->GlowLight)
	{
		const FLinearColor Col = (InKind == EFrontierPickupKind::SarsaparillaHeal)
			? FLinearColor(0.24f, 0.96f, 0.56f)
			: FLinearColor(1.0f, 0.78f, 0.22f);
		Orb->GlowLight->SetLightColor(Col);
	}
	return Orb;
}

bool AFrontierPickupOrb::TickPickup(float DeltaSeconds, const FVector& PlayerPos, bool bCanCollect, bool& OutCollected)
{
	OutCollected = false;
	const float Dt = FMath::Clamp(DeltaSeconds, 0.0f, 0.1f);
	ElapsedSec += Dt;
	if (ElapsedSec >= MaxLifeSec)
	{
		Destroy();
		return false;
	}

	FVector CurPos = GetActorLocation();
	if (bCanCollect)
	{
		const FVector ToPlayer = PlayerPos - CurPos;
		const float Dist2D = ToPlayer.Size2D();
		if (Dist2D <= 118.0f && FMath::Abs(ToPlayer.Z) <= 130.0f)
		{
			OutCollected = true;
			Destroy();
			return false;
		}
		if (Dist2D <= 300.0f && Dist2D > 1.0f)
		{
			const FVector PullDir = ToPlayer.GetSafeNormal();
			CurPos += PullDir * (780.0f * Dt);
			BaseLocation = CurPos;
		}
	}

	const float BobZ = FMath::Sin(ElapsedSec * 3.8f) * 10.0f;
	SetActorLocation(FVector(BaseLocation.X, BaseLocation.Y, BaseLocation.Z + BobZ));
	AddActorLocalRotation(FRotator(0.0f, Dt * 145.0f, 0.0f));
	return true;
}
