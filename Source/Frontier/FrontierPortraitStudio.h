#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FrontierPortraitStudio.generated.h"

class UCameraComponent;
class UPointLightComponent;
class UPoseableMeshComponent;
class USceneComponent;
class USpotLightComponent;

/**
 * Dedicated Stage 4 Jiahao 3D Portrait Studio (F6) matching native/portrait/studio.gd & actor.gd.
 * Uses the imported 16-bone jiahao.glb SkeletalMesh with 3-point sunset portrait lighting,
 * 4 camera framings (面部/半身/全身/背面), drag orbit, wheel zoom, travel kit toggle, and breathing idle.
 */
UCLASS()
class FRONTIER_API AFrontierPortraitStudio : public AActor
{
	GENERATED_BODY()

public:
	AFrontierPortraitStudio();

	void SetStudioActive(bool bInActive);
	bool IsStudioActive() const { return bStudioActive; }

	void SelectPreset(int32 PresetIndex, bool bInstant = false);
	UFUNCTION(BlueprintCallable, Category = "Frontier|Portrait")
	void ResetCurrentPreset();
	void OrbitByPixels(float DeltaX, float DeltaY);
	UFUNCTION(BlueprintCallable, Category = "Frontier|Portrait")
	void OrbitByDegrees(float YawDeltaDeg, float PitchDeltaDeg);
	void ZoomByWheel(float WheelDelta);
	void ToggleAutoSpin();
	void ToggleStill();
	void ToggleTravelKit();
	void ToggleReferenceArt();
	void ToggleHudHidden();

	void TickStudio(float DeltaSeconds);

	UFUNCTION(BlueprintPure, Category = "Frontier|Portrait")
	int32 GetSelectedPreset() const { return SelectedPreset; }
	UFUNCTION(BlueprintPure, Category = "Frontier|Portrait")
	float GetCurrentYawDeg() const { return CurrentView.X; }
	UFUNCTION(BlueprintPure, Category = "Frontier|Portrait")
	float GetGoalYawDeg() const { return GoalView.X; }
	UFUNCTION(BlueprintPure, Category = "Frontier|Portrait")
	float GetCurrentPitchDeg() const { return CurrentView.Y; }
	UFUNCTION(BlueprintPure, Category = "Frontier|Portrait")
	float GetCurrentDistanceCm() const { return CurrentView.W; }
	bool IsAutoSpinning() const { return bAutoSpin; }
	bool IsStill() const { return bStill; }
	bool IsTravelKitShown() const { return bShowTravelKit; }
	bool IsShowingReferenceArt() const { return bShowReferenceArt; }
	bool IsHudHidden() const { return bHudHidden; }

	UCameraComponent* GetStudioCamera() const { return StudioCamera; }

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Frontier|Portrait")
	TObjectPtr<USceneComponent> StudioRoot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Frontier|Portrait")
	TObjectPtr<USceneComponent> CharacterTurntable;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Frontier|Portrait")
	TObjectPtr<UPoseableMeshComponent> JiahaoMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Frontier|Portrait")
	TObjectPtr<UCameraComponent> StudioCamera;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Frontier|Portrait")
	TObjectPtr<USpotLightComponent> KeyLight;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Frontier|Portrait")
	TObjectPtr<UPointLightComponent> FillLight;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Frontier|Portrait")
	TObjectPtr<USpotLightComponent> RimLight;

private:
	void ApplyTravelKitVisibility();
	void UpdateCameraFrame();
	void UpdateBreathingPose(float DeltaSeconds);

	// View state: X=YawDeg, Y=PitchDeg, Z=TargetHeightCm, W=DistanceCm
	FVector4 CurrentView = FVector4(-28.0f, 6.0f, 146.0f, 192.0f);
	FVector4 GoalView = FVector4(-28.0f, 6.0f, 146.0f, 192.0f);

	int32 SelectedPreset = 1; // 0:面部, 1:半身, 2:全身, 3:背面
	bool bStudioActive = false;
	bool bAutoSpin = false;
	bool bStill = false;
	bool bShowTravelKit = false;
	bool bShowReferenceArt = false;
	bool bHudHidden = false;

	float BreatheElapsed = 0.0f;
	bool bCapturedBaseBones = false;
	FRotator BaseChestRot = FRotator::ZeroRotator;
	FRotator BaseHeadRot = FRotator::ZeroRotator;
};
