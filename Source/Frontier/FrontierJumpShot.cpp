#include "FrontierJumpShot.h"

#include "Frontier.h"
#include "Camera/CameraComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "ProceduralMeshComponent.h"
#include "Serialization/MemoryReader.h"
#include "UObject/ConstructorHelpers.h"

AFrontierJumpShot::AFrontierJumpShot()
{
	PrimaryActorTick.bCanEverTick = false;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("FootAnchor")));
	Body = CreateDefaultSubobject<UPoseableMeshComponent>(TEXT("JiahaoShotBody"));
	Body->SetupAttachment(RootComponent);
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Body->SetBoundsScale(2.f);
	Body->SetCastShadow(true);
	static ConstructorHelpers::FObjectFinder<USkeletalMesh> Mesh(
		TEXT("/Game/Frontier/Models/Jiahao/jiahao/SkeletalMeshes/jiahao.jiahao"));
	if (Mesh.Succeeded()) Body->SetSkinnedAssetAndUpdate(Mesh.Object);

	Bottle = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("SarsaparillaBottle"));
	Bottle->SetupAttachment(RootComponent);
	Bottle->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Bottle->SetCanEverAffectNavigation(false);
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Paint(
		TEXT("/Game/Frontier/Materials/M_AtlasVertexColor.M_AtlasVertexColor"));
	if (Paint.Succeeded()) Bottle->SetMaterial(0, Paint.Object);

	View = CreateDefaultSubobject<UCameraComponent>(TEXT("ShotCamera"));
	View->SetupAttachment(RootComponent);
	View->SetFieldOfView(79.f);
	View->bConstrainAspectRatio = false;
	View->bOverrideAspectRatioAxisConstraint = true;
	View->SetAspectRatioAxisConstraint(AspectRatio_MaintainYFOV);
	Fill = CreateDefaultSubobject<UPointLightComponent>(TEXT("WarmFill"));
	Fill->SetupAttachment(RootComponent);
	Fill->SetRelativeLocation(FVector(-140, 157, 192));
	Fill->SetIntensityUnits(ELightUnits::Candelas);
	Fill->SetIntensity(23.f);
	Fill->SetLightColor(FLinearColor::FromSRGBColor(FColor(255,229,195)));
	Fill->SetAttenuationRadius(380.f);
	Fill->SetCastShadows(false);
	Stop();
}

bool AFrontierJumpShot::ReadClip()
{
	TArray<uint8> Bytes;
	const FString Path = FPaths::ProjectContentDir() / TEXT("Frontier/Emotes/JiahaoShot.bin");
	if (!Body->GetSkinnedAsset() || !FFileHelper::LoadFileToArray(Bytes, *Path) ||
		Bytes.Num() != 16 + 32 * (Tracks-1) + Frames * Tracks * 28 ||
		FMemory::Memcmp(Bytes.GetData(), "JHS1", 4) != 0) return false;
	FMemoryReader Stream(Bytes);
	Stream.Seek(4);
	int32 Count, Channels, Hertz;
	Stream << Count << Channels << Hertz;
	if (Count != Frames || Channels != Tracks-1 || Hertz != Rate) return false;

	// PoseableMesh expects parents to be updated first. Imported meshes may have
	// an extra root and a different bone order from the source GLB.
	const FReferenceSkeleton& Ref = Body->GetSkinnedAsset()->GetRefSkeleton();
	TArray<FTransform> Rest = Ref.GetRefBonePose();
	for (int32 I = 0; I < Rest.Num(); ++I)
	{
		const int32 Parent = Ref.GetParentIndex(I);
		if (Parent != INDEX_NONE) Rest[I] *= Rest[Parent];
	}
	Bones.Reset();
	TArray<FTransform> Bind;
	Order.Reset();
	for (int32 I = 0; I < Channels; ++I)
	{
		ANSICHAR Label[33] = {};
		Stream.Serialize(Label, 32);
		const FName Bone(ANSI_TO_TCHAR(Label));
		const int32 Index = Ref.FindBoneIndex(Bone);
		if (Index == INDEX_NONE || Bones.Contains(Bone))
		{
			UE_LOG(LogFrontier, Error, TEXT("Invalid jump shot bone %s"), *Bone.ToString());
			return false;
		}
		Bones.Add(Bone);
		Bind.Add(Rest[Index]);
		Order.Add(I);
	}
	Order.Sort([&](int32 A, int32 B){ return Ref.FindBoneIndex(Bones[A]) < Ref.FindBoneIndex(Bones[B]); });
	Keys.Reset(Count*Tracks);
	for (int32 I = 0; I < Count*Tracks; ++I)
	{
		float P[7];
		Stream.Serialize(P, sizeof(P));
		const FQuat Q(P[3], P[4], P[5], P[6]);
		const FVector V(P[0], P[1], P[2]);
		if (!Q.IsNormalized() || V.ContainsNaN()) return false;
		const FTransform Delta(Q, V);
		const int32 Track = I % Tracks;
		// Apply the sampled skin transform to the imported component-space bind.
		// Resolve before blending to avoid interpolating around the world origin.
		Keys.Add(Track == Channels ? Delta : Bind[Track] * Delta);
	}
	return !Stream.IsError();
}

bool AFrontierJumpShot::CreateBottle()
{
	TArray<uint8> Bytes;
	const FString Path = FPaths::ProjectContentDir() / TEXT("Frontier/Emotes/JiahaoBottle.bin");
	if (!FFileHelper::LoadFileToArray(Bytes, *Path) || Bytes.Num() < 12 ||
		FMemory::Memcmp(Bytes.GetData(), "JHB1", 4) != 0) return false;
	FMemoryReader Stream(Bytes);
	Stream.Seek(4);
	int32 Count, Indices;
	Stream << Count << Indices;
	if (Count <= 0 || Indices <= 0 || Indices%3 || Bytes.Num() != 12 + 36LL*Count + 4LL*Indices) return false;
	TArray<FVector> Positions, Normals;
	TArray<FLinearColor> Colors;
	TArray<FVector2D> UVs;
	TArray<FProcMeshTangent> Tangents;
	TArray<int32> Triangles;
	for (int32 I = 0; I < Count; ++I)
	{
		float P[9];
		Stream.Serialize(P, sizeof(P));
		Positions.Emplace(P[0], P[1], P[2]);
		Normals.Emplace(P[3], P[4], P[5]);
		Colors.Emplace(P[6], P[7], P[8], 1.f);
	}
	Triangles.SetNumUninitialized(Indices);
	Stream.Serialize(Triangles.GetData(), Indices*4);
	for (int32 Index : Triangles) if (!Positions.IsValidIndex(Index)) return false;
	Bottle->CreateMeshSection_LinearColor(0, Positions, Triangles, Normals, UVs, Colors, Tangents, false);
	return true;
}

bool AFrontierJumpShot::Start(const FVector& Floor, double FacingYaw)
{
	if (Keys.IsEmpty())
	{
		if (!ReadClip() || !CreateBottle())
		{
			Keys.Reset();
			UE_LOG(LogFrontier, Error, TEXT("Cannot prepare Jiahao jump shot assets"));
			return false;
		}
		// Match the light outfit used when baking the action.
		for (int32 I = 0; I < Body->GetNumMaterials(); ++I)
		{
			if (const UMaterialInterface* M = Body->GetMaterial(I))
			{
				if (M->GetName().Contains(TEXT("Jiahao___saddlery")) || M->GetName().Contains(TEXT("Slung_Frontier")))
					Body->ShowMaterialSection(I, I, false, 0);
			}
		}
	}
	if (!IsPlaying())
	{
		SetActorLocationAndRotation(Floor, FRotator(0, FacingYaw-90., 0));
		Orbit = 49.f;
		Elevation = -3.8f;
		// Keep the full arc in frame as the bottle approaches the near side.
		Distance = 374.f;
		FrameCamera(true);
	}
	Elapsed = 0.f;
	SetActorHiddenInGame(false);
	Fill->SetVisibility(true);
	Pose(Elapsed);
	return true;
}

void AFrontierJumpShot::Pose(float Time)
{
	const float Sample = FMath::Clamp(Time*Rate, 0.f, float(Frames-1));
	const int32 Frame = FMath::Min(Frames-2, FMath::FloorToInt(Sample));
	auto SampleTrack = [&](int32 Track)
	{
		const int32 Index = Frame*Tracks + Track;
		FTransform Transform;
		Transform.Blend(Keys[Index], Keys[Index+Tracks], Sample-Frame);
		return Transform;
	};
	for (int32 I : Order)
		Body->SetBoneTransformByName(Bones[I], SampleTrack(I), EBoneSpaces::ComponentSpace);
	Bottle->SetRelativeTransform(SampleTrack(Tracks-1));
}

void AFrontierJumpShot::FrameCamera(bool bFindClearAngle)
{
	const FVector Target = GetActorLocation() + FVector(0,0,134);
	FCollisionQueryParams Trace(SCENE_QUERY_STAT(JiahaoCamera), false, this);
	Trace.AddIgnoredActor(GetOwner());
	auto CameraOffset = [&](float Angle)
	{
		const FVector Dir = FRotator(Elevation, GetActorRotation().Yaw + 90.0 + Angle, 0).Vector();
		FHitResult Hit;
		if (GetWorld()->SweepSingleByChannel(Hit, Target, Target + Dir*Distance, FQuat::Identity,
			ECC_Camera, FCollisionShape::MakeSphere(9.f), Trace))
			return Dir * FMath::Max(24.f, Hit.Distance - 5.f);
		return Dir * Distance;
	};
	FVector Offset = CameraOffset(Orbit);
	if (bFindClearAngle && Offset.Size() < Distance - 1)
	{
		const float StartAngle = Orbit;
		for (float Step : {30.f, -30.f, 65.f, -65.f, 110.f, -110.f, 180.f})
		{
			const FVector Alternative = CameraOffset(StartAngle + Step);
			if (Alternative.SizeSquared() > Offset.SizeSquared())
			{
				Offset = Alternative;
				Orbit = StartAngle + Step;
			}
			if (Offset.Size() >= Distance - 1) break;
		}
	}
	View->SetWorldLocationAndRotation(Target+Offset, (-Offset).Rotation());
}

bool AFrontierJumpShot::Advance(float DeltaTime, float MouseX, float MouseY)
{
	if (!FMath::IsNearlyZero(MouseX) || !FMath::IsNearlyZero(MouseY))
	{
		Orbit -= .24f * MouseX;
		Elevation = FMath::Clamp(Elevation - .18f * MouseY, -10.f, 68.f);
		FrameCamera(false);
	}
	Elapsed = FMath::Min(float(Duration), Elapsed + DeltaTime);
	Pose(Elapsed);
	return Elapsed >= Duration;
}

void AFrontierJumpShot::Zoom(float Direction)
{
	Distance = FMath::Clamp(Distance + Direction * 24.f, 155.f, 570.f);
	FrameCamera(false);
}

void AFrontierJumpShot::Stop()
{
	SetActorHiddenInGame(true);
	if (Fill) Fill->SetVisibility(false);
}
