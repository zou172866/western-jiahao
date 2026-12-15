#include "FrontierArsenal.h"

namespace FrontierArsenal
{
	static const FFrontierWeaponSpec GWeaponSpecs[TotalWeaponCount] = {
		// 0: Protected AWM (exact original parameters & viewmodel transforms preserved)
		{
			EFrontierWeaponId::AWM,
			TEXT("awm"),
			TEXT("AWM 狙击步枪"),
			TEXT("/Game/Frontier/Models/AWM/awm_clean/StaticMeshes/awm_clean.awm_clean"),
			false, false, false, false, true,
			5, 0.51f, 1.35f, 1, 0.0f, 120.0f, 20000.0f, 0.0f, 33.0f, 1.0f,
			FVector(0.0f, 0.0f, 0.0f),
			FRotator(0.0f, 0.0f, 0.0f),
			FVector(1.0f),
			EFrontierLeftHandPose::Grip,
			EFrontierRightHandPose::Grip,
			FVector(88.6f, 1.9f, -5.2f),
			FRotator(-6.7f, -3.4f, 5.7f),
			FVector(-22.5f, 5.8f, -13.1f),
			FRotator(2.6f, -9.7f, -32.5f),
			true, true
		},
		// 1: Revolver (single-action / quick six-shooter)
		{
			EFrontierWeaponId::Revolver,
			TEXT("revolver"),
			TEXT("荒野左轮"),
			TEXT("/Game/Frontier/Models/Weapons/revolver/StaticMeshes/revolver.revolver"),
			false, false, false, false, false,
			6, 0.28f, 1.20f, 1, 0.25f, 58.0f, 16000.0f, 0.0f, 58.0f, 0.85f,
			FVector(96.0f, -10.0f, 18.0f),
			FRotator(0.0f, 0.0f, 0.0f),
			FVector(1.55f),
			EFrontierLeftHandPose::Open,
			EFrontierRightHandPose::Grip,
			FVector(46.0f, -26.0f, -36.0f),
			FRotator(-12.0f, 18.0f, 24.0f),
			FVector(36.0f, -6.0f, -26.0f),
			FRotator(4.0f, -8.0f, -24.0f),
			true, true
		},
		// 2: Winchester lever-action rifle
		{
			EFrontierWeaponId::Winchester,
			TEXT("winchester"),
			TEXT("温彻斯特连珠枪"),
			TEXT("/Game/Frontier/Models/Weapons/winchester/StaticMeshes/winchester.winchester"),
			false, false, false, false, false,
			8, 0.40f, 1.40f, 1, 0.12f, 82.0f, 18000.0f, 0.0f, 50.0f, 0.92f,
			FVector(58.0f, 0.0f, 6.0f),
			FRotator(0.0f, 0.0f, 0.0f),
			FVector(1.70f),
			EFrontierLeftHandPose::Grip,
			EFrontierRightHandPose::Grip,
			FVector(110.0f, 2.0f, -10.0f),
			FRotator(-6.0f, -3.0f, 6.0f),
			FVector(-12.0f, 6.0f, -16.0f),
			FRotator(2.6f, -9.7f, -32.0f),
			true, true
		},
		// 3: Coach double-barrel shotgun
		{
			EFrontierWeaponId::CoachShotgun,
			TEXT("coach_shotgun"),
			TEXT("驿车双管霰弹"),
			TEXT("/Game/Frontier/Models/Weapons/coach_shotgun/StaticMeshes/coach_shotgun.coach_shotgun"),
			false, false, false, false, false,
			2, 0.34f, 1.25f, 7, 3.6f, 24.0f, 9000.0f, 0.0f, 64.0f, 1.35f,
			FVector(62.0f, 2.0f, 2.0f),
			FRotator(0.0f, 0.0f, 0.0f),
			FVector(1.68f),
			EFrontierLeftHandPose::Grip,
			EFrontierRightHandPose::Grip,
			FVector(102.0f, 2.0f, -12.0f),
			FRotator(-6.0f, -3.0f, 6.0f),
			FVector(-18.0f, 6.0f, -18.0f),
			FRotator(2.6f, -9.7f, -32.0f),
			true, true
		},
		// 4: Gatling rotary repeater (full auto on hold LMB)
		{
			EFrontierWeaponId::Gatling,
			TEXT("gatling"),
			TEXT("黄铜加特林"),
			TEXT("/Game/Frontier/Models/Weapons/gatling/StaticMeshes/gatling.gatling"),
			false, false, false, true, false,
			40, 0.095f, 1.95f, 1, 1.35f, 22.0f, 15000.0f, 0.0f, 64.0f, 0.42f,
			FVector(64.0f, 14.0f, -24.0f),
			FRotator(0.0f, 0.0f, 0.0f),
			FVector(1.60f),
			EFrontierLeftHandPose::Grip,
			EFrontierRightHandPose::Grip,
			FVector(102.0f, -12.0f, 6.0f),
			FRotator(-4.0f, 12.0f, 18.0f),
			FVector(-26.0f, 26.0f, -24.0f),
			FRotator(4.0f, -12.0f, -28.0f),
			true, true
		},
		// 5: Rail Rifle (precision railgun with optic scope)
		{
			EFrontierWeaponId::RailRifle,
			TEXT("rail_rifle"),
			TEXT("电磁磁轨步枪"),
			TEXT("/Game/Frontier/Models/Weapons/rail_rifle/StaticMeshes/rail_rifle.rail_rifle"),
			false, false, false, false, true,
			4, 0.66f, 1.50f, 1, 0.0f, 165.0f, 24000.0f, 0.0f, 38.0f, 1.15f,
			FVector(52.0f, 0.0f, 4.0f),
			FRotator(0.0f, 0.0f, 0.0f),
			FVector(1.72f),
			EFrontierLeftHandPose::Grip,
			EFrontierRightHandPose::Grip,
			FVector(110.0f, 2.0f, -8.0f),
			FRotator(-6.7f, -3.4f, 5.7f),
			FVector(-18.0f, 6.0f, -14.0f),
			FRotator(2.6f, -9.7f, -32.5f),
			true, true
		},
		// 6: Plunger Detonator (SkeletalMesh Box+Handle + fp_hand_left_plunger + C4 blast)
		{
			EFrontierWeaponId::PlungerDetonator,
			TEXT("plunger_detonator"),
			TEXT("爆破起爆器 · C4"),
			TEXT("/Game/Frontier/Models/Weapons/plunger_detonator/SkeletalMeshes/plunger_detonator.plunger_detonator"),
			true, false, true, false, false,
			3, 0.72f, 1.40f, 1, 0.0f, 150.0f, 14000.0f, 450.0f, 68.0f, 0.90f,
			FVector(122.0f, -92.0f, -72.0f),
			FRotator(6.0f, 20.0f, -6.0f),
			FVector(3.4f),
			EFrontierLeftHandPose::Plunger,
			EFrontierRightHandPose::Open,
			FVector(124.0f, -104.0f, 22.0f),
			FRotator(-8.0f, 20.0f, 8.0f),
			FVector(104.0f, 26.0f, -12.0f),
			FRotator(10.0f, -18.0f, -12.0f),
			true, true
		},
		// 7: Melee Knife slot (uses active V1 Sundown skin + fp_hand_right_knife + fp_hand_left_open)
		{
			EFrontierWeaponId::Knife,
			TEXT("knife"),
			TEXT("近战格斗刀"),
			nullptr,
			false, true, false, false, false,
			0, 0.36f, 0.0f, 1, 0.0f, 95.0f, 360.0f, 130.0f, 72.0f, 0.50f,
			FVector(116.0f, 14.0f, -4.0f),
			FRotator(14.0f, -18.0f, -12.0f),
			FVector(1.30f),
			EFrontierLeftHandPose::Open,
			EFrontierRightHandPose::Knife,
			FVector(96.0f, -168.0f, -26.0f),
			FRotator(8.0f, 22.0f, 12.0f),
			FVector(112.0f, 12.0f, -8.0f),
			FRotator(10.0f, -14.0f, -10.0f),
			true, true
		},
	};

	static const FFrontierKnifeSpec GKnifeSpecs[KnifeSkinCount] = {
		{
			EFrontierKnifeSkinId::Butterfly,
			TEXT("butterfly"),
			TEXT("蝴蝶刀 · V1落日"),
			TEXT("/Game/Frontier/Models/Knives/butterfly/StaticMeshes/butterfly.butterfly"),
			FVector(12.0f, -2.0f, 10.0f),
			FRotator(-16.0f, -92.0f, 8.0f),
			FVector(1.35f)
		},
		{
			EFrontierKnifeSkinId::Karambit,
			TEXT("karambit"),
			TEXT("爪子刀 · V1落日"),
			TEXT("/Game/Frontier/Models/Knives/karambit/StaticMeshes/karambit.karambit"),
			FVector(14.0f, -6.0f, 8.0f),
			FRotator(-12.0f, -90.0f, 14.0f),
			FVector(1.30f)
		},
		{
			EFrontierKnifeSkinId::Katana,
			TEXT("katana"),
			TEXT("武士刀 · V1落日"),
			TEXT("/Game/Frontier/Models/Knives/katana/StaticMeshes/katana.katana"),
			FVector(16.0f, -2.0f, 12.0f),
			FRotator(-22.0f, -90.0f, 6.0f),
			FVector(1.45f)
		},
		{
			EFrontierKnifeSkinId::Kunai,
			TEXT("kunai"),
			TEXT("苦无 · V1落日"),
			TEXT("/Game/Frontier/Models/Knives/kunai/StaticMeshes/kunai.kunai"),
			FVector(14.0f, -2.0f, 10.0f),
			FRotator(-18.0f, -90.0f, 8.0f),
			FVector(1.35f)
		},
		{
			EFrontierKnifeSkinId::Phase,
			TEXT("phase"),
			TEXT("相位刃 · V1落日"),
			TEXT("/Game/Frontier/Models/Knives/phase/StaticMeshes/phase.phase"),
			FVector(14.0f, -2.0f, 12.0f),
			FRotator(-18.0f, -90.0f, 8.0f),
			FVector(1.38f)
		},
		{
			EFrontierKnifeSkinId::Scythe,
			TEXT("scythe"),
			TEXT("死神镰 · V1落日"),
			TEXT("/Game/Frontier/Models/Knives/scythe/StaticMeshes/scythe.scythe"),
			FVector(16.0f, -8.0f, 12.0f),
			FRotator(-16.0f, -90.0f, 10.0f),
			FVector(1.32f)
		},
	};

	const FFrontierWeaponSpec& GetWeaponSpec(EFrontierWeaponId Id)
	{
		const int32 Index = FMath::Clamp(static_cast<int32>(Id), 0, TotalWeaponCount - 1);
		return GWeaponSpecs[Index];
	}

	const FFrontierKnifeSpec& GetKnifeSpec(EFrontierKnifeSkinId SkinId)
	{
		const int32 Index = FMath::Clamp(static_cast<int32>(SkinId), 0, KnifeSkinCount - 1);
		return GKnifeSpecs[Index];
	}

	EFrontierWeaponId GetNextWeapon(EFrontierWeaponId Current, int32 Delta)
	{
		int32 Index = (static_cast<int32>(Current) + Delta) % TotalWeaponCount;
		if (Index < 0)
		{
			Index += TotalWeaponCount;
		}
		return static_cast<EFrontierWeaponId>(Index);
	}

	EFrontierWeaponId GetNextFirearm(EFrontierWeaponId Current, int32 Delta)
	{
		int32 Cur = static_cast<int32>(Current);
		if (Cur >= FirearmCount)
		{
			return EFrontierWeaponId::AWM;
		}
		int32 Next = (Cur + Delta) % FirearmCount;
		if (Next < 0)
		{
			Next += FirearmCount;
		}
		return static_cast<EFrontierWeaponId>(Next);
	}

	EFrontierKnifeSkinId GetNextKnifeSkin(EFrontierKnifeSkinId Current, int32 Delta)
	{
		int32 Index = (static_cast<int32>(Current) + Delta) % KnifeSkinCount;
		if (Index < 0)
		{
			Index += KnifeSkinCount;
		}
		return static_cast<EFrontierKnifeSkinId>(Index);
	}

	const TCHAR* GetLeftHandAssetPath(EFrontierLeftHandPose Pose)
	{
		switch (Pose)
		{
		case EFrontierLeftHandPose::Open:
			return TEXT("/Game/Frontier/Models/Hands/fp_hand_left_open/SkeletalMeshes/fp_hand_left_open.fp_hand_left_open");
		case EFrontierLeftHandPose::Plunger:
			return TEXT("/Game/Frontier/Models/Hands/fp_hand_left_plunger/SkeletalMeshes/fp_hand_left_plunger.fp_hand_left_plunger");
		case EFrontierLeftHandPose::Grip:
		default:
			return TEXT("/Game/Frontier/Models/HandLeft/fp_hand_left/SkeletalMeshes/fp_hand_left.fp_hand_left");
		}
	}

	const TCHAR* GetRightHandAssetPath(EFrontierRightHandPose Pose)
	{
		switch (Pose)
		{
		case EFrontierRightHandPose::Open:
			return TEXT("/Game/Frontier/Models/Hands/fp_hand_right_open/SkeletalMeshes/fp_hand_right_open.fp_hand_right_open");
		case EFrontierRightHandPose::Knife:
			return TEXT("/Game/Frontier/Models/Hands/fp_hand_right_knife/SkeletalMeshes/fp_hand_right_knife.fp_hand_right_knife");
		case EFrontierRightHandPose::Thumb:
			return TEXT("/Game/Frontier/Models/Hands/fp_hand_right_thumb/SkeletalMeshes/fp_hand_right_thumb.fp_hand_right_thumb");
		case EFrontierRightHandPose::Grip:
		default:
			return TEXT("/Game/Frontier/Models/HandRight/fp_hand_right/SkeletalMeshes/fp_hand_right.fp_hand_right");
		}
	}

	const TCHAR* GetDynamiteC4AssetPath()
	{
		return TEXT("/Game/Frontier/Models/Props/dynamite_c4/StaticMeshes/dynamite_c4.dynamite_c4");
	}
}
