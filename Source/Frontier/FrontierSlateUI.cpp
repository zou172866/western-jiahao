#include "FrontierSlateUI.h"
#include "FrontierAtlasWorld.h"
#include "FrontierChallengeManager.h"
#include "FrontierDroneActor.h"
#include "FrontierEnemyActor.h"
#include "FrontierExplosiveBarrel.h"
#include "FrontierPickupOrb.h"
#include "FrontierPlayerController.h"
#include "FrontierPortraitStudio.h"
#include "FrontierPropManager.h"

#include "Engine/Engine.h"
#include "Engine/Texture2D.h"
#include "Fonts/CompositeFont.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Misc/Paths.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"
#include "TextureResource.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/Notifications/SProgressBar.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SLeafWidget.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

namespace FrontierPalette
{
	static const FLinearColor Ivory(1.0f, 0.945f, 0.808f, 1.0f);            // #FFF1CE
	static const FLinearColor Gold(0.965f, 0.769f, 0.502f, 1.0f);           // #F6C480
	static const FLinearColor Dim(0.761f, 0.710f, 0.624f, 1.0f);            // #C2B59F
	static const FLinearColor Aqua(0.463f, 0.886f, 0.863f, 1.0f);           // #76E2DC
	static const FLinearColor HitOrange(1.0f, 0.706f, 0.349f, 1.0f);        // #FFB459
	static const FLinearColor ScopeDot(1.0f, 0.463f, 0.208f, 1.0f);         // #FF7635
	static const FLinearColor Ink(0.047f, 0.032f, 0.023f, 0.93f);
	static const FLinearColor InkHud(0.040f, 0.030f, 0.020f, 0.74f);
	static const FLinearColor RuleGold(0.780f, 0.627f, 0.427f, 0.95f);      // #C7A06D
	static const FLinearColor PlaqueBorder(0.702f, 0.529f, 0.341f, 0.95f);  // #B38757
	static const FLinearColor PrimaryNormal(0.678f, 0.235f, 0.125f, 0.96f); // #AD3C20
	static const FLinearColor PrimaryHover(0.812f, 0.345f, 0.161f, 0.98f);  // #CF5829
	static const FLinearColor SecondaryNormal(0.080f, 0.055f, 0.044f, 0.80f);
	static const FLinearColor SecondaryHover(0.353f, 0.231f, 0.137f, 0.92f); // #5A3B23
	static const FLinearColor BorderBright(0.929f, 0.729f, 0.459f, 1.0f);    // #EDBA75
	static const FLinearColor BorderSoft(0.588f, 0.451f, 0.325f, 0.95f);     // #967353
}

/** Inline 8-point golden compass rose matching native/hud.gd, DPI-aware inside layout. */
class SFrontierCompassRose : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SFrontierCompassRose) {}
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs) {}

	virtual FVector2D ComputeDesiredSize(float LayoutScaleMultiplier) const override
	{
		return FVector2D(44.0f, 44.0f);
	}

	virtual int32 OnPaint(
		const FPaintArgs& Args,
		const FGeometry& AllottedGeometry,
		const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements,
		int32 LayerId,
		const FWidgetStyle& InWidgetStyle,
		bool bParentEnabled) const override
	{
		const FVector2D Size = AllottedGeometry.GetLocalSize();
		const FVector2D Center = Size * 0.5f;
		const float Scale = FMath::Min(Size.X, Size.Y) / 44.0f;

		TArray<FVector2D> RingPts;
		constexpr int32 RingSegs = 36;
		RingPts.Reserve(RingSegs + 1);
		for (int32 i = 0; i <= RingSegs; ++i)
		{
			const float Angle = (static_cast<float>(i) / static_cast<float>(RingSegs)) * 2.0f * PI;
			RingPts.Add(Center + FVector2D(FMath::Cos(Angle), FMath::Sin(Angle)) * (14.0f * Scale));
		}
		FSlateDrawElement::MakeLines(OutDrawElements, LayerId, AllottedGeometry.ToPaintGeometry(), RingPts, ESlateDrawEffect::None, FrontierPalette::Gold, true, 1.4f);

		for (int32 i = 0; i < 8; ++i)
		{
			const float Angle = static_cast<float>(i) * (2.0f * PI / 8.0f);
			const FVector2D Dir(FMath::Cos(Angle), FMath::Sin(Angle));
			const FVector2D Side(-Dir.Y, Dir.X);
			const float TipLen = ((i % 2 == 0) ? 21.0f : 13.0f) * Scale;
			TArray<FVector2D> RayPts = {
				Center + Dir * (2.5f * Scale) - Side * (2.6f * Scale),
				Center + Dir * TipLen,
				Center + Dir * (2.5f * Scale) + Side * (2.6f * Scale)
			};
			FSlateDrawElement::MakeLines(OutDrawElements, LayerId, AllottedGeometry.ToPaintGeometry(), RayPts, ESlateDrawEffect::None, FrontierPalette::Gold, true, 1.8f);
		}
		return LayerId + 1;
	}
};

static UTexture2D* CreateHorizontalScrimTexture(float MinFloorAlpha)
{
	constexpr int32 Width = 256;
	UTexture2D* Tex = UTexture2D::CreateTransient(Width, 1, PF_B8G8R8A8);
	if (!Tex)
	{
		return nullptr;
	}

	Tex->SRGB = true;
	Tex->Filter = TF_Bilinear;
	Tex->AddressX = TA_Clamp;
	Tex->AddressY = TA_Clamp;
	Tex->NeverStream = true;

	FTexture2DMipMap& Mip = Tex->GetPlatformData()->Mips[0];
	uint8* Data = static_cast<uint8*>(Mip.BulkData.Lock(LOCK_READ_WRITE));
	for (int32 X = 0; X < Width; ++X)
	{
		const float U = static_cast<float>(X) / static_cast<float>(Width - 1);
		float Alpha = 0.0f;
		if (U < 0.22f)
		{
			Alpha = FMath::Lerp(0.95f, 0.85f, U / 0.22f);
		}
		else if (U < 0.43f)
		{
			Alpha = FMath::Lerp(0.85f, 0.50f, (U - 0.22f) / 0.21f);
		}
		else if (U < 0.72f)
		{
			Alpha = FMath::Lerp(0.50f, 0.04f, (U - 0.43f) / 0.29f);
		}
		else
		{
			Alpha = FMath::Lerp(0.04f, 0.06f, (U - 0.72f) / 0.28f);
		}
		Alpha = FMath::Max(Alpha, MinFloorAlpha);

		const uint8 A = static_cast<uint8>(FMath::Clamp(FMath::RoundToInt(Alpha * 255.0f), 0, 255));
		Data[X * 4 + 0] = 10;
		Data[X * 4 + 1] = 13;
		Data[X * 4 + 2] = 18;
		Data[X * 4 + 3] = A;
	}
	Mip.BulkData.Unlock();
	Tex->UpdateResource();
	return Tex;
}

static UTexture2D* CreateScopeMaskTexture()
{
	constexpr int32 Size = 512;
	UTexture2D* Tex = UTexture2D::CreateTransient(Size, Size, PF_B8G8R8A8);
	if (!Tex)
	{
		return nullptr;
	}

	Tex->SRGB = true;
	Tex->Filter = TF_Bilinear;
	Tex->AddressX = TA_Clamp;
	Tex->AddressY = TA_Clamp;
	Tex->NeverStream = true;

	FTexture2DMipMap& Mip = Tex->GetPlatformData()->Mips[0];
	uint8* Data = static_cast<uint8*>(Mip.BulkData.Lock(LOCK_READ_WRITE));
	const float Half = static_cast<float>(Size) * 0.5f;
	const float InnerR = Half * 0.91f;
	const float RingOuterR = Half * 0.942f;

	for (int32 Y = 0; Y < Size; ++Y)
	{
		for (int32 X = 0; X < Size; ++X)
		{
			const float DX = static_cast<float>(X) + 0.5f - Half;
			const float DY = static_cast<float>(Y) + 0.5f - Half;
			const float Dist = FMath::Sqrt(DX * DX + DY * DY);

			uint8 R = 4, G = 3, B = 2, A = 0;
			if (Dist < InnerR - 2.0f)
			{
				// Subtle optical glass edge vignette inside aperture
				const float Edge = FMath::Clamp((Dist / InnerR - 0.78f) / 0.22f, 0.0f, 1.0f);
				A = static_cast<uint8>(FMath::RoundToInt(Edge * Edge * 46.0f));
			}
			else if (Dist <= RingOuterR)
			{
				// Warm antique brass bezel ring matching native/hud.gd (0.2, 0.136, 0.085)
				const float Soft = FMath::Clamp((Dist - (InnerR - 2.0f)) / 2.5f, 0.0f, 1.0f);
				R = 54;
				G = 37;
				B = 23;
				A = static_cast<uint8>(FMath::RoundToInt(Soft * 255.0f));
			}
			else
			{
				// Solid near-black mask outside scope aperture
				R = 4;
				G = 3;
				B = 2;
				A = 255;
			}

			const int32 Idx = (Y * Size + X) * 4;
			Data[Idx + 0] = B;
			Data[Idx + 1] = G;
			Data[Idx + 2] = R;
			Data[Idx + 3] = A;
		}
	}
	Mip.BulkData.Unlock();
	Tex->UpdateResource();
	return Tex;
}

static UTexture2D* CreateRadarDiskTexture()
{
	constexpr int32 Size = 128;
	UTexture2D* Tex = UTexture2D::CreateTransient(Size, Size, PF_B8G8R8A8);
	if (!Tex)
	{
		return nullptr;
	}
	Tex->SRGB = true;
	Tex->AddressX = TA_Clamp;
	Tex->AddressY = TA_Clamp;
	Tex->Filter = TF_Bilinear;

	FTexture2DMipMap& Mip = Tex->GetPlatformData()->Mips[0];
	uint8* Data = static_cast<uint8*>(Mip.BulkData.Lock(LOCK_READ_WRITE));
	const float Half = static_cast<float>(Size) * 0.5f;
	const float OuterR = Half - 2.0f;
	const float RimInnerR = OuterR - 3.0f;
	const float MidRingR = OuterR * 0.52f;

	for (int32 Y = 0; Y < Size; ++Y)
	{
		for (int32 X = 0; X < Size; ++X)
		{
			const float DX = static_cast<float>(X) + 0.5f - Half;
			const float DY = static_cast<float>(Y) + 0.5f - Half;
			const float Dist = FMath::Sqrt(DX * DX + DY * DY);

			uint8 R = 12, G = 9, B = 6, A = 0;
			if (Dist <= OuterR + 1.0f)
			{
				const float EdgeAA = FMath::Clamp(OuterR + 1.0f - Dist, 0.0f, 1.0f);
				if (Dist >= RimInnerR)
				{
					// Antique western brass rim (#D9A962)
					R = 218; G = 169; B = 98;
					A = static_cast<uint8>(FMath::RoundToInt(EdgeAA * 228.0f));
				}
				else
				{
					// Deep parchment-ink translucent compass face with subtle mid-range ring
					const float MidRingDelta = FMath::Abs(Dist - MidRingR);
					if (MidRingDelta < 1.15f)
					{
						R = 160; G = 128; B = 84;
						A = 148;
					}
					else
					{
						const float Rad = Dist / RimInnerR;
						R = static_cast<uint8>(14 + Rad * 12);
						G = static_cast<uint8>(10 + Rad * 9);
						B = static_cast<uint8>(8 + Rad * 6);
						A = static_cast<uint8>(174 + Rad * 32);
					}
				}
			}

			const int32 Idx = (Y * Size + X) * 4;
			Data[Idx + 0] = B;
			Data[Idx + 1] = G;
			Data[Idx + 2] = R;
			Data[Idx + 3] = A;
		}
	}
	Mip.BulkData.Unlock();
	Tex->UpdateResource();
	return Tex;
}

void SFrontierOverlayWidget::BuildProceduralTextures()
{
	MenuScrimTexture.Reset(CreateHorizontalScrimTexture(0.0f));
	PauseScrimTexture.Reset(CreateHorizontalScrimTexture(0.32f));
	ScopeMaskTexture.Reset(CreateScopeMaskTexture());
	RadarDiskTexture.Reset(CreateRadarDiskTexture());

	MenuScrimBrush = FSlateBrush();
	MenuScrimBrush.DrawAs = ESlateBrushDrawType::Image;
	MenuScrimBrush.ImageSize = FVector2D(256.0f, 1.0f);
	MenuScrimBrush.SetResourceObject(MenuScrimTexture.Get());

	PauseScrimBrush = FSlateBrush();
	PauseScrimBrush.DrawAs = ESlateBrushDrawType::Image;
	PauseScrimBrush.ImageSize = FVector2D(256.0f, 1.0f);
	PauseScrimBrush.SetResourceObject(PauseScrimTexture.Get());

	ScopeMaskBrush = FSlateBrush();
	ScopeMaskBrush.DrawAs = ESlateBrushDrawType::Image;
	ScopeMaskBrush.ImageSize = FVector2D(512.0f, 512.0f);
	ScopeMaskBrush.SetResourceObject(ScopeMaskTexture.Get());

	RadarDiskBrush = FSlateBrush();
	RadarDiskBrush.DrawAs = ESlateBrushDrawType::Image;
	RadarDiskBrush.ImageSize = FVector2D(128.0f, 128.0f);
	RadarDiskBrush.SetResourceObject(RadarDiskTexture.Get());

	if (UTexture2D* PlaqueTex = LoadObject<UTexture2D>(nullptr, TEXT("/Game/Frontier/UI/T_Jiahao_Plaque.T_Jiahao_Plaque")))
	{
		JiahaoPlaqueTexture.Reset(PlaqueTex);
		JiahaoPlaqueBrush = FSlateBrush();
		JiahaoPlaqueBrush.DrawAs = ESlateBrushDrawType::Image;
		JiahaoPlaqueBrush.ImageSize = FVector2D(92.0f, 92.0f);
		JiahaoPlaqueBrush.SetResourceObject(JiahaoPlaqueTexture.Get());
	}

	if (UTexture2D* RefTex = LoadObject<UTexture2D>(nullptr, TEXT("/Game/Frontier/UI/T_Jiahao_Reference.T_Jiahao_Reference")))
	{
		JiahaoRefTexture.Reset(RefTex);
		JiahaoRefBrush = FSlateBrush();
		JiahaoRefBrush.DrawAs = ESlateBrushDrawType::Image;
		JiahaoRefBrush.ImageSize = FVector2D(static_cast<float>(RefTex->GetSizeX()), static_cast<float>(RefTex->GetSizeY()));
		JiahaoRefBrush.SetResourceObject(JiahaoRefTexture.Get());
	}
}

void SFrontierOverlayWidget::Construct(const FArguments& InArgs)
{
	OwnerController = InArgs._OwnerController;
	PaintLineBuf.Reserve(8);

	const FString FontsDir = FPaths::ConvertRelativePathToFull(FPaths::ProjectContentDir() / TEXT("Frontier/Fonts"));
	RegularCompositeFont = MakeShared<FStandaloneCompositeFont>(
		FName(TEXT("SourceHanSansCNRegular")),
		FontsDir / TEXT("SourceHanSansCN-Regular.otf"),
		EFontHinting::Default,
		EFontLoadingPolicy::LazyLoad);
	BoldCompositeFont = MakeShared<FStandaloneCompositeFont>(
		FName(TEXT("SourceHanSansCNBold")),
		FontsDir / TEXT("SourceHanSansCN-Bold.otf"),
		EFontHinting::Default,
		EFontLoadingPolicy::LazyLoad);

	BuildProceduralTextures();

	TransparentButtonStyle = FCoreStyle::Get().GetWidgetStyle<FButtonStyle>("NoBorder");
	TransparentButtonStyle.SetNormalPadding(FMargin(0.0f));
	TransparentButtonStyle.SetPressedPadding(FMargin(0.0f));

	const FSlateBrush* WhiteBrush = FCoreStyle::Get().GetBrush("GenericWhiteBox");
	ButtonWidgets.SetNum(3);
	const int32 ShotButtonIndex = ButtonWidgets.AddDefaulted();
	ButtonWidgets[ShotButtonIndex] = SNew(SButton)
		.ButtonStyle(&TransparentButtonStyle)
		.Visibility_Lambda([Owner = OwnerController]()
		{
			return Owner.IsValid() && Owner->GetPlayMode() == EFrontierPlayMode::MainMenu
				? EVisibility::Visible : EVisibility::Collapsed;
		})
		.IsFocusable(false)
		.Cursor(EMouseCursor::Hand)
		.ContentPadding(FMargin(0.0f))
		.OnClicked_Lambda([Owner = OwnerController]()
		{
			if (AFrontierPlayerController* PC = Owner.Get()) PC->PlayJumpShot();
			return FReply::Handled();
		})
		[
			SNew(SBorder)
			.BorderImage(WhiteBrush)
			.BorderBackgroundColor(this, &SFrontierOverlayWidget::GetButtonBorderColor, ShotButtonIndex, false)
			.Padding(FMargin(1.0f))
			[
				SNew(SBorder)
				.BorderImage(WhiteBrush)
				.BorderBackgroundColor(this, &SFrontierOverlayWidget::GetButtonFillColor, ShotButtonIndex, false)
				.HAlign(HAlign_Center)
				.Padding(FMargin(16.0f, 7.0f))
				[
					SNew(STextBlock)
					.Text(FText::FromString(TEXT("嘉豪投篮    4")))
					.Font(MakeFont(15.0f, true))
					.ColorAndOpacity(FrontierPalette::Gold)
				]
			]
		];

	const auto ShotActive = [Owner = OwnerController]()
	{
		return Owner.IsValid() && Owner->IsJumpShotActive();
	};

	ChildSlot
	[
		SNew(SOverlay)

		// Layer 1: Main Menu / Pause / End Settlement Overlay
		+ SOverlay::Slot()
		.HAlign(HAlign_Fill)
		.VAlign(VAlign_Fill)
		[
			SNew(SOverlay)
			.Visibility(this, &SFrontierOverlayWidget::GetOverlayVisibility)

			// Left column content matching native/hud.gd
			+ SOverlay::Slot()
			.HAlign(HAlign_Left)
			.VAlign(VAlign_Center)
			.Padding(FMargin(74.0f, 0.0f, 0.0f, 38.0f))
			[
				SNew(SVerticalBox)

				// Compass rose + KAIROS / 1895 eyebrow
				+ SVerticalBox::Slot()
				.AutoHeight()
				.Padding(FMargin(0.0f, 0.0f, 0.0f, 10.0f))
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot()
					.AutoWidth()
					.VAlign(VAlign_Center)
					.Padding(FMargin(0.0f, 0.0f, 14.0f, 0.0f))
					[
						SNew(SFrontierCompassRose)
					]
					+ SHorizontalBox::Slot()
					.AutoWidth()
					.VAlign(VAlign_Center)
					[
						SNew(STextBlock)
						.Text(FText::FromString(TEXT("K A I R O S   /   1 8 9 5")))
						.Font(MakeFont(15.0f, true))
						.ColorAndOpacity(FrontierPalette::Gold)
						.ShadowOffset(FVector2D(1.0f, 2.0f))
						.ShadowColorAndOpacity(FLinearColor(0.0f, 0.0f, 0.0f, 0.65f))
					]
				]

				// Main title
				+ SVerticalBox::Slot()
				.AutoHeight()
				.Padding(FMargin(0.0f, 0.0f, 0.0f, 12.0f))
				[
					SNew(STextBlock)
					.Text(this, &SFrontierOverlayWidget::GetTitleText)
					.Font(MakeFont(62.0f, true))
					.ColorAndOpacity(FrontierPalette::Ivory)
					.ShadowOffset(FVector2D(2.0f, 3.0f))
					.ShadowColorAndOpacity(FLinearColor(0.0f, 0.0f, 0.0f, 0.70f))
				]

				// Gold divider rule
				+ SVerticalBox::Slot()
				.AutoHeight()
				.Padding(FMargin(2.0f, 2.0f, 0.0f, 18.0f))
				[
					SNew(SBox)
					.WidthOverride(410.0f)
					.HeightOverride(2.0f)
					[
						SNew(SBorder)
						.BorderImage(WhiteBrush)
						.BorderBackgroundColor(FrontierPalette::RuleGold)
					]
				]

				// Subtitle
				+ SVerticalBox::Slot()
				.AutoHeight()
				.Padding(FMargin(2.0f, 0.0f, 0.0f, 10.0f))
				[
					SNew(STextBlock)
					.Text(this, &SFrontierOverlayWidget::GetSubtitleText)
					.Font(MakeFont(24.0f, true))
					.ColorAndOpacity(FrontierPalette::Gold)
					.ShadowOffset(FVector2D(1.0f, 2.0f))
					.ShadowColorAndOpacity(FLinearColor(0.0f, 0.0f, 0.0f, 0.65f))
				]

				// Description / Hint
				+ SVerticalBox::Slot()
				.AutoHeight()
				.Padding(FMargin(2.0f, 0.0f, 0.0f, 28.0f))
				[
					SNew(STextBlock)
					.Text(this, &SFrontierOverlayWidget::GetHintText)
					.Font(MakeFont(16.0f, false))
					.ColorAndOpacity(FrontierPalette::Ivory)
					.ShadowOffset(FVector2D(1.0f, 2.0f))
					.ShadowColorAndOpacity(FLinearColor(0.0f, 0.0f, 0.0f, 0.65f))
				]

				// Button 0 (Primary)
				+ SVerticalBox::Slot()
				.AutoHeight()
				.Padding(FMargin(0.0f, 0.0f, 0.0f, 14.0f))
				[
					MakeMenuButton(
						0,
						TAttribute<FText>::CreateSP(this, &SFrontierOverlayWidget::GetButtonLabel, 0),
						FText::FromString(TEXT("→")),
						true)
				]

				// Button 1
				+ SVerticalBox::Slot()
				.AutoHeight()
				.Padding(FMargin(0.0f, 0.0f, 0.0f, 14.0f))
				[
					MakeMenuButton(
						1,
						TAttribute<FText>::CreateSP(this, &SFrontierOverlayWidget::GetButtonLabel, 1),
						FText::FromString(TEXT("›")),
						false)
				]

				// Button 2
				+ SVerticalBox::Slot()
				.AutoHeight()
				[
					MakeMenuButton(
						2,
						TAttribute<FText>::CreateSP(this, &SFrontierOverlayWidget::GetButtonLabel, 2),
						FText::FromString(TEXT("›")),
						false)
				]
			]

			// Bottom-right Enemy Waves (F8) + Scene Atlas (F7) + 3D Studio (F6) + Jiahao best record plaque
			+ SOverlay::Slot()
			.HAlign(HAlign_Right)
			.VAlign(VAlign_Bottom)
			.Padding(FMargin(0.0f, 0.0f, 74.0f, 92.0f))
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot()
				.AutoHeight()
				.HAlign(HAlign_Right)
				.Padding(FMargin(0.0f, 0.0f, 0.0f, 10.0f))
				[
					SNew(SButton)
					.Visibility(this, &SFrontierOverlayWidget::GetAtlasEntryButtonVisibility)
					.ButtonStyle(&TransparentButtonStyle)
					.Cursor(EMouseCursor::Hand)
					.ContentPadding(FMargin(0.0f))
					.OnClicked(this, &SFrontierOverlayWidget::HandleStartEnemyWavesClicked)
					[
						SNew(SBox)
						.WidthOverride(318.0f)
						.HeightOverride(48.0f)
						[
							SNew(SBorder)
							.BorderImage(WhiteBrush)
							.BorderBackgroundColor(FrontierPalette::BorderBright)
							.Padding(FMargin(4.0f, 1.0f, 1.0f, 1.0f))
							[
								SNew(SBorder)
								.BorderImage(WhiteBrush)
								.BorderBackgroundColor(FrontierPalette::PrimaryNormal)
								.HAlign(HAlign_Center)
								.VAlign(VAlign_Center)
								[
									SNew(STextBlock)
									.Text(FText::FromString(TEXT("敌群波次   /   15 敌 + Boss    F8")))
									.Font(MakeFont(15.0f, true))
									.ColorAndOpacity(FrontierPalette::Ivory)
								]
							]
						]
					]
				]
				+ SVerticalBox::Slot()
				.AutoHeight()
				.HAlign(HAlign_Right)
				.Padding(FMargin(0.0f, 0.0f, 0.0f, 10.0f))
				[
					SNew(SButton)
					.Visibility(this, &SFrontierOverlayWidget::GetAtlasEntryButtonVisibility)
					.ButtonStyle(&TransparentButtonStyle)
					.Cursor(EMouseCursor::Hand)
					.ContentPadding(FMargin(0.0f))
					.OnClicked(this, &SFrontierOverlayWidget::HandleOpenAtlasClicked)
					[
						SNew(SBox)
						.WidthOverride(318.0f)
						.HeightOverride(48.0f)
						[
							SNew(SBorder)
							.BorderImage(WhiteBrush)
							.BorderBackgroundColor(FrontierPalette::RuleGold)
							.Padding(FMargin(4.0f, 1.0f, 1.0f, 1.0f))
							[
								SNew(SBorder)
								.BorderImage(WhiteBrush)
								.BorderBackgroundColor(FLinearColor(0.145f, 0.095f, 0.068f, 0.95f))
								.HAlign(HAlign_Center)
								.VAlign(VAlign_Center)
								[
									SNew(STextBlock)
									.Text(FText::FromString(TEXT("场景漫游   /   20 张地图    F7")))
									.Font(MakeFont(15.0f, true))
									.ColorAndOpacity(FrontierPalette::Gold)
								]
							]
						]
					]
				]
				+ SVerticalBox::Slot()
				.AutoHeight()
				.HAlign(HAlign_Right)
				.Padding(FMargin(0.0f, 0.0f, 0.0f, 10.0f))
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot()
					.AutoWidth()
					.Padding(FMargin(0.0f, 0.0f, 10.0f, 0.0f))
					[
						ButtonWidgets[ShotButtonIndex].ToSharedRef()
					]
					+ SHorizontalBox::Slot()
					.AutoWidth()
					[
						SNew(SButton)
						.ButtonStyle(&TransparentButtonStyle)
						.Cursor(EMouseCursor::Hand)
						.ContentPadding(FMargin(0.0f))
						.OnClicked(this, &SFrontierOverlayWidget::HandleOpenPortraitClicked)
						[
							SNew(SBorder)
							.BorderImage(WhiteBrush)
							.BorderBackgroundColor(FrontierPalette::PlaqueBorder)
							.Padding(FMargin(1.0f))
							[
								SNew(SBorder)
								.BorderImage(WhiteBrush)
								.BorderBackgroundColor(FLinearColor(0.180f, 0.110f, 0.075f, 0.94f))
								.Padding(FMargin(16.0f, 7.0f))
								[
									SNew(STextBlock)
									.Text(FText::FromString(TEXT("3D 形象   F6")))
									.Font(MakeFont(15.0f, true))
									.ColorAndOpacity(FrontierPalette::Gold)
								]
							]
						]
					]
				]
				+ SVerticalBox::Slot()
				.AutoHeight()
				[
					SNew(SBorder)
					.BorderImage(WhiteBrush)
					.BorderBackgroundColor(FrontierPalette::PlaqueBorder)
					.Padding(FMargin(1.0f))
					[
						SNew(SBorder)
						.BorderImage(WhiteBrush)
						.BorderBackgroundColor(FrontierPalette::Ink)
						.Padding(FMargin(6.0f))
						[
							SNew(SBox)
							.WidthOverride(304.0f)
							.HeightOverride(94.0f)
							[
								SNew(SHorizontalBox)
								+ SHorizontalBox::Slot()
								.AutoWidth()
								.VAlign(VAlign_Center)
								[
									SNew(SBox)
									.WidthOverride(92.0f)
									.HeightOverride(92.0f)
									[
										SNew(SImage)
										.Image(&JiahaoPlaqueBrush)
									]
								]
								+ SHorizontalBox::Slot()
								.FillWidth(1.0f)
								.VAlign(VAlign_Center)
								.Padding(FMargin(18.0f, 0.0f, 10.0f, 0.0f))
								[
									SNew(SVerticalBox)
									+ SVerticalBox::Slot()
									.AutoHeight()
									.Padding(FMargin(0.0f, 0.0f, 0.0f, 6.0f))
									[
										SNew(STextBlock)
										.Text(FText::FromString(TEXT("嘉豪")))
										.Font(MakeFont(22.0f, true))
										.ColorAndOpacity(FrontierPalette::Ivory)
									]
									+ SVerticalBox::Slot()
									.AutoHeight()
									[
										SNew(STextBlock)
										.Text(this, &SFrontierOverlayWidget::GetBestRecordText)
										.Font(MakeFont(14.0f, false))
										.ColorAndOpacity(FrontierPalette::Gold)
									]
								]
							]
						]
					]
				]
			]

			// Bottom interactive clickable settings bar + live status readout
			+ SOverlay::Slot()
			.HAlign(HAlign_Fill)
			.VAlign(VAlign_Bottom)
			[
				SNew(SBorder)
				.BorderImage(WhiteBrush)
				.BorderBackgroundColor(FrontierPalette::Ink)
				.Padding(FMargin(74.0f, 11.0f, 74.0f, 11.0f))
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot()
					.AutoWidth()
					.VAlign(VAlign_Center)
					.Padding(FMargin(0.0f, 0.0f, 8.0f, 0.0f))
					[
						MakeSettingsPillButton(
							TEXT("quality"),
							TAttribute<FText>::CreateSP(this, &SFrontierOverlayWidget::GetQualityPillText),
							true)
					]
					+ SHorizontalBox::Slot()
					.AutoWidth()
					.VAlign(VAlign_Center)
					.Padding(FMargin(0.0f, 0.0f, 8.0f, 0.0f))
					[
						MakeSettingsPillButton(
							TEXT("sensitivity"),
							TAttribute<FText>::CreateSP(this, &SFrontierOverlayWidget::GetSensitivityPillText),
							false)
					]
					+ SHorizontalBox::Slot()
					.AutoWidth()
					.VAlign(VAlign_Center)
					.Padding(FMargin(0.0f, 0.0f, 8.0f, 0.0f))
					[
						MakeSettingsPillButton(
							TEXT("fps"),
							TAttribute<FText>::CreateSP(this, &SFrontierOverlayWidget::GetFpsPillText),
							TAttribute<bool>::CreateLambda([this]() { return OwnerController.IsValid() && OwnerController->IsFpsVisible(); }))
					]
					+ SHorizontalBox::Slot()
					.AutoWidth()
					.VAlign(VAlign_Center)
					.Padding(FMargin(0.0f, 0.0f, 8.0f, 0.0f))
					[
						MakeSettingsPillButton(
							TEXT("vsync"),
							TAttribute<FText>::CreateSP(this, &SFrontierOverlayWidget::GetVSyncPillText),
							TAttribute<bool>::CreateLambda([this]() { return OwnerController.IsValid() && OwnerController->IsVSyncEnabled(); }))
					]
					+ SHorizontalBox::Slot()
					.AutoWidth()
					.VAlign(VAlign_Center)
					.Padding(FMargin(0.0f, 0.0f, 8.0f, 0.0f))
					[
						MakeSettingsPillButton(
							TEXT("mute"),
							TAttribute<FText>::CreateSP(this, &SFrontierOverlayWidget::GetMutePillText),
							TAttribute<bool>::CreateLambda([this]() { return OwnerController.IsValid() && OwnerController->IsAudioMuted(); }))
					]
					+ SHorizontalBox::Slot()
					.AutoWidth()
					.VAlign(VAlign_Center)
					[
						MakeSettingsPillButton(
							TEXT("fullscreen"),
							FText::FromString(TEXT("全屏 F11")),
							false)
					]
					+ SHorizontalBox::Slot()
					.FillWidth(1.0f)
					[
						SNullWidget::NullWidget
					]
					+ SHorizontalBox::Slot()
					.AutoWidth()
					.VAlign(VAlign_Center)
					[
						SNew(STextBlock)
						.Text(this, &SFrontierOverlayWidget::GetSettingsSummaryText)
						.Font(MakeFont(13.0f, true))
						.ColorAndOpacity(FrontierPalette::Gold)
					]
				]
			]
		]

		// Layer 2: In-Game Playing HUD (non-hit-testable)
		+ SOverlay::Slot()
		.HAlign(HAlign_Fill)
		.VAlign(VAlign_Fill)
		[
			SNew(SOverlay)
			.Visibility(this, &SFrontierOverlayWidget::GetPlayingHudVisibility)

			// Top-left roam location badge
			+ SOverlay::Slot()
			.HAlign(HAlign_Left)
			.VAlign(VAlign_Top)
			.Padding(FMargin(32.0f, 24.0f, 0.0f, 0.0f))
			[
				SNew(SBorder)
				.Visibility(this, &SFrontierOverlayWidget::GetRoamBadgeVisibility)
				.BorderImage(WhiteBrush)
				.BorderBackgroundColor(FrontierPalette::InkHud)
				.Padding(FMargin(18.0f, 10.0f))
				[
					SNew(STextBlock)
					.Text(FText::FromString(TEXT("圣城广场   /   自由漫游")))
					.Font(MakeFont(17.0f, true))
					.ColorAndOpacity(FrontierPalette::Ivory)
				]
			]

			// Move the challenge clock clear of the bottle's arc during the emote.
			+ SOverlay::Slot()
			.HAlign(HAlign_Fill)
			.VAlign(VAlign_Top)
			.Padding(FMargin(28.0f, 22.0f, 28.0f, 0.0f))
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().FillWidth(TAttribute<float>::CreateLambda([ShotActive](){ return ShotActive() ? 0.f : 1.f; }))
				[ SNullWidget::NullWidget ]
				+ SHorizontalBox::Slot().AutoWidth()
			[
				SNew(SBox)
				.Visibility(this, &SFrontierOverlayWidget::GetChallengeBarVisibility)
				.WidthOverride(454.0f)
				.HeightOverride(52.0f)
				[
					SNew(SBorder)
					.BorderImage(WhiteBrush)
					.BorderBackgroundColor(FrontierPalette::Ink)
					.Padding(FMargin(22.0f, 0.0f, 22.0f, 3.0f))
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot()
						.FillWidth(1.0f)
						.HAlign(HAlign_Left)
						.VAlign(VAlign_Center)
						[
							SNew(STextBlock)
							.Text(this, &SFrontierOverlayWidget::GetWaveText)
							.Font(MakeFont(16.0f, true))
							.ColorAndOpacity(FrontierPalette::Gold)
						]
						+ SHorizontalBox::Slot()
						.AutoWidth()
						.HAlign(HAlign_Center)
						.VAlign(VAlign_Center)
						[
							SNew(STextBlock)
							.Text(this, &SFrontierOverlayWidget::GetTimerText)
							.Font(MakeFont(20.0f, true))
							.ColorAndOpacity(FrontierPalette::Ivory)
						]
						+ SHorizontalBox::Slot()
						.FillWidth(1.0f)
						.HAlign(HAlign_Right)
						.VAlign(VAlign_Center)
						[
							SNew(STextBlock)
							.Text(this, &SFrontierOverlayWidget::GetKillsText)
							.Font(MakeFont(16.0f, true))
							.ColorAndOpacity(FrontierPalette::Ivory)
						]
					]
				]
			]
				+ SHorizontalBox::Slot().FillWidth(1.f)
				[ SNullWidget::NullWidget ]
			]

			// Center wave transition notice
			+ SOverlay::Slot()
			.HAlign(HAlign_Center)
			.VAlign(VAlign_Top)
			.Padding(FMargin(0.0f, 108.0f, 0.0f, 0.0f))
			[
				SNew(STextBlock)
				.Visibility(this, &SFrontierOverlayWidget::GetWaveToastVisibility)
				.Text(FText::FromString(TEXT("下一波即将抵达")))
				.Font(MakeFont(19.0f, true))
				.ColorAndOpacity(FrontierPalette::Ivory)
				.ShadowOffset(FVector2D(1.0f, 2.0f))
				.ShadowColorAndOpacity(FLinearColor(0.0f, 0.0f, 0.0f, 0.75f))
			]

			// Center-upper plaza prop / grapple feedback toast
			+ SOverlay::Slot()
			.HAlign(HAlign_Center)
			.VAlign(VAlign_Top)
			.Padding(FMargin(0.0f, 88.0f, 0.0f, 0.0f))
			[
				SNew(SBorder)
				.Visibility(this, &SFrontierOverlayWidget::GetPropToastVisibility)
				.BorderImage(WhiteBrush)
				.BorderBackgroundColor(FrontierPalette::Ink)
				.Padding(FMargin(20.0f, 9.0f))
				[
					SNew(STextBlock)
					.Text(this, &SFrontierOverlayWidget::GetPropToastText)
					.Font(MakeFont(16.0f, true))
					.ColorAndOpacity(FrontierPalette::Gold)
				]
			]

			// Center-upper combat alert banner (Boss Phase 2 Enrage / Shield Surge)
			+ SOverlay::Slot()
			.HAlign(HAlign_Center)
			.VAlign(VAlign_Top)
			.Padding(FMargin(0.0f, 92.0f, 0.0f, 0.0f))
			[
				SNew(SBorder)
				.Visibility(this, &SFrontierOverlayWidget::GetCombatBannerVisibility)
				.BorderImage(WhiteBrush)
				.BorderBackgroundColor(FLinearColor(0.56f, 0.09f, 0.06f, 0.90f))
				.Padding(FMargin(22.0f, 6.0f))
				[
					SNew(STextBlock)
					.Text(this, &SFrontierOverlayWidget::GetCombatBannerText)
					.Font(MakeFont(15.0f, true))
					.ColorAndOpacity(FrontierPalette::Gold)
				]
			]

			// Top-center Boss HP bar (active during Wave 4 Boss or Mountain Shrine Boss trial)
			+ SOverlay::Slot()
			.HAlign(HAlign_Center)
			.VAlign(VAlign_Top)
			.Padding(FMargin(0.0f, 146.0f, 0.0f, 0.0f))
			[
				SNew(SBox)
				.Visibility(this, &SFrontierOverlayWidget::GetBossBarVisibility)
				.WidthOverride(440.0f)
				[
					SNew(SBorder)
					.BorderImage(WhiteBrush)
					.BorderBackgroundColor(FrontierPalette::PlaqueBorder)
					.Padding(FMargin(1.0f))
					[
						SNew(SBorder)
						.BorderImage(WhiteBrush)
						.BorderBackgroundColor(FrontierPalette::Ink)
						.Padding(FMargin(14.0f, 7.0f))
						[
							SNew(SVerticalBox)
							+ SVerticalBox::Slot()
							.AutoHeight()
							.HAlign(HAlign_Center)
							.Padding(FMargin(0.0f, 0.0f, 0.0f, 5.0f))
							[
								SNew(STextBlock)
								.Text(this, &SFrontierOverlayWidget::GetBossNameText)
								.Font(MakeFont(15.0f, true))
								.ColorAndOpacity(FrontierPalette::Gold)
							]
							+ SVerticalBox::Slot()
							.AutoHeight()
							[
								SNew(SBox)
								.HeightOverride(9.0f)
								[
									SNew(SBorder)
									.BorderImage(WhiteBrush)
									.BorderBackgroundColor(FLinearColor(0.08f, 0.06f, 0.05f, 0.95f))
									.Padding(FMargin(0.0f))
									[
										SNew(SProgressBar)
										.BackgroundImage(FCoreStyle::Get().GetBrush("NoBrush"))
										.FillImage(WhiteBrush)
										.BorderPadding(FVector2D::ZeroVector)
										.FillColorAndOpacity_Lambda([Owner = OwnerController]()
										{
											const bool bEnraged = Owner.IsValid() && Owner->IsActiveBossEnraged();
											return bEnraged
												? FSlateColor(FLinearColor(1.0f, 0.36f, 0.08f, 1.0f))
												: FSlateColor(FLinearColor(0.86f, 0.19f, 0.14f, 1.0f));
										})
										.Percent_Lambda([Owner = OwnerController]() -> TOptional<float>
										{
											return Owner.IsValid() ? Owner->GetActiveBossHealthFraction() : 0.0f;
										})
									]
								]
							]
						]
					]
				]
			]

			// Center-lower [E] interactable prop prompt
			+ SOverlay::Slot()
			.HAlign(HAlign_Center)
			.VAlign(VAlign_Bottom)
			.Padding(FMargin(0.0f, 0.0f, 0.0f, 118.0f))
			[
				SNew(SBorder)
				.Visibility(this, &SFrontierOverlayWidget::GetPropPromptVisibility)
				.BorderImage(WhiteBrush)
				.BorderBackgroundColor(FrontierPalette::Ink)
				.Padding(FMargin(22.0f, 10.0f))
				[
					SNew(STextBlock)
					.Text(this, &SFrontierOverlayWidget::GetPropPromptText)
					.Font(MakeFont(16.0f, true))
					.ColorAndOpacity(FrontierPalette::Ivory)
				]
			]

			// Bottom-left active temporary plaza buffs pill (Speed / LowGrav / FastReload countdown)
			+ SOverlay::Slot()
			.HAlign(HAlign_Left)
			.VAlign(VAlign_Bottom)
			.Padding(FMargin(28.0f, 0.0f, 0.0f, 134.0f))
			[
				SNew(SBorder)
				.Visibility_Lambda([Owner = OwnerController]()
				{
					return (Owner.IsValid() && !Owner->GetActiveBuffsSummary().IsEmpty())
						? EVisibility::HitTestInvisible
						: EVisibility::Collapsed;
				})
				.BorderImage(WhiteBrush)
				.BorderBackgroundColor(FrontierPalette::Ink)
				.Padding(FMargin(12.0f, 5.0f))
				[
					SNew(STextBlock)
					.Text_Lambda([Owner = OwnerController]()
					{
						return Owner.IsValid() ? FText::FromString(Owner->GetActiveBuffsSummary()) : FText::GetEmpty();
					})
					.Font(MakeFont(12.0f, true))
					.ColorAndOpacity(FrontierPalette::Aqua)
				]
			]

			// Bottom-left Arena Vitals card (Shield + Health; non-progression per-run)
			+ SOverlay::Slot()
			.HAlign(HAlign_Left)
			.VAlign(VAlign_Bottom)
			.Padding(FMargin(28.0f, 0.0f, 0.0f, 74.0f))
			[
				SNew(SBox)
				.Visibility(this, &SFrontierOverlayWidget::GetVitalsBarVisibility)
				.WidthOverride(304.0f)
				[
					SNew(SBorder)
					.BorderImage(WhiteBrush)
					.BorderBackgroundColor_Lambda([Owner = OwnerController]()
					{
						const float BreakA = Owner.IsValid() ? Owner->GetPlayerShieldBreakFlashAlpha() : 0.0f;
						return (BreakA > 0.04f)
							? FSlateColor(FLinearColor::LerpUsingHSV(FrontierPalette::PlaqueBorder, FrontierPalette::Aqua, BreakA))
							: FSlateColor(FrontierPalette::PlaqueBorder);
					})
					.Padding_Lambda([Owner = OwnerController]()
					{
						const float BreakA = Owner.IsValid() ? Owner->GetPlayerShieldBreakFlashAlpha() : 0.0f;
						return (BreakA > 0.04f) ? FMargin(2.0f) : FMargin(1.0f);
					})
					[
						SNew(SBorder)
						.BorderImage(WhiteBrush)
						.BorderBackgroundColor(FrontierPalette::Ink)
						.Padding(FMargin(14.0f, 8.0f))
						[
							SNew(SVerticalBox)
							+ SVerticalBox::Slot()
							.AutoHeight()
							.Padding(FMargin(0.0f, 0.0f, 0.0f, 5.0f))
							[
								SNew(STextBlock)
								.Text(this, &SFrontierOverlayWidget::GetVitalsText)
								.Font(MakeFont(13.0f, true))
								.ColorAndOpacity(FrontierPalette::Ivory)
							]
							+ SVerticalBox::Slot()
							.AutoHeight()
							.Padding(FMargin(0.0f, 0.0f, 0.0f, 4.0f))
							[
								SNew(SBox)
								.HeightOverride(6.0f)
								[
									SNew(SBorder)
									.BorderImage(WhiteBrush)
									.BorderBackgroundColor(FLinearColor(0.06f, 0.10f, 0.14f, 0.95f))
									.Padding(FMargin(0.0f))
									[
										SNew(SProgressBar)
										.BackgroundImage(FCoreStyle::Get().GetBrush("NoBrush"))
										.FillImage(WhiteBrush)
										.BorderPadding(FVector2D::ZeroVector)
										.FillColorAndOpacity(FLinearColor(0.22f, 0.72f, 0.98f, 1.0f))
										.Percent_Lambda([Owner = OwnerController]() -> TOptional<float>
										{
											return Owner.IsValid() ? Owner->GetPlayerShieldFraction() : 1.0f;
										})
									]
								]
							]
							+ SVerticalBox::Slot()
							.AutoHeight()
							[
								SNew(SBox)
								.HeightOverride(8.0f)
								[
									SNew(SBorder)
									.BorderImage(WhiteBrush)
									.BorderBackgroundColor(FLinearColor(0.12f, 0.05f, 0.05f, 0.95f))
									.Padding(FMargin(0.0f))
									[
										SNew(SProgressBar)
										.BackgroundImage(FCoreStyle::Get().GetBrush("NoBrush"))
										.FillImage(WhiteBrush)
										.BorderPadding(FVector2D::ZeroVector)
										.FillColorAndOpacity(FLinearColor(0.86f, 0.23f, 0.16f, 1.0f))
										.Percent_Lambda([Owner = OwnerController]() -> TOptional<float>
										{
											return Owner.IsValid() ? Owner->GetPlayerHealthFraction() : 1.0f;
										})
									]
								]
							]
						]
					]
				]
			]

			// Bottom-left control strip
			+ SOverlay::Slot()
			.HAlign(HAlign_Left)
			.VAlign(VAlign_Bottom)
			.Padding(TAttribute<FMargin>::CreateLambda([ShotActive]()
			{
				// Reserve the width of the right-hand badge only while it's visible.
				return FMargin(28.0f, 0.0f, ShotActive() ? 28.0f : 370.0f, 24.0f);
			}))
			[
				SNew(SScaleBox)
				.Stretch(EStretch::ScaleToFit)
				.StretchDirection(EStretchDirection::DownOnly)
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot()
					.AutoHeight()
					[
						SNew(SBorder)
						.BorderImage(WhiteBrush)
						.BorderBackgroundColor(FrontierPalette::InkHud)
						.Padding(FMargin(18.0f, 11.0f))
						[
							SNew(SHorizontalBox)
							+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
							[
								SNew(STextBlock)
								.Visibility_Lambda([ShotActive]() { return ShotActive() ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
								.Text(FText::FromString(TEXT("嘉豪 · 投篮     ")))
								.Font(MakeFont(15.0f, true))
								.ColorAndOpacity(FrontierPalette::Gold)
							]
							+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
							[
								SNew(STextBlock)
								.Text(this, &SFrontierOverlayWidget::GetControlTipText)
								.Font(MakeFont(14.0f, false))
								.ColorAndOpacity(FrontierPalette::Ivory)
							]
						]
					]
					+ SVerticalBox::Slot()
					.AutoHeight()
					[
						SNew(SBox)
						.HeightOverride(3.0f)
						.Visibility_Lambda([ShotActive]() { return ShotActive() ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
						[
							SNew(SProgressBar)
							.BackgroundImage(FCoreStyle::Get().GetBrush("NoBrush"))
							.FillImage(WhiteBrush)
							.FillColorAndOpacity(FrontierPalette::Gold)
							.Percent_Lambda([Owner = OwnerController]() -> TOptional<float>
							{
								return Owner.IsValid() ? FMath::Clamp(Owner->GetJumpShotProgress(), 0.0f, 1.0f) : 0.0f;
							})
						]
					]
				]
			]

			// Bottom-right 8-slot quick weapon dock (1 AWM .. 0 C4, 3 Knife) with live empty-mag warnings
			+ SOverlay::Slot()
			.HAlign(HAlign_Right)
			.VAlign(VAlign_Bottom)
			.Padding(FMargin(0.0f, 0.0f, 28.0f, 88.0f))
			[
				SNew(SHorizontalBox)
				.Visibility_Lambda([Owner = OwnerController, ShotActive]()
				{
					if (ShotActive()) return EVisibility::Collapsed;
					if (Owner.IsValid() && Owner->GetSniperScopeOverlayAlpha() > 0.55f) return EVisibility::Collapsed;
					return EVisibility::HitTestInvisible;
				})
				+ SHorizontalBox::Slot().AutoWidth().Padding(FMargin(2.0f, 0.0f)) [ MakeWeaponDockSlot(EFrontierWeaponId::AWM, TEXT("1 AWM")) ]
				+ SHorizontalBox::Slot().AutoWidth().Padding(FMargin(2.0f, 0.0f)) [ MakeWeaponDockSlot(EFrontierWeaponId::Revolver, TEXT("5 左轮")) ]
				+ SHorizontalBox::Slot().AutoWidth().Padding(FMargin(2.0f, 0.0f)) [ MakeWeaponDockSlot(EFrontierWeaponId::Winchester, TEXT("6 连珠")) ]
				+ SHorizontalBox::Slot().AutoWidth().Padding(FMargin(2.0f, 0.0f)) [ MakeWeaponDockSlot(EFrontierWeaponId::CoachShotgun, TEXT("7 霰弹")) ]
				+ SHorizontalBox::Slot().AutoWidth().Padding(FMargin(2.0f, 0.0f)) [ MakeWeaponDockSlot(EFrontierWeaponId::Gatling, TEXT("8 加特林")) ]
				+ SHorizontalBox::Slot().AutoWidth().Padding(FMargin(2.0f, 0.0f)) [ MakeWeaponDockSlot(EFrontierWeaponId::RailRifle, TEXT("9 磁轨")) ]
				+ SHorizontalBox::Slot().AutoWidth().Padding(FMargin(2.0f, 0.0f)) [ MakeWeaponDockSlot(EFrontierWeaponId::PlungerDetonator, TEXT("0 C4")) ]
				+ SHorizontalBox::Slot().AutoWidth().Padding(FMargin(2.0f, 0.0f)) [ MakeWeaponDockSlot(EFrontierWeaponId::Knife, TEXT("3 刀")) ]
			]

			// Bottom-right Jiahao weapon/knife & ammo bar
			+ SOverlay::Slot()
			.HAlign(HAlign_Right)
			.VAlign(VAlign_Bottom)
			.Padding(FMargin(0.0f, 0.0f, 28.0f, 24.0f))
			[
				SNew(SBox)
				.Visibility_Lambda([ShotActive]() { return ShotActive() ? EVisibility::Collapsed : EVisibility::HitTestInvisible; })
				.WidthOverride(326.0f)
				.HeightOverride(58.0f)
				[
					SNew(SBorder)
					.BorderImage(WhiteBrush)
					.BorderBackgroundColor(FrontierPalette::Ink)
					.Padding(FMargin(18.0f, 0.0f, 18.0f, 0.0f))
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot()
						.FillWidth(1.0f)
						.HAlign(HAlign_Left)
						.VAlign(VAlign_Center)
						[
							SNew(STextBlock)
							.Text(this, &SFrontierOverlayWidget::GetWeaponNameText)
							.Font(MakeFont(17.0f, true))
							.ColorAndOpacity(FrontierPalette::Gold)
						]
						+ SHorizontalBox::Slot()
						.AutoWidth()
						.HAlign(HAlign_Right)
						.VAlign(VAlign_Center)
						.Padding(FMargin(12.0f, 0.0f, 0.0f, 0.0f))
						[
							SNew(STextBlock)
							.Text(this, &SFrontierOverlayWidget::GetAmmoText)
							.Font(MakeFont(19.0f, true))
							.ColorAndOpacity_Lambda([Owner = OwnerController]()
							{
								if (Owner.IsValid() && !Owner->IsActiveWeaponMelee())
								{
									const int32 Cur = Owner->GetChallengeAmmo();
									const int32 MaxA = FMath::Max(1, Owner->GetActiveWeaponMaxAmmo());
									if (Cur == 0) return FSlateColor(FLinearColor(0.98f, 0.24f, 0.16f, 1.0f));
									if (Cur <= FMath::Max(1, MaxA / 4)) return FSlateColor(FrontierPalette::HitOrange);
								}
								return FSlateColor(FrontierPalette::Ivory);
							})
						]
					]
				]
			]
		]

		// Layer 3: Stage 4 Jiahao 3D Portrait Studio Overlay (F6)
		+ SOverlay::Slot()
		.HAlign(HAlign_Fill)
		.VAlign(VAlign_Fill)
		[
			SNew(SOverlay)
			.Visibility(this, &SFrontierOverlayWidget::GetPortraitStudioVisibility)

			// Fullscreen original artwork is painted aspect-fitted inside OnPaint to avoid SImage thumbnail shrink.

			// Top-left title block (hidden during reference art view or H hide)
			+ SOverlay::Slot()
			.HAlign(HAlign_Left)
			.VAlign(VAlign_Top)
			.Padding(FMargin(48.0f, 32.0f, 0.0f, 0.0f))
			[
				SNew(SVerticalBox)
				.Visibility(this, &SFrontierOverlayWidget::GetPortraitChromeVisibility)
				+ SVerticalBox::Slot()
				.AutoHeight()
				.Padding(FMargin(0.0f, 0.0f, 0.0f, 6.0f))
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot()
					.AutoWidth()
					.VAlign(VAlign_Center)
					.Padding(FMargin(0.0f, 0.0f, 12.0f, 0.0f))
					[
						SNew(SFrontierCompassRose)
					]
					+ SHorizontalBox::Slot()
					.AutoWidth()
					.VAlign(VAlign_Center)
					[
						SNew(STextBlock)
						.Text(FText::FromString(TEXT("圣 城 广 场   /   1 8 9 5")))
						.Font(MakeFont(15.0f, true))
						.ColorAndOpacity(FrontierPalette::Gold)
						.ShadowOffset(FVector2D(1.0f, 2.0f))
						.ShadowColorAndOpacity(FLinearColor(0.0f, 0.0f, 0.0f, 0.7f))
					]
				]
				+ SVerticalBox::Slot()
				.AutoHeight()
				[
					SNew(STextBlock)
					.Text(FText::FromString(TEXT("嘉豪")))
					.Font(MakeFont(56.0f, true))
					.ColorAndOpacity(FrontierPalette::Ivory)
					.ShadowOffset(FVector2D(2.0f, 3.0f))
					.ShadowColorAndOpacity(FLinearColor(0.0f, 0.0f, 0.0f, 0.72f))
				]
			]

			// Top-right actions: 查看原画 (Tab) + 返回 (Esc)
			+ SOverlay::Slot()
			.HAlign(HAlign_Right)
			.VAlign(VAlign_Top)
			.Padding(FMargin(0.0f, 34.0f, 48.0f, 0.0f))
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot()
				.AutoWidth()
				.Padding(FMargin(0.0f, 0.0f, 10.0f, 0.0f))
				[
					MakePortraitTabButton(
						TEXT("art"),
						TAttribute<FText>::CreateSP(this, &SFrontierOverlayWidget::GetPortraitArtLabel),
						TAttribute<bool>::CreateSP(this, &SFrontierOverlayWidget::IsPortraitArtActive),
						118.0f)
				]
				+ SHorizontalBox::Slot()
				.AutoWidth()
				[
					MakePortraitTabButton(
						TEXT("exit"),
						FText::FromString(TEXT("返回")),
						false,
						78.0f)
				]
			]

			// Bottom control row: 4 view presets | hints | kit / spin / quality
			+ SOverlay::Slot()
			.HAlign(HAlign_Fill)
			.VAlign(VAlign_Bottom)
			.Padding(FMargin(48.0f, 0.0f, 48.0f, 34.0f))
			[
				SNew(SHorizontalBox)
				.Visibility(this, &SFrontierOverlayWidget::GetPortraitChromeVisibility)

				+ SHorizontalBox::Slot()
				.AutoWidth()
				.Padding(FMargin(0.0f, 0.0f, 4.0f, 0.0f))
				[
					MakePortraitTabButton(TEXT("0"), FText::FromString(TEXT("面部")),
						TAttribute<bool>::CreateSP(this, &SFrontierOverlayWidget::IsPortraitPresetActive, 0), 78.0f)
				]
				+ SHorizontalBox::Slot()
				.AutoWidth()
				.Padding(FMargin(0.0f, 0.0f, 4.0f, 0.0f))
				[
					MakePortraitTabButton(TEXT("1"), FText::FromString(TEXT("半身")),
						TAttribute<bool>::CreateSP(this, &SFrontierOverlayWidget::IsPortraitPresetActive, 1), 78.0f)
				]
				+ SHorizontalBox::Slot()
				.AutoWidth()
				.Padding(FMargin(0.0f, 0.0f, 4.0f, 0.0f))
				[
					MakePortraitTabButton(TEXT("2"), FText::FromString(TEXT("全身")),
						TAttribute<bool>::CreateSP(this, &SFrontierOverlayWidget::IsPortraitPresetActive, 2), 78.0f)
				]
				+ SHorizontalBox::Slot()
				.AutoWidth()
				[
					MakePortraitTabButton(TEXT("3"), FText::FromString(TEXT("背面")),
						TAttribute<bool>::CreateSP(this, &SFrontierOverlayWidget::IsPortraitPresetActive, 3), 78.0f)
				]

				+ SHorizontalBox::Slot()
				.FillWidth(1.0f)
				.HAlign(HAlign_Center)
				.VAlign(VAlign_Center)
				[
					SNew(STextBlock)
					.Text(this, &SFrontierOverlayWidget::GetPortraitTipText)
					.Font(MakeFont(14.0f, false))
					.ColorAndOpacity(FrontierPalette::Ivory)
					.ShadowOffset(FVector2D(1.0f, 2.0f))
					.ShadowColorAndOpacity(FLinearColor(0.0f, 0.0f, 0.0f, 0.72f))
				]

				+ SHorizontalBox::Slot()
				.AutoWidth()
				.Padding(FMargin(0.0f, 0.0f, 10.0f, 0.0f))
				[
					MakePortraitTabButton(
						TEXT("kit"),
						TAttribute<FText>::CreateSP(this, &SFrontierOverlayWidget::GetPortraitKitLabel),
						TAttribute<bool>::CreateSP(this, &SFrontierOverlayWidget::IsPortraitKitActive),
						96.0f)
				]
				+ SHorizontalBox::Slot()
				.AutoWidth()
				.Padding(FMargin(0.0f, 0.0f, 10.0f, 0.0f))
				[
					MakePortraitTabButton(
						TEXT("spin"),
						TAttribute<FText>::CreateSP(this, &SFrontierOverlayWidget::GetPortraitSpinLabel),
						TAttribute<bool>::CreateSP(this, &SFrontierOverlayWidget::IsPortraitSpinActive),
						112.0f)
				]
				+ SHorizontalBox::Slot()
				.AutoWidth()
				[
					MakePortraitTabButton(
						TEXT("quality"),
						TAttribute<FText>::CreateSP(this, &SFrontierOverlayWidget::GetPortraitQualityLabel),
						false,
						102.0f)
				]
			]
		]

		// Layer 4: Stage 5 Atlas 20-Map Browser Overlay (F7)
		+ SOverlay::Slot()
		.HAlign(HAlign_Left)
		.VAlign(VAlign_Fill)
		.Padding(FMargin(42.0f, 36.0f, 0.0f, 36.0f))
		[
			SNew(SBox)
			.Visibility(this, &SFrontierOverlayWidget::GetAtlasSelectVisibility)
			.WidthOverride(448.0f)
			[
				SNew(SBorder)
				.BorderImage(WhiteBrush)
				.BorderBackgroundColor(FrontierPalette::PlaqueBorder)
				.Padding(FMargin(1.5f))
				[
					SNew(SBorder)
					.BorderImage(WhiteBrush)
					.BorderBackgroundColor(FLinearColor(0.047f, 0.032f, 0.023f, 0.92f))
					.Padding(FMargin(24.0f, 22.0f))
					[
						SNew(SVerticalBox)

						+ SVerticalBox::Slot()
						.AutoHeight()
						.Padding(FMargin(0.0f, 0.0f, 0.0f, 6.0f))
						[
							SNew(STextBlock)
							.Text(FText::FromString(TEXT("场景漫游   /   20 张地图")))
							.Font(MakeFont(22.0f, true))
							.ColorAndOpacity(FrontierPalette::Ivory)
						]

						+ SVerticalBox::Slot()
						.AutoHeight()
						.Padding(FMargin(0.0f, 0.0f, 0.0f, 16.0f))
						[
							SNew(STextBlock)
							.Text(this, &SFrontierOverlayWidget::GetAtlasProgressText)
							.Font(MakeFont(13.0f, false))
							.ColorAndOpacity(FrontierPalette::Gold)
						]

						// 5 Category tabs: 边境 / 列车 / 竞速 / 终章 / 异度
						+ SVerticalBox::Slot()
						.AutoHeight()
						.Padding(FMargin(0.0f, 0.0f, 0.0f, 14.0f))
						[
							SNew(SHorizontalBox)
							+ SHorizontalBox::Slot().FillWidth(1.0f).Padding(FMargin(0, 0, 4, 0))
							[
								SNew(SButton).ButtonStyle(&TransparentButtonStyle).Cursor(EMouseCursor::Hand).ContentPadding(FMargin(0))
								.OnClicked(this, &SFrontierOverlayWidget::HandleAtlasCategoryClicked, 0)
								[
									SNew(SBorder).BorderImage(WhiteBrush).Padding(FMargin(0, 8))
									.BorderBackgroundColor_Lambda([this]() { return IsAtlasCategoryActive(0) ? FrontierPalette::Gold : FLinearColor(0.14f, 0.09f, 0.06f, 0.9f); })
									.HAlign(HAlign_Center)
									[
										SNew(STextBlock).Text(FText::FromString(TEXT("边境"))).Font(MakeFont(14.0f, true))
										.ColorAndOpacity_Lambda([this]() { return IsAtlasCategoryActive(0) ? FLinearColor(0.12f, 0.07f, 0.05f, 1.0f) : FrontierPalette::Ivory; })
									]
								]
							]
							+ SHorizontalBox::Slot().FillWidth(1.0f).Padding(FMargin(0, 0, 4, 0))
							[
								SNew(SButton).ButtonStyle(&TransparentButtonStyle).Cursor(EMouseCursor::Hand).ContentPadding(FMargin(0))
								.OnClicked(this, &SFrontierOverlayWidget::HandleAtlasCategoryClicked, 1)
								[
									SNew(SBorder).BorderImage(WhiteBrush).Padding(FMargin(0, 8))
									.BorderBackgroundColor_Lambda([this]() { return IsAtlasCategoryActive(1) ? FrontierPalette::Gold : FLinearColor(0.14f, 0.09f, 0.06f, 0.9f); })
									.HAlign(HAlign_Center)
									[
										SNew(STextBlock).Text(FText::FromString(TEXT("列车"))).Font(MakeFont(14.0f, true))
										.ColorAndOpacity_Lambda([this]() { return IsAtlasCategoryActive(1) ? FLinearColor(0.12f, 0.07f, 0.05f, 1.0f) : FrontierPalette::Ivory; })
									]
								]
							]
							+ SHorizontalBox::Slot().FillWidth(1.0f).Padding(FMargin(0, 0, 4, 0))
							[
								SNew(SButton).ButtonStyle(&TransparentButtonStyle).Cursor(EMouseCursor::Hand).ContentPadding(FMargin(0))
								.OnClicked(this, &SFrontierOverlayWidget::HandleAtlasCategoryClicked, 2)
								[
									SNew(SBorder).BorderImage(WhiteBrush).Padding(FMargin(0, 8))
									.BorderBackgroundColor_Lambda([this]() { return IsAtlasCategoryActive(2) ? FrontierPalette::Gold : FLinearColor(0.14f, 0.09f, 0.06f, 0.9f); })
									.HAlign(HAlign_Center)
									[
										SNew(STextBlock).Text(FText::FromString(TEXT("竞速"))).Font(MakeFont(14.0f, true))
										.ColorAndOpacity_Lambda([this]() { return IsAtlasCategoryActive(2) ? FLinearColor(0.12f, 0.07f, 0.05f, 1.0f) : FrontierPalette::Ivory; })
									]
								]
							]
							+ SHorizontalBox::Slot().FillWidth(1.0f).Padding(FMargin(0, 0, 4, 0))
							[
								SNew(SButton).ButtonStyle(&TransparentButtonStyle).Cursor(EMouseCursor::Hand).ContentPadding(FMargin(0))
								.OnClicked(this, &SFrontierOverlayWidget::HandleAtlasCategoryClicked, 3)
								[
									SNew(SBorder).BorderImage(WhiteBrush).Padding(FMargin(0, 8))
									.BorderBackgroundColor_Lambda([this]() { return IsAtlasCategoryActive(3) ? FrontierPalette::Gold : FLinearColor(0.14f, 0.09f, 0.06f, 0.9f); })
									.HAlign(HAlign_Center)
									[
										SNew(STextBlock).Text(FText::FromString(TEXT("终章"))).Font(MakeFont(14.0f, true))
										.ColorAndOpacity_Lambda([this]() { return IsAtlasCategoryActive(3) ? FLinearColor(0.12f, 0.07f, 0.05f, 1.0f) : FrontierPalette::Ivory; })
									]
								]
							]
							+ SHorizontalBox::Slot().FillWidth(1.0f)
							[
								SNew(SButton).ButtonStyle(&TransparentButtonStyle).Cursor(EMouseCursor::Hand).ContentPadding(FMargin(0))
								.OnClicked(this, &SFrontierOverlayWidget::HandleAtlasCategoryClicked, 4)
								[
									SNew(SBorder).BorderImage(WhiteBrush).Padding(FMargin(0, 8))
									.BorderBackgroundColor_Lambda([this]() { return IsAtlasCategoryActive(4) ? FrontierPalette::Gold : FLinearColor(0.14f, 0.09f, 0.06f, 0.9f); })
									.HAlign(HAlign_Center)
									[
										SNew(STextBlock).Text(FText::FromString(TEXT("异度"))).Font(MakeFont(14.0f, true))
										.ColorAndOpacity_Lambda([this]() { return IsAtlasCategoryActive(4) ? FLinearColor(0.12f, 0.07f, 0.05f, 1.0f) : FrontierPalette::Ivory; })
									]
								]
							]
						]

						// Up to 5 map slots in active category
						+ SVerticalBox::Slot().AutoHeight().Padding(FMargin(0, 0, 0, 8))
						[
							SNew(SButton).Visibility(this, &SFrontierOverlayWidget::GetAtlasSlotVisibility, 0)
							.ButtonStyle(&TransparentButtonStyle).Cursor(EMouseCursor::Hand).ContentPadding(FMargin(0))
							.OnClicked(this, &SFrontierOverlayWidget::HandleAtlasSlotClicked, 0)
							[
								SNew(SBorder).BorderImage(WhiteBrush).Padding(FMargin(14, 10))
								.BorderBackgroundColor_Lambda([this]() { return IsAtlasSlotActive(0) ? FrontierPalette::PrimaryNormal : FLinearColor(0.10f, 0.07f, 0.05f, 0.85f); })
								[
									SNew(SHorizontalBox)
									+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
									[ SNew(STextBlock).Text(this, &SFrontierOverlayWidget::GetAtlasSlotLabel, 0).Font(MakeFont(15.0f, true)).ColorAndOpacity(FrontierPalette::Ivory) ]
									+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
									[ SNew(STextBlock).Text(this, &SFrontierOverlayWidget::GetAtlasSlotBadge, 0).Font(MakeFont(12.0f, false)).ColorAndOpacity(FrontierPalette::Gold) ]
								]
							]
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(FMargin(0, 0, 0, 8))
						[
							SNew(SButton).Visibility(this, &SFrontierOverlayWidget::GetAtlasSlotVisibility, 1)
							.ButtonStyle(&TransparentButtonStyle).Cursor(EMouseCursor::Hand).ContentPadding(FMargin(0))
							.OnClicked(this, &SFrontierOverlayWidget::HandleAtlasSlotClicked, 1)
							[
								SNew(SBorder).BorderImage(WhiteBrush).Padding(FMargin(14, 10))
								.BorderBackgroundColor_Lambda([this]() { return IsAtlasSlotActive(1) ? FrontierPalette::PrimaryNormal : FLinearColor(0.10f, 0.07f, 0.05f, 0.85f); })
								[
									SNew(SHorizontalBox)
									+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
									[ SNew(STextBlock).Text(this, &SFrontierOverlayWidget::GetAtlasSlotLabel, 1).Font(MakeFont(15.0f, true)).ColorAndOpacity(FrontierPalette::Ivory) ]
									+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
									[ SNew(STextBlock).Text(this, &SFrontierOverlayWidget::GetAtlasSlotBadge, 1).Font(MakeFont(12.0f, false)).ColorAndOpacity(FrontierPalette::Gold) ]
								]
							]
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(FMargin(0, 0, 0, 8))
						[
							SNew(SButton).Visibility(this, &SFrontierOverlayWidget::GetAtlasSlotVisibility, 2)
							.ButtonStyle(&TransparentButtonStyle).Cursor(EMouseCursor::Hand).ContentPadding(FMargin(0))
							.OnClicked(this, &SFrontierOverlayWidget::HandleAtlasSlotClicked, 2)
							[
								SNew(SBorder).BorderImage(WhiteBrush).Padding(FMargin(14, 10))
								.BorderBackgroundColor_Lambda([this]() { return IsAtlasSlotActive(2) ? FrontierPalette::PrimaryNormal : FLinearColor(0.10f, 0.07f, 0.05f, 0.85f); })
								[
									SNew(SHorizontalBox)
									+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
									[ SNew(STextBlock).Text(this, &SFrontierOverlayWidget::GetAtlasSlotLabel, 2).Font(MakeFont(15.0f, true)).ColorAndOpacity(FrontierPalette::Ivory) ]
									+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
									[ SNew(STextBlock).Text(this, &SFrontierOverlayWidget::GetAtlasSlotBadge, 2).Font(MakeFont(12.0f, false)).ColorAndOpacity(FrontierPalette::Gold) ]
								]
							]
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(FMargin(0, 0, 0, 8))
						[
							SNew(SButton).Visibility(this, &SFrontierOverlayWidget::GetAtlasSlotVisibility, 3)
							.ButtonStyle(&TransparentButtonStyle).Cursor(EMouseCursor::Hand).ContentPadding(FMargin(0))
							.OnClicked(this, &SFrontierOverlayWidget::HandleAtlasSlotClicked, 3)
							[
								SNew(SBorder).BorderImage(WhiteBrush).Padding(FMargin(14, 10))
								.BorderBackgroundColor_Lambda([this]() { return IsAtlasSlotActive(3) ? FrontierPalette::PrimaryNormal : FLinearColor(0.10f, 0.07f, 0.05f, 0.85f); })
								[
									SNew(SHorizontalBox)
									+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
									[ SNew(STextBlock).Text(this, &SFrontierOverlayWidget::GetAtlasSlotLabel, 3).Font(MakeFont(15.0f, true)).ColorAndOpacity(FrontierPalette::Ivory) ]
									+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
									[ SNew(STextBlock).Text(this, &SFrontierOverlayWidget::GetAtlasSlotBadge, 3).Font(MakeFont(12.0f, false)).ColorAndOpacity(FrontierPalette::Gold) ]
								]
							]
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(FMargin(0, 0, 0, 14))
						[
							SNew(SButton).Visibility(this, &SFrontierOverlayWidget::GetAtlasSlotVisibility, 4)
							.ButtonStyle(&TransparentButtonStyle).Cursor(EMouseCursor::Hand).ContentPadding(FMargin(0))
							.OnClicked(this, &SFrontierOverlayWidget::HandleAtlasSlotClicked, 4)
							[
								SNew(SBorder).BorderImage(WhiteBrush).Padding(FMargin(14, 10))
								.BorderBackgroundColor_Lambda([this]() { return IsAtlasSlotActive(4) ? FrontierPalette::PrimaryNormal : FLinearColor(0.10f, 0.07f, 0.05f, 0.85f); })
								[
									SNew(SHorizontalBox)
									+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
									[ SNew(STextBlock).Text(this, &SFrontierOverlayWidget::GetAtlasSlotLabel, 4).Font(MakeFont(15.0f, true)).ColorAndOpacity(FrontierPalette::Ivory) ]
									+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
									[ SNew(STextBlock).Text(this, &SFrontierOverlayWidget::GetAtlasSlotBadge, 4).Font(MakeFont(12.0f, false)).ColorAndOpacity(FrontierPalette::Gold) ]
								]
							]
						]

						// Selected map details
						+ SVerticalBox::Slot().AutoHeight().Padding(FMargin(0, 4, 0, 6))
						[
							SNew(STextBlock)
							.Text(this, &SFrontierOverlayWidget::GetAtlasMapTitleText)
							.Font(MakeFont(17.0f, true))
							.ColorAndOpacity(FrontierPalette::Gold)
						]
						+ SVerticalBox::Slot().FillHeight(1.0f).Padding(FMargin(0, 0, 0, 14))
						[
							SNew(STextBlock)
							.Text(this, &SFrontierOverlayWidget::GetAtlasMapSubtitleText)
							.Font(MakeFont(13.0f, false))
							.ColorAndOpacity(FrontierPalette::Dim)
							.AutoWrapText(true)
						]

						// Walk / Fly / Back action row
						+ SVerticalBox::Slot().AutoHeight().Padding(FMargin(0, 0, 0, 8))
						[
							SNew(SHorizontalBox)
							+ SHorizontalBox::Slot().FillWidth(1.0f).Padding(FMargin(0, 0, 8, 0))
							[
								SNew(SButton).ButtonStyle(&TransparentButtonStyle).Cursor(EMouseCursor::Hand).ContentPadding(FMargin(0))
								.OnClicked(this, &SFrontierOverlayWidget::HandleAtlasWalkClicked)
								[
									SNew(SBorder).BorderImage(WhiteBrush).BorderBackgroundColor(FrontierPalette::PrimaryNormal).Padding(FMargin(0, 12)).HAlign(HAlign_Center)
									[ SNew(STextBlock).Text(FText::FromString(TEXT("步行漫游  Enter"))).Font(MakeFont(15.0f, true)).ColorAndOpacity(FrontierPalette::Ivory) ]
								]
							]
							+ SHorizontalBox::Slot().FillWidth(1.0f)
							[
								SNew(SButton).ButtonStyle(&TransparentButtonStyle).Cursor(EMouseCursor::Hand).ContentPadding(FMargin(0))
								.OnClicked(this, &SFrontierOverlayWidget::HandleAtlasFlyClicked)
								[
									SNew(SBorder).BorderImage(WhiteBrush).BorderBackgroundColor(FrontierPalette::SecondaryHover).Padding(FMargin(0, 12)).HAlign(HAlign_Center)
									[ SNew(STextBlock).Text(FText::FromString(TEXT("自由飞行  F"))).Font(MakeFont(15.0f, true)).ColorAndOpacity(FrontierPalette::Gold) ]
								]
							]
						]
						+ SVerticalBox::Slot().AutoHeight()
						[
							SNew(SButton).ButtonStyle(&TransparentButtonStyle).Cursor(EMouseCursor::Hand).ContentPadding(FMargin(0))
							.OnClicked(this, &SFrontierOverlayWidget::HandleAtlasExitClicked)
							[
								SNew(SBorder).BorderImage(WhiteBrush).BorderBackgroundColor(FrontierPalette::SecondaryNormal).Padding(FMargin(0, 10)).HAlign(HAlign_Center)
								[ SNew(STextBlock).Text(FText::FromString(TEXT("返回圣城广场  Esc / F7"))).Font(MakeFont(14.0f, false)).ColorAndOpacity(FrontierPalette::Ivory) ]
							]
						]
					]
				]
			]
		]

		// Layer 5: Atlas Walk / Fly minimal HUD
		+ SOverlay::Slot()
		.HAlign(HAlign_Fill)
		.VAlign(VAlign_Fill)
		[
			SNew(SOverlay)
			.Visibility(this, &SFrontierOverlayWidget::GetAtlasRoamHudVisibility)

			+ SOverlay::Slot()
			.HAlign(HAlign_Left)
			.VAlign(VAlign_Top)
			.Padding(FMargin(32.0f, 24.0f, 0.0f, 0.0f))
			[
				SNew(SBorder)
				.BorderImage(WhiteBrush)
				.BorderBackgroundColor(FrontierPalette::InkHud)
				.Padding(FMargin(18.0f, 10.0f))
				[
					SNew(STextBlock)
					.Text(this, &SFrontierOverlayWidget::GetAtlasRoamHeaderText)
					.Font(MakeFont(16.0f, true))
					.ColorAndOpacity(FrontierPalette::Ivory)
				]
			]

			+ SOverlay::Slot()
			.HAlign(HAlign_Left)
			.VAlign(VAlign_Bottom)
			.Padding(FMargin(28.0f, 0.0f, 0.0f, 24.0f))
			[
				SNew(SBorder)
				.BorderImage(WhiteBrush)
				.BorderBackgroundColor(FrontierPalette::InkHud)
				.Padding(FMargin(18.0f, 11.0f))
				[
					SNew(STextBlock)
					.Text(FText::FromString(TEXT("WASD 移动    鼠标 转向    Shift 加速    F 切换步行/飞行    R 复位    H 隐藏提示    Esc 返回选图")))
					.Font(MakeFont(14.0f, false))
					.ColorAndOpacity(FrontierPalette::Ivory)
				]
			]
		]

		// Layer 6: Optional FPS Readout (F4)
		+ SOverlay::Slot()
		.HAlign(HAlign_Right)
		.VAlign(VAlign_Top)
		.Padding(FMargin(0.0f, 20.0f, 24.0f, 0.0f))
		[
			SNew(SBorder)
			.Visibility(this, &SFrontierOverlayWidget::GetFpsVisibility)
			.BorderImage(WhiteBrush)
			.BorderBackgroundColor(FrontierPalette::InkHud)
			.Padding(FMargin(14.0f, 7.0f))
			[
				SNew(STextBlock)
				.Text(this, &SFrontierOverlayWidget::GetFpsText)
				.Font(MakeFont(14.0f, false))
				.ColorAndOpacity(FrontierPalette::Ivory)
			]
		]
	];
}

void SFrontierOverlayWidget::RefreshState()
{
	Invalidate(EInvalidateWidgetReason::Paint | EInvalidateWidgetReason::Visibility);
}

FSlateFontInfo SFrontierOverlayWidget::MakeFont(float Size, bool bBold) const
{
	return FSlateFontInfo(bBold ? BoldCompositeFont : RegularCompositeFont, Size);
}

TSharedRef<SWidget> SFrontierOverlayWidget::MakeMenuButton(
	int32 Index,
	TAttribute<FText> LabelAttr,
	TAttribute<FText> GlyphAttr,
	bool bPrimary)
{
	const FSlateBrush* WhiteBrush = FCoreStyle::Get().GetBrush("GenericWhiteBox");

	TSharedRef<SButton> Button = SNew(SButton)
		.ButtonStyle(&TransparentButtonStyle)
		.Cursor(EMouseCursor::Hand)
		.ContentPadding(FMargin(0.0f))
		.OnClicked(this, &SFrontierOverlayWidget::HandleButtonClicked, Index)
		[
			SNew(SBox)
			.WidthOverride(408.0f)
			.HeightOverride(58.0f)
			[
				SNew(SBorder)
				.BorderImage(WhiteBrush)
				.BorderBackgroundColor(this, &SFrontierOverlayWidget::GetButtonBorderColor, Index, bPrimary)
				.Padding(FMargin(1.5f))
				[
					SNew(SBorder)
					.BorderImage(WhiteBrush)
					.BorderBackgroundColor(this, &SFrontierOverlayWidget::GetButtonFillColor, Index, bPrimary)
					.Padding(FMargin(24.0f, 0.0f, 22.0f, 0.0f))
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot()
						.FillWidth(1.0f)
						.VAlign(VAlign_Center)
						[
							SNew(STextBlock)
							.Text(LabelAttr)
							.Font(MakeFont(19.0f, true))
							.ColorAndOpacity(FrontierPalette::Ivory)
						]
						+ SHorizontalBox::Slot()
						.AutoWidth()
						.VAlign(VAlign_Center)
						[
							SNew(STextBlock)
							.Text(GlyphAttr)
							.Font(MakeFont(20.0f, true))
							.ColorAndOpacity(FrontierPalette::Gold)
						]
					]
				]
			]
		];

	ButtonWidgets[Index] = Button;
	return Button;
}

static void DrawLineSeg(
	FSlateWindowElementList& OutDrawElements,
	int32 LayerId,
	const FGeometry& Geom,
	TArray<FVector2D>& Buf,
	const FVector2D& A,
	const FVector2D& B,
	const FLinearColor& Color,
	float Thickness)
{
	Buf.Reset();
	Buf.Add(A);
	Buf.Add(B);
	FSlateDrawElement::MakeLines(OutDrawElements, LayerId, Geom.ToPaintGeometry(), Buf, ESlateDrawEffect::None, Color, true, Thickness);
}

static void DrawPolyline3(
	FSlateWindowElementList& OutDrawElements,
	int32 LayerId,
	const FGeometry& Geom,
	TArray<FVector2D>& Buf,
	const FVector2D& A,
	const FVector2D& B,
	const FVector2D& C,
	const FLinearColor& Color,
	float Thickness)
{
	Buf.Reset();
	Buf.Add(A);
	Buf.Add(B);
	Buf.Add(C);
	FSlateDrawElement::MakeLines(OutDrawElements, LayerId, Geom.ToPaintGeometry(), Buf, ESlateDrawEffect::None, Color, true, Thickness);
}

static void DrawPolyline4(
	FSlateWindowElementList& OutDrawElements,
	int32 LayerId,
	const FGeometry& Geom,
	TArray<FVector2D>& Buf,
	const FVector2D& A,
	const FVector2D& B,
	const FVector2D& C,
	const FVector2D& D,
	const FLinearColor& Color,
	float Thickness)
{
	Buf.Reset();
	Buf.Add(A);
	Buf.Add(B);
	Buf.Add(C);
	Buf.Add(D);
	FSlateDrawElement::MakeLines(OutDrawElements, LayerId, Geom.ToPaintGeometry(), Buf, ESlateDrawEffect::None, Color, true, Thickness);
}

static void DrawDiamondOutline(
	FSlateWindowElementList& OutDrawElements,
	int32 LayerId,
	const FGeometry& Geom,
	TArray<FVector2D>& Buf,
	const FVector2D& Center,
	float Radius,
	const FLinearColor& Color,
	float Thickness)
{
	Buf.Reset();
	Buf.Add(Center + FVector2D(0.0f, -Radius));
	Buf.Add(Center + FVector2D(Radius, 0.0f));
	Buf.Add(Center + FVector2D(0.0f, Radius));
	Buf.Add(Center + FVector2D(-Radius, 0.0f));
	Buf.Add(Center + FVector2D(0.0f, -Radius));
	FSlateDrawElement::MakeLines(OutDrawElements, LayerId, Geom.ToPaintGeometry(), Buf, ESlateDrawEffect::None, Color, true, Thickness);
}

int32 SFrontierOverlayWidget::OnPaint(
	const FPaintArgs& Args,
	const FGeometry& AllottedGeometry,
	const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements,
	int32 LayerId,
	const FWidgetStyle& InWidgetStyle,
	bool bParentEnabled) const
{
	const FVector2D Size = AllottedGeometry.GetLocalSize();
	const FVector2D Center = Size * 0.5f;
	const FSlateBrush* WhiteBrush = FCoreStyle::Get().GetBrush("GenericWhiteBox");
	const EFrontierPlayMode Mode = GetPlayMode();
	const AFrontierPlayerController* PC = OwnerController.Get();
	const UFrontierChallengeManager* Mgr = PC ? PC->GetChallengeManager() : nullptr;

	if (Mode == EFrontierPlayMode::MainMenu || Mode == EFrontierPlayMode::Paused || Mode == EFrontierPlayMode::Finished)
	{
		const FSlateBrush& Scrim = (Mode == EFrontierPlayMode::Paused || Mode == EFrontierPlayMode::Finished)
			? PauseScrimBrush
			: MenuScrimBrush;
		FSlateDrawElement::MakeBox(
			OutDrawElements,
			LayerId,
			AllottedGeometry.ToPaintGeometry(),
			&Scrim,
			ESlateDrawEffect::None,
			FLinearColor::White);
		++LayerId;
	}
	else if (Mode == EFrontierPlayMode::PortraitStudio)
	{
		const AFrontierPortraitStudio* Studio = PC ? PC->GetPortraitStudio() : nullptr;
		if (Studio && Studio->IsShowingReferenceArt())
		{
			// Solid warm espresso backdrop + aspect-fitted full resolution original artwork (1672 x 941)
			FSlateDrawElement::MakeBox(
				OutDrawElements,
				LayerId,
				AllottedGeometry.ToPaintGeometry(),
				WhiteBrush,
				ESlateDrawEffect::None,
				FLinearColor::FromSRGBColor(FColor(17, 11, 7, 255)));

			const float ArtW = (JiahaoRefTexture.IsValid() && JiahaoRefTexture->GetSizeX() > 0)
				? static_cast<float>(JiahaoRefTexture->GetSizeX()) : 1672.0f;
			const float ArtH = (JiahaoRefTexture.IsValid() && JiahaoRefTexture->GetSizeY() > 0)
				? static_cast<float>(JiahaoRefTexture->GetSizeY()) : 941.0f;
			const float Scale = FMath::Min(Size.X / ArtW, Size.Y / ArtH);
			const FVector2D Fitted(ArtW * Scale, ArtH * Scale);
			const FVector2D TopLeft = (Size - Fitted) * 0.5f;

			FSlateDrawElement::MakeBox(
				OutDrawElements,
				LayerId + 1,
				AllottedGeometry.ToPaintGeometry(Fitted, FSlateLayoutTransform(TopLeft)),
				&JiahaoRefBrush,
				ESlateDrawEffect::None,
				FLinearColor::White);
			LayerId += 2;
		}
		else if (Studio && !Studio->IsHudHidden())
		{
			// Subtle top & bottom bars for crisp control legibility without washing out Jiahao
			FSlateDrawElement::MakeBox(
				OutDrawElements,
				LayerId,
				AllottedGeometry.ToPaintGeometry(FVector2D(Size.X, 112.0f), FSlateLayoutTransform(FVector2D(0.0f, Size.Y - 112.0f))),
				WhiteBrush,
				ESlateDrawEffect::None,
				FLinearColor(0.035f, 0.020f, 0.014f, 0.58f));
			++LayerId;
		}
	}
	else if (IsFrontierPlayingMode(Mode) && PC && !PC->IsJumpShotActive())
	{
		const float Zoom = PC ? PC->GetSniperScopeOverlayAlpha() : 0.0f;

		// 1. Sniper Scope Vignette + Mil-Dot Crosshair when ADS (matching native/hud.gd)
		if (Zoom > 0.08f)
		{
			const float Opacity = FMath::SmoothStep(0.27f, 0.92f, Zoom);
			const float ApertureDiameter = FMath::Min(Size.X, Size.Y) * 0.94f;
			const float HalfSq = ApertureDiameter * 0.5f;
			const FVector2D SqTopLeft(Center.X - HalfSq, Center.Y - HalfSq);
			FLinearColor MatteColor = FLinearColor::FromSRGBColor(FColor(4, 3, 2, 255));
			MatteColor.A = Opacity;

			// Circular aperture texture
			FSlateDrawElement::MakeBox(
				OutDrawElements,
				LayerId,
				AllottedGeometry.ToPaintGeometry(FVector2D(ApertureDiameter, ApertureDiameter), FSlateLayoutTransform(SqTopLeft)),
				&ScopeMaskBrush,
				ESlateDrawEffect::None,
				FLinearColor(1.0f, 1.0f, 1.0f, Opacity));

			// Matte bars around aperture square
			if (SqTopLeft.X > 0.0f)
			{
				FSlateDrawElement::MakeBox(OutDrawElements, LayerId,
					AllottedGeometry.ToPaintGeometry(FVector2D(SqTopLeft.X + 1.0f, Size.Y), FSlateLayoutTransform(FVector2D(0.0f, 0.0f))),
					WhiteBrush, ESlateDrawEffect::None, MatteColor);
				FSlateDrawElement::MakeBox(OutDrawElements, LayerId,
					AllottedGeometry.ToPaintGeometry(FVector2D(Size.X - (SqTopLeft.X + ApertureDiameter) + 1.0f, Size.Y),
						FSlateLayoutTransform(FVector2D(SqTopLeft.X + ApertureDiameter - 1.0f, 0.0f))),
					WhiteBrush, ESlateDrawEffect::None, MatteColor);
			}
			if (SqTopLeft.Y > 0.0f)
			{
				FSlateDrawElement::MakeBox(OutDrawElements, LayerId,
					AllottedGeometry.ToPaintGeometry(FVector2D(ApertureDiameter, SqTopLeft.Y + 1.0f), FSlateLayoutTransform(FVector2D(SqTopLeft.X, 0.0f))),
					WhiteBrush, ESlateDrawEffect::None, MatteColor);
				FSlateDrawElement::MakeBox(OutDrawElements, LayerId,
					AllottedGeometry.ToPaintGeometry(FVector2D(ApertureDiameter, Size.Y - (SqTopLeft.Y + ApertureDiameter) + 1.0f),
						FSlateLayoutTransform(FVector2D(SqTopLeft.X, SqTopLeft.Y + ApertureDiameter - 1.0f))),
					WhiteBrush, ESlateDrawEffect::None, MatteColor);
			}
			++LayerId;

			// Scope crosshairs & mil-dot ticks
			const float Radius = HalfSq * 0.91f;
			const FLinearColor ReticleInk(0.025f, 0.016f, 0.009f, Opacity);
			const FVector2D Dirs[4] = { FVector2D(1,0), FVector2D(0,1), FVector2D(-1,0), FVector2D(0,-1) };
			for (int32 i = 0; i < 4; ++i)
			{
				const FVector2D& V = Dirs[i];
				const FVector2D Ortho(-V.Y, V.X);
				DrawLineSeg(OutDrawElements, LayerId, AllottedGeometry, PaintLineBuf, Center + V * 7.0f, Center + V * Radius, ReticleInk, 1.8f);
				for (int32 j = 0; j < 6; ++j)
				{
					const FVector2D TickPos = Center + V * (28.0f + static_cast<float>(j) * 22.0f);
					DrawLineSeg(OutDrawElements, LayerId, AllottedGeometry, PaintLineBuf, TickPos - Ortho * 4.0f, TickPos + Ortho * 4.0f, ReticleInk, 1.4f);
				}
			}
			if (PC && PC->IsScopeTargetLocked() && Zoom > 0.55f)
			{
				const bool bHeadLock = PC->IsScopeHeadshotLocked();
				const FLinearColor LockCol = bHeadLock ? FrontierPalette::Gold : FrontierPalette::HitOrange;
				DrawDiamondOutline(OutDrawElements, LayerId, AllottedGeometry, PaintLineBuf, Center, bHeadLock ? 13.0f : 11.0f, FrontierPalette::Ink, 3.6f);
				DrawDiamondOutline(OutDrawElements, LayerId + 1, AllottedGeometry, PaintLineBuf, Center, bHeadLock ? 11.5f : 9.5f, LockCol, 2.0f);
				const FString LockLabel = bHeadLock ? TEXT("锁定 · 爆头") : TEXT("目标锁定");
				const FSlateFontInfo LockFont = MakeFont(12.5f, true);
				const FVector2D MeasuredL = FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(LockLabel, LockFont);
				const float LPillW = MeasuredL.X + 24.0f;
				const float LPillH = 26.0f;
				const FVector2D LPillPos(Center.X - LPillW * 0.5f, Center.Y + Radius * 0.43f);
				FSlateDrawElement::MakeBox(
					OutDrawElements, LayerId,
					AllottedGeometry.ToPaintGeometry(FVector2D(LPillW, LPillH), FSlateLayoutTransform(LPillPos)),
					WhiteBrush, ESlateDrawEffect::None, FLinearColor(0.05f, 0.03f, 0.02f, 0.88f));
				FSlateDrawElement::MakeText(
					OutDrawElements, LayerId + 1,
					AllottedGeometry.ToPaintGeometry(FVector2D(LPillW, LPillH), FSlateLayoutTransform(LPillPos + FVector2D(12.0f, FMath::Max(1.0f, (LPillH - MeasuredL.Y) * 0.5f - 2.0f)))),
					LockLabel, LockFont, ESlateDrawEffect::None, LockCol);
			}
			if (PC && PC->IsHoldingScopeBreath())
			{
				const FVector2D PillSize(92.0f, 24.0f);
				const FVector2D PillPos(Center.X - PillSize.X * 0.5f, Center.Y + Radius * 0.62f);
				FSlateDrawElement::MakeBox(
					OutDrawElements, LayerId,
					AllottedGeometry.ToPaintGeometry(PillSize, FSlateLayoutTransform(PillPos)),
					WhiteBrush, ESlateDrawEffect::None, FrontierPalette::Ink);
				FSlateDrawElement::MakeText(
					OutDrawElements, LayerId + 1,
					AllottedGeometry.ToPaintGeometry(PillSize, FSlateLayoutTransform(PillPos + FVector2D(16.0f, 3.0f))),
					TEXT("屏息稳狙"), MakeFont(14.0f, true), ESlateDrawEffect::None, FrontierPalette::Gold);
			}
			LayerId += 2;
		}

		// 1a-2. Subtle Peripheral Radial Kinetic Speed Lines during Frontier Slide & Grapple Flight
		const float SpeedA = PC ? PC->GetSpeedLinesAlpha() : 0.0f;
		if (SpeedA > 0.04f && Zoom < 0.5f)
		{
			const float HalfDiag = Center.Size();
			const float OuterR = HalfDiag * 0.98f;
			const float InnerR = HalfDiag * 0.77f;
			const float AnglesDeg[10] = { -162.0f, -148.0f, -134.0f, -46.0f, -32.0f, -18.0f, 18.0f, 36.0f, 144.0f, 162.0f };
			const FLinearColor StreakCol(0.95f, 0.92f, 0.84f, FMath::Clamp(SpeedA * 0.42f, 0.0f, 0.45f));
			for (int32 si = 0; si < 10; ++si)
			{
				const float Rad = FMath::DegreesToRadians(AnglesDeg[si]);
				const FVector2D Dir(FMath::Cos(Rad), FMath::Sin(Rad));
				DrawLineSeg(OutDrawElements, LayerId, AllottedGeometry, PaintLineBuf, Center + Dir * InnerR, Center + Dir * OuterR, StreakCol, 2.0f);
			}
			++LayerId;
		}

		// Convert viewport pixel coordinates to local Slate space cleanly across any resolution & DPI curve
		int32 VpW = 0, VpH = 0;
		if (PC)
		{
			PC->GetViewportSize(VpW, VpH);
		}
		const FVector2D ScreenToLocal(
			(VpW > 0) ? (Size.X / static_cast<float>(VpW)) : 1.0f,
			(VpH > 0) ? (Size.Y / static_cast<float>(VpH)) : 1.0f);

		// 2. 3D-Projected Markers: Golden Diamonds for Clockwork Birds & Overhead HP Bars for Enemies
		if (PC && PC->GetCachedTargetMarkers().Num() > 0)
		{
			const float ScopeClampR = FMath::Min(Size.X, Size.Y) * 0.42f;
			for (const FFrontierDroneScreenMarker& Marker : PC->GetCachedTargetMarkers())
			{
				if (!Marker.bVisible)
				{
					continue;
				}
				const FVector2D LocalPos(Marker.ScreenPos.X * ScreenToLocal.X, Marker.ScreenPos.Y * ScreenToLocal.Y);
				if (Zoom > 0.8f && FVector2D::Distance(LocalPos, Center) > ScopeClampR)
				{
					continue;
				}
				if (Marker.bIsEnemy)
				{
					if (Marker.bTelegraphing)
					{
						const FVector2D WarnPos(LocalPos.X - 11.0f, LocalPos.Y - (Marker.bIsBoss ? 22.0f : 26.0f));
						FSlateDrawElement::MakeBox(
							OutDrawElements, LayerId,
							AllottedGeometry.ToPaintGeometry(FVector2D(22.0f, 16.0f), FSlateLayoutTransform(WarnPos)),
							WhiteBrush, ESlateDrawEffect::None, FLinearColor(0.76f, 0.16f, 0.08f, 0.92f));
						FSlateDrawElement::MakeText(
							OutDrawElements, LayerId + 1,
							AllottedGeometry.ToPaintGeometry(FVector2D(22.0f, 16.0f), FSlateLayoutTransform(WarnPos + FVector2D(5.5f, -0.5f))),
							TEXT("!"), MakeFont(12.0f, true), ESlateDrawEffect::None, FrontierPalette::Gold);
					}
					if (Marker.bIsBoss)
					{
						continue; // Boss has dedicated top-center Boss HP bar
					}
					const float BarW = 50.0f;
					const float BarH = 5.5f;
					const float HpFrac = FMath::Clamp(Marker.HealthFraction, 0.0f, 1.0f);
					const FLinearColor FillCol = (HpFrac <= 0.35f)
						? FLinearColor(1.0f, 0.22f, 0.14f, 0.98f)
						: FLinearColor(0.92f, 0.44f, 0.18f, 0.96f);
					const FVector2D TopLeft(LocalPos.X - BarW * 0.5f, LocalPos.Y - BarH);
					FSlateDrawElement::MakeBox(
						OutDrawElements, LayerId,
						AllottedGeometry.ToPaintGeometry(FVector2D(BarW + 2.0f, BarH + 2.0f), FSlateLayoutTransform(TopLeft - FVector2D(1.0f, 1.0f))),
						WhiteBrush, ESlateDrawEffect::None, FrontierPalette::Ink);
					FSlateDrawElement::MakeBox(
						OutDrawElements, LayerId + 1,
						AllottedGeometry.ToPaintGeometry(FVector2D(BarW * HpFrac, BarH), FSlateLayoutTransform(TopLeft)),
						WhiteBrush, ESlateDrawEffect::None, FillCol);
				}
				else
				{
					DrawDiamondOutline(OutDrawElements, LayerId, AllottedGeometry, PaintLineBuf, LocalPos, 7.0f, FLinearColor(0.28f, 0.14f, 0.08f, 0.95f), 2.5f);
					DrawDiamondOutline(OutDrawElements, LayerId + 1, AllottedGeometry, PaintLineBuf, LocalPos, 5.2f, FrontierPalette::Gold, 1.8f);
				}
			}
			LayerId += 2;
		}

		// 2b. Grapple Anchor lock reticle [Q] over aimed overhead grapple_anchor
		if (PC && PC->GetPropManager() && PC->GetPropManager()->HasGrappleLock() && Zoom < 0.75f)
		{
			const FVector2D RawPos = PC->GetPropManager()->GetGrappleLockScreenPos();
			const FVector2D LocalPos(RawPos.X * ScreenToLocal.X, RawPos.Y * ScreenToLocal.Y);
			DrawDiamondOutline(OutDrawElements, LayerId, AllottedGeometry, PaintLineBuf, LocalPos, 15.0f, FrontierPalette::Ink, 4.0f);
			DrawDiamondOutline(OutDrawElements, LayerId + 1, AllottedGeometry, PaintLineBuf, LocalPos, 13.0f, FrontierPalette::Aqua, 2.4f);
			DrawDiamondOutline(OutDrawElements, LayerId + 2, AllottedGeometry, PaintLineBuf, LocalPos, 6.0f, FrontierPalette::Gold, 1.8f);
			const FVector2D TagPos(LocalPos.X - 18.0f, LocalPos.Y + 18.0f);
			FSlateDrawElement::MakeBox(
				OutDrawElements, LayerId + 1,
				AllottedGeometry.ToPaintGeometry(FVector2D(36.0f, 18.0f), FSlateLayoutTransform(TagPos)),
				WhiteBrush, ESlateDrawEffect::None, FLinearColor(0.05f, 0.035f, 0.025f, 0.88f));
			FSlateDrawElement::MakeText(
				OutDrawElements, LayerId + 2,
				AllottedGeometry.ToPaintGeometry(FVector2D(36.0f, 18.0f), FSlateLayoutTransform(TagPos + FVector2D(7.0f, 1.0f))),
				TEXT("[Q]"), MakeFont(11.0f, true), ESlateDrawEffect::None, FrontierPalette::Aqua);
			LayerId += 3;
		}

		// 2c. 3D-Projected Floating Damage Numbers & Headshot Crit Callouts
		if (PC && Mgr && Mgr->GetDamagePopups().Num() > 0)
		{
			for (const FFrontierDamagePopup& Pop : Mgr->GetDamagePopups())
			{
				FVector2D RawScreen;
				if (!PC->ProjectWorldLocationToScreen(Pop.WorldLocation, RawScreen, true))
				{
					continue;
				}
				const float U = FMath::Clamp(Pop.AgeSec / FMath::Max(0.1f, Pop.LifeSec), 0.0f, 1.0f);
				const float Alpha = (U < 0.7f) ? 1.0f : (1.0f - (U - 0.7f) / 0.3f);
				const FVector2D LocalPos(
					RawScreen.X * ScreenToLocal.X - 24.0f + Pop.ScreenJitterPx.X,
					RawScreen.Y * ScreenToLocal.Y - 26.0f - 44.0f * U + Pop.ScreenJitterPx.Y);
				const FString TextStr = Pop.bIsHeadshot
					? FString::Printf(TEXT("%d 爆头!"), Pop.DamageAmount)
					: (Pop.bIsKill ? FString::Printf(TEXT("%d 击破!"), Pop.DamageAmount) : FString::Printf(TEXT("%d"), Pop.DamageAmount));
				const FSlateFontInfo PopFont = MakeFont(Pop.bIsHeadshot ? 20.0f : 16.0f, true);
				FLinearColor PopColor = Pop.bIsHeadshot
					? FrontierPalette::Gold
					: (Pop.bIsKill ? FrontierPalette::HitOrange : FrontierPalette::Ivory);
				PopColor.A = Alpha;
				FLinearColor ShadowCol(0.02f, 0.01f, 0.01f, Alpha * 0.85f);

				FSlateDrawElement::MakeText(
					OutDrawElements, LayerId,
					AllottedGeometry.ToPaintGeometry(FVector2D(180.0f, 36.0f), FSlateLayoutTransform(LocalPos + FVector2D(1.5f, 1.5f))),
					TextStr, PopFont, ESlateDrawEffect::None, ShadowCol);
				FSlateDrawElement::MakeText(
					OutDrawElements, LayerId + 1,
					AllottedGeometry.ToPaintGeometry(FVector2D(180.0f, 36.0f), FSlateLayoutTransform(LocalPos)),
					TextStr, PopFont, ESlateDrawEffect::None, PopColor);
			}
			LayerId += 2;
		}

		// 3. Per-Weapon Dynamic Crosshair + Center Reload Arc + Empty-Mag Prompt + Hitmarker
		const float FlashRem = Mgr ? Mgr->GetFlashRemaining() : 0.0f;
		const float HitRem = Mgr ? Mgr->GetHitMarkerRemaining() : 0.0f;
		const bool bCritMarker = Mgr && Mgr->WasLastHitCritical();
		const EFrontierWeaponId CurWeapon = PC ? PC->GetEquippedWeaponId() : EFrontierWeaponId::AWM;
		const APawn* MovePawn = PC ? PC->GetPawn() : nullptr;
		const float MoveBloom = MovePawn ? FMath::Clamp(MovePawn->GetVelocity().Size2D() / 900.0f, 0.0f, 1.0f) * 7.5f : 0.0f;
		const bool bShowCustomCrosshair = (Zoom < 0.6f) && (Mode == EFrontierPlayMode::Challenge || (Mgr && Mgr->GetAliveEnemyCount() > 0) || CurWeapon != EFrontierWeaponId::AWM);

		if (bShowCustomCrosshair)
		{
			if (CurWeapon == EFrontierWeaponId::CoachShotgun)
			{
				// Wide western shotgun spread corner brackets reflecting pellet cone
				const float R = 19.0f + MoveBloom + FlashRem * 65.0f;
				const float Arm = 7.5f;
				const FVector2D Corners[4] = { FVector2D(1,1), FVector2D(-1,1), FVector2D(-1,-1), FVector2D(1,-1) };
				for (int32 i = 0; i < 4; ++i)
				{
					const FVector2D C = Corners[i];
					const FVector2D P0 = Center + FVector2D(C.X * R, C.Y * (R - Arm));
					const FVector2D P1 = Center + FVector2D(C.X * R, C.Y * R);
					const FVector2D P2 = Center + FVector2D(C.X * (R - Arm), C.Y * R);
					DrawPolyline3(OutDrawElements, LayerId, AllottedGeometry, PaintLineBuf, P0, P1, P2, FrontierPalette::Ink, 4.0f);
					DrawPolyline3(OutDrawElements, LayerId + 1, AllottedGeometry, PaintLineBuf, P0, P1, P2, FrontierPalette::Gold, 2.0f);
				}
			}
			else if (CurWeapon == EFrontierWeaponId::RailRifle)
			{
				// Sleek horizontal electric-cyan rail accelerator brackets [  .  ]
				const float W = 16.0f + MoveBloom * 0.6f + FlashRem * 55.0f;
				const float H = 7.0f;
				const FVector2D L0 = Center + FVector2D(-W + 4.0f, -H);
				const FVector2D L1 = Center + FVector2D(-W, -H);
				const FVector2D L2 = Center + FVector2D(-W, H);
				const FVector2D L3 = Center + FVector2D(-W + 4.0f, H);
				const FVector2D R0 = Center + FVector2D(W - 4.0f, -H);
				const FVector2D R1 = Center + FVector2D(W, -H);
				const FVector2D R2 = Center + FVector2D(W, H);
				const FVector2D R3 = Center + FVector2D(W - 4.0f, H);
				DrawPolyline4(OutDrawElements, LayerId, AllottedGeometry, PaintLineBuf, L0, L1, L2, L3, FrontierPalette::Ink, 3.8f);
				DrawPolyline4(OutDrawElements, LayerId, AllottedGeometry, PaintLineBuf, R0, R1, R2, R3, FrontierPalette::Ink, 3.8f);
				DrawPolyline4(OutDrawElements, LayerId + 1, AllottedGeometry, PaintLineBuf, L0, L1, L2, L3, FrontierPalette::Aqua, 2.0f);
				DrawPolyline4(OutDrawElements, LayerId + 1, AllottedGeometry, PaintLineBuf, R0, R1, R2, R3, FrontierPalette::Aqua, 2.0f);
			}
			else if (CurWeapon == EFrontierWeaponId::PlungerDetonator)
			{
				// Demolition blast diamond reticle
				const float D = 12.0f + FlashRem * 45.0f;
				DrawDiamondOutline(OutDrawElements, LayerId, AllottedGeometry, PaintLineBuf, Center, D, FrontierPalette::Ink, 3.8f);
				DrawDiamondOutline(OutDrawElements, LayerId + 1, AllottedGeometry, PaintLineBuf, Center, D, FrontierPalette::HitOrange, 2.0f);
			}
			else if (CurWeapon == EFrontierWeaponId::Knife)
			{
				// Compact melee slash chevrons <  >
				const float K = 11.0f + FlashRem * 28.0f;
				const FVector2D L0 = Center + FVector2D(-K, -6.0f);
				const FVector2D L1 = Center + FVector2D(-K - 5.0f, 0.0f);
				const FVector2D L2 = Center + FVector2D(-K, 6.0f);
				const FVector2D R0 = Center + FVector2D(K, -6.0f);
				const FVector2D R1 = Center + FVector2D(K + 5.0f, 0.0f);
				const FVector2D R2 = Center + FVector2D(K, 6.0f);
				DrawPolyline3(OutDrawElements, LayerId, AllottedGeometry, PaintLineBuf, L0, L1, L2, FrontierPalette::Ink, 3.6f);
				DrawPolyline3(OutDrawElements, LayerId, AllottedGeometry, PaintLineBuf, R0, R1, R2, FrontierPalette::Ink, 3.6f);
				DrawPolyline3(OutDrawElements, LayerId + 1, AllottedGeometry, PaintLineBuf, L0, L1, L2, FrontierPalette::Gold, 1.8f);
				DrawPolyline3(OutDrawElements, LayerId + 1, AllottedGeometry, PaintLineBuf, R0, R1, R2, FrontierPalette::Gold, 1.8f);
			}
			else
			{
				// Precision 4-tick firearm reticle with dynamic movement & recoil bloom
				const float Gap = 6.0f + MoveBloom + FlashRem * 60.0f;
				const FVector2D Dirs[4] = { FVector2D(1,0), FVector2D(0,1), FVector2D(-1,0), FVector2D(0,-1) };
				for (int32 i = 0; i < 4; ++i)
				{
					const FVector2D P0 = Center + Dirs[i] * Gap;
					const FVector2D P1 = Center + Dirs[i] * (Gap + 11.0f);
					DrawLineSeg(OutDrawElements, LayerId, AllottedGeometry, PaintLineBuf, P0, P1, FrontierPalette::Ink, 4.0f);
					DrawLineSeg(OutDrawElements, LayerId + 1, AllottedGeometry, PaintLineBuf, P0, P1, FrontierPalette::Aqua, 2.0f);
				}

				// Gatling sustained-fire rotary barrel heat bar right beneath reticle
				const float GatHeat = (CurWeapon == EFrontierWeaponId::Gatling && PC) ? PC->GetGatlingHeatAlpha() : 0.0f;
				if (GatHeat > 0.04f && (!Mgr || Mgr->GetReloadRemaining() <= 0.0f))
				{
					const float BarW = 42.0f;
					const float BarH = 4.0f;
					const FVector2D HeatOrigin(Center.X - BarW * 0.5f, Center.Y + 26.0f);
					const FLinearColor HeatCol = FLinearColor::LerpUsingHSV(FrontierPalette::Gold, FLinearColor(1.0f, 0.22f, 0.08f, 1.0f), GatHeat);
					FSlateDrawElement::MakeBox(
						OutDrawElements, LayerId,
						AllottedGeometry.ToPaintGeometry(FVector2D(BarW + 2.0f, BarH + 2.0f), FSlateLayoutTransform(HeatOrigin - FVector2D(1.0f, 1.0f))),
						WhiteBrush, ESlateDrawEffect::None, FrontierPalette::Ink);
					FSlateDrawElement::MakeBox(
						OutDrawElements, LayerId + 1,
						AllottedGeometry.ToPaintGeometry(FVector2D(BarW * GatHeat, BarH), FSlateLayoutTransform(HeatOrigin)),
						WhiteBrush, ESlateDrawEffect::None, HeatCol);
				}
			}

			if (HitRem > 0.0f)
			{
				const float InnerR = bCritMarker ? 8.0f : 10.0f;
				const float OuterR = bCritMarker ? 26.0f : 22.0f;
				const FLinearColor MarkCol = bCritMarker ? FrontierPalette::Gold : FrontierPalette::HitOrange;
				const FVector2D Diags[4] = {
					FVector2D(0.7071f, 0.7071f), FVector2D(-0.7071f, 0.7071f),
					FVector2D(-0.7071f, -0.7071f), FVector2D(0.7071f, -0.7071f)
				};
				for (int32 i = 0; i < 4; ++i)
				{
					DrawLineSeg(OutDrawElements, LayerId + 2, AllottedGeometry, PaintLineBuf, Center + Diags[i] * InnerR, Center + Diags[i] * OuterR, MarkCol, bCritMarker ? 4.0f : 3.2f);
				}
			}
			LayerId += 3;
		}

		// 3a. Center-Reticle Reload Progress Bar & Empty-Mag [R 换弹] Prompt
		if (PC && Mgr && Zoom < 0.6f && !PC->IsActiveWeaponMelee())
		{
			const float ReloadRem = Mgr->GetReloadRemaining();
			if (ReloadRem > 0.0f)
			{
				const float ReloadTot = FMath::Max(0.25f, Mgr->GetActiveReloadDuration());
				const float Progress = FMath::Clamp(1.0f - (ReloadRem / ReloadTot), 0.0f, 1.0f);
				const float BarW = 72.0f;
				const float BarH = 5.0f;
				const FVector2D BarTL(Center.X - BarW * 0.5f, Center.Y + 28.0f);
				FSlateDrawElement::MakeBox(OutDrawElements, LayerId,
					AllottedGeometry.ToPaintGeometry(FVector2D(BarW + 2.0f, BarH + 2.0f), FSlateLayoutTransform(BarTL - FVector2D(1.0f, 1.0f))),
					WhiteBrush, ESlateDrawEffect::None, FrontierPalette::Ink);
				FSlateDrawElement::MakeBox(OutDrawElements, LayerId + 1,
					AllottedGeometry.ToPaintGeometry(FVector2D(BarW * Progress, BarH), FSlateLayoutTransform(BarTL)),
					WhiteBrush, ESlateDrawEffect::None, FrontierPalette::Gold);
				LayerId += 2;
			}
			else if (PC->GetChallengeAmmo() == 0)
			{
				const FVector2D PromptPos(Center.X - 30.0f, Center.Y + 26.0f);
				FSlateDrawElement::MakeText(OutDrawElements, LayerId,
					AllottedGeometry.ToPaintGeometry(FVector2D(100.0f, 22.0f), FSlateLayoutTransform(PromptPos + FVector2D(1.0f, 1.0f))),
					TEXT("按 R 换弹"), MakeFont(12.0f, true), ESlateDrawEffect::None, FrontierPalette::Ink);
				FSlateDrawElement::MakeText(OutDrawElements, LayerId + 1,
					AllottedGeometry.ToPaintGeometry(FVector2D(100.0f, 22.0f), FSlateLayoutTransform(PromptPos)),
					TEXT("按 R 换弹"), MakeFont(12.0f, true), ESlateDrawEffect::None, FrontierPalette::HitOrange);
				LayerId += 2;
			}
		}

		// 3a-2. 360-Degree Directional Crimson Hit Indicator Chevron Around Crosshair
		const float DirHitAlpha = PC ? PC->GetDirectionalHitAlpha() : 0.0f;
		if (DirHitAlpha > 0.02f)
		{
			const float Angle = PC->GetDirectionalHitAngleRad();
			const FVector2D Radial(FMath::Sin(Angle), -FMath::Cos(Angle));
			const FVector2D Tang(-Radial.Y, Radial.X);
			const float RingR = 56.0f;
			const FVector2D Tip = Center + Radial * (RingR + 13.0f);
			const FVector2D WingL = Center + Radial * RingR - Tang * 11.0f;
			const FVector2D WingR = Center + Radial * RingR + Tang * 11.0f;
			const FLinearColor HitRed(0.98f, 0.16f, 0.10f, FMath::Clamp(DirHitAlpha * 0.95f, 0.0f, 0.95f));
			const FLinearColor HitShadow(0.05f, 0.01f, 0.01f, DirHitAlpha * 0.65f);
			DrawPolyline3(OutDrawElements, LayerId, AllottedGeometry, PaintLineBuf, WingL, Tip, WingR, HitShadow, 6.5f);
			DrawPolyline3(OutDrawElements, LayerId + 1, AllottedGeometry, PaintLineBuf, WingL, Tip, WingR, HitRed, 3.6f);
			LayerId += 2;
		}

		// 1b. Soft 3-step Crimson Edge Damage Vignette + Low-HP (<30%) Subtle Heartbeat Pulse
		const float HitFlash = PC ? PC->GetPlayerHitFlashAlpha() : 0.0f;
		const float HpFrac = PC ? PC->GetPlayerHealthFraction() : 1.0f;
		const float LowHpPulse = (HpFrac > 0.0f && HpFrac <= 0.30f)
			? (0.28f + 0.18f * FMath::Sin(static_cast<float>(FPlatformTime::Seconds()) * 5.2f))
			: 0.0f;
		const float VignetteIntensity = FMath::Max(HitFlash, LowHpPulse);
		if (VignetteIntensity > 0.02f)
		{
			const float BaseA = FMath::Clamp(VignetteIntensity * 0.36f, 0.0f, 0.40f);
			const float Bands[3] = { 62.0f, 34.0f, 14.0f };
			const float Weights[3] = { 0.22f, 0.42f, 0.75f };
			for (int32 b = 0; b < 3; ++b)
			{
				const float T = Bands[b];
				const FLinearColor Col(0.76f, 0.05f, 0.03f, BaseA * Weights[b]);
				FSlateDrawElement::MakeBox(OutDrawElements, LayerId + b,
					AllottedGeometry.ToPaintGeometry(FVector2D(Size.X, T), FSlateLayoutTransform(FVector2D(0.0f, 0.0f))),
					WhiteBrush, ESlateDrawEffect::None, Col);
				FSlateDrawElement::MakeBox(OutDrawElements, LayerId + b,
					AllottedGeometry.ToPaintGeometry(FVector2D(Size.X, T), FSlateLayoutTransform(FVector2D(0.0f, Size.Y - T))),
					WhiteBrush, ESlateDrawEffect::None, Col);
				FSlateDrawElement::MakeBox(OutDrawElements, LayerId + b,
					AllottedGeometry.ToPaintGeometry(FVector2D(T, FMath::Max(0.0f, Size.Y - 2.0f * T)), FSlateLayoutTransform(FVector2D(0.0f, T))),
					WhiteBrush, ESlateDrawEffect::None, Col);
				FSlateDrawElement::MakeBox(OutDrawElements, LayerId + b,
					AllottedGeometry.ToPaintGeometry(FVector2D(T, FMath::Max(0.0f, Size.Y - 2.0f * T)), FSlateLayoutTransform(FVector2D(Size.X - T, T))),
					WhiteBrush, ESlateDrawEffect::None, Col);
			}
			LayerId += 3;
		}

		// 1c. Electric-Cyan Shield Shatter Edge Glint (distinct from crimson HP vignette)
		const float ShieldBreakA = PC ? PC->GetPlayerShieldBreakFlashAlpha() : 0.0f;
		if (ShieldBreakA > 0.04f)
		{
			const float CyanBands[2] = { 26.0f, 8.0f };
			const float CyanWeights[2] = { 0.22f, 0.52f };
			for (int32 cb = 0; cb < 2; ++cb)
			{
				const float T = CyanBands[cb];
				const FLinearColor CyanCol(0.18f, 0.86f, 1.0f, ShieldBreakA * CyanWeights[cb]);
				FSlateDrawElement::MakeBox(OutDrawElements, LayerId + cb,
					AllottedGeometry.ToPaintGeometry(FVector2D(Size.X, T), FSlateLayoutTransform(FVector2D(0.0f, 0.0f))),
					WhiteBrush, ESlateDrawEffect::None, CyanCol);
				FSlateDrawElement::MakeBox(OutDrawElements, LayerId + cb,
					AllottedGeometry.ToPaintGeometry(FVector2D(Size.X, T), FSlateLayoutTransform(FVector2D(0.0f, Size.Y - T))),
					WhiteBrush, ESlateDrawEffect::None, CyanCol);
				FSlateDrawElement::MakeBox(OutDrawElements, LayerId + cb,
					AllottedGeometry.ToPaintGeometry(FVector2D(T, FMath::Max(0.0f, Size.Y - 2.0f * T)), FSlateLayoutTransform(FVector2D(0.0f, T))),
					WhiteBrush, ESlateDrawEffect::None, CyanCol);
				FSlateDrawElement::MakeBox(OutDrawElements, LayerId + cb,
					AllottedGeometry.ToPaintGeometry(FVector2D(T, FMath::Max(0.0f, Size.Y - 2.0f * T)), FSlateLayoutTransform(FVector2D(Size.X - T, T))),
					WhiteBrush, ESlateDrawEffect::None, CyanCol);
			}
			LayerId += 2;
		}

		// 3b. Top-Right Western Compass Tactical Radar Minimap (Player-Up Rotating)
		if (PC && PC->ShouldShowTacticalRadar() && RadarDiskTexture.IsValid())
		{
			const APawn* PlayerPawn = PC->GetPawn();
			const FVector PlayerPos = PlayerPawn ? PlayerPawn->GetActorLocation() : FVector::ZeroVector;
			const float PlayerYawRad = FMath::DegreesToRadians(PC->GetControlRotation().Yaw);
			const float CosYaw = FMath::Cos(PlayerYawRad);
			const float SinYaw = FMath::Sin(PlayerYawRad);

			const float RadarR = 62.0f;
			const FVector2D RadarCenter(Size.X - 94.0f, PC->IsFpsVisible() ? 130.0f : 92.0f);
			const float WorldRangeCm = 2400.0f;

			// Anti-aliased circular brass-ring radar disk
			FSlateDrawElement::MakeBox(
				OutDrawElements, LayerId,
				AllottedGeometry.ToPaintGeometry(FVector2D(RadarR * 2.0f, RadarR * 2.0f), FSlateLayoutTransform(RadarCenter - FVector2D(RadarR, RadarR))),
				&RadarDiskBrush, ESlateDrawEffect::None, FLinearColor::White);

			// Subtle compass crosshairs + player forward FOV cone (+/- 32 deg)
			const FLinearColor AxisCol(0.75f, 0.62f, 0.42f, 0.24f);
			DrawLineSeg(OutDrawElements, LayerId + 1, AllottedGeometry, PaintLineBuf, RadarCenter + FVector2D(-RadarR + 6.0f, 0.0f), RadarCenter + FVector2D(RadarR - 6.0f, 0.0f), AxisCol, 1.0f);
			DrawLineSeg(OutDrawElements, LayerId + 1, AllottedGeometry, PaintLineBuf, RadarCenter + FVector2D(0.0f, -RadarR + 6.0f), RadarCenter + FVector2D(0.0f, RadarR - 6.0f), AxisCol, 1.0f);

			const FLinearColor ConeCol(0.96f, 0.78f, 0.48f, 0.36f);
			DrawLineSeg(OutDrawElements, LayerId + 1, AllottedGeometry, PaintLineBuf, RadarCenter, RadarCenter + FVector2D(-26.0f, -44.0f), ConeCol, 1.2f);
			DrawLineSeg(OutDrawElements, LayerId + 1, AllottedGeometry, PaintLineBuf, RadarCenter, RadarCenter + FVector2D(26.0f, -44.0f), ConeCol, 1.2f);

			// Helper: project world delta onto player-up radar coordinates (forward = -Y on screen, right = +X)
			auto ProjectToRadar = [&](const FVector& TargetWorld) -> FVector2D
			{
				const float WX = TargetWorld.X - PlayerPos.X;
				const float WY = TargetWorld.Y - PlayerPos.Y;
				// Forward dot = WX*Cos + WY*Sin ; Right dot = -WX*Sin + WY*Cos
				const float FwdDist = WX * CosYaw + WY * SinYaw;
				const float RightDist = -WX * SinYaw + WY * CosYaw;
				FVector2D Local(RightDist / WorldRangeCm, -FwdDist / WorldRangeCm);
				const float Mag = Local.Size();
				if (Mag > 0.90f)
				{
					Local *= (0.90f / Mag);
				}
				return RadarCenter + Local * (RadarR - 6.0f);
			};

			// Rotating North ('N') marker along outer rim (World +X = North-Saloon axis)
			{
				const FVector2D NorthDir(-SinYaw, -CosYaw);
				const FVector2D NPos = RadarCenter + NorthDir * (RadarR - 11.0f) - FVector2D(4.5f, 6.5f);
				FSlateDrawElement::MakeText(
					OutDrawElements, LayerId + 2,
					AllottedGeometry.ToPaintGeometry(FVector2D(16.0f, 16.0f), FSlateLayoutTransform(NPos)),
					TEXT("N"), MakeFont(10.0f, true), ESlateDrawEffect::None, FrontierPalette::Gold);
			}

			// Interactive Plaza Props blips (JumpPads cyan, Chests/Crates warm gold, Shrines crimson-gold)
			if (const UFrontierPropManager* PM = PC->GetPropManager())
			{
				for (const TObjectPtr<AFrontierInteractableActor>& Prop : PM->GetPropsList())
				{
					if (!IsValid(Prop))
					{
						continue;
					}
					const EFrontierPropKind K = Prop->GetPropKind();
					if (K == EFrontierPropKind::GrappleAnchor)
					{
						continue;
					}
					const FVector2D BPos = ProjectToRadar(Prop->GetActorLocation());
					FLinearColor BCol = FrontierPalette::Dim;
					float BSize = 3.5f;
					if (K == EFrontierPropKind::JumpPad)
					{
						BCol = FrontierPalette::Aqua;
						BSize = 4.2f;
					}
					else if (K == EFrontierPropKind::LootChest || K == EFrontierPropKind::SupplyCrate)
					{
						BCol = FrontierPalette::Gold;
						BSize = 3.8f;
					}
					else if (K == EFrontierPropKind::ShrineBlood || K == EFrontierPropKind::ShrineMountain)
					{
						BCol = FLinearColor(0.95f, 0.42f, 0.16f, 0.92f);
						BSize = 4.5f;
					}
					else
					{
						continue;
					}
					FSlateDrawElement::MakeBox(
						OutDrawElements, LayerId + 2,
						AllottedGeometry.ToPaintGeometry(FVector2D(BSize, BSize), FSlateLayoutTransform(BPos - FVector2D(BSize * 0.5f, BSize * 0.5f))),
						WhiteBrush, ESlateDrawEffect::None, BCol);
				}
			}

			// Active Clockwork Bird blips (classic challenge), Explosive TNT Barrels & Active Enemy / Boss blips
			if (Mgr)
			{
				for (const TObjectPtr<AFrontierExplosiveBarrel>& Barrel : Mgr->GetBarrelsList())
				{
					if (IsValid(Barrel) && Barrel->IsArmed())
					{
						const FVector2D BPos = ProjectToRadar(Barrel->GetActorLocation());
						FSlateDrawElement::MakeBox(
							OutDrawElements, LayerId + 2,
							AllottedGeometry.ToPaintGeometry(FVector2D(4.6f, 4.6f), FSlateLayoutTransform(BPos - FVector2D(2.3f, 2.3f))),
							WhiteBrush, ESlateDrawEffect::None, FLinearColor(1.0f, 0.44f, 0.08f, 0.96f));
					}
				}
				for (const TObjectPtr<AFrontierPickupOrb>& Orb : Mgr->GetPickupsList())
				{
					if (IsValid(Orb))
					{
						const FVector2D BPos = ProjectToRadar(Orb->GetActorLocation());
						const FLinearColor OrbCol = (Orb->GetPickupKind() == EFrontierPickupKind::SarsaparillaHeal)
							? FLinearColor(0.24f, 0.96f, 0.56f, 0.96f)
							: FrontierPalette::Gold;
						FSlateDrawElement::MakeBox(
							OutDrawElements, LayerId + 2,
							AllottedGeometry.ToPaintGeometry(FVector2D(4.0f, 4.0f), FSlateLayoutTransform(BPos - FVector2D(2.0f, 2.0f))),
							WhiteBrush, ESlateDrawEffect::None, OrbCol);
					}
				}
				if (Mode == EFrontierPlayMode::Challenge && !Mgr->IsEnemyWaveTrack())
				{
					for (int32 i = 0; i < UFrontierChallengeManager::TargetsPerWave; ++i)
					{
						if (const AFrontierDroneActor* Drone = Mgr->GetActiveDrone(i))
						{
							if (Drone->IsDroneActive())
							{
								const FVector2D BPos = ProjectToRadar(Drone->GetActorLocation());
								DrawDiamondOutline(OutDrawElements, LayerId + 3, AllottedGeometry, PaintLineBuf, BPos, 4.5f, FrontierPalette::Gold, 1.8f);
							}
						}
					}
				}
				for (AFrontierEnemyActor* Enemy : Mgr->GetActiveEnemiesList())
				{
					if (!IsValid(Enemy) || !Enemy->IsEnemyAlive())
					{
						continue;
					}
					const FVector2D BPos = ProjectToRadar(Enemy->GetActorLocation());
					if (Enemy->IsBossEnemy())
					{
						DrawDiamondOutline(OutDrawElements, LayerId + 3, AllottedGeometry, PaintLineBuf, BPos, 7.5f, FrontierPalette::Gold, 2.4f);
						FSlateDrawElement::MakeBox(
							OutDrawElements, LayerId + 3,
							AllottedGeometry.ToPaintGeometry(FVector2D(5.0f, 5.0f), FSlateLayoutTransform(BPos - FVector2D(2.5f, 2.5f))),
							WhiteBrush, ESlateDrawEffect::None, FLinearColor(1.0f, 0.24f, 0.12f, 1.0f));
					}
					else
					{
						FSlateDrawElement::MakeBox(
							OutDrawElements, LayerId + 3,
							AllottedGeometry.ToPaintGeometry(FVector2D(5.5f, 5.5f), FSlateLayoutTransform(BPos - FVector2D(2.75f, 2.75f))),
							WhiteBrush, ESlateDrawEffect::None, FLinearColor(0.95f, 0.22f, 0.14f, 0.98f));
					}
				}
			}

			// Player center bright ivory chevron
			DrawPolyline3(
				OutDrawElements, LayerId + 4, AllottedGeometry, PaintLineBuf,
				RadarCenter + FVector2D(-4.5f, 4.5f),
				RadarCenter + FVector2D(0.0f, -6.0f),
				RadarCenter + FVector2D(4.5f, 4.5f),
				FrontierPalette::Ivory, 2.2f);
			LayerId += 5;

			// 3b-2. Compact Radar Rim Hostile Counter Pill (残敌 X / 首领压阵) when enemies are active
			float FeedOffsetY = 14.0f;
			const int32 AliveHostiles = Mgr ? Mgr->GetAliveEnemyCount() : 0;
			if (AliveHostiles > 0)
			{
				const bool bBossUp = PC && PC->HasActiveBoss();
				const int32 Minions = bBossUp ? FMath::Max(0, AliveHostiles - 1) : AliveHostiles;
				const FString HostileText = bBossUp
					? (Minions > 0 ? FString::Printf(TEXT("首领 + %d 敌"), Minions) : TEXT("首领压阵"))
					: FString::Printf(TEXT("残敌  %d"), AliveHostiles);
				const FSlateFontInfo BadgeFont = MakeFont(11.0f, true);
				const FVector2D BSize = FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(HostileText, BadgeFont);
				const float BadgeW = FMath::Max(84.0f, BSize.X + 20.0f);
				const float BadgeH = 24.0f;
				const FVector2D BadgePos(RadarCenter.X - BadgeW * 0.5f, RadarCenter.Y + RadarR + 5.0f);
				const FLinearColor BadgeBorder = bBossUp
					? FLinearColor(0.95f, 0.24f, 0.14f, 0.96f)
					: FrontierPalette::PlaqueBorder;
				FSlateDrawElement::MakeBox(
					OutDrawElements, LayerId,
					AllottedGeometry.ToPaintGeometry(FVector2D(BadgeW + 2.0f, BadgeH + 2.0f), FSlateLayoutTransform(BadgePos - FVector2D(1.0f, 1.0f))),
					WhiteBrush, ESlateDrawEffect::None, BadgeBorder);
				FSlateDrawElement::MakeBox(
					OutDrawElements, LayerId + 1,
					AllottedGeometry.ToPaintGeometry(FVector2D(BadgeW, BadgeH), FSlateLayoutTransform(BadgePos)),
					WhiteBrush, ESlateDrawEffect::None, FLinearColor(0.055f, 0.036f, 0.025f, 0.90f));
				FSlateDrawElement::MakeText(
					OutDrawElements, LayerId + 2,
					AllottedGeometry.ToPaintGeometry(FVector2D(BadgeW, BadgeH), FSlateLayoutTransform(BadgePos + FVector2D((BadgeW - BSize.X) * 0.5f, FMath::Max(1.0f, (BadgeH - BSize.Y) * 0.5f - 2.0f)))),
					HostileText, BadgeFont, ESlateDrawEffect::None, bBossUp ? FrontierPalette::Gold : FrontierPalette::Ivory);
				LayerId += 3;
				FeedOffsetY = 36.0f;
			}

			// 3c. Top-Right Sleek Western Tactical Kill Feed directly below Compass Radar
			if (Mgr && Mgr->GetKillFeed().Num() > 0)
			{
				const float FeedTopY = RadarCenter.Y + RadarR + FeedOffsetY;
				const float FeedRightX = Size.X - 24.0f;
				const float PillH = 26.0f;
				const float PillGap = 5.0f;
				const FSlateFontInfo FeedFont = MakeFont(11.0f, true);
				const TSharedRef<FSlateFontMeasure> FontMeasure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
				const TArray<FFrontierKillFeedEntry>& Feed = Mgr->GetKillFeed();
				for (int32 fi = 0; fi < Feed.Num(); ++fi)
				{
					const FFrontierKillFeedEntry& Entry = Feed[fi];
					const float Remain = Entry.LifeSec - Entry.AgeSec;
					const float Fade = FMath::Clamp(Remain / 0.85f, 0.0f, 1.0f);
					if (Fade <= 0.02f)
					{
						continue;
					}
					const float SlideIn = FMath::SmoothStep(0.0f, 0.14f, Entry.AgeSec);
					const float SlideOffX = (1.0f - SlideIn) * 28.0f;
					const FString ModTag = Entry.bBoss
						? (Entry.bHeadshot ? TEXT(" · 爆头首领") : TEXT(" · 首领"))
						: (Entry.bHeadshot ? TEXT(" · 爆头") : (Entry.bExplosive ? TEXT(" · 爆破") : TEXT("")));
					const FString LineText = FString::Printf(TEXT("[%s%s]  %s"), *Entry.WeaponTag, *ModTag, *Entry.VictimName);
					const FVector2D Measured = FontMeasure->Measure(LineText, FeedFont);
					const float PillW = FMath::Clamp(Measured.X + 24.0f, 136.0f, 300.0f);
					const FVector2D PillPos(FeedRightX - PillW + SlideOffX, FeedTopY + static_cast<float>(fi) * (PillH + PillGap));
					const float TextY = FMath::Max(1.0f, (PillH - Measured.Y) * 0.5f - 1.0f);

					const FLinearColor AccentCol = Entry.bBoss
						? FLinearColor(1.0f, 0.30f, 0.14f, Fade)
						: (Entry.bHeadshot
							? FLinearColor(1.0f, 0.82f, 0.24f, Fade)
							: (Entry.bExplosive
								? FLinearColor(1.0f, 0.48f, 0.12f, Fade)
								: FLinearColor(0.84f, 0.72f, 0.54f, Fade)));

					// Dark western parchment-ink background pill + left accent stripe
					FSlateDrawElement::MakeBox(
						OutDrawElements, LayerId,
						AllottedGeometry.ToPaintGeometry(FVector2D(PillW, PillH), FSlateLayoutTransform(PillPos)),
						WhiteBrush, ESlateDrawEffect::None, FLinearColor(0.055f, 0.036f, 0.025f, 0.84f * Fade));
					FSlateDrawElement::MakeBox(
						OutDrawElements, LayerId + 1,
						AllottedGeometry.ToPaintGeometry(FVector2D(3.5f, PillH), FSlateLayoutTransform(PillPos)),
						WhiteBrush, ESlateDrawEffect::None, AccentCol);
					FSlateDrawElement::MakeText(
						OutDrawElements, LayerId + 2,
						AllottedGeometry.ToPaintGeometry(FVector2D(PillW - 14.0f, PillH), FSlateLayoutTransform(PillPos + FVector2D(11.0f, TextY))),
						LineText, FeedFont, ESlateDrawEffect::None,
						FLinearColor(0.97f, 0.92f, 0.82f, Fade));
				}
				LayerId += 3;
			}
		}

		// 3d. Bottom-Right Active Kill-Streak Combo Chip (连破 ×N + depleting combo timer bar)
		if (PC && Zoom < 0.55f && PC->GetKillStreakCount() >= 2 && PC->GetKillStreakWindowFraction() > 0.02f)
		{
			const int32 Streak = PC->GetKillStreakCount();
			const float Frac = PC->GetKillStreakWindowFraction();
			const FString StreakLabel = FString::Printf(TEXT("连破  ×%d"), Streak);
			const FSlateFontInfo StreakFont = MakeFont(13.5f, true);
			const FVector2D SSize = FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(StreakLabel, StreakFont);
			const float ChipW = FMath::Max(104.0f, SSize.X + 26.0f);
			const float ChipH = 28.0f;
			const FVector2D ChipPos(Size.X - 28.0f - ChipW, Size.Y - 166.0f);
			const FLinearColor StreakBorder = (Streak >= 4)
				? FLinearColor(1.0f, 0.30f, 0.12f, 0.96f)
				: FrontierPalette::Gold;
			FSlateDrawElement::MakeBox(
				OutDrawElements, LayerId,
				AllottedGeometry.ToPaintGeometry(FVector2D(ChipW + 2.0f, ChipH + 2.0f), FSlateLayoutTransform(ChipPos - FVector2D(1.0f, 1.0f))),
				WhiteBrush, ESlateDrawEffect::None, StreakBorder);
			FSlateDrawElement::MakeBox(
				OutDrawElements, LayerId + 1,
				AllottedGeometry.ToPaintGeometry(FVector2D(ChipW, ChipH), FSlateLayoutTransform(ChipPos)),
				WhiteBrush, ESlateDrawEffect::None, FLinearColor(0.06f, 0.036f, 0.024f, 0.92f));
			FSlateDrawElement::MakeText(
				OutDrawElements, LayerId + 2,
				AllottedGeometry.ToPaintGeometry(FVector2D(ChipW, ChipH - 4.0f), FSlateLayoutTransform(ChipPos + FVector2D((ChipW - SSize.X) * 0.5f, FMath::Max(1.0f, (ChipH - 4.0f - SSize.Y) * 0.5f - 1.5f)))),
				StreakLabel, StreakFont, ESlateDrawEffect::None, FrontierPalette::Gold);
			const FLinearColor BarCol = FLinearColor::LerpUsingHSV(FLinearColor(1.0f, 0.24f, 0.10f, 1.0f), FrontierPalette::Gold, Frac);
			FSlateDrawElement::MakeBox(
				OutDrawElements, LayerId + 2,
				AllottedGeometry.ToPaintGeometry(FVector2D(ChipW * Frac, 3.0f), FSlateLayoutTransform(ChipPos + FVector2D(0.0f, ChipH - 3.0f))),
				WhiteBrush, ESlateDrawEffect::None, BarCol);
			LayerId += 3;
		}

		// Center dot
		FSlateDrawElement::MakeBox(
			OutDrawElements,
			LayerId,
			AllottedGeometry.ToPaintGeometry(FVector2D(5.0f, 5.0f), FSlateLayoutTransform(Center - FVector2D(2.5f, 2.5f))),
			WhiteBrush,
			ESlateDrawEffect::None,
			(Zoom > 0.7f) ? FrontierPalette::ScopeDot : FrontierPalette::Ivory);
		++LayerId;
	}

	int32 OutLayer = SCompoundWidget::OnPaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled);

	// 4. Golden depleting timer underline on the top challenge bar (+ Classic 9-Bird Personal-Best Pace Pill)
	if (Mode == EFrontierPlayMode::Challenge && Mgr)
	{
		const float BarWidth = 454.0f;
		const float Limit = FMath::Max(1.0f, Mgr->GetActiveTimeLimitSec());
		const float RemainFrac = FMath::Clamp(1.0f - Mgr->GetElapsedSec() / Limit, 0.0f, 1.0f);
		const FVector2D BarOrigin(PC && PC->IsJumpShotActive() ? 28.0f : Center.X - BarWidth * 0.5f, 22.0f + 49.0f);
		FSlateDrawElement::MakeBox(
			OutDrawElements,
			OutLayer + 1,
			AllottedGeometry.ToPaintGeometry(FVector2D(BarWidth * RemainFrac, 3.0f), FSlateLayoutTransform(BarOrigin)),
			WhiteBrush,
			ESlateDrawEffect::None,
			FrontierPalette::Gold);
		OutLayer += 2;

		const float BestSec = PC ? PC->GetBestChallengeTimeSec() : 0.0f;
		if (PC && !PC->IsEnemyWaveTrack() && !PC->IsJumpShotActive() && !PC->IsCombatBannerVisible()
			&& BestSec > 0.0f && Mgr->GetWaveDelayRemaining() <= 0.0f)
		{
			const float DeltaSec = Mgr->GetElapsedSec() - BestSec;
			const bool bAhead = (DeltaSec <= 0.0f);
			const FString PaceStr = bAhead
				? FString::Printf(TEXT("最佳 %.2fs  ·  领先 %.2fs"), BestSec, -DeltaSec)
				: FString::Printf(TEXT("最佳 %.2fs  ·  +%.2fs"), BestSec, DeltaSec);
			const FSlateFontInfo PaceFont = MakeFont(11.5f, true);
			const FVector2D Measured = FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(PaceStr, PaceFont);
			const float PillW = Measured.X + 26.0f;
			const float PillH = 26.0f;
			const FVector2D PillPos(Center.X - PillW * 0.5f, BarOrigin.Y + 8.0f);
			const FLinearColor PaceCol = bAhead ? FrontierPalette::Aqua : FrontierPalette::Dim;
			FSlateDrawElement::MakeBox(
				OutDrawElements, OutLayer,
				AllottedGeometry.ToPaintGeometry(FVector2D(PillW, PillH), FSlateLayoutTransform(PillPos)),
				WhiteBrush, ESlateDrawEffect::None, FLinearColor(0.05f, 0.035f, 0.024f, 0.84f));
			FSlateDrawElement::MakeText(
				OutDrawElements, OutLayer + 1,
				AllottedGeometry.ToPaintGeometry(FVector2D(PillW, PillH), FSlateLayoutTransform(PillPos + FVector2D(13.0f, FMath::Max(1.0f, (PillH - Measured.Y) * 0.5f - 2.0f)))),
				PaceStr, PaceFont, ESlateDrawEffect::None, PaceCol);
			OutLayer += 2;
		}
	}

	return OutLayer;
}

TSharedRef<SWidget> SFrontierOverlayWidget::MakePortraitTabButton(
	const FString& ActionId,
	TAttribute<FText> LabelAttr,
	TAttribute<bool> ActiveAttr,
	float Width)
{
	const FSlateBrush* WhiteBrush = FCoreStyle::Get().GetBrush("GenericWhiteBox");
	return SNew(SButton)
		.ButtonStyle(&TransparentButtonStyle)
		.Cursor(EMouseCursor::Hand)
		.ContentPadding(FMargin(0.0f))
		.OnClicked(this, &SFrontierOverlayWidget::HandlePortraitActionClicked, ActionId)
		[
			SNew(SBox)
			.WidthOverride(Width)
			.HeightOverride(42.0f)
			[
				SNew(SBorder)
				.BorderImage(WhiteBrush)
				.BorderBackgroundColor(FrontierPalette::PlaqueBorder)
				.Padding(FMargin(1.0f))
				[
					SNew(SBorder)
					.BorderImage(WhiteBrush)
					.BorderBackgroundColor_Lambda([ActiveAttr]()
					{
						return ActiveAttr.Get(false)
							? FrontierPalette::Gold
							: FLinearColor(0.102f, 0.063f, 0.039f, 0.87f);
					})
					.HAlign(HAlign_Center)
					.VAlign(VAlign_Center)
					[
						SNew(STextBlock)
						.Text(LabelAttr)
						.Font(MakeFont(15.0f, true))
						.ColorAndOpacity_Lambda([ActiveAttr]()
						{
							return ActiveAttr.Get(false)
								? FLinearColor(0.161f, 0.094f, 0.067f, 1.0f)
								: FrontierPalette::Ivory;
						})
					]
				]
			]
		];
}

TSharedRef<SWidget> SFrontierOverlayWidget::MakeSettingsPillButton(
	const FString& SettingId,
	TAttribute<FText> LabelAttr,
	TAttribute<bool> HighlightAttr)
{
	const FSlateBrush* WhiteBrush = FCoreStyle::Get().GetBrush("GenericWhiteBox");
	return SNew(SButton)
		.ButtonStyle(&TransparentButtonStyle)
		.Cursor(EMouseCursor::Hand)
		.ContentPadding(FMargin(0.0f))
		.OnClicked(this, &SFrontierOverlayWidget::HandleSettingPillClicked, SettingId)
		[
			SNew(SBorder)
			.BorderImage(WhiteBrush)
			.BorderBackgroundColor_Lambda([HighlightAttr]()
			{
				return HighlightAttr.Get(false) ? FrontierPalette::RuleGold : FrontierPalette::BorderSoft;
			})
			.Padding(FMargin(1.0f))
			[
				SNew(SBorder)
				.BorderImage(WhiteBrush)
				.BorderBackgroundColor_Lambda([HighlightAttr]()
				{
					return HighlightAttr.Get(false)
						? FLinearColor(0.20f, 0.125f, 0.075f, 0.94f)
						: FLinearColor(0.095f, 0.062f, 0.044f, 0.88f);
				})
				.Padding(FMargin(11.0f, 5.0f))
				[
					SNew(STextBlock)
					.Text(LabelAttr)
					.Font(MakeFont(12.5f, true))
					.ColorAndOpacity_Lambda([HighlightAttr]()
					{
						return HighlightAttr.Get(false) ? FrontierPalette::Gold : FrontierPalette::Ivory;
					})
				]
			]
		];
}

TSharedRef<SWidget> SFrontierOverlayWidget::MakeWeaponDockSlot(EFrontierWeaponId WeaponId, const TCHAR* Label)
{
	const FSlateBrush* WhiteBrush = FCoreStyle::Get().GetBrush("GenericWhiteBox");
	const bool bIsMeleeSlot = (WeaponId == EFrontierWeaponId::Knife);
	return SNew(SBorder)
		.BorderImage(WhiteBrush)
		.BorderBackgroundColor_Lambda([Owner = OwnerController, WeaponId, bIsMeleeSlot]()
		{
			const bool bEquipped = Owner.IsValid() && Owner->GetEquippedWeaponId() == WeaponId;
			const bool bEmpty = !bIsMeleeSlot && Owner.IsValid() && Owner->GetStoredWeaponAmmo(WeaponId) == 0;
			if (bEmpty)
			{
				return FSlateColor(FLinearColor(0.98f, 0.24f, 0.16f, 0.96f));
			}
			return bEquipped
				? FSlateColor(FrontierPalette::Gold)
				: FSlateColor(FLinearColor(0.28f, 0.20f, 0.13f, 0.65f));
		})
		.Padding(FMargin(1.0f))
		[
			SNew(SBorder)
			.BorderImage(WhiteBrush)
			.BorderBackgroundColor_Lambda([Owner = OwnerController, WeaponId, bIsMeleeSlot]()
			{
				const bool bEquipped = Owner.IsValid() && Owner->GetEquippedWeaponId() == WeaponId;
				const bool bEmpty = !bIsMeleeSlot && Owner.IsValid() && Owner->GetStoredWeaponAmmo(WeaponId) == 0;
				if (bEquipped)
				{
					return bEmpty
						? FSlateColor(FLinearColor(0.84f, 0.22f, 0.14f, 0.96f))
						: FSlateColor(FrontierPalette::Gold);
				}
				return bEmpty
					? FSlateColor(FLinearColor(0.28f, 0.06f, 0.05f, 0.92f))
					: FSlateColor(FrontierPalette::InkHud);
			})
			.Padding(FMargin(6.0f, 2.5f))
			[
				SNew(STextBlock)
				.Text(FText::FromString(Label))
				.Font(MakeFont(11.0f, true))
				.ColorAndOpacity_Lambda([Owner = OwnerController, WeaponId, bIsMeleeSlot]()
				{
					const bool bEquipped = Owner.IsValid() && Owner->GetEquippedWeaponId() == WeaponId;
					const bool bEmpty = !bIsMeleeSlot && Owner.IsValid() && Owner->GetStoredWeaponAmmo(WeaponId) == 0;
					if (bEquipped)
					{
						return bEmpty ? FSlateColor(FrontierPalette::Ivory) : FSlateColor(FrontierPalette::Ink);
					}
					return bEmpty
						? FSlateColor(FLinearColor(1.0f, 0.54f, 0.44f, 1.0f))
						: FSlateColor(FrontierPalette::Ivory);
				})
			]
		];
}

FReply SFrontierOverlayWidget::HandleButtonClicked(int32 Index)
{
	if (AFrontierPlayerController* PC = OwnerController.Get())
	{
		PC->ExecuteMenuAction(Index);
	}
	return FReply::Handled();
}

FReply SFrontierOverlayWidget::HandleSettingPillClicked(FString SettingId)
{
	if (AFrontierPlayerController* PC = OwnerController.Get())
	{
		if (SettingId == TEXT("quality"))
		{
			PC->CycleQualityPreset();
		}
		else if (SettingId == TEXT("sensitivity"))
		{
			PC->CycleLookSensitivity();
		}
		else if (SettingId == TEXT("fps"))
		{
			PC->ToggleFpsDisplay();
		}
		else if (SettingId == TEXT("vsync"))
		{
			PC->ToggleVSync();
		}
		else if (SettingId == TEXT("mute"))
		{
			PC->ToggleMute();
		}
		else if (SettingId == TEXT("fullscreen"))
		{
			PC->ToggleFullscreen();
		}
	}
	return FReply::Handled();
}

FReply SFrontierOverlayWidget::HandlePortraitActionClicked(FString ActionId)
{
	if (AFrontierPlayerController* PC = OwnerController.Get())
	{
		PC->ExecutePortraitAction(ActionId);
	}
	return FReply::Handled();
}

FReply SFrontierOverlayWidget::HandleOpenPortraitClicked()
{
	if (AFrontierPlayerController* PC = OwnerController.Get())
	{
		PC->OpenPortraitStudio();
	}
	return FReply::Handled();
}

FReply SFrontierOverlayWidget::HandleOpenAtlasClicked()
{
	if (AFrontierPlayerController* PC = OwnerController.Get())
	{
		PC->OpenAtlasBrowser();
	}
	return FReply::Handled();
}

FReply SFrontierOverlayWidget::HandleStartEnemyWavesClicked()
{
	if (AFrontierPlayerController* PC = OwnerController.Get())
	{
		PC->EnterEnemyWaveChallenge();
	}
	return FReply::Handled();
}

FReply SFrontierOverlayWidget::HandleAtlasCategoryClicked(int32 CatIndex)
{
	if (AFrontierPlayerController* PC = OwnerController.Get())
	{
		PC->SelectAtlasMap(CatIndex, 0);
	}
	return FReply::Handled();
}

FReply SFrontierOverlayWidget::HandleAtlasSlotClicked(int32 SlotIndex)
{
	if (AFrontierPlayerController* PC = OwnerController.Get())
	{
		const AFrontierAtlasWorld* Atlas = PC->GetAtlasWorld();
		PC->SelectAtlasMap(Atlas ? Atlas->GetCurrentCategory() : 0, SlotIndex);
	}
	return FReply::Handled();
}

FReply SFrontierOverlayWidget::HandleAtlasWalkClicked()
{
	if (AFrontierPlayerController* PC = OwnerController.Get())
	{
		PC->EnterAtlasWalkMode();
	}
	return FReply::Handled();
}

FReply SFrontierOverlayWidget::HandleAtlasFlyClicked()
{
	if (AFrontierPlayerController* PC = OwnerController.Get())
	{
		PC->EnterAtlasFlyMode();
	}
	return FReply::Handled();
}

FReply SFrontierOverlayWidget::HandleAtlasExitClicked()
{
	if (AFrontierPlayerController* PC = OwnerController.Get())
	{
		PC->CloseAtlasBrowser();
	}
	return FReply::Handled();
}

EFrontierPlayMode SFrontierOverlayWidget::GetPlayMode() const
{
	const AFrontierPlayerController* PC = OwnerController.Get();
	return PC ? PC->GetPlayMode() : EFrontierPlayMode::MainMenu;
}

EVisibility SFrontierOverlayWidget::GetOverlayVisibility() const
{
	const EFrontierPlayMode Mode = GetPlayMode();
	return (Mode == EFrontierPlayMode::MainMenu || Mode == EFrontierPlayMode::Paused || Mode == EFrontierPlayMode::Finished)
		? EVisibility::Visible
		: EVisibility::Collapsed;
}

EVisibility SFrontierOverlayWidget::GetAtlasEntryButtonVisibility() const
{
	return (GetPlayMode() == EFrontierPlayMode::MainMenu) ? EVisibility::Visible : EVisibility::Collapsed;
}

EVisibility SFrontierOverlayWidget::GetAtlasSelectVisibility() const
{
	return (GetPlayMode() == EFrontierPlayMode::AtlasSelect) ? EVisibility::Visible : EVisibility::Collapsed;
}

EVisibility SFrontierOverlayWidget::GetAtlasRoamHudVisibility() const
{
	const EFrontierPlayMode Mode = GetPlayMode();
	const AFrontierPlayerController* PC = OwnerController.Get();
	if ((Mode == EFrontierPlayMode::AtlasWalk || Mode == EFrontierPlayMode::AtlasFly) && (!PC || !PC->IsAtlasHudHidden()))
	{
		return EVisibility::HitTestInvisible;
	}
	return EVisibility::Collapsed;
}

EVisibility SFrontierOverlayWidget::GetAtlasSlotVisibility(int32 SlotIndex) const
{
	const AFrontierPlayerController* PC = OwnerController.Get();
	const AFrontierAtlasWorld* Atlas = PC ? PC->GetAtlasWorld() : nullptr;
	if (!Atlas)
	{
		return EVisibility::Collapsed;
	}
	const TArray<const FFrontierAtlasMapSpec*> Group = Atlas->GetMapsInCategory(Atlas->GetCurrentCategory());
	return Group.IsValidIndex(SlotIndex) ? EVisibility::Visible : EVisibility::Collapsed;
}

EVisibility SFrontierOverlayWidget::GetPlayingHudVisibility() const
{
	return IsFrontierPlayingMode(GetPlayMode()) ? EVisibility::HitTestInvisible : EVisibility::Collapsed;
}

EVisibility SFrontierOverlayWidget::GetPortraitStudioVisibility() const
{
	return (GetPlayMode() == EFrontierPlayMode::PortraitStudio) ? EVisibility::Visible : EVisibility::Collapsed;
}

EVisibility SFrontierOverlayWidget::GetPortraitChromeVisibility() const
{
	const AFrontierPlayerController* PC = OwnerController.Get();
	const AFrontierPortraitStudio* Studio = PC ? PC->GetPortraitStudio() : nullptr;
	if (!Studio || Studio->IsShowingReferenceArt() || Studio->IsHudHidden())
	{
		return EVisibility::Collapsed;
	}
	return EVisibility::Visible;
}

EVisibility SFrontierOverlayWidget::GetPortraitReferenceVisibility() const
{
	const AFrontierPlayerController* PC = OwnerController.Get();
	const AFrontierPortraitStudio* Studio = PC ? PC->GetPortraitStudio() : nullptr;
	return (Studio && Studio->IsShowingReferenceArt()) ? EVisibility::Visible : EVisibility::Collapsed;
}

EVisibility SFrontierOverlayWidget::GetChallengeBarVisibility() const
{
	return (GetPlayMode() == EFrontierPlayMode::Challenge) ? EVisibility::HitTestInvisible : EVisibility::Collapsed;
}

EVisibility SFrontierOverlayWidget::GetRoamBadgeVisibility() const
{
	const AFrontierPlayerController* PC = OwnerController.Get();
	return (PC && PC->GetPlayMode() == EFrontierPlayMode::Roam && !PC->IsJumpShotActive())
		? EVisibility::HitTestInvisible : EVisibility::Collapsed;
}

EVisibility SFrontierOverlayWidget::GetWaveToastVisibility() const
{
	const AFrontierPlayerController* PC = OwnerController.Get();
	const UFrontierChallengeManager* Mgr = PC ? PC->GetChallengeManager() : nullptr;
	return (GetPlayMode() == EFrontierPlayMode::Challenge && PC && !PC->IsJumpShotActive() && Mgr && Mgr->GetWaveDelayRemaining() > 0.0f)
		? EVisibility::HitTestInvisible
		: EVisibility::Collapsed;
}

EVisibility SFrontierOverlayWidget::GetPropPromptVisibility() const
{
	const AFrontierPlayerController* PC = OwnerController.Get();
	return (PC && !PC->IsJumpShotActive() && !PC->GetPropInteractPrompt().IsEmpty())
		? EVisibility::HitTestInvisible
		: EVisibility::Collapsed;
}

EVisibility SFrontierOverlayWidget::GetPropToastVisibility() const
{
	const AFrontierPlayerController* PC = OwnerController.Get();
	if (!PC || PC->IsJumpShotActive() || PC->IsCombatBannerVisible() || PC->GetPropToastText().IsEmpty())
	{
		return EVisibility::Collapsed;
	}
	return EVisibility::HitTestInvisible;
}

EVisibility SFrontierOverlayWidget::GetCombatBannerVisibility() const
{
	const AFrontierPlayerController* PC = OwnerController.Get();
	return (PC && PC->IsCombatBannerVisible()) ? EVisibility::HitTestInvisible : EVisibility::Collapsed;
}

EVisibility SFrontierOverlayWidget::GetBossBarVisibility() const
{
	const AFrontierPlayerController* PC = OwnerController.Get();
	return (PC && !PC->IsJumpShotActive() && PC->HasActiveBoss())
		? EVisibility::HitTestInvisible
		: EVisibility::Collapsed;
}

EVisibility SFrontierOverlayWidget::GetVitalsBarVisibility() const
{
	const AFrontierPlayerController* PC = OwnerController.Get();
	return (PC && PC->ShouldShowVitalsHud()) ? EVisibility::HitTestInvisible : EVisibility::Collapsed;
}

EVisibility SFrontierOverlayWidget::GetFpsVisibility() const
{
	const AFrontierPlayerController* PC = OwnerController.Get();
	return (PC && PC->IsFpsVisible()) ? EVisibility::HitTestInvisible : EVisibility::Collapsed;
}

FText SFrontierOverlayWidget::GetTitleText() const
{
	const AFrontierPlayerController* PC = OwnerController.Get();
	switch (GetPlayMode())
	{
	case EFrontierPlayMode::Paused:
		return FText::FromString(TEXT("已暂停"));
	case EFrontierPlayMode::Finished:
		if (PC && PC->DidWinLastChallenge())
		{
			return FText::FromString(TEXT("挑战完成"));
		}
		if (PC && PC->WasDefeatedByHealth())
		{
			return FText::FromString(TEXT("挑战受挫"));
		}
		return FText::FromString(TEXT("时间到"));
	default:
		return FText::FromString(TEXT("荒野秘藏"));
	}
}

FText SFrontierOverlayWidget::GetSubtitleText() const
{
	const AFrontierPlayerController* PC = OwnerController.Get();
	const UFrontierChallengeManager* Mgr = PC ? PC->GetChallengeManager() : nullptr;
	switch (GetPlayMode())
	{
	case EFrontierPlayMode::Paused:
		return FText::FromString((PC && PC->WasChallengeMode())
			? TEXT("圣城广场   /   限时挑战")
			: TEXT("圣城广场   /   自由漫游"));
	case EFrontierPlayMode::Finished:
	{
		const FString Rank = (PC && PC->DidWinLastChallenge()) ? PC->GetRunRankTitle() : FString();
		const FString StatPart = FString::Printf(
			TEXT("%s  %d / %d    ·    命中率  %d%%"),
			(PC && PC->IsEnemyWaveTrack()) ? TEXT("击破") : TEXT("击落"),
			Mgr ? Mgr->GetCleared() : 0,
			PC ? PC->GetChallengeTotalTargets() : 9,
			Mgr ? Mgr->GetAccuracyPercent() : 0);
		return FText::FromString(Rank.IsEmpty() ? StatPart : FString::Printf(TEXT("%s    |    %s"), *Rank, *StatPart));
	}
	default:
		return FText::FromString(TEXT("圣城广场   /   限时挑战"));
	}
}

FText SFrontierOverlayWidget::GetHintText() const
{
	const AFrontierPlayerController* PC = OwnerController.Get();
	const UFrontierChallengeManager* Mgr = PC ? PC->GetChallengeManager() : nullptr;
	switch (GetPlayMode())
	{
	case EFrontierPlayMode::Paused:
		return FText::FromString(TEXT("按 Esc 继续，按 F11 切换全屏。"));
	case EFrontierPlayMode::Finished:
		if (PC && PC->WasDefeatedByHealth())
		{
			return FText::FromString(FString::Printf(
				TEXT("生命值耗尽   ·   总伤害 %d   ·   爆头 %d   ·   最高连破 %d\n可借建筑掩体躲避弹幕或开启宝箱回血"),
				Mgr ? Mgr->GetRunTotalDamage() : 0,
				Mgr ? Mgr->GetRunHeadshots() : 0,
				Mgr ? Mgr->GetRunMaxKillStreak() : 0));
		}
		if (PC && PC->IsEnemyWaveTrack() && Mgr)
		{
			FString Extra;
			if (Mgr->GetRunAirborneTrickshots() > 0)
			{
				Extra += FString::Printf(TEXT("   ·   凌空 %d"), Mgr->GetRunAirborneTrickshots());
			}
			if (Mgr->GetRunIntercepts() > 0)
			{
				Extra += FString::Printf(TEXT("   ·   拦截 %d"), Mgr->GetRunIntercepts());
			}
			if (Mgr->GetRunRailMultiHits() > 0)
			{
				Extra += FString::Printf(TEXT("   ·   贯穿 %d"), Mgr->GetRunRailMultiHits());
			}
			return FText::FromString(FString::Printf(
				TEXT("本轮用时 %.2f 秒   ·   总伤害 %d\n精准爆头 %d 次   ·   最高连破 %d   ·   承伤 %d%s"),
				Mgr->GetElapsedSec(),
				Mgr->GetRunTotalDamage(),
				Mgr->GetRunHeadshots(),
				Mgr->GetRunMaxKillStreak(),
				Mgr->GetRunDamageTaken(),
				*Extra));
		}
		if (PC && PC->DidSetNewBestRecord())
		{
			return FText::FromString(FString::Printf(TEXT("本轮用时 %.2f 秒   ·   刷新最佳纪录！"), Mgr ? Mgr->GetElapsedSec() : 0.0f));
		}
		return FText::FromString(FString::Printf(TEXT("本轮用时 %.2f 秒"), Mgr ? Mgr->GetElapsedSec() : 0.0f));
	default:
		return FText::FromString(TEXT("60 秒内击落 3 波机械飞鸟，共 9 只。"));
	}
}

FText SFrontierOverlayWidget::GetButtonLabel(int32 Index) const
{
	switch (GetPlayMode())
	{
	case EFrontierPlayMode::Paused:
		if (Index == 0) return FText::FromString(TEXT("继续游戏"));
		if (Index == 1) return FText::FromString(TEXT("重新开始"));
		return FText::FromString(TEXT("返回主菜单"));
	case EFrontierPlayMode::Finished:
		if (Index == 0) return FText::FromString(TEXT("再来一局"));
		if (Index == 1) return FText::FromString(TEXT("自由漫游"));
		return FText::FromString(TEXT("返回主菜单"));
	default:
		if (Index == 0) return FText::FromString(TEXT("开始挑战"));
		if (Index == 1) return FText::FromString(TEXT("自由漫游"));
		return FText::FromString(TEXT("退出游戏"));
	}
}

FText SFrontierOverlayWidget::GetSettingsSummaryText() const
{
	const AFrontierPlayerController* PC = OwnerController.Get();
	return PC ? FText::FromString(PC->GetSettingsSummaryString()) : FText::GetEmpty();
}

FText SFrontierOverlayWidget::GetQualityPillText() const
{
	const AFrontierPlayerController* PC = OwnerController.Get();
	return FText::FromString(FString::Printf(TEXT("画质：%s  F1-F3"), PC ? *PC->GetQualityDisplayLabel() : TEXT("均衡")));
}

FText SFrontierOverlayWidget::GetSensitivityPillText() const
{
	const AFrontierPlayerController* PC = OwnerController.Get();
	return FText::FromString(FString::Printf(TEXT("灵敏度：%.2f×"), PC ? PC->GetLookSensitivity() : 1.0f));
}

FText SFrontierOverlayWidget::GetFpsPillText() const
{
	const AFrontierPlayerController* PC = OwnerController.Get();
	return FText::FromString((PC && PC->IsFpsVisible()) ? TEXT("帧率：开  F4") : TEXT("帧率：关  F4"));
}

FText SFrontierOverlayWidget::GetVSyncPillText() const
{
	const AFrontierPlayerController* PC = OwnerController.Get();
	return FText::FromString((PC && PC->IsVSyncEnabled()) ? TEXT("同步：开  V") : TEXT("同步：关  V"));
}

FText SFrontierOverlayWidget::GetMutePillText() const
{
	const AFrontierPlayerController* PC = OwnerController.Get();
	return FText::FromString((PC && PC->IsAudioMuted()) ? TEXT("静音：开  M") : TEXT("静音：关  M"));
}

FText SFrontierOverlayWidget::GetBestRecordText() const
{
	const AFrontierPlayerController* PC = OwnerController.Get();
	const float Best = PC ? PC->GetBestChallengeTimeSec() : 0.0f;
	if (Best > 0.0f)
	{
		return FText::FromString(FString::Printf(TEXT("最佳   %.2f 秒"), Best));
	}
	return FText::FromString(TEXT("最佳   暂无纪录"));
}

FText SFrontierOverlayWidget::GetWaveText() const
{
	const AFrontierPlayerController* PC = OwnerController.Get();
	const int32 Wave = PC ? (PC->GetChallengeWaveIndex() + 1) : 1;
	const int32 TotalWaves = PC ? PC->GetChallengeTotalWaves() : 3;
	return FText::FromString(FString::Printf(TEXT("第 %d / %d 波"), Wave, TotalWaves));
}

FText SFrontierOverlayWidget::GetTimerText() const
{
	const AFrontierPlayerController* PC = OwnerController.Get();
	const float Elapsed = PC ? PC->GetChallengeElapsedSec() : 0.0f;
	const float Limit = PC ? PC->GetChallengeTimeLimitSec() : UFrontierChallengeManager::TimeLimitSec;
	const int32 TotalSecs = FMath::CeilToInt(FMath::Max(0.0f, Limit - Elapsed));
	const int32 Mins = TotalSecs / 60;
	const int32 Secs = TotalSecs % 60;
	return FText::FromString(FString::Printf(TEXT("%02d:%02d"), Mins, Secs));
}

FText SFrontierOverlayWidget::GetKillsText() const
{
	const AFrontierPlayerController* PC = OwnerController.Get();
	const int32 Goal = PC ? PC->GetChallengeTotalTargets() : 9;
	const TCHAR* Verb = (PC && PC->IsEnemyWaveTrack()) ? TEXT("击破") : TEXT("击落");
	return FText::FromString(FString::Printf(TEXT("%s %d / %d"), Verb, PC ? PC->GetChallengeCleared() : 0, Goal));
}

FText SFrontierOverlayWidget::GetWeaponNameText() const
{
	const AFrontierPlayerController* PC = OwnerController.Get();
	if (!PC)
	{
		return FText::FromString(TEXT("AWM 狙击步枪"));
	}
	if (PC->GetActiveHandGesture() == EFrontierHandGesture::ThumbsDown)
	{
		return FText::FromString(TEXT("手势 · 倒赞"));
	}
	return FText::FromString(PC->GetActiveWeaponDisplayName());
}

FText SFrontierOverlayWidget::GetAmmoText() const
{
	const AFrontierPlayerController* PC = OwnerController.Get();
	const UFrontierChallengeManager* Mgr = PC ? PC->GetChallengeManager() : nullptr;
	if (PC && PC->GetActiveHandGesture() == EFrontierHandGesture::ThumbsDown)
	{
		return FText::FromString(TEXT("TAUNT"));
	}
	if (PC && PC->IsActiveWeaponMelee())
	{
		return FText::FromString(TEXT("近战 V1"));
	}
	if (Mgr && Mgr->GetReloadRemaining() > 0.0f)
	{
		return FText::FromString(TEXT("换弹中"));
	}
	const int32 CurAmmo = PC ? PC->GetChallengeAmmo() : 5;
	const int32 MaxAmmo = PC ? PC->GetActiveWeaponMaxAmmo() : 5;
	return FText::FromString(FString::Printf(TEXT("%d  /  %d"), CurAmmo, MaxAmmo));
}

FText SFrontierOverlayWidget::GetPropPromptText() const
{
	const AFrontierPlayerController* PC = OwnerController.Get();
	return PC ? FText::FromString(PC->GetPropInteractPrompt()) : FText::GetEmpty();
}

FText SFrontierOverlayWidget::GetPropToastText() const
{
	const AFrontierPlayerController* PC = OwnerController.Get();
	return PC ? FText::FromString(PC->GetPropToastText()) : FText::GetEmpty();
}

FText SFrontierOverlayWidget::GetCombatBannerText() const
{
	const AFrontierPlayerController* PC = OwnerController.Get();
	return PC ? FText::FromString(PC->GetCombatBannerText()) : FText::GetEmpty();
}

FText SFrontierOverlayWidget::GetVitalsText() const
{
	const AFrontierPlayerController* PC = OwnerController.Get();
	const int32 Shield = PC ? PC->GetPlayerShieldInt() : 50;
	const int32 Health = PC ? PC->GetPlayerHealthInt() : 100;
	const bool bShieldBrokenFlash = PC && PC->GetPlayerShieldBreakFlashAlpha() > 0.05f;
	if (bShieldBrokenFlash)
	{
		return FText::FromString(FString::Printf(TEXT("护盾 %d/50 破盾!  ·  生命 %d/100"), Shield, Health));
	}
	return FText::FromString(FString::Printf(TEXT("护盾 %d/50   ·   生命 %d/100"), Shield, Health));
}

FText SFrontierOverlayWidget::GetBossNameText() const
{
	const AFrontierPlayerController* PC = OwnerController.Get();
	return PC ? FText::FromString(PC->GetActiveBossName()) : FText::GetEmpty();
}

FText SFrontierOverlayWidget::GetControlTipText() const
{
	if (OwnerController.IsValid() && OwnerController->IsJumpShotActive())
	{
		return FText::FromString(TEXT("鼠标 环绕    滚轮 缩放    4 重播    Esc 退出"));
	}
	if (GetPlayMode() == EFrontierPlayMode::Challenge)
	{
		return FText::FromString(TEXT("左键 射击/挥砍  右键 开镜  R 换弹  Shift+C 滑铲  二段跳  1-3/5-0 切枪刀  B 刀皮  E 交互  Q 抓钩  4 投篮"));
	}
	return FText::FromString(TEXT("WASD 移动  Shift+C 滑铲  二段跳  1-3/5-0 切枪刀  B 刀皮  T 倒赞  F 检视  E 交互  Q 抓钩  4 投篮"));
}

FText SFrontierOverlayWidget::GetFpsText() const
{
	const AFrontierPlayerController* PC = OwnerController.Get();
	const int32 Fps = PC ? PC->GetSmoothedFps() : 0;
	const FString Quality = PC ? PC->GetQualityDisplayLabel() : TEXT("均衡");
	return FText::FromString(FString::Printf(TEXT("%d FPS  ·  %s"), Fps, *Quality));
}

FText SFrontierOverlayWidget::GetPortraitArtLabel() const
{
	return FText::FromString(IsPortraitArtActive() ? TEXT("返回模型") : TEXT("查看原画"));
}

FText SFrontierOverlayWidget::GetPortraitKitLabel() const
{
	return FText::FromString(IsPortraitKitActive() ? TEXT("行装  G") : TEXT("轻装  G"));
}

FText SFrontierOverlayWidget::GetPortraitSpinLabel() const
{
	return FText::FromString(IsPortraitSpinActive() ? TEXT("停止旋转") : TEXT("自动旋转"));
}

FText SFrontierOverlayWidget::GetPortraitQualityLabel() const
{
	const AFrontierPlayerController* PC = OwnerController.Get();
	return FText::FromString(FString::Printf(TEXT("画质  %s"), PC ? *PC->GetQualityDisplayLabel() : TEXT("均衡")));
}

FText SFrontierOverlayWidget::GetPortraitTipText() const
{
	const AFrontierPlayerController* PC = OwnerController.Get();
	const AFrontierPortraitStudio* Studio = PC ? PC->GetPortraitStudio() : nullptr;
	const bool bStill = Studio && Studio->IsStill();
	return FText::FromString(bStill
		? TEXT("拖动 / A·D 旋转   ·   滚轮 / Q·E 缩放   ·   R 复位   ·   P 继续   ·   H 隐藏")
		: TEXT("拖动 / A·D 旋转   ·   滚轮 / Q·E 缩放   ·   R 复位   ·   P 定格   ·   H 隐藏"));
}

bool SFrontierOverlayWidget::IsPortraitPresetActive(int32 PresetIndex) const
{
	const AFrontierPlayerController* PC = OwnerController.Get();
	const AFrontierPortraitStudio* Studio = PC ? PC->GetPortraitStudio() : nullptr;
	return Studio && Studio->GetSelectedPreset() == PresetIndex;
}

bool SFrontierOverlayWidget::IsPortraitArtActive() const
{
	const AFrontierPlayerController* PC = OwnerController.Get();
	const AFrontierPortraitStudio* Studio = PC ? PC->GetPortraitStudio() : nullptr;
	return Studio && Studio->IsShowingReferenceArt();
}

bool SFrontierOverlayWidget::IsPortraitKitActive() const
{
	const AFrontierPlayerController* PC = OwnerController.Get();
	const AFrontierPortraitStudio* Studio = PC ? PC->GetPortraitStudio() : nullptr;
	return Studio && Studio->IsTravelKitShown();
}

bool SFrontierOverlayWidget::IsPortraitSpinActive() const
{
	const AFrontierPlayerController* PC = OwnerController.Get();
	const AFrontierPortraitStudio* Studio = PC ? PC->GetPortraitStudio() : nullptr;
	return Studio && Studio->IsAutoSpinning();
}

bool SFrontierOverlayWidget::IsAtlasCategoryActive(int32 CatIndex) const
{
	const AFrontierPlayerController* PC = OwnerController.Get();
	const AFrontierAtlasWorld* Atlas = PC ? PC->GetAtlasWorld() : nullptr;
	return Atlas && Atlas->GetCurrentCategory() == CatIndex;
}

bool SFrontierOverlayWidget::IsAtlasSlotActive(int32 SlotIndex) const
{
	const AFrontierPlayerController* PC = OwnerController.Get();
	const AFrontierAtlasWorld* Atlas = PC ? PC->GetAtlasWorld() : nullptr;
	return Atlas && Atlas->GetCurrentSlot() == SlotIndex;
}

FText SFrontierOverlayWidget::GetAtlasProgressText() const
{
	const AFrontierPlayerController* PC = OwnerController.Get();
	const int32 ClearedCampaign = PC ? PC->GetCompletedCampaignStageCount() : 0;
	const int32 VisitedMaps = PC ? PC->GetVisitedAtlasCount() : 0;
	return FText::FromString(FString::Printf(TEXT("战役 %d/15  ·  探索 %d/20  ·  ←/→ 切类  ↑/↓ 选图"), ClearedCampaign, VisitedMaps));
}

FText SFrontierOverlayWidget::GetAtlasMapTitleText() const
{
	const AFrontierPlayerController* PC = OwnerController.Get();
	const AFrontierAtlasWorld* Atlas = PC ? PC->GetAtlasWorld() : nullptr;
	const FFrontierAtlasMapSpec* Spec = Atlas ? Atlas->GetCurrentSpec() : nullptr;
	if (!Spec)
	{
		return FText::GetEmpty();
	}
	return FText::FromString(Spec->Name);
}

FText SFrontierOverlayWidget::GetAtlasMapSubtitleText() const
{
	const AFrontierPlayerController* PC = OwnerController.Get();
	const AFrontierAtlasWorld* Atlas = PC ? PC->GetAtlasWorld() : nullptr;
	const FFrontierAtlasMapSpec* Spec = Atlas ? Atlas->GetCurrentSpec() : nullptr;
	if (!Spec)
	{
		return FText::GetEmpty();
	}
	const FString StageTag = (Spec->CampaignStageIndex > 0)
		? FString::Printf(TEXT("战役第 %d 关 · 场景漫游（战斗波次待续）"), Spec->CampaignStageIndex)
		: TEXT("异度/拓展地图 · 场景漫游");
	return FText::FromString(FString::Printf(TEXT("%s\n%s"), *StageTag, *Spec->Subtitle));
}

FText SFrontierOverlayWidget::GetAtlasSlotLabel(int32 SlotIndex) const
{
	const AFrontierPlayerController* PC = OwnerController.Get();
	const AFrontierAtlasWorld* Atlas = PC ? PC->GetAtlasWorld() : nullptr;
	if (!Atlas) return FText::GetEmpty();
	const TArray<const FFrontierAtlasMapSpec*> Group = Atlas->GetMapsInCategory(Atlas->GetCurrentCategory());
	if (!Group.IsValidIndex(SlotIndex)) return FText::GetEmpty();
	const FFrontierAtlasMapSpec* Spec = Group[SlotIndex];
	const bool bVisited = PC && PC->HasVisitedAtlasMap(Spec->Id);
	return FText::FromString(FString::Printf(TEXT("%s%s"), bVisited ? TEXT("★ ") : TEXT(""), *Spec->Name));
}

FText SFrontierOverlayWidget::GetAtlasSlotBadge(int32 SlotIndex) const
{
	const AFrontierPlayerController* PC = OwnerController.Get();
	const AFrontierAtlasWorld* Atlas = PC ? PC->GetAtlasWorld() : nullptr;
	if (!Atlas) return FText::GetEmpty();
	const TArray<const FFrontierAtlasMapSpec*> Group = Atlas->GetMapsInCategory(Atlas->GetCurrentCategory());
	if (!Group.IsValidIndex(SlotIndex)) return FText::GetEmpty();
	const FFrontierAtlasMapSpec* Spec = Group[SlotIndex];
	if (Spec->CampaignStageIndex > 0)
	{
		return FText::FromString(FString::Printf(TEXT("战役 %02d"), Spec->CampaignStageIndex));
	}
	return FText::FromString(Spec->CategoryLabel);
}

FText SFrontierOverlayWidget::GetAtlasRoamHeaderText() const
{
	const AFrontierPlayerController* PC = OwnerController.Get();
	const AFrontierAtlasWorld* Atlas = PC ? PC->GetAtlasWorld() : nullptr;
	const FFrontierAtlasMapSpec* Spec = Atlas ? Atlas->GetCurrentSpec() : nullptr;
	const FString MapTitle = Spec ? Spec->Name : TEXT("场景漫游");
	const FString ModeLabel = (GetPlayMode() == EFrontierPlayMode::AtlasFly) ? TEXT("自由飞行") : TEXT("步行漫游");
	const float GravMult = Atlas ? Atlas->GetCurrentGravityMult() : 1.0f;
	if (!FMath::IsNearlyEqual(GravMult, 1.0f, 0.05f))
	{
		return FText::FromString(FString::Printf(TEXT("%s   /   %s   ·   重力 %.1f×"), *MapTitle, *ModeLabel, GravMult));
	}
	return FText::FromString(FString::Printf(TEXT("%s   /   %s"), *MapTitle, *ModeLabel));
}

FSlateColor SFrontierOverlayWidget::GetButtonFillColor(int32 Index, bool bPrimary) const
{
	const bool bHovered = ButtonWidgets.IsValidIndex(Index) && ButtonWidgets[Index].IsValid() && ButtonWidgets[Index]->IsHovered();
	if (bPrimary)
	{
		return bHovered ? FrontierPalette::PrimaryHover : FrontierPalette::PrimaryNormal;
	}
	return bHovered ? FrontierPalette::SecondaryHover : FrontierPalette::SecondaryNormal;
}

FSlateColor SFrontierOverlayWidget::GetButtonBorderColor(int32 Index, bool bPrimary) const
{
	const bool bHovered = ButtonWidgets.IsValidIndex(Index) && ButtonWidgets[Index].IsValid() && ButtonWidgets[Index]->IsHovered();
	return (bPrimary || bHovered) ? FrontierPalette::BorderBright : FrontierPalette::BorderSoft;
}
