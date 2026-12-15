#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FrontierDroneActor.generated.h"

class UPoseableMeshComponent;
class USkeletalMesh;

UCLASS()
class FRONTIER_API AFrontierDroneActor : public AActor
{
	GENERATED_BODY()

public:
	AFrontierDroneActor();

	void SetDroneActive(bool bInActive);
	bool IsDroneActive() const { return bDroneActive; }

	void UpdateFlightPose(float ElapsedSec, int32 WaveIndex, int32 BirdIndex);

	FVector GetTargetCenterWorld() const;

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Frontier|Challenge")
	TObjectPtr<UPoseableMeshComponent> DroneMesh;

private:
	bool bDroneActive = false;
	bool bHasCapturedBaseWingRot = false;
	FRotator BaseLeftWingRot = FRotator::ZeroRotator;
	FRotator BaseRightWingRot = FRotator::ZeroRotator;
};
