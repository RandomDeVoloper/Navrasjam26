#pragma once

#include "CoreMinimal.h"
#include "Widgets/SLeafWidget.h"

class ARaftDashHUD;
class FRaftPainter;
enum class ERaftIcon : uint8;
struct FRaftUIStyle;

/**
 * Oyun göstergeleri. Her gösterge saldaki bir modüle bağlıdır: modül verilince göstergesi de
 * akıntıya kapılıp ekrandan gider, geri gelince yerine oturur. Hedef, tuşlar ve kayıt noktası her zaman kalır.
 */
class SRaftDash : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SRaftDash) {}
		SLATE_ARGUMENT(TWeakObjectPtr<ARaftDashHUD>, HUD)
		SLATE_ARGUMENT(TSharedPtr<FRaftUIStyle>, Style)
	SLATE_END_ARGS()

	void Construct(const FArguments& Args);

	virtual void Tick(const FGeometry& Geometry, const double Now, const float DeltaSeconds) override;
	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Clip, FSlateWindowElementList& Out,
		int32 Layer, const FWidgetStyle& WidgetStyle, bool bParentEnabled) const override;
	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(1.0, 1.0); }

private:
	enum class EState : uint8 { Installed, Carried, Ground, Given, None };
	static constexpr int32 NumModules = 4;

	struct FModuleGauge
	{
		EState State = EState::None;

		/** Durum değişeli geçen süre (sn). */
		float Age = 100.f;

		/** 1 = gösterge yerinde, 0 = akıntıyla gitti. */
		float Here = 0.f;
	};

	void UpdateModules(const ARaftDashHUD& HUD, float DeltaSeconds);
	void UpdateCurrent(const ARaftDashHUD& HUD, float DeltaSeconds);

	void PaintModules(FRaftPainter& Pen) const;
	void PaintCurrent(FRaftPainter& Pen) const;
	void PaintHelm(FRaftPainter& Pen) const;
	void PaintObjective(FRaftPainter& Pen) const;
	void PaintPrompt(FRaftPainter& Pen) const;

	/** Harpunun nişangâhı: tutunacak yerde halka, balıkta mercan rengi. */
	void PaintAim(FRaftPainter& Pen) const;
	void PaintCheckpoint(FRaftPainter& Pen) const;

	/** Bitiş yazısı, sonra bütün ekranın kararması. */
	void PaintFinish(FRaftPainter& Pen, float FinishTime) const;

	TWeakObjectPtr<ARaftDashHUD> HUD;
	TSharedPtr<FRaftUIStyle> Style;

	FModuleGauge Modules[NumModules];

	float Time = 0.f;
	float Alpha = 0.f;

	/** Göstergelerin salın yalpasıyla kayması. */
	FVector2f Sway = FVector2f::ZeroVector;

	/** Akıntının ekrandaki açısı (radyan, yukarıdan) ve hızı (m/sn). */
	float CurrentAngle = 0.f;
	float CurrentTurn = 0.f;
	float CurrentSpeed = 0.f;

	/** Kuzeyin ekrandaki açısı. */
	float NorthAngle = 0.f;

	/** Akıntı göstergesinin gücü: batarya gidince söner, ibre düşer. */
	float Power = 0.f;

	/** Kumanda göstergesinin görünürlüğü. */
	float Helm = 0.f;
	float Steer = 0.f;
	float Throttle = 0.f;
	float Speed = 0.f;
	float Brake = 0.f;

	FString Objective;
	float ObjectiveAge = 100.f;

	/** Nişangâhın görünürlüğü, bir şeye değince halkanın açılması ve balık rengi. */
	float Aim = 0.f;
	float AimOn = 0.f;
	float AimFish = 0.f;
	int32 Catch = 0;

	FString Prompt;
	FString Warning;
	float WarningAlpha = 0.f;

	float Restart = 0.f;
	float SavedAge = 100.f;
	float PlayTime = 0.f;
};
