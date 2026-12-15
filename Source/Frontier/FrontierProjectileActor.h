#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FrontierProjectileActor.generated.h"

class UPointLightComponent;
class UProceduralMeshComponent;

/**
 * Transient glowing enemy energy bolt / plasma projectile.
 * Ticked deterministically by UFrontierChallengeManager so pause/Atlas/JumpShot freeze it cleanly.
 */
UCLASS()
class FRONTIER_API AFrontierProjectileActor : public AActor
{
	GENERATED_BODY()

public:
	AFrontierProjectileActor();

	static AFrontierProjectileActor* SpawnBolt(
		UWorld* World,
		const FVector& Origin,
		const FVector& Velocity,
		float InDamage,
		const FLinearColor& InColor,
		float RadiusCm = 11.0f,
		float InLifeSec = 3.6f);

	/** Advances bolt by DeltaSeconds; returns false if bolt hit cover/player or expired and should be removed. */
	bool TickBolt(float DeltaSeconds, const FVector& PlayerCenterWorld, bool bPlayerVulnerable, float& OutPlayerDamage);

	FVector GetOriginWorld() const { return SpawnOriginWorld; }

private:
	void BuildBoltMesh(float RadiusCm, const FLinearColor& Color);

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UProceduralMeshComponent> BoltMesh;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UPointLightComponent> GlowLight;

	FVector MoveVelocity = FVector::ZeroVector;
	FVector SpawnOriginWorld = FVector::ZeroVector;
	FLinearColor BoltColor = FLinearColor(1.0f, 0.35f, 0.1f, 1.0f);
	float DamageAmount = 12.0f;
	float ElapsedSec = 0.0f;
	float MaxLifeSec = 3.6f;
};
