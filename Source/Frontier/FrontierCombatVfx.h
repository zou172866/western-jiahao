#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FrontierCombatVfx.generated.h"

class UMaterialInterface;
class UPointLightComponent;
class UProceduralMeshComponent;

UENUM()
enum class EFrontierVfxStyle : uint8
{
	TracerBeam,
	ExplosionSphere,
	ImpactStar,
	ShellCasing,
	ShockwaveRing,
};

/**
 * Lightweight transient 3D combat VFX actor (tracers, railgun beams, C4 explosions, crit impact sparks).
 * Self-destroys cleanly after its short lifetime; zero external asset dependencies beyond project materials.
 */
UCLASS()
class FRONTIER_API AFrontierCombatVfx : public AActor
{
	GENERATED_BODY()

public:
	AFrontierCombatVfx();

	virtual void Tick(float DeltaSeconds) override;

	static AFrontierCombatVfx* SpawnTracer(
		UWorld* World,
		const FVector& StartWorld,
		const FVector& EndWorld,
		const FLinearColor& Color,
		float RadiusCm = 2.6f,
		float LifeSec = 0.14f);

	static AFrontierCombatVfx* SpawnExplosion(
		UWorld* World,
		const FVector& CenterWorld,
		float MaxRadiusCm = 420.0f,
		const FLinearColor& Color = FLinearColor(1.0f, 0.45f, 0.08f, 1.0f),
		float LifeSec = 0.36f);

	static AFrontierCombatVfx* SpawnImpactSpark(
		UWorld* World,
		const FVector& CenterWorld,
		const FLinearColor& Color,
		float ScaleCm = 24.0f,
		float LifeSec = 0.18f);

	static AFrontierCombatVfx* SpawnShellEject(
		UWorld* World,
		const FVector& SpawnWorld,
		const FVector& InitialVelocityCmPerSec,
		const FLinearColor& Color = FLinearColor(1.0f, 0.76f, 0.28f, 1.0f),
		float LifeSec = 0.42f);

	static AFrontierCombatVfx* SpawnShockwaveRing(
		UWorld* World,
		const FVector& CenterWorld,
		float MaxRadiusCm = 140.0f,
		const FLinearColor& Color = FLinearColor(1.0f, 0.72f, 0.22f, 1.0f),
		float LifeSec = 0.34f);

	static UMaterialInterface* ResolveVfxMaterial();

protected:
	UPROPERTY()
	TObjectPtr<UProceduralMeshComponent> MeshComp;

	UPROPERTY()
	TObjectPtr<UPointLightComponent> FlashLight;

private:
	void BuildBeamMesh(const FVector& LocalEnd, float RadiusCm, const FLinearColor& Color);
	void BuildOctaSphereMesh(float RadiusCm, const FLinearColor& Color);
	void BuildStarBurstMesh(float ScaleCm, const FLinearColor& Color);
	void BuildShellCasingMesh(const FLinearColor& Color);
	void BuildRingMesh(float BaseRadiusCm, const FLinearColor& Color);

	EFrontierVfxStyle Style = EFrontierVfxStyle::TracerBeam;
	float ElapsedSec = 0.0f;
	float MaxLifeSec = 0.15f;
	float BaseLightIntensity = 0.0f;
	float TargetScale = 1.0f;
	FVector BallisticVelocity = FVector::ZeroVector;
};
