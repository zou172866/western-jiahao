#include "FrontierProjectileActor.h"
#include "FrontierCombatVfx.h"

#include "Components/PointLightComponent.h"
#include "Engine/World.h"
#include "ProceduralMeshComponent.h"

AFrontierProjectileActor::AFrontierProjectileActor()
{
	PrimaryActorTick.bCanEverTick = false;

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	BoltMesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("BoltMesh"));
	BoltMesh->SetupAttachment(Root);
	BoltMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	BoltMesh->SetCastShadow(false);
	BoltMesh->SetCanEverAffectNavigation(false);

	GlowLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("GlowLight"));
	GlowLight->SetupAttachment(Root);
	GlowLight->SetIntensityUnits(ELightUnits::Candelas);
	GlowLight->SetIntensity(380.0f);
	GlowLight->SetAttenuationRadius(260.0f);
	GlowLight->SetCastShadows(false);
}

void AFrontierProjectileActor::BuildBoltMesh(float RadiusCm, const FLinearColor& Color)
{
	// Elongated diamond energy bolt oriented along local +X
	TArray<FVector> Verts;
	TArray<int32> Tris;
	TArray<FVector> Normals;
	TArray<FVector2D> UVs;
	TArray<FLinearColor> Colors;
	TArray<FProcMeshTangent> Tangents;

	const float NoseLen = RadiusCm * 2.2f;
	const float TailLen = RadiusCm * 4.4f;
	const FLinearColor HotTip(
		FMath::Min(1.0f, Color.R * 0.7f + 0.45f),
		FMath::Min(1.0f, Color.G * 0.7f + 0.45f),
		FMath::Min(1.0f, Color.B * 0.7f + 0.45f),
		1.0f);
	const FLinearColor TailCol(Color.R * 0.25f, Color.G * 0.25f, Color.B * 0.25f, 1.0f);

	Verts.Add(FVector(NoseLen, 0.0f, 0.0f));       // 0 nose
	Verts.Add(FVector(-TailLen, 0.0f, 0.0f));      // 1 tail
	Verts.Add(FVector(0.0f, RadiusCm, 0.0f));      // 2 right
	Verts.Add(FVector(0.0f, 0.0f, RadiusCm));      // 3 up
	Verts.Add(FVector(0.0f, -RadiusCm, 0.0f));     // 4 left
	Verts.Add(FVector(0.0f, 0.0f, -RadiusCm));     // 5 down

	Normals.Add(FVector(1, 0, 0));
	Normals.Add(FVector(-1, 0, 0));
	Normals.Add(FVector(0, 1, 0));
	Normals.Add(FVector(0, 0, 1));
	Normals.Add(FVector(0, -1, 0));
	Normals.Add(FVector(0, 0, -1));

	Colors.Add(HotTip);
	Colors.Add(TailCol);
	Colors.Add(Color);
	Colors.Add(Color);
	Colors.Add(Color);
	Colors.Add(Color);

	for (int32 i = 0; i < 4; ++i)
	{
		const int32 C1 = 2 + i;
		const int32 C2 = 2 + ((i + 1) % 4);
		Tris.Add(0); Tris.Add(C1); Tris.Add(C2);
		Tris.Add(1); Tris.Add(C2); Tris.Add(C1);
	}

	BoltMesh->CreateMeshSection_LinearColor(0, Verts, Tris, Normals, UVs, Colors, Tangents, false);
	if (UMaterialInterface* Mat = AFrontierCombatVfx::ResolveVfxMaterial())
	{
		BoltMesh->SetMaterial(0, Mat);
	}
}

AFrontierProjectileActor* AFrontierProjectileActor::SpawnBolt(
	UWorld* World,
	const FVector& Origin,
	const FVector& Velocity,
	float InDamage,
	const FLinearColor& InColor,
	float RadiusCm,
	float InLifeSec)
{
	if (!World || Velocity.IsNearlyZero())
	{
		return nullptr;
	}
	FActorSpawnParameters Params;
	Params.ObjectFlags |= RF_Transient;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	const FRotator Facing = Velocity.Rotation();
	AFrontierProjectileActor* Bolt = World->SpawnActor<AFrontierProjectileActor>(Origin, Facing, Params);
	if (!Bolt)
	{
		return nullptr;
	}
	Bolt->MoveVelocity = Velocity;
	Bolt->SpawnOriginWorld = Origin;
	Bolt->DamageAmount = FMath::Max(1.0f, InDamage);
	Bolt->BoltColor = InColor;
	Bolt->MaxLifeSec = FMath::Max(0.4f, InLifeSec);
	Bolt->BuildBoltMesh(RadiusCm, InColor);
	if (Bolt->GlowLight)
	{
		Bolt->GlowLight->SetLightColor(InColor);
	}
	return Bolt;
}

bool AFrontierProjectileActor::TickBolt(float DeltaSeconds, const FVector& PlayerCenterWorld, bool bPlayerVulnerable, float& OutPlayerDamage)
{
	OutPlayerDamage = 0.0f;
	const float Dt = FMath::Clamp(DeltaSeconds, 0.0f, 0.1f);
	ElapsedSec += Dt;
	if (ElapsedSec >= MaxLifeSec)
	{
		Destroy();
		return false;
	}

	const FVector CurPos = GetActorLocation();
	const FVector NextPos = CurPos + MoveVelocity * Dt;

	// Check player capsule intersection along segment
	if (bPlayerVulnerable)
	{
		const FVector ClosestPt = FMath::ClosestPointOnSegment(PlayerCenterWorld, CurPos, NextPos);
		const float DistXY = FVector::Dist2D(ClosestPt, PlayerCenterWorld);
		const float DistZ = FMath::Abs(ClosestPt.Z - PlayerCenterWorld.Z);
		if (DistXY <= 66.0f && DistZ <= 104.0f)
		{
			OutPlayerDamage = DamageAmount;
			AFrontierCombatVfx::SpawnImpactSpark(GetWorld(), ClosestPt, BoltColor, 26.0f, 0.18f);
			Destroy();
			return false;
		}
	}

	// Check world static cover occlusion
	if (UWorld* World = GetWorld())
	{
		FCollisionQueryParams Params(SCENE_QUERY_STAT(FrontierBoltCover), true, this);
		FHitResult Hit;
		if (World->LineTraceSingleByChannel(Hit, CurPos, NextPos, ECC_WorldStatic, Params) && Hit.bBlockingHit)
		{
			AFrontierCombatVfx::SpawnImpactSpark(World, Hit.ImpactPoint, BoltColor, 18.0f, 0.15f);
			Destroy();
			return false;
		}
	}

	SetActorLocation(NextPos);
	AddActorLocalRotation(FRotator(0.0f, 0.0f, Dt * 540.0f));
	return true;
}
