#include "FrontierInteractableActor.h"
#include "Frontier.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"

AFrontierInteractableActor::AFrontierInteractableActor()
{
	PrimaryActorTick.bCanEverTick = false;

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	PropMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PropMesh"));
	PropMesh->SetupAttachment(Root);
	PropMesh->SetCastShadow(true);

	PopVisualMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PopVisualMesh"));
	PopVisualMesh->SetupAttachment(Root);
	PopVisualMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	PopVisualMesh->SetCastShadow(false);
	PopVisualMesh->SetVisibility(false);
}

const TCHAR* AFrontierInteractableActor::GetAssetPathForKind(EFrontierPropKind Kind)
{
	switch (Kind)
	{
	case EFrontierPropKind::JumpPad:
		return TEXT("/Game/Frontier/Models/Props/jump_pad/StaticMeshes/jump_pad.jump_pad");
	case EFrontierPropKind::LootChest:
		return TEXT("/Game/Frontier/Models/Props/loot_chest/StaticMeshes/loot_chest.loot_chest");
	case EFrontierPropKind::SupplyCrate:
		return TEXT("/Game/Frontier/Models/Props/supply_crate/StaticMeshes/supply_crate.supply_crate");
	case EFrontierPropKind::SlotMachine:
		return TEXT("/Game/Frontier/Models/Props/slot_machine/StaticMeshes/slot_machine.slot_machine");
	case EFrontierPropKind::UpgradeForge:
		return TEXT("/Game/Frontier/Models/Props/upgrade_forge/StaticMeshes/upgrade_forge.upgrade_forge");
	case EFrontierPropKind::ShrineBlood:
		return TEXT("/Game/Frontier/Models/Props/shrine_blood/StaticMeshes/shrine_blood.shrine_blood");
	case EFrontierPropKind::ShrineMountain:
		return TEXT("/Game/Frontier/Models/Props/shrine_mountain/StaticMeshes/shrine_mountain.shrine_mountain");
	case EFrontierPropKind::GrappleAnchor:
		return TEXT("/Game/Frontier/Models/Props/grapple_anchor/StaticMeshes/grapple_anchor.grapple_anchor");
	case EFrontierPropKind::VaultPortal:
		return TEXT("/Game/Frontier/Models/Props/vault_portal/StaticMeshes/vault_portal.vault_portal");
	default:
		return TEXT("/Game/Frontier/Models/Props/loot_chest/StaticMeshes/loot_chest.loot_chest");
	}
}

void AFrontierInteractableActor::InitializeProp(
	EFrontierPropKind InKind,
	const FString& InDisplayName,
	const FString& InPromptVerb,
	const FVector& DesiredLocation,
	const FRotator& DesiredRotation,
	float InScale,
	bool bSnapToFloor)
{
	PropKind = InKind;
	DisplayName = InDisplayName;
	PromptVerb = InPromptVerb;
	BaseScale = FVector(FMath::Clamp(InScale, 0.25f, 4.0f));
	FloorSnapGapCm = 0.0f;

	if (UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, GetAssetPathForKind(InKind)))
	{
		PropMesh->SetStaticMesh(Mesh);
	}
	else
	{
		UE_LOG(LogFrontier, Warning, TEXT("Failed to load prop mesh for %s"), *DisplayName);
	}

	// Keep JumpPad & GrappleAnchor non-blocking so traversal/launch never snags the player capsule.
	if (InKind == EFrontierPropKind::JumpPad || InKind == EFrontierPropKind::GrappleAnchor)
	{
		PropMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
	else
	{
		PropMesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		PropMesh->SetCollisionResponseToAllChannels(ECR_Block);
		PropMesh->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	}

	FVector FinalLocation = DesiredLocation;
	if (bSnapToFloor && GetWorld())
	{
		FCollisionQueryParams Params(SCENE_QUERY_STAT(FrontierPropFloorSnap), true, this);
		FHitResult Hit;
		// Start below stall awnings & overhead wires so props snap strictly to plaza dirt/cobbles.
		const FVector TraceStart(DesiredLocation.X, DesiredLocation.Y, 120.0f);
		const FVector TraceEnd(DesiredLocation.X, DesiredLocation.Y, -300.0f);
		if (GetWorld()->LineTraceSingleByChannel(Hit, TraceStart, TraceEnd, ECC_WorldStatic, Params) && Hit.bBlockingHit)
		{
			FinalLocation.Z = Hit.ImpactPoint.Z;
			FloorSnapGapCm = FMath::Abs(FinalLocation.Z - Hit.ImpactPoint.Z);
		}
		else
		{
			FloorSnapGapCm = 999.0f;
		}
	}

	SetActorLocationAndRotation(FinalLocation, DesiredRotation);
	PropMesh->SetRelativeScale3D(BaseScale);
	PopVisualMesh->SetVisibility(false);
}

void AFrontierInteractableActor::TickProp(float DeltaSeconds)
{
	const float Dt = FMath::Clamp(DeltaSeconds, 0.0f, 0.1f);
	IdleTime += Dt;
	CooldownRemaining = FMath::Max(0.0f, CooldownRemaining - Dt);

	if (PulseRemaining > 0.0f)
	{
		PulseRemaining = FMath::Max(0.0f, PulseRemaining - Dt);
		const float Pulse = FMath::Sin(PI * FMath::Clamp(PulseRemaining / 0.45f, 0.0f, 1.0f));
		if (PropKind == EFrontierPropKind::JumpPad)
		{
			PropMesh->SetRelativeScale3D(BaseScale * FVector(1.0f + 0.08f * Pulse, 1.0f + 0.08f * Pulse, 1.0f + 0.35f * Pulse));
		}
		else
		{
			PropMesh->SetRelativeScale3D(BaseScale * (1.0f + 0.10f * Pulse));
			PropMesh->SetRelativeLocation(FVector(0.0f, 0.0f, 12.0f * Pulse));
		}
	}
	else if (PropKind == EFrontierPropKind::GrappleAnchor)
	{
		// Gentle idle hover & rotation so overhead grapple anchors read crisply against the sky
		PropMesh->SetRelativeLocation(FVector(0.0f, 0.0f, FMath::Sin(IdleTime * 2.6f) * 14.0f));
		PropMesh->SetRelativeRotation(FRotator(0.0f, IdleTime * 48.0f, 0.0f));
		PropMesh->SetRelativeScale3D(BaseScale);
	}
	else
	{
		PropMesh->SetRelativeLocation(FVector::ZeroVector);
		PropMesh->SetRelativeScale3D(BaseScale);
	}

	if (PopRemaining > 0.0f && PopVisualMesh)
	{
		PopRemaining = FMath::Max(0.0f, PopRemaining - Dt);
		const float U = 1.0f - (PopRemaining / FMath::Max(0.1f, PopDuration));
		const float BaseHeight = (PropKind == EFrontierPropKind::LootChest) ? 55.0f : 120.0f;
		const float Rise = FMath::Sin(PI * FMath::Clamp(U, 0.0f, 1.0f)) * 95.0f;
		PopVisualMesh->SetRelativeLocation(FVector(0.0f, 0.0f, BaseHeight + Rise));
		PopVisualMesh->SetRelativeRotation(FRotator(0.0f, U * 540.0f, 0.0f));
		PopVisualMesh->SetVisibility(PopRemaining > 0.0f);
	}
}

void AFrontierInteractableActor::TriggerFeedback(const TCHAR* OptionalPopMeshPath)
{
	PulseRemaining = 0.45f;
	UseCount += 1;

	if (OptionalPopMeshPath && PopVisualMesh)
	{
		if (UStaticMesh* PopMesh = LoadObject<UStaticMesh>(nullptr, OptionalPopMeshPath))
		{
			PopVisualMesh->SetStaticMesh(PopMesh);
			PopVisualMesh->SetRelativeScale3D(FVector(2.2f));
			PopVisualMesh->SetVisibility(true);
			PopDuration = 1.6f;
			PopRemaining = PopDuration;
		}
	}
}

void AFrontierInteractableActor::ResetPropState()
{
	PulseRemaining = 0.0f;
	PopRemaining = 0.0f;
	CooldownRemaining = 0.0f;
	UseCount = 0;
	if (PropMesh)
	{
		PropMesh->SetRelativeLocation(FVector::ZeroVector);
		PropMesh->SetRelativeScale3D(BaseScale);
	}
	if (PopVisualMesh)
	{
		PopVisualMesh->SetVisibility(false);
	}
}

FString AFrontierInteractableActor::GetInteractPrompt() const
{
	if (PropKind == EFrontierPropKind::GrappleAnchor)
	{
		return FString::Printf(TEXT("[Q] %s · %s"), *PromptVerb, *DisplayName);
	}
	if (CooldownRemaining > 0.0f)
	{
		return FString::Printf(TEXT("%s（冷却 %.1fs）"), *DisplayName, CooldownRemaining);
	}
	return FString::Printf(TEXT("[E] %s · %s"), *PromptVerb, *DisplayName);
}

bool AFrontierInteractableActor::HasLoadedMesh() const
{
	return PropMesh && PropMesh->GetStaticMesh() != nullptr;
}

FVector AFrontierInteractableActor::GetInteractionFocusWorld() const
{
	const FVector Loc = GetActorLocation();
	switch (PropKind)
	{
	case EFrontierPropKind::GrappleAnchor:
		return Loc;
	case EFrontierPropKind::VaultPortal:
		return Loc + FVector(0.0f, 0.0f, 180.0f);
	case EFrontierPropKind::ShrineBlood:
	case EFrontierPropKind::ShrineMountain:
		return Loc + FVector(0.0f, 0.0f, 130.0f);
	case EFrontierPropKind::SlotMachine:
	case EFrontierPropKind::UpgradeForge:
		return Loc + FVector(0.0f, 0.0f, 105.0f);
	default:
		return Loc + FVector(0.0f, 0.0f, 65.0f);
	}
}
