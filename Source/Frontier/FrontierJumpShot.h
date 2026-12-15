#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FrontierJumpShot.generated.h"

class UCameraComponent;
class UPoseableMeshComponent;
class UProceduralMeshComponent;
class UPointLightComponent;

// Transient in-world emote. The player retains the original location and facing.
UCLASS()
class FRONTIER_API AFrontierJumpShot : public AActor
{
	GENERATED_BODY()
public:
	AFrontierJumpShot();
	bool Start(const FVector& Floor, double FacingYaw);
	void Stop();
	bool Advance(float DeltaTime, float MouseX, float MouseY);
	void Zoom(float Direction);
	float Progress() const { return Elapsed / Duration; }
	bool IsPlaying() const { return !IsHidden(); }

private:
	static constexpr int32 Rate = 60;
	static constexpr int32 Duration = 6;
	static constexpr int32 Frames = Rate * Duration + 1;
	static constexpr int32 Tracks = 17; // 16 skin matrices and the bottle
	bool ReadClip();
	bool CreateBottle();
	void Pose(float Time);
	void FrameCamera(bool bFindClearAngle);
	UPROPERTY() TObjectPtr<UPoseableMeshComponent> Body;
	UPROPERTY() TObjectPtr<UProceduralMeshComponent> Bottle;
	UPROPERTY() TObjectPtr<UCameraComponent> View;
	UPROPERTY() TObjectPtr<UPointLightComponent> Fill;
	TArray<FTransform> Keys;
	TArray<FName> Bones;
	TArray<int32> Order;
	float Elapsed = 0.f;
	float Orbit = 0.f;
	float Elevation = 0.f;
	float Distance = 0.f;
};
