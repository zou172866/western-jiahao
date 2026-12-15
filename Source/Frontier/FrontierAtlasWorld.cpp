#include "FrontierAtlasWorld.h"
#include "Frontier.h"

#include "Camera/CameraComponent.h"
#include "Components/BoxComponent.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Materials/MaterialInterface.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "ProceduralMeshComponent.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

const FVector AFrontierAtlasWorld::AtlasWorldOrigin(0.0f, 0.0f, 50000.0f);

namespace FrontierAtlasCatalogDef
{
	static const TCHAR* CategoryNames[5] = {
		TEXT("边境"), TEXT("列车"), TEXT("竞速"), TEXT("终章"), TEXT("异度")
	};

	struct FGroupEntry
	{
		const TCHAR* Id;
		const TCHAR* ShortTitle;
		int32 Category;
		int32 Slot;
		int32 CampaignStage; // 1..15 from CAMPAIGN_STAGES, 0 for bonus/anomaly
	};

	static const FGroupEntry Entries[] = {
		// 0: 边境
		{ TEXT("sky-islands"),       TEXT("浮空群岛"),     0, 0,  3 },
		{ TEXT("citadel"),           TEXT("裂隙堡垒"),     0, 1,  2 },
		{ TEXT("extraction-delve"),  TEXT("深潜金库"),     0, 2,  0 },
		{ TEXT("horde-bonk"),        TEXT("边境牧场"),     0, 3,  0 },
		// 1: 列车
		{ TEXT("train-heist"),       TEXT("峡谷列车"),     1, 0,  4 },
		{ TEXT("train-orbital"),     TEXT("轨道磁浮专列"), 1, 1,  5 },
		{ TEXT("train-foundry"),     TEXT("熔炉重列"),     1, 2,  6 },
		// 2: 竞速
		{ TEXT("speedrun-1"),        TEXT("霓虹天台"),     2, 0,  7 },
		{ TEXT("speedrun-2"),        TEXT("裂隙跃塔"),     2, 1,  8 },
		{ TEXT("speedrun-3"),        TEXT("熔炉走廊"),     2, 2,  9 },
		{ TEXT("speedrun-4"),        TEXT("天穹栈道"),     2, 3, 10 },
		{ TEXT("speedrun-5"),        TEXT("秘藏圣殿"),     2, 4, 11 },
		// 3: 终章
		{ TEXT("vertical-tower"),    TEXT("熔炉竖井"),     3, 0, 12 },
		{ TEXT("neon-viaduct"),      TEXT("霓虹断桥"),     3, 1, 13 },
		{ TEXT("orbital-reactor"),   TEXT("轨道反应堆"),   3, 2, 14 },
		{ TEXT("vault-throne"),      TEXT("秘藏王座"),     3, 3, 15 },
		// 4: 异度
		{ TEXT("chrono-shift"),      TEXT("双相折跃断桥"), 4, 0,  0 },
		{ TEXT("mirror-skyline"),    TEXT("镜面空域"),     4, 1,  0 },
		{ TEXT("zero-g-helix"),      TEXT("琉璃井"),       4, 2,  0 },
		{ TEXT("monolith-protocol"), TEXT("游龙试炼场"),   4, 3,  0 },
	};

	static const FGroupEntry* FindEntry(const FString& Id)
	{
		for (const FGroupEntry& E : Entries)
		{
			if (Id.Equals(E.Id, ESearchCase::IgnoreCase))
			{
				return &E;
			}
		}
		return nullptr;
	}
}

AFrontierAtlasWorld::AFrontierAtlasWorld()
{
	PrimaryActorTick.bCanEverTick = false;

	AtlasRoot = CreateDefaultSubobject<USceneComponent>(TEXT("AtlasRoot"));
	SetRootComponent(AtlasRoot);

	VisualMesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("VisualMesh"));
	VisualMesh->SetupAttachment(AtlasRoot);
	VisualMesh->bUseAsyncCooking = false;
	VisualMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	VisualMesh->SetCastShadow(true);

	RampCollisionMesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("RampCollisionMesh"));
	RampCollisionMesh->SetupAttachment(AtlasRoot);
	RampCollisionMesh->bUseAsyncCooking = false;
	RampCollisionMesh->SetVisibility(false);
	RampCollisionMesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	RampCollisionMesh->SetCollisionResponseToAllChannels(ECR_Block);

	AtlasCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("AtlasCamera"));
	AtlasCamera->SetupAttachment(AtlasRoot);
	AtlasCamera->SetFieldOfView(72.0f);
	AtlasCamera->bConstrainAspectRatio = false;
}

FVector AFrontierAtlasWorld::GodotToUELocal(float GX, float GY, float GZ)
{
	return FVector(-GZ * 100.0f, GX * 100.0f, GY * 100.0f);
}

void AFrontierAtlasWorld::EnsureCatalogLoaded()
{
	if (bCatalogLoaded)
	{
		return;
	}
	bCatalogLoaded = true;

	const FString JsonPath = FPaths::ConvertRelativePathToFull(FPaths::ProjectContentDir() / TEXT("Frontier/Atlas/atlas.json"));
	FString JsonStr;
	if (!FFileHelper::LoadFileToString(JsonStr, *JsonPath))
	{
		UE_LOG(LogFrontier, Error, TEXT("Failed to read Atlas catalog: %s"), *JsonPath);
		return;
	}

	TArray<TSharedPtr<FJsonValue>> RootArr;
	TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(JsonStr);
	if (!FJsonSerializer::Deserialize(Reader, RootArr))
	{
		UE_LOG(LogFrontier, Error, TEXT("Failed to parse atlas.json"));
		return;
	}

	for (const TSharedPtr<FJsonValue>& Val : RootArr)
	{
		const TSharedPtr<FJsonObject> Obj = Val.IsValid() ? Val->AsObject() : nullptr;
		if (!Obj.IsValid())
		{
			continue;
		}
		FFrontierAtlasMapSpec Spec;
		Spec.Id = Obj->GetStringField(TEXT("id"));
		const FrontierAtlasCatalogDef::FGroupEntry* Meta = FrontierAtlasCatalogDef::FindEntry(Spec.Id);
		if (!Meta)
		{
			continue;
		}
		Spec.CategoryIndex = Meta->Category;
		Spec.SlotIndex = Meta->Slot;
		Spec.CategoryLabel = FrontierAtlasCatalogDef::CategoryNames[Meta->Category];
		Spec.CampaignStageIndex = Meta->CampaignStage;
		Spec.Name = Obj->HasField(TEXT("name")) ? Obj->GetStringField(TEXT("name")) : FString(Meta->ShortTitle);
		Spec.Subtitle = Obj->HasField(TEXT("subtitle")) ? Obj->GetStringField(TEXT("subtitle")) : FString();
		Spec.bHasGroundPlane = !Obj->HasField(TEXT("hasGroundPlane")) || Obj->GetBoolField(TEXT("hasGroundPlane"));
		Spec.GravityMult = Obj->HasField(TEXT("gravityMult")) ? static_cast<float>(Obj->GetNumberField(TEXT("gravityMult"))) : 1.0f;

		if (Obj->HasField(TEXT("bounds")))
		{
			const TSharedPtr<FJsonObject> B = Obj->GetObjectField(TEXT("bounds"));
			if (B.IsValid())
			{
				Spec.BoundMinX = static_cast<float>(B->GetNumberField(TEXT("minX")));
				Spec.BoundMaxX = static_cast<float>(B->GetNumberField(TEXT("maxX")));
				Spec.BoundMinZ = static_cast<float>(B->GetNumberField(TEXT("minZ")));
				Spec.BoundMaxZ = static_cast<float>(B->GetNumberField(TEXT("maxZ")));
			}
		}

		if (Obj->HasField(TEXT("playerSpawn")))
		{
			const TArray<TSharedPtr<FJsonValue>>& S = Obj->GetArrayField(TEXT("playerSpawn"));
			if (S.Num() >= 3)
			{
				Spec.SpawnGodot = FVector(
					static_cast<float>(S[0]->AsNumber()),
					static_cast<float>(S[1]->AsNumber()),
					static_cast<float>(S[2]->AsNumber()));
			}
		}

		if (Obj->HasField(TEXT("files")))
		{
			for (const TSharedPtr<FJsonValue>& F : Obj->GetArrayField(TEXT("files")))
			{
				const FString FName = F->AsString();
				if (FName.EndsWith(TEXT(".bin")) && !FName.Contains(TEXT("-plants")) && !FName.Contains(TEXT("-passing")))
				{
					Spec.BinFiles.Add(FName);
				}
			}
		}

		if (Obj->HasField(TEXT("boxes")))
		{
			for (const TSharedPtr<FJsonValue>& BVal : Obj->GetArrayField(TEXT("boxes")))
			{
				const TSharedPtr<FJsonObject> BO = BVal->AsObject();
				if (!BO.IsValid()) continue;
				FFrontierAtlasBox Box;
				Box.MinGodot = FVector(
					static_cast<float>(BO->GetNumberField(TEXT("minX"))),
					static_cast<float>(BO->GetNumberField(TEXT("minY"))),
					static_cast<float>(BO->GetNumberField(TEXT("minZ"))));
				Box.MaxGodot = FVector(
					static_cast<float>(BO->GetNumberField(TEXT("maxX"))),
					static_cast<float>(BO->GetNumberField(TEXT("maxY"))),
					static_cast<float>(BO->GetNumberField(TEXT("maxZ"))));
				Spec.Boxes.Add(Box);
			}
		}

		if (Obj->HasField(TEXT("ramps")))
		{
			for (const TSharedPtr<FJsonValue>& RVal : Obj->GetArrayField(TEXT("ramps")))
			{
				const TSharedPtr<FJsonObject> RO = RVal->AsObject();
				if (!RO.IsValid()) continue;
				FFrontierAtlasRamp Ramp;
				Ramp.MinX = static_cast<float>(RO->GetNumberField(TEXT("minX")));
				Ramp.MaxX = static_cast<float>(RO->GetNumberField(TEXT("maxX")));
				Ramp.MinZ = static_cast<float>(RO->GetNumberField(TEXT("minZ")));
				Ramp.MaxZ = static_cast<float>(RO->GetNumberField(TEXT("maxZ")));
				Ramp.bAxisX = RO->GetStringField(TEXT("axis")).Equals(TEXT("x"), ESearchCase::IgnoreCase);
				Ramp.YLow = static_cast<float>(RO->GetNumberField(TEXT("yLow")));
				Ramp.YHigh = static_cast<float>(RO->GetNumberField(TEXT("yHigh")));
				Ramp.Dir = static_cast<float>(RO->GetNumberField(TEXT("dir")));
				Spec.Ramps.Add(Ramp);
			}
		}

		MapCatalog.Add(Spec.Id, MoveTemp(Spec));
	}

	UE_LOG(LogFrontier, Log, TEXT("Loaded %d Atlas maps from %s"), MapCatalog.Num(), *JsonPath);
}

bool AFrontierAtlasWorld::LoadKgm1FileIntoSection(const FString& FileName, int32 SectionIndex, int32& OutTriangles)
{
	OutTriangles = 0;
	const TArray<uint8>* Cached = CachedBinBytes.Find(FileName);
	if (!Cached)
	{
		const FString FullPath = FPaths::ConvertRelativePathToFull(FPaths::ProjectContentDir() / TEXT("Frontier/Atlas") / FileName);
		TArray<uint8> LoadedBytes;
		if (!FFileHelper::LoadFileToArray(LoadedBytes, *FullPath))
		{
			UE_LOG(LogFrontier, Warning, TEXT("Atlas bin missing: %s"), *FullPath);
			return false;
		}
		Cached = &CachedBinBytes.Add(FileName, MoveTemp(LoadedBytes));
	}
	const TArray<uint8>& Bytes = *Cached;
	if (Bytes.Num() < 8 || FMemory::Memcmp(Bytes.GetData(), "KGM1", 4) != 0)
	{
		return false;
	}

	uint32 Count = 0;
	FMemory::Memcpy(&Count, Bytes.GetData() + 4, 4);
	if (Count == 0 || static_cast<int64>(Bytes.Num()) != 8 + static_cast<int64>(Count) * 48)
	{
		return false;
	}

	const float* PosPtr = reinterpret_cast<const float*>(Bytes.GetData() + 8);
	const float* NrmPtr = reinterpret_cast<const float*>(Bytes.GetData() + 8 + Count * 12);
	const float* UvPtr  = reinterpret_cast<const float*>(Bytes.GetData() + 8 + Count * 24);
	const float* ColPtr = reinterpret_cast<const float*>(Bytes.GetData() + 8 + Count * 32);

	TArray<FVector> Verts;
	TArray<FVector> Normals;
	TArray<FVector2D> UVs;
	TArray<FLinearColor> Colors;
	TArray<int32> Triangles;
	TArray<FProcMeshTangent> Tangents;

	Verts.SetNumUninitialized(Count);
	Normals.SetNumUninitialized(Count);
	UVs.SetNumUninitialized(Count);
	Colors.SetNumUninitialized(Count);
	Triangles.SetNumUninitialized(Count);

	for (uint32 i = 0; i < Count; ++i)
	{
		const float GX = PosPtr[i * 3 + 0];
		const float GY = PosPtr[i * 3 + 1];
		const float GZ = PosPtr[i * 3 + 2];
		Verts[i] = GodotToUELocal(GX, GY, GZ);

		const float NX = NrmPtr[i * 3 + 0];
		const float NY = NrmPtr[i * 3 + 1];
		const float NZ = NrmPtr[i * 3 + 2];
		Normals[i] = FVector(-NZ, NX, NY).GetSafeNormal();

		UVs[i] = FVector2D(UvPtr[i * 2 + 0], UvPtr[i * 2 + 1]);
		Colors[i] = FLinearColor(ColPtr[i * 4 + 0], ColPtr[i * 4 + 1], ColPtr[i * 4 + 2], ColPtr[i * 4 + 3]);
	}

	// Flip winding (i, i+2, i+1) for RH Godot -> LH Unreal handedness conversion
	for (uint32 i = 0; i + 2 < Count; i += 3)
	{
		Triangles[i + 0] = static_cast<int32>(i + 0);
		Triangles[i + 1] = static_cast<int32>(i + 2);
		Triangles[i + 2] = static_cast<int32>(i + 1);
	}

	VisualMesh->CreateMeshSection_LinearColor(SectionIndex, Verts, Triangles, Normals, UVs, Colors, Tangents, false);
	if (VertexColorMaterial)
	{
		VisualMesh->SetMaterial(SectionIndex, VertexColorMaterial);
	}

	OutTriangles = static_cast<int32>(Count / 3);
	return true;
}

void AFrontierAtlasWorld::AddBoxCollider(const FVector& MinG, const FVector& MaxG)
{
	const FVector P0 = GodotToUELocal(MinG.X, MinG.Y, MinG.Z);
	const FVector P1 = GodotToUELocal(MaxG.X, MaxG.Y, MaxG.Z);
	const FVector MinUE = P0.ComponentMin(P1);
	const FVector MaxUE = P0.ComponentMax(P1);
	const FVector Extent = (MaxUE - MinUE) * 0.5f;
	if (Extent.X < 1.0f || Extent.Y < 1.0f || Extent.Z < 1.0f)
	{
		return;
	}

	UBoxComponent* Box = NewObject<UBoxComponent>(this);
	Box->SetupAttachment(AtlasRoot);
	Box->SetBoxExtent(Extent, false);
	Box->SetRelativeLocation((MinUE + MaxUE) * 0.5f);
	Box->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	Box->SetCollisionResponseToAllChannels(ECR_Block);
	Box->SetHiddenInGame(true);
	Box->RegisterComponent();
	BoxColliders.Add(Box);
}

void AFrontierAtlasWorld::BuildColliders(const FFrontierAtlasMapSpec& Spec)
{
	for (UBoxComponent* Box : BoxColliders)
	{
		if (IsValid(Box))
		{
			Box->DestroyComponent();
		}
	}
	BoxColliders.Reset();
	RampCollisionMesh->ClearAllMeshSections();

	if (Spec.bHasGroundPlane)
	{
		AddBoxCollider(FVector(Spec.BoundMinX, -1.0f, Spec.BoundMinZ), FVector(Spec.BoundMaxX, 0.0f, Spec.BoundMaxZ));
	}
	for (const FFrontierAtlasBox& Box : Spec.Boxes)
	{
		AddBoxCollider(Box.MinGodot, Box.MaxGodot);
	}

	if (Spec.Ramps.Num() > 0)
	{
		TArray<FVector> Verts;
		TArray<int32> Tris;
		for (const FFrontierAtlasRamp& R : Spec.Ramps)
		{
			auto Corner = [&](int32 i, int32 j) -> FVector
			{
				const float X = (i == 0) ? R.MinX : R.MaxX;
				const float Z = (j == 0) ? R.MinZ : R.MaxZ;
				const int32 End = R.bAxisX ? i : j;
				const bool bHigh = (End == (R.Dir > 0.0f ? 1 : 0));
				const float Y = bHigh ? R.YHigh : R.YLow;
				return GodotToUELocal(X, Y, Z);
			};

			const int32 Base = Verts.Num();
			Verts.Add(Corner(0, 0));
			Verts.Add(Corner(1, 0));
			Verts.Add(Corner(1, 1));
			Verts.Add(Corner(0, 1));
			// Double-sided sloped deck triangles for rock-solid walking collision
			Tris.Append({ Base + 0, Base + 1, Base + 2, Base + 0, Base + 2, Base + 3 });
			Tris.Append({ Base + 0, Base + 2, Base + 1, Base + 0, Base + 3, Base + 2 });
		}
		TArray<FVector> DummyN;
		TArray<FVector2D> DummyUV;
		TArray<FColor> DummyC;
		TArray<FProcMeshTangent> DummyT;
		RampCollisionMesh->CreateMeshSection(0, Verts, Tris, DummyN, DummyUV, DummyC, DummyT, true);
	}
}

void AFrontierAtlasWorld::ClearLoadedMap()
{
	if (VisualMesh)
	{
		VisualMesh->ClearAllMeshSections();
	}
	if (RampCollisionMesh)
	{
		RampCollisionMesh->ClearAllMeshSections();
	}
	for (UBoxComponent* Box : BoxColliders)
	{
		if (IsValid(Box))
		{
			Box->DestroyComponent();
		}
	}
	BoxColliders.Reset();
	CurrentSpec = nullptr;
	LoadedTriangles = 0;
}

bool AFrontierAtlasWorld::LoadMapByCategoryAndSlot(int32 CategoryIndex, int32 SlotIndex)
{
	EnsureCatalogLoaded();
	if (!VertexColorMaterial)
	{
		VertexColorMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Frontier/Materials/M_AtlasVertexColor.M_AtlasVertexColor"));
	}

	const int32 WrappedCat = ((CategoryIndex % 5) + 5) % 5;
	TArray<const FFrontierAtlasMapSpec*> Group = GetMapsInCategory(WrappedCat);
	if (Group.Num() == 0)
	{
		return false;
	}
	const int32 WrappedSlot = ((SlotIndex % Group.Num()) + Group.Num()) % Group.Num();
	const FFrontierAtlasMapSpec* Spec = Group[WrappedSlot];
	if (!Spec)
	{
		return false;
	}

	ClearLoadedMap();
	CurrentCategory = WrappedCat;
	CurrentSlot = WrappedSlot;
	CurrentSpec = Spec;

	int32 SectionIdx = 0;
	int32 TotalTris = 0;
	for (const FString& BinName : Spec->BinFiles)
	{
		int32 Tris = 0;
		if (LoadKgm1FileIntoSection(BinName, SectionIdx, Tris))
		{
			TotalTris += Tris;
			++SectionIdx;
		}
	}
	LoadedTriangles = TotalTris;
	BuildColliders(*Spec);
	ResetOverviewCamera();

	UE_LOG(LogFrontier, Log, TEXT("Atlas loaded [%s] (%s): %d sections, %d tris, %d boxes, %d ramps"),
		*Spec->Id, *Spec->Name, SectionIdx, LoadedTriangles, Spec->Boxes.Num(), Spec->Ramps.Num());
	return true;
}

void AFrontierAtlasWorld::ResetOverviewCamera()
{
	if (!CurrentSpec || !AtlasCamera)
	{
		return;
	}

	// Exact overview offsets from native/atlas.gd lines 136-156
	float Height = 5.4f;
	float Behind = 3.2f;
	float Offset = -1.8f;
	float YawRad = 0.12f;
	float TiltRad = -0.21f;

	const FString& Id = CurrentSpec->Id;
	if (Id == TEXT("sky-islands"))            { Offset = 12.0f; Height = 9.0f;  Behind = 1.0f;   TiltRad = -0.21f; YawRad = 0.54f; }
	else if (Id == TEXT("train-heist"))       { Offset = -10.0f; Height = 6.0f;  Behind = 0.5f;   TiltRad = -0.23f; YawRad = -0.32f; }
	else if (Id == TEXT("train-foundry"))     { Offset = 9.0f;  Height = 6.0f;  Behind = 2.5f;   TiltRad = -0.21f; YawRad = 0.52f; }
	else if (Id == TEXT("citadel") || Id == TEXT("vault-throne") || Id == TEXT("monolith-protocol"))
	                                          { Height = 6.4f;  TiltRad = -0.215f; }
	else if (Id == TEXT("vertical-tower"))    { Offset = 0.0f;  Height = 37.8f; Behind = 5.5f;   TiltRad = -1.0f;  YawRad = 0.30f; }
	else if (Id == TEXT("zero-g-helix"))      { Offset = 10.0f; Height = 9.0f;  Behind = 14.0f;  TiltRad = -0.05f; YawRad = 0.72f; }
	else if (Id == TEXT("speedrun-2"))        { Offset = -9.0f; Height = 20.5f; Behind = 10.0f;  TiltRad = -0.45f; YawRad = -0.10f; }
	else if (Id == TEXT("mirror-skyline"))    { Offset = 17.0f; Height = 17.8f; Behind = -12.0f; TiltRad = -0.44f; YawRad = 0.82f; }
	else if (Id == TEXT("orbital-reactor"))   { Height = 4.0f;  TiltRad = -0.13f; }
	else if (Id == TEXT("horde-bonk"))        { Height = 5.0f;  Behind = 9.0f; }

	const FVector S = CurrentSpec->SpawnGodot;
	FlyCamLocalPos = GodotToUELocal(S.X + Offset, S.Y + Height, S.Z + Behind);
	FlyCamVelocity = FVector::ZeroVector;
	FlyCamRot = FRotator(FMath::RadiansToDegrees(TiltRad), FMath::RadiansToDegrees(-YawRad), 0.0f);
	OverviewDriftTime = 0.0f;

	AtlasCamera->SetRelativeLocation(FlyCamLocalPos);
	AtlasCamera->SetRelativeRotation(FlyCamRot);
}

void AFrontierAtlasWorld::TickOverviewDrift(float DeltaSeconds)
{
	if (!AtlasCamera || !CurrentSpec)
	{
		return;
	}
	OverviewDriftTime += FMath::Clamp(DeltaSeconds, 0.0f, 0.08f);
	const FVector RightAxis = FRotationMatrix(FlyCamRot).GetUnitAxis(EAxis::Y);
	const FVector DriftOffset = RightAxis * (FMath::Sin(OverviewDriftTime * 0.36f) * 32.0f)
		+ FVector(0.0f, 0.0f, FMath::Sin(OverviewDriftTime * 0.54f) * 10.0f);
	const FRotator DriftRot(
		FlyCamRot.Pitch + FMath::Sin(OverviewDriftTime * 0.42f) * 0.45f,
		FlyCamRot.Yaw + FMath::Sin(OverviewDriftTime * 0.36f) * 1.35f,
		0.0f);
	AtlasCamera->SetRelativeLocation(FlyCamLocalPos + DriftOffset);
	AtlasCamera->SetRelativeRotation(DriftRot);
}

void AFrontierAtlasWorld::TickFlyCamera(float DeltaSeconds, float Forward, float Right, float Up, bool bFast, float YawDeltaDeg, float PitchDeltaDeg)
{
	if (!AtlasCamera)
	{
		return;
	}

	const float Dt = FMath::Clamp(DeltaSeconds, 0.0f, 0.08f);
	FlyCamRot.Yaw = FRotator::NormalizeAxis(FlyCamRot.Yaw + YawDeltaDeg);
	FlyCamRot.Pitch = FMath::Clamp(FlyCamRot.Pitch + PitchDeltaDeg, -88.0f, 88.0f);
	FlyCamRot.Roll = 0.0f;

	const FVector Fwd = FlyCamRot.Vector();
	const FVector Rgt = FRotationMatrix(FlyCamRot).GetUnitAxis(EAxis::Y);
	FVector Move = Fwd * Forward + Rgt * Right + FVector::UpVector * Up;
	if (Move.SizeSquared() > 1.0f)
	{
		Move.Normalize();
	}

	const float SpeedCm = bFast ? 2200.0f : 800.0f; // 22 m/s sprint vs 8 m/s normal (native/atlas.gd line 234)
	const FVector TargetVel = Move * SpeedCm;
	FlyCamVelocity = FMath::VInterpTo(FlyCamVelocity, TargetVel, Dt, 10.5f);
	FlyCamLocalPos += FlyCamVelocity * Dt;

	AtlasCamera->SetRelativeLocation(FlyCamLocalPos);
	AtlasCamera->SetRelativeRotation(FlyCamRot);
}

void AFrontierAtlasWorld::SyncFlyCameraFromWorldTransform(const FVector& WorldLoc, const FRotator& WorldRot)
{
	FlyCamLocalPos = WorldLoc - GetActorLocation();
	FlyCamRot = FRotator(FRotator::NormalizeAxis(WorldRot.Pitch), FRotator::NormalizeAxis(WorldRot.Yaw), 0.0f);
	if (AtlasCamera)
	{
		AtlasCamera->SetRelativeLocation(FlyCamLocalPos);
		AtlasCamera->SetRelativeRotation(FlyCamRot);
	}
}

FVector AFrontierAtlasWorld::GetCurrentSpawnWorld() const
{
	if (!CurrentSpec)
	{
		return GetActorLocation() + FVector(0.0f, 0.0f, 200.0f);
	}
	return GetActorLocation() + GodotToUELocal(CurrentSpec->SpawnGodot.X, CurrentSpec->SpawnGodot.Y + 0.25f, CurrentSpec->SpawnGodot.Z);
}

float AFrontierAtlasWorld::GetCurrentGravityMult() const
{
	return CurrentSpec ? CurrentSpec->GravityMult : 1.0f;
}

FString AFrontierAtlasWorld::GetCategoryName(int32 CatIdx) const
{
	return FrontierAtlasCatalogDef::CategoryNames[FMath::Clamp(CatIdx, 0, 4)];
}

TArray<const FFrontierAtlasMapSpec*> AFrontierAtlasWorld::GetMapsInCategory(int32 CatIdx) const
{
	TArray<const FFrontierAtlasMapSpec*> Out;
	for (const FrontierAtlasCatalogDef::FGroupEntry& E : FrontierAtlasCatalogDef::Entries)
	{
		if (E.Category == CatIdx)
		{
			if (const FFrontierAtlasMapSpec* Found = MapCatalog.Find(E.Id))
			{
				Out.Add(Found);
			}
		}
	}
	return Out;
}
