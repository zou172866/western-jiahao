#pragma once

#include "CoreMinimal.h"
#include "FrontierArsenal.h"
#include "FrontierTypes.h"
#include "Styling/SlateBrush.h"
#include "UObject/StrongObjectPtr.h"
#include "Widgets/SCompoundWidget.h"

class AFrontierPlayerController;
class UTexture2D;

class SFrontierOverlayWidget : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SFrontierOverlayWidget) {}
		SLATE_ARGUMENT(TWeakObjectPtr<AFrontierPlayerController>, OwnerController)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	void RefreshState();

	virtual int32 OnPaint(
		const FPaintArgs& Args,
		const FGeometry& AllottedGeometry,
		const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements,
		int32 LayerId,
		const FWidgetStyle& InWidgetStyle,
		bool bParentEnabled) const override;

private:
	void BuildProceduralTextures();
	FSlateFontInfo MakeFont(float Size, bool bBold) const;
	TSharedRef<SWidget> MakeMenuButton(
		int32 Index,
		TAttribute<FText> LabelAttr,
		TAttribute<FText> GlyphAttr,
		bool bPrimary);
	TSharedRef<SWidget> MakePortraitTabButton(
		const FString& ActionId,
		TAttribute<FText> LabelAttr,
		TAttribute<bool> ActiveAttr,
		float Width);
	TSharedRef<SWidget> MakeSettingsPillButton(
		const FString& SettingId,
		TAttribute<FText> LabelAttr,
		TAttribute<bool> HighlightAttr);
	TSharedRef<SWidget> MakeWeaponDockSlot(EFrontierWeaponId WeaponId, const TCHAR* Label);

	FReply HandleButtonClicked(int32 Index);
	FReply HandleSettingPillClicked(FString SettingId);
	FReply HandlePortraitActionClicked(FString ActionId);
	FReply HandleOpenPortraitClicked();
	FReply HandleOpenAtlasClicked();
	FReply HandleStartEnemyWavesClicked();
	FReply HandleAtlasCategoryClicked(int32 CatIndex);
	FReply HandleAtlasSlotClicked(int32 SlotIndex);
	FReply HandleAtlasWalkClicked();
	FReply HandleAtlasFlyClicked();
	FReply HandleAtlasExitClicked();

	EFrontierPlayMode GetPlayMode() const;
	EVisibility GetOverlayVisibility() const;
	EVisibility GetAtlasEntryButtonVisibility() const;
	EVisibility GetPlayingHudVisibility() const;
	EVisibility GetPortraitStudioVisibility() const;
	EVisibility GetPortraitChromeVisibility() const;
	EVisibility GetPortraitReferenceVisibility() const;
	EVisibility GetAtlasSelectVisibility() const;
	EVisibility GetAtlasRoamHudVisibility() const;
	EVisibility GetAtlasSlotVisibility(int32 SlotIndex) const;
	EVisibility GetChallengeBarVisibility() const;
	EVisibility GetRoamBadgeVisibility() const;
	EVisibility GetWaveToastVisibility() const;
	EVisibility GetPropPromptVisibility() const;
	EVisibility GetPropToastVisibility() const;
	EVisibility GetCombatBannerVisibility() const;
	EVisibility GetBossBarVisibility() const;
	EVisibility GetVitalsBarVisibility() const;
	EVisibility GetFpsVisibility() const;

	FText GetTitleText() const;
	FText GetSubtitleText() const;
	FText GetHintText() const;
	FText GetButtonLabel(int32 Index) const;
	FText GetSettingsSummaryText() const;
	FText GetQualityPillText() const;
	FText GetSensitivityPillText() const;
	FText GetFpsPillText() const;
	FText GetVSyncPillText() const;
	FText GetMutePillText() const;
	FText GetBestRecordText() const;
	FText GetWaveText() const;
	FText GetTimerText() const;
	FText GetKillsText() const;
	FText GetWeaponNameText() const;
	FText GetAmmoText() const;
	FText GetPropPromptText() const;
	FText GetPropToastText() const;
	FText GetCombatBannerText() const;
	FText GetVitalsText() const;
	FText GetBossNameText() const;
	FText GetControlTipText() const;
	FText GetFpsText() const;
	FText GetPortraitArtLabel() const;
	FText GetPortraitKitLabel() const;
	FText GetPortraitSpinLabel() const;
	FText GetPortraitQualityLabel() const;
	FText GetPortraitTipText() const;
	FText GetAtlasProgressText() const;
	FText GetAtlasMapTitleText() const;
	FText GetAtlasMapSubtitleText() const;
	FText GetAtlasSlotLabel(int32 SlotIndex) const;
	FText GetAtlasSlotBadge(int32 SlotIndex) const;
	FText GetAtlasRoamHeaderText() const;

	bool IsPortraitPresetActive(int32 PresetIndex) const;
	bool IsPortraitArtActive() const;
	bool IsPortraitKitActive() const;
	bool IsPortraitSpinActive() const;
	bool IsAtlasCategoryActive(int32 CatIndex) const;
	bool IsAtlasSlotActive(int32 SlotIndex) const;

	FSlateColor GetButtonFillColor(int32 Index, bool bPrimary) const;
	FSlateColor GetButtonBorderColor(int32 Index, bool bPrimary) const;

	TWeakObjectPtr<AFrontierPlayerController> OwnerController;
	TSharedPtr<const FCompositeFont> RegularCompositeFont;
	TSharedPtr<const FCompositeFont> BoldCompositeFont;

	TStrongObjectPtr<UTexture2D> MenuScrimTexture;
	TStrongObjectPtr<UTexture2D> PauseScrimTexture;
	TStrongObjectPtr<UTexture2D> ScopeMaskTexture;
	TStrongObjectPtr<UTexture2D> RadarDiskTexture;
	TStrongObjectPtr<UTexture2D> JiahaoPlaqueTexture;
	TStrongObjectPtr<UTexture2D> JiahaoRefTexture;

	FSlateBrush MenuScrimBrush;
	FSlateBrush PauseScrimBrush;
	FSlateBrush ScopeMaskBrush;
	FSlateBrush RadarDiskBrush;
	FSlateBrush JiahaoPlaqueBrush;
	FSlateBrush JiahaoRefBrush;

	FButtonStyle TransparentButtonStyle;
	TArray<TSharedPtr<SWidget>> ButtonWidgets;
	mutable TArray<FVector2D> PaintLineBuf;
};
