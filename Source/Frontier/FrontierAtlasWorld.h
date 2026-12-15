#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FrontierAtlasWorld.generated.h"

class UBoxComponent;
class UCameraComponent;
class UMaterialInterface;
class UProceduralMeshComponent;
class USceneComponent;

struct FFrontierAtlasBox
{
	FVector MinGodot = FVector::ZeroVector;
	FVector MaxGodot = FVector::ZeroVector;
};

struct FFrontierAtlasRamp
{
	float MinX = 0.0f;
	float MaxX = 0.0f;
	float MinZ = 0.0f;
	float MaxZ = 0.0f;
	bool bAxisX = false;
	float YLow = 0.0f;
	float YHigh = 0.0f;
	float Dir = 1.0f;
};

struct FFrontierAtlasMapSpec
{
	FString Id;
	FString Name;
	FString Subtitle;
	FString CategoryLabel;
	int32 CategoryIndex = 0;
	int32 SlotIndex = 0;
	int32 CampaignStageIndex = 0; // 1..15 if in CAMPAIGN_STAGES, 0 otherwise
	bool bHasGroundPlane = true;
	float BoundMinX = -32.0f;
	float BoundMaxX = 32.0f;
	float BoundMinZ = -32.0f;
	float BoundMaxZ = 32.0f;
	float GravityMult = 1.0f;
	FVector SpawnGodot = FVector(0.0f, 0.2f, 15.0f);
	TArray<FString> BinFiles;
	TArray<FFrontierAtlasBox> Boxes;
	TArray<FFrontierAtlasRamp> Ramps;
};

/**
 * Runtime loader and collision builder for the 20 Atlas roam maps (F7) from Content/Frontier/Atlas/.
 * Isolated at Z = +50000 cm so Saint City Plaza remains completely untouched and returns in 0 ms.
 */
UCLASS()
class FRONTIER_API AFrontierAtlasWorld : public AActor
{
	GENERATED_BODY()

public:
	AFrontierAtlasWorld();

	static const FVector AtlasWorldOrigin;

	void EnsureCatalogLoaded();
	bool LoadMapByCategoryAndSlot(int32 CategoryIndex, int32 SlotIndex);
	void ClearLoadedMap();

	void ResetOverviewCamera();
	void TickOverviewDrift(float DeltaSeconds);
	void TickFlyCamera(float DeltaSeconds, float Forward, float Right, float Up, bool bFast, float YawDeltaDeg, float PitchDeltaDeg);
	void SyncFlyCameraFromWorldTransform(const FVector& WorldLoc, const FRotator& WorldRot);

	FVector GetCurrentSpawnWorld() const;
	float GetCurrentGravityMult() const;
	const FFrontierAtlasMapSpec* GetCurrentSpec() const { return CurrentSpec; }

	int32 GetCategoryCount() const { return 5; }
	FString GetCategoryName(int32 CatIdx) const;
	TArray<const FFrontierAtlasMapSpec*> GetMapsInCategory(int32 CatIdx) const;
	int32 GetCurrentCategory() const { return CurrentCategory; }
	int32 GetCurrentSlot() const { return CurrentSlot; }
	int32 GetTotalMapCount() const { return MapCatalog.Num(); }
	int32 GetLoadedTriangleCount() const { return LoadedTriangles; }

	UFUNCTION(BlueprintPure, Category = "Frontier|Atlas")
	int32 GetCachedBinFileCount() const { return CachedBinBytes.Num(); }

	UFUNCTION(BlueprintPure, Category = "Frontier|Atlas")
	float GetOverviewDriftTime() const { return OverviewDriftTime; }

	UCameraComponent* GetAtlasCamera() const { return AtlasCamera; }

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Frontier|Atlas")
	TObjectPtr<USceneComponent> AtlasRoot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Frontier|Atlas")
	TObjectPtr<UProceduralMeshComponent> VisualMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Frontier|Atlas")
	TObjectPtr<UProceduralMeshComponent> RampCollisionMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Frontier|Atlas")
	TObjectPtr<UCameraComponent> AtlasCamera;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> VertexColorMaterial;

	UPROPERTY()
	TArray<TObjectPtr<UBoxComponent>> BoxColliders;

private:
	static FVector GodotToUELocal(float GX, float GY, float GZ);
	bool LoadKgm1FileIntoSection(const FString& FileName, int32 SectionIndex, int32& OutTriangles);
	void BuildColliders(const FFrontierAtlasMapSpec& Spec);
	void AddBoxCollider(const FVector& MinG, const FVector& MaxG);

	TMap<FString, FFrontierAtlasMapSpec> MapCatalog;
	TMap<FString, TArray<uint8>> CachedBinBytes;
	bool bCatalogLoaded = false;
	int32 CurrentCategory = 0;
	int32 CurrentSlot = 0;
	int32 LoadedTriangles = 0;
	const FFrontierAtlasMapSpec* CurrentSpec = nullptr;

	FVector FlyCamLocalPos = FVector::ZeroVector;
	FVector FlyCamVelocity = FVector::ZeroVector;
	FRotator FlyCamRot = FRotator::ZeroRotator;
	float OverviewDriftTime = 0.0f;
};
