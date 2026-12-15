#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FrontierExplosiveBarrel.generated.h"

class UPointLightComponent;
class UStaticMeshComponent;

/**
 * Shootable RF_Transient Western TNT / Dynamite bundle around the Saint City Compass flanks.
 * Explodes in a 480 cm AoE blast (260 dmg + chain reaction) when shot or slashed, respawning after 16s.
 */
UCLASS()
class FRONTIER_API AFrontierExplosiveBarrel : public AActor
{
	GENERATED_BODY()

public:
	AFrontierExplosiveBarrel();

	void InitializeBarrel(const FVector& InLocation, float InYawDeg);
	void ResetBarrel();
	void TriggerDetonated();
	void TickBarrel(float DeltaSeconds);
	void SetHiddenForAtlas(bool bHide);

	UFUNCTION(BlueprintPure, Category = "Frontier|Combat")
	bool IsArmed() const { return bArmed && !bHiddenForAtlas; }

	FVector GetHitCenterWorld() const;
	float GetHitRadiusCm() const { return 58.0f; }

private:
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> BarrelMesh;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UPointLightComponent> EmberLight;

	bool bArmed = true;
	bool bHiddenForAtlas = false;
	float RespawnRemainingSec = 0.0f;
	float PulseTime = 0.0f;
	float PopInAlpha = 1.0f;
	float BaseScale = 3.2f;
};
