#pragma once

#include "CoreMinimal.h"
#include "Widgets/SLeafWidget.h"

class ARaftDashHUD;
class FRaftPainter;
struct FRaftUIStyle;

/**
 * Ana menü ve duraklatma menüsü. Fare, klavye ve oyun kolu ile gezilir.
 * Seçim basınca değil bırakınca çalışır: "Yola çık" basılıyken sal sıkıca tutulur, bırakınca CTRL kopar ve gider.
 */
class SRaftMenu : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SRaftMenu) {}
		SLATE_ARGUMENT(TWeakObjectPtr<ARaftDashHUD>, HUD)
		SLATE_ARGUMENT(TSharedPtr<FRaftUIStyle>, Style)
	SLATE_END_ARGS()

	void Construct(const FArguments& Args);

	/** İlk sayfayı açar: menüde ana sayfa, oyunda duraklatma. */
	void OpenMain();

	virtual void Tick(const FGeometry& Geometry, const double Now, const float DeltaSeconds) override;
	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Clip, FSlateWindowElementList& Out,
		int32 Layer, const FWidgetStyle& WidgetStyle, bool bParentEnabled) const override;
	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(1.0, 1.0); }

	virtual bool SupportsKeyboardFocus() const override { return true; }
	virtual FReply OnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;
	virtual FReply OnKeyUp(const FGeometry& Geometry, const FKeyEvent& Event) override;
	virtual FReply OnMouseMove(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply OnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply OnMouseButtonUp(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply OnMouseButtonDoubleClick(const FGeometry& Geometry, const FPointerEvent& Event) override { return OnMouseButtonDown(Geometry, Event); }
	virtual FCursorReply OnCursorQuery(const FGeometry& Geometry, const FPointerEvent& Event) const override;

private:
	enum class EPage : uint8 { Main, Controls, Settings, Video };
	enum class EItem : uint8 { Start, Resume, Checkpoint, Controls, Settings, MainMenu, Quit, Volume, LookSpeed, Sway,
		Resolution, FullScreen, Quality, RenderScale, FrameLimit, VSync, Video, Back };

	struct FItem
	{
		EItem Id;
		FString Label;
	};

	void OpenPage(EPage NewPage, EItem Select);
	void Select(int32 Index);
	void Press(int32 Index);
	void Release(bool bActivate);
	void Activate(EItem Item);

	/** Ayar satırını bir adım değiştirir. */
	void Adjust(EItem Item, int32 Step);
	bool IsSlider(EItem Item) const { return Item == EItem::Volume || Item == EItem::LookSpeed; }
	bool IsSetting(EItem Item) const { return Item >= EItem::Volume && Item <= EItem::VSync; }
	bool IsVideo(EItem Item) const { return Item >= EItem::Resolution && Item <= EItem::VSync; }

	/** Görüntü ayarını değiştirir. Ekran her basışta yanıp sönmesin diye değişiklik kısa bir süre sonra uygulanır. */
	void AdjustVideo(EItem Item, int32 Step);
	void ApplyVideo();

	/** Kaydırıcının 0..1 konumu. */
	float GetSlider(EItem Item) const;
	void SetSlider(EItem Item, float Value);
	FString GetValue(EItem Item) const;

	bool IsMainMenu() const;
	bool IsOpen() const;

	/** Satırın ortasının yüksekliği, tasarım biriminde. */
	float GetRowY(int32 Index) const;
	int32 FindRow(const FGeometry& Geometry, const FVector2D& Screen) const;
	FVector2f ToDesign(const FGeometry& Geometry, const FVector2D& Screen) const;

	void PaintTitle(FRaftPainter& Pen) const;
	void PaintItems(FRaftPainter& Pen) const;
	void PaintControls(FRaftPainter& Pen) const;

	/** Seçili satırdan saldaki modülüne giden halat. */
	void PaintTether(FRaftPainter& Pen) const;

	TWeakObjectPtr<ARaftDashHUD> HUD;
	TSharedPtr<FRaftUIStyle> Style;

	EPage Page = EPage::Main;
	TArray<FItem> Items;
	int32 Selected = 0;
	int32 Pressed = INDEX_NONE;
	float PageAge = 0.f;
	float SelectAge = 0.f;
	float Time = 0.f;

	/** Değişen görüntü ayarının uygulanmasına kalan süre (sn). Eksi: bekleyen yok. */
	float VideoDelay = -1.f;

	/** Başlığın gerginliği: 0 = dalgada, 1 = sıkı tutuluyor. */
	float Grip = 0.f;

	/** Her satırın seçili olma ağırlığı. */
	TArray<float> Weights;
};
