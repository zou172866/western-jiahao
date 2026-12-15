#include "FrontierExplosiveBarrel.h"
#include "Frontier.h"

#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"

AFrontierExplosiveBarrel::AFrontierExplosiveBarrel()
{
	PrimaryActorTick.bCanEverTick = false;

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	BarrelMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BarrelMesh"));
	BarrelMesh->SetupAttachment(Root);
	BarrelMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	BarrelMesh->SetCastShadow(true);

	EmberLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("EmberLight"));
	EmberLight->SetupAttachment(Root);
	EmberLight->SetRelativeLocation(FVector(0.0f, 0.0f, 54.0f));
	EmberLight->SetIntensityUnits(ELightUnits::Candelas);
	EmberLight->SetLightColor(FLinearColor(1.0f, 0.30f, 0.06f));
	EmberLight->SetIntensity(220.0f);
	EmberLight->SetAttenuationRadius(260.0f);
	EmberLight->SetCastShadows(false);
}

void AFrontierExplosiveBarrel::InitializeBarrel(const FVector& InLocation, float InYawDeg)
{
	static TWeakObjectPtr<UStaticMesh> CachedDynamiteMesh;
	UStaticMesh* LoadedMesh = CachedDynamiteMesh.Get();
	if (!LoadedMesh)
	{
		LoadedMesh = LoadObject<UStaticMesh>(
			nullptr, TEXT("/Game/Frontier/Models/Props/dynamite_c4/StaticMeshes/dynamite_c4.dynamite_c4"));
		CachedDynamiteMesh = LoadedMesh;
	}

	FVector SpawnLoc = InLocation;
	if (UWorld* World = GetWorld())
	{
		FCollisionQueryParams Params(SCENE_QUERY_STAT(FrontierBarrelFloor), true, this);
		FHitResult Hit;
		if (World->LineTraceSingleByChannel(
			Hit,
			FVector(InLocation.X, InLocation.Y, 120.0f),
			FVector(InLocation.X, InLocation.Y, -320.0f),
			ECC_WorldStatic,
			Params) && Hit.bBlockingHit)
		{
			SpawnLoc.Z = Hit.ImpactPoint.Z;
		}
	}

	if (BarrelMesh && LoadedMesh)
	{
		BarrelMesh->SetStaticMesh(LoadedMesh);
		const FBoxSphereBounds Bounds = LoadedMesh->GetBounds();
		const float MinLocalZ = Bounds.Origin.Z - Bounds.BoxExtent.Z;
		if (FMath::Abs(MinLocalZ) > 0.25f)
		{
			SpawnLoc.Z -= MinLocalZ * BaseScale;
		}
	}

	SetActorLocationAndRotation(SpawnLoc, FRotator(0.0f, InYawDeg, 0.0f));
	SetActorScale3D(FVector(BaseScale));
	PulseTime = InYawDeg * 0.03f;
	ResetBarrel();
}

void AFrontierExplosiveBarrel::ResetBarrel()
{
	bArmed = true;
	RespawnRemainingSec = 0.0f;
	PopInAlpha = 1.0f;
	SetActorScale3D(FVector(BaseScale));
	SetActorHiddenInGame(bHiddenForAtlas);
	if (EmberLight)
	{
		EmberLight->SetVisibility(!bHiddenForAtlas);
	}
}

void AFrontierExplosiveBarrel::TriggerDetonated()
{
	if (!bArmed)
	{
		return;
	}
	bArmed = false;
	RespawnRemainingSec = 16.0f;
	PopInAlpha = 0.0f;
	SetActorHiddenInGame(true);
	if (EmberLight)
	{
		EmberLight->SetVisibility(false);
	}
}

void AFrontierExplosiveBarrel::SetHiddenForAtlas(bool bHide)
{
	bHiddenForAtlas = bHide;
	SetActorHiddenInGame(bHide || !bArmed);
	if (EmberLight)
	{
		EmberLight->SetVisibility(!bHide && bArmed);
	}
}

void AFrontierExplosiveBarrel::TickBarrel(float DeltaSeconds)
{
	const float Dt = FMath::Clamp(DeltaSeconds, 0.0f, 0.1f);
	PulseTime += Dt;
	if (!bArmed)
	{
		RespawnRemainingSec -= Dt;
		if (RespawnRemainingSec <= 0.0f)
		{
			bArmed = true;
			PopInAlpha = 0.05f;
			SetActorHiddenInGame(bHiddenForAtlas);
			if (EmberLight)
			{
				EmberLight->SetVisibility(!bHiddenForAtlas);
			}
		}
		return;
	}

	if (PopInAlpha < 1.0f)
	{
		PopInAlpha = FMath::Min(1.0f, PopInAlpha + Dt * 3.4f);
		SetActorScale3D(FVector(BaseScale * FMath::InterpEaseOut(0.15f, 1.0f, PopInAlpha, 2.0f)));
	}
	if (EmberLight && !bHiddenForAtlas)
	{
		const float Flicker = 180.0f + 95.0f * (0.5f + 0.5f * FMath::Sin(PulseTime * 6.2f));
		EmberLight->SetIntensity(Flicker);
	}
}

FVector AFrontierExplosiveBarrel::GetHitCenterWorld() const
{
	return GetActorLocation() + FVector(0.0f, 0.0f, 36.0f);
}
