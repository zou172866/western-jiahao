#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FrontierInteractableActor.generated.h"

class UStaticMeshComponent;

UENUM(BlueprintType)
enum class EFrontierPropKind : uint8
{
	JumpPad        UMETA(DisplayName = "JumpPad"),
	LootChest      UMETA(DisplayName = "LootChest"),
	SupplyCrate    UMETA(DisplayName = "SupplyCrate"),
	SlotMachine    UMETA(DisplayName = "SlotMachine"),
	UpgradeForge   UMETA(DisplayName = "UpgradeForge"),
	ShrineBlood    UMETA(DisplayName = "ShrineBlood"),
	ShrineMountain UMETA(DisplayName = "ShrineMountain"),
	GrappleAnchor  UMETA(DisplayName = "GrappleAnchor"),
	VaultPortal    UMETA(DisplayName = "VaultPortal"),
};

/**
 * Runtime-spawned (RF_Transient) interactive plaza prop using imported /Game/Frontier/Models/Props/*.
 * Zero modification to /Game/SaintCity/Maps/L_CopperSun.umap and zero progression persistence.
 */
UCLASS()
class FRONTIER_API AFrontierInteractableActor : public AActor
{
	GENERATED_BODY()

public:
	AFrontierInteractableActor();

	void InitializeProp(
		EFrontierPropKind InKind,
		const FString& InDisplayName,
		const FString& InPromptVerb,
		const FVector& DesiredLocation,
		const FRotator& DesiredRotation,
		float InScale = 1.0f,
		bool bSnapToFloor = true);

	void TickProp(float DeltaSeconds);
	void TriggerFeedback(const TCHAR* OptionalPopMeshPath = nullptr);
	void ResetPropState();

	UFUNCTION(BlueprintPure, Category = "Frontier|Props")
	EFrontierPropKind GetPropKind() const { return PropKind; }

	UFUNCTION(BlueprintPure, Category = "Frontier|Props")
	FString GetDisplayName() const { return DisplayName; }

	UFUNCTION(BlueprintPure, Category = "Frontier|Props")
	FString GetInteractPrompt() const;

	UFUNCTION(BlueprintPure, Category = "Frontier|Props")
	bool HasLoadedMesh() const;

	UFUNCTION(BlueprintPure, Category = "Frontier|Props")
	float GetFloorSnapGapCm() const { return FloorSnapGapCm; }

	UFUNCTION(BlueprintPure, Category = "Frontier|Props")
	bool IsOnCooldown() const { return CooldownRemaining > 0.0f; }

	UFUNCTION(BlueprintPure, Category = "Frontier|Props")
	bool IsPropHidden() const { return IsHidden(); }

	void StartCooldown(float Seconds) { CooldownRemaining = FMath::Max(CooldownRemaining, Seconds); }
	void SetLaunchVelocity(const FVector& InVel) { CustomLaunchVelocity = InVel; }
	FVector GetLaunchVelocity() const { return CustomLaunchVelocity; }
	FVector GetInteractionFocusWorld() const;

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Frontier|Props")
	TObjectPtr<UStaticMeshComponent> PropMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Frontier|Props")
	TObjectPtr<UStaticMeshComponent> PopVisualMesh;

private:
	static const TCHAR* GetAssetPathForKind(EFrontierPropKind Kind);

	EFrontierPropKind PropKind = EFrontierPropKind::JumpPad;
	FString DisplayName;
	FString PromptVerb;
	FVector BaseScale = FVector::OneVector;
	FVector CustomLaunchVelocity = FVector(420.0f, 0.0f, 1240.0f);
	float FloorSnapGapCm = 0.0f;
	float IdleTime = 0.0f;
	float PulseRemaining = 0.0f;
	float PopRemaining = 0.0f;
	float PopDuration = 1.6f;
	float CooldownRemaining = 0.0f;
	int32 UseCount = 0;
};
