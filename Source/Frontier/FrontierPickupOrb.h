#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FrontierPickupOrb.generated.h"

class UPointLightComponent;
class UStaticMeshComponent;

UENUM(BlueprintType)
enum class EFrontierPickupKind : uint8
{
	SarsaparillaHeal UMETA(DisplayName = "SarsaparillaHeal"),
	VaultCoinAmmo    UMETA(DisplayName = "VaultCoinAmmo"),
};

/**
 * Push-forward RF_Transient combat drop spawned by defeated plaza enemies.
 * Uses imported sarsaparilla_bottle (Heal+Shield) and vault_coin (Ammo+Shield) with magnetic auto-collect.
 */
UCLASS()
class FRONTIER_API AFrontierPickupOrb : public AActor
{
	GENERATED_BODY()

public:
	AFrontierPickupOrb();

	static AFrontierPickupOrb* SpawnDrop(UWorld* World, EFrontierPickupKind InKind, const FVector& WorldLocation);

	/** Ticks spin/bob/magnetism. Returns false if collected or expired. */
	bool TickPickup(float DeltaSeconds, const FVector& PlayerPos, bool bCanCollect, bool& OutCollected);

	EFrontierPickupKind GetPickupKind() const { return PickupKind; }

private:
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> MeshComp;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UPointLightComponent> GlowLight;

	EFrontierPickupKind PickupKind = EFrontierPickupKind::SarsaparillaHeal;
	FVector BaseLocation = FVector::ZeroVector;
	float ElapsedSec = 0.0f;
	float MaxLifeSec = 18.0f;
};
