#include "FrontierCombatVfx.h"

#include "Components/PointLightComponent.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"

AFrontierCombatVfx::AFrontierCombatVfx()
{
	PrimaryActorTick.bCanEverTick = true;

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	MeshComp = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("VfxMesh"));
	MeshComp->SetupAttachment(Root);
	MeshComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	MeshComp->SetCastShadow(false);
	MeshComp->SetCanEverAffectNavigation(false);

	FlashLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("FlashLight"));
	FlashLight->SetupAttachment(Root);
	FlashLight->SetIntensityUnits(ELightUnits::Candelas);
	FlashLight->SetIntensity(0.0f);
	FlashLight->SetCastShadows(false);
	FlashLight->SetVisibility(false);
}

UMaterialInterface* AFrontierCombatVfx::ResolveVfxMaterial()
{
	static TWeakObjectPtr<UMaterialInterface> CachedMat;
	if (CachedMat.IsValid())
	{
		return CachedMat.Get();
	}
	UMaterialInterface* Mat = LoadObject<UMaterialInterface>(
		nullptr, TEXT("/Game/Frontier/Materials/M_FrontierVfxEmissive.M_FrontierVfxEmissive"));
	if (!Mat)
	{
		Mat = LoadObject<UMaterialInterface>(
			nullptr, TEXT("/Game/Frontier/Materials/M_AtlasVertexColor.M_AtlasVertexColor"));
	}
	CachedMat = Mat;
	return Mat;
}

void AFrontierCombatVfx::BuildBeamMesh(const FVector& LocalEnd, float RadiusCm, const FLinearColor& Color)
{
	const float Len = LocalEnd.Size();
	if (Len < 1.0f)
	{
		return;
	}
	const FVector Fwd = LocalEnd / Len;
	FVector Right = FVector::CrossProduct(FVector::UpVector, Fwd);
	if (Right.SizeSquared() < 0.01f)
	{
		Right = FVector::CrossProduct(FVector::ForwardVector, Fwd);
	}
	Right.Normalize();
	const FVector Up = FVector::CrossProduct(Fwd, Right).GetSafeNormal();

	const FVector Offsets[4] = {
		Right * RadiusCm,
		Up * RadiusCm,
		-Right * RadiusCm,
		-Up * RadiusCm
	};

	TArray<FVector> Verts;
	TArray<int32> Tris;
	TArray<FVector> Normals;
	TArray<FVector2D> UVs;
	TArray<FLinearColor> Colors;
	TArray<FProcMeshTangent> Tangents;

	const FLinearColor TailColor(Color.R * 0.45f, Color.G * 0.45f, Color.B * 0.45f, 1.0f);
	for (int32 i = 0; i < 4; ++i)
	{
		Verts.Add(Offsets[i] * 0.25f);
		Normals.Add(Offsets[i].GetSafeNormal());
		Colors.Add(TailColor);
	}
	for (int32 i = 0; i < 4; ++i)
	{
		Verts.Add(LocalEnd + Offsets[i]);
		Normals.Add(Offsets[i].GetSafeNormal());
		Colors.Add(Color);
	}
	for (int32 i = 0; i < 4; ++i)
	{
		const int32 Next = (i + 1) % 4;
		Tris.Add(i);
		Tris.Add(Next);
		Tris.Add(4 + Next);
		Tris.Add(i);
		Tris.Add(4 + Next);
		Tris.Add(4 + i);
	}

	MeshComp->CreateMeshSection_LinearColor(0, Verts, Tris, Normals, UVs, Colors, Tangents, false);
	if (UMaterialInterface* Mat = ResolveVfxMaterial())
	{
		MeshComp->SetMaterial(0, Mat);
	}
}

void AFrontierCombatVfx::BuildOctaSphereMesh(float RadiusCm, const FLinearColor& Color)
{
	// Additive translucent energy blast: subtle glowing inner shell + bright equatorial shockwave ring + starburst spikes
	TArray<FVector> Verts;
	TArray<int32> Tris;
	TArray<FVector> Normals;
	TArray<FVector2D> UVs;
	TArray<FLinearColor> Colors;
	TArray<FProcMeshTangent> Tangents;

	// 1. Soft translucent inner fireball shell (low additive weight so it glows without solid-color washout)
	constexpr int32 Rings = 6;
	constexpr int32 Segs = 14;
	const FLinearColor ShellCol(Color.R * 0.36f, Color.G * 0.36f, Color.B * 0.36f, 1.0f);
	for (int32 r = 0; r <= Rings; ++r)
	{
		const float Phi = PI * static_cast<float>(r) / static_cast<float>(Rings);
		const float SinPhi = FMath::Sin(Phi);
		const float CosPhi = FMath::Cos(Phi);
		for (int32 s = 0; s <= Segs; ++s)
		{
			const float Theta = 2.0f * PI * static_cast<float>(s) / static_cast<float>(Segs);
			const FVector Dir(SinPhi * FMath::Cos(Theta), SinPhi * FMath::Sin(Theta), CosPhi);
			Verts.Add(Dir * (RadiusCm * 0.78f));
			Normals.Add(Dir);
			const float Hot = 0.65f + 0.35f * FMath::Abs(CosPhi);
			Colors.Add(FLinearColor(ShellCol.R * Hot, ShellCol.G * Hot, ShellCol.B * Hot, 1.0f));
		}
	}
	const int32 Row = Segs + 1;
	for (int32 r = 0; r < Rings; ++r)
	{
		for (int32 s = 0; s < Segs; ++s)
		{
			const int32 A = r * Row + s;
			const int32 B = A + 1;
			const int32 C = (r + 1) * Row + s;
			const int32 D = C + 1;
			Tris.Add(A); Tris.Add(C); Tris.Add(B);
			Tris.Add(B); Tris.Add(C); Tris.Add(D);
		}
	}

	// 2. Bright expanding equatorial shockwave ring
	const int32 RingBase = Verts.Num();
	constexpr int32 RingSegs = 20;
	const float InnerR = RadiusCm * 0.96f;
	const float OuterR = RadiusCm * 1.42f;
	const FLinearColor RingHot(Color.R * 1.15f, Color.G * 0.88f, Color.B * 0.45f, 1.0f);
	const FLinearColor RingEdge(Color.R * 0.15f, Color.G * 0.10f, Color.B * 0.04f, 1.0f);
	for (int32 s = 0; s <= RingSegs; ++s)
	{
		const float Theta = 2.0f * PI * static_cast<float>(s) / static_cast<float>(RingSegs);
		const FVector Radial(FMath::Cos(Theta), FMath::Sin(Theta), 0.0f);
		Verts.Add(Radial * InnerR);
		Normals.Add(FVector::UpVector);
		Colors.Add(RingHot);
		Verts.Add(Radial * OuterR);
		Normals.Add(FVector::UpVector);
		Colors.Add(RingEdge);
	}
	for (int32 s = 0; s < RingSegs; ++s)
	{
		const int32 A = RingBase + s * 2;
		const int32 B = A + 1;
		const int32 C = A + 2;
		const int32 D = A + 3;
		Tris.Add(A); Tris.Add(B); Tris.Add(C);
		Tris.Add(B); Tris.Add(D); Tris.Add(C);
	}

	MeshComp->CreateMeshSection_LinearColor(0, Verts, Tris, Normals, UVs, Colors, Tangents, false);
	if (UMaterialInterface* Mat = ResolveVfxMaterial())
	{
		MeshComp->SetMaterial(0, Mat);
	}
}

void AFrontierCombatVfx::BuildStarBurstMesh(float ScaleCm, const FLinearColor& Color)
{
	TArray<FVector> Verts;
	TArray<int32> Tris;
	TArray<FVector> Normals;
	TArray<FVector2D> UVs;
	TArray<FLinearColor> Colors;
	TArray<FProcMeshTangent> Tangents;

	const FVector Axes[3] = { FVector(1,0,0), FVector(0,1,0), FVector(0,0,1) };
	const float Thick = ScaleCm * 0.16f;
	for (int32 a = 0; a < 3; ++a)
	{
		const FVector Dir = Axes[a];
		const FVector U = Axes[(a + 1) % 3] * Thick;
		const FVector V = Axes[(a + 2) % 3] * Thick;
		const int32 Base = Verts.Num();
		Verts.Add(Dir * ScaleCm);
		Verts.Add(-Dir * ScaleCm);
		Verts.Add(U);
		Verts.Add(V);
		Verts.Add(-U);
		Verts.Add(-V);
		for (int32 k = 0; k < 6; ++k)
		{
			Normals.Add(Verts[Base + k].GetSafeNormal());
			Colors.Add(Color);
		}
		for (int32 k = 0; k < 4; ++k)
		{
			const int32 C1 = Base + 2 + k;
			const int32 C2 = Base + 2 + ((k + 1) % 4);
			Tris.Add(Base + 0); Tris.Add(C1); Tris.Add(C2);
			Tris.Add(Base + 1); Tris.Add(C2); Tris.Add(C1);
		}
	}

	MeshComp->CreateMeshSection_LinearColor(0, Verts, Tris, Normals, UVs, Colors, Tangents, false);
	if (UMaterialInterface* Mat = ResolveVfxMaterial())
	{
		MeshComp->SetMaterial(0, Mat);
	}
}

void AFrontierCombatVfx::BuildShellCasingMesh(const FLinearColor& Color)
{
	TArray<FVector> Verts;
	TArray<int32> Tris;
	TArray<FVector> Normals;
	TArray<FVector2D> UVs;
	TArray<FLinearColor> Colors;
	TArray<FProcMeshTangent> Tangents;

	constexpr int32 Sides = 6;
	constexpr float HalfLen = 2.8f;
	constexpr float Radius = 0.85f;
	const FLinearColor RimCol(Color.R * 0.65f, Color.G * 0.58f, Color.B * 0.35f, 1.0f);

	for (int32 i = 0; i <= Sides; ++i)
	{
		const float Ang = 2.0f * PI * static_cast<float>(i) / static_cast<float>(Sides);
		const FVector Radial(0.0f, FMath::Cos(Ang), FMath::Sin(Ang));
		Verts.Add(FVector(-HalfLen, Radial.Y * Radius, Radial.Z * Radius));
		Normals.Add(Radial);
		Colors.Add(RimCol);

		Verts.Add(FVector(HalfLen, Radial.Y * Radius * 0.88f, Radial.Z * Radius * 0.88f));
		Normals.Add(Radial);
		Colors.Add(Color);
	}
	for (int32 i = 0; i < Sides; ++i)
	{
		const int32 A = i * 2;
		const int32 B = A + 1;
		const int32 C = A + 2;
		const int32 D = A + 3;
		Tris.Add(A); Tris.Add(C); Tris.Add(B);
		Tris.Add(B); Tris.Add(C); Tris.Add(D);
	}

	MeshComp->CreateMeshSection_LinearColor(0, Verts, Tris, Normals, UVs, Colors, Tangents, false);
	if (UMaterialInterface* Mat = ResolveVfxMaterial())
	{
		MeshComp->SetMaterial(0, Mat);
	}
}

void AFrontierCombatVfx::BuildRingMesh(float BaseRadiusCm, const FLinearColor& Color)
{
	TArray<FVector> Verts;
	TArray<int32> Tris;
	TArray<FVector> Normals;
	TArray<FVector2D> UVs;
	TArray<FLinearColor> Colors;
	TArray<FProcMeshTangent> Tangents;

	constexpr int32 Segs = 28;
	const float InnerR = BaseRadiusCm * 0.90f;
	const float OuterR = BaseRadiusCm * 1.05f;
	const FLinearColor CoreCol(Color.R * 0.40f, Color.G * 0.36f, Color.B * 0.24f, 1.0f);
	const FLinearColor OuterCol(Color.R * 0.04f, Color.G * 0.03f, Color.B * 0.02f, 1.0f);

	for (int32 s = 0; s <= Segs; ++s)
	{
		const float Theta = 2.0f * PI * static_cast<float>(s) / static_cast<float>(Segs);
		const FVector Radial(FMath::Cos(Theta), FMath::Sin(Theta), 0.0f);
		Verts.Add(Radial * InnerR);
		Normals.Add(FVector::UpVector);
		Colors.Add(CoreCol);

		Verts.Add(Radial * OuterR);
		Normals.Add(FVector::UpVector);
		Colors.Add(OuterCol);
	}
	for (int32 s = 0; s < Segs; ++s)
	{
		const int32 A = s * 2;
		const int32 B = A + 1;
		const int32 C = A + 2;
		const int32 D = A + 3;
		// Double-sided flat ring so visible from above or below
		Tris.Add(A); Tris.Add(B); Tris.Add(C);
		Tris.Add(B); Tris.Add(D); Tris.Add(C);
		Tris.Add(A); Tris.Add(C); Tris.Add(B);
		Tris.Add(B); Tris.Add(C); Tris.Add(D);
	}

	MeshComp->CreateMeshSection_LinearColor(0, Verts, Tris, Normals, UVs, Colors, Tangents, false);
	if (UMaterialInterface* Mat = ResolveVfxMaterial())
	{
		MeshComp->SetMaterial(0, Mat);
	}
}

AFrontierCombatVfx* AFrontierCombatVfx::SpawnTracer(
	UWorld* World,
	const FVector& StartWorld,
	const FVector& EndWorld,
	const FLinearColor& Color,
	float RadiusCm,
	float LifeSec)
{
	if (!World)
	{
		return nullptr;
	}
	FActorSpawnParameters Params;
	Params.ObjectFlags |= RF_Transient;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	AFrontierCombatVfx* Vfx = World->SpawnActor<AFrontierCombatVfx>(StartWorld, FRotator::ZeroRotator, Params);
	if (!Vfx)
	{
		return nullptr;
	}
	Vfx->Style = EFrontierVfxStyle::TracerBeam;
	Vfx->MaxLifeSec = FMath::Max(0.05f, LifeSec);
	Vfx->BuildBeamMesh(EndWorld - StartWorld, RadiusCm, Color);
	return Vfx;
}

AFrontierCombatVfx* AFrontierCombatVfx::SpawnExplosion(
	UWorld* World,
	const FVector& CenterWorld,
	float MaxRadiusCm,
	const FLinearColor& Color,
	float LifeSec)
{
	if (!World)
	{
		return nullptr;
	}
	FActorSpawnParameters Params;
	Params.ObjectFlags |= RF_Transient;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	AFrontierCombatVfx* Vfx = World->SpawnActor<AFrontierCombatVfx>(CenterWorld, FRotator::ZeroRotator, Params);
	if (!Vfx)
	{
		return nullptr;
	}
	Vfx->Style = EFrontierVfxStyle::ExplosionSphere;
	Vfx->MaxLifeSec = FMath::Max(0.12f, LifeSec);
	Vfx->TargetScale = FMath::Clamp(MaxRadiusCm / 100.0f, 1.0f, 6.0f);
	Vfx->BuildOctaSphereMesh(75.0f, Color);
	Vfx->SetActorScale3D(FVector(0.25f));
	if (Vfx->FlashLight)
	{
		Vfx->BaseLightIntensity = 240.0f;
		Vfx->FlashLight->SetLightColor(Color);
		Vfx->FlashLight->SetSourceRadius(75.0f);
		Vfx->FlashLight->SetAttenuationRadius(FMath::Max(650.0f, MaxRadiusCm * 2.0f));
		Vfx->FlashLight->SetIntensity(Vfx->BaseLightIntensity);
		Vfx->FlashLight->SetVisibility(true);
	}
	return Vfx;
}

AFrontierCombatVfx* AFrontierCombatVfx::SpawnImpactSpark(
	UWorld* World,
	const FVector& CenterWorld,
	const FLinearColor& Color,
	float ScaleCm,
	float LifeSec)
{
	if (!World)
	{
		return nullptr;
	}
	FActorSpawnParameters Params;
	Params.ObjectFlags |= RF_Transient;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	AFrontierCombatVfx* Vfx = World->SpawnActor<AFrontierCombatVfx>(CenterWorld, FRotator::ZeroRotator, Params);
	if (!Vfx)
	{
		return nullptr;
	}
	Vfx->Style = EFrontierVfxStyle::ImpactStar;
	Vfx->MaxLifeSec = FMath::Max(0.08f, LifeSec);
	Vfx->BuildStarBurstMesh(ScaleCm, Color);
	if (Vfx->FlashLight)
	{
		Vfx->BaseLightIntensity = 24.0f;
		Vfx->FlashLight->SetLightColor(Color);
		Vfx->FlashLight->SetSourceRadius(25.0f);
		Vfx->FlashLight->SetAttenuationRadius(220.0f);
		Vfx->FlashLight->SetIntensity(Vfx->BaseLightIntensity);
		Vfx->FlashLight->SetVisibility(true);
	}
	return Vfx;
}

AFrontierCombatVfx* AFrontierCombatVfx::SpawnShellEject(
	UWorld* World,
	const FVector& SpawnWorld,
	const FVector& InitialVelocityCmPerSec,
	const FLinearColor& Color,
	float LifeSec)
{
	if (!World)
	{
		return nullptr;
	}
	FActorSpawnParameters Params;
	Params.ObjectFlags |= RF_Transient;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	AFrontierCombatVfx* Vfx = World->SpawnActor<AFrontierCombatVfx>(SpawnWorld, FRotator::ZeroRotator, Params);
	if (!Vfx)
	{
		return nullptr;
	}
	Vfx->Style = EFrontierVfxStyle::ShellCasing;
	Vfx->MaxLifeSec = FMath::Max(0.15f, LifeSec);
	Vfx->BallisticVelocity = InitialVelocityCmPerSec;
	Vfx->BuildShellCasingMesh(Color);
	return Vfx;
}

AFrontierCombatVfx* AFrontierCombatVfx::SpawnShockwaveRing(
	UWorld* World,
	const FVector& CenterWorld,
	float MaxRadiusCm,
	const FLinearColor& Color,
	float LifeSec)
{
	if (!World)
	{
		return nullptr;
	}
	FActorSpawnParameters Params;
	Params.ObjectFlags |= RF_Transient;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	AFrontierCombatVfx* Vfx = World->SpawnActor<AFrontierCombatVfx>(CenterWorld, FRotator::ZeroRotator, Params);
	if (!Vfx)
	{
		return nullptr;
	}
	Vfx->Style = EFrontierVfxStyle::ShockwaveRing;
	Vfx->MaxLifeSec = FMath::Max(0.14f, LifeSec);
	Vfx->TargetScale = FMath::Clamp(MaxRadiusCm / 80.0f, 0.75f, 8.0f);
	Vfx->BuildRingMesh(80.0f, Color);
	Vfx->SetActorScale3D(FVector(0.22f, 0.22f, 1.0f));
	if (Vfx->FlashLight)
	{
		Vfx->BaseLightIntensity = 18.0f;
		Vfx->FlashLight->SetLightColor(Color);
		Vfx->FlashLight->SetSourceRadius(45.0f);
		Vfx->FlashLight->SetAttenuationRadius(FMath::Max(280.0f, MaxRadiusCm * 1.5f));
		Vfx->FlashLight->SetIntensity(Vfx->BaseLightIntensity);
		Vfx->FlashLight->SetVisibility(true);
	}
	return Vfx;
}

void AFrontierCombatVfx::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	ElapsedSec += DeltaSeconds;
	if (ElapsedSec >= MaxLifeSec)
	{
		Destroy();
		return;
	}

	const float U = FMath::Clamp(ElapsedSec / MaxLifeSec, 0.0f, 1.0f);
	if (Style == EFrontierVfxStyle::TracerBeam)
	{
		// Keep length, thin out quickly as beam fades
		const float Fade = 1.0f - U;
		if (MeshComp)
		{
			MeshComp->SetRelativeScale3D(FVector(1.0f, 1.0f, 1.0f));
			if (Fade < 0.15f)
			{
				MeshComp->SetVisibility(false);
			}
		}
	}
	else if (Style == EFrontierVfxStyle::ExplosionSphere)
	{
		const float Expand = FMath::InterpEaseOut(0.25f, TargetScale, U, 2.2f);
		const float Collapse = (U > 0.72f) ? (1.0f - (U - 0.72f) / 0.28f) : 1.0f;
		SetActorScale3D(FVector(Expand * FMath::Max(0.05f, Collapse)));
		AddActorLocalRotation(FRotator(DeltaSeconds * 95.0f, DeltaSeconds * 160.0f, 0.0f));
	}
	else if (Style == EFrontierVfxStyle::ImpactStar)
	{
		const float Pop = FMath::Sin(PI * U);
		SetActorScale3D(FVector(0.35f + 1.15f * Pop));
		AddActorLocalRotation(FRotator(DeltaSeconds * 240.0f, DeltaSeconds * 320.0f, 0.0f));
	}
	else if (Style == EFrontierVfxStyle::ShellCasing)
	{
		BallisticVelocity.Z -= 980.0f * DeltaSeconds;
		SetActorLocation(GetActorLocation() + BallisticVelocity * DeltaSeconds);
		AddActorLocalRotation(FRotator(DeltaSeconds * 960.0f, DeltaSeconds * 540.0f, DeltaSeconds * 720.0f));
		const float Shrink = (U > 0.72f) ? FMath::Clamp(1.0f - (U - 0.72f) / 0.28f, 0.05f, 1.0f) : 1.0f;
		SetActorScale3D(FVector(Shrink));
	}
	else if (Style == EFrontierVfxStyle::ShockwaveRing)
	{
		const float Expand = FMath::InterpEaseOut(0.22f, TargetScale, U, 2.4f);
		const float FadeZ = (U > 0.78f) ? FMath::Clamp(1.0f - (U - 0.78f) / 0.22f, 0.05f, 1.0f) : 1.0f;
		SetActorScale3D(FVector(Expand, Expand, FadeZ));
		AddActorLocalRotation(FRotator(0.0f, DeltaSeconds * 140.0f, 0.0f));
	}

	if (FlashLight && BaseLightIntensity > 0.0f)
	{
		FlashLight->SetIntensity(BaseLightIntensity * FMath::Square(1.0f - U));
	}
}
