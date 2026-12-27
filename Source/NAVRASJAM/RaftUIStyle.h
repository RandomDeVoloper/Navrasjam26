#pragma once

#include "CoreMinimal.h"
#include "Layout/Geometry.h"
#include "Styling/SlateBrush.h"

class FSlateWindowElementList;
class UFontFace;
class UTexture2D;
struct FCompositeFont;

/** Arayüz renkleri. Krem ve camgöbeği ikon çizimlerinden alındı. */
namespace RaftColor
{
	inline FLinearColor Hex(uint32 RGB) { return FLinearColor::FromSRGBColor(FColor((RGB >> 16) & 255, (RGB >> 8) & 255, RGB & 255)); }

	const FLinearColor Bone = Hex(0xF1E4C8);
	const FLinearColor Rope = Hex(0xDEC194);
	const FLinearColor Deep = Hex(0x0C222D);
	const FLinearColor Current = Hex(0x6FD0DF);
	const FLinearColor Amber = Hex(0xF5B437);
	const FLinearColor Coral = Hex(0xF4683C);
}

enum class ERaftFont : uint8 { Title, Strong, Text };

/** Görseller. Sıra ARaftDashHUD'un yüklediği sırayla aynıdır. Harfler CTRL (metal) ve DRIFT (ahşap) başlığınındır. */
enum class ERaftIcon : uint8
{
	Rudder, Motor, Brake, Battery, Compass, Arrow, Bezel, Lever, Foam, Splash,
	CtrlC, CtrlT, CtrlR, CtrlL, DriftD, DriftR, DriftI, DriftF, DriftT, BrandLogo
};

enum class ERaftAlign : uint8 { Left, Center, Right };

/** Yazı tipleri ve ikonlar. Varlıkları ARaftDashHUD canlı tutar. */
struct FRaftUIStyle
{
	FRaftUIStyle(const TArray<TObjectPtr<UTexture2D>>& InIcons, const TArray<TObjectPtr<UFontFace>>& InFonts);

	TArray<TSharedPtr<const FCompositeFont>> Fonts;
	TArray<FSlateBrush> Icons;
	FSlateBrush Disc;
	FSlateBrush Plate;
};

/**
 * Arayüzü çizen kalem. Bütün ölçüler 1080 satırlık bir ekrana göre verilir; genişlik ekranın oranına göre değişir.
 * Açılar radyan, artısı saat yönü.
 */
class FRaftPainter
{
public:
	FRaftPainter(const FRaftUIStyle& InStyle, const FGeometry& InGeometry, FSlateWindowElementList& InOut, int32 InLayer);

	/** Ekranın tasarım birimindeki boyutu. */
	FVector2f Size;

	/** Bundan sonra çizilen her şeyin görünürlüğü ve kayması. */
	float Alpha = 1.f;
	FVector2f Offset = FVector2f::ZeroVector;

	/** Bir üst katmana geçer: sonrakiler öncekilerin üstünde görünür. */
	void NextLayer() { ++Layer; }
	int32 GetLayer() const { return Layer; }

	/** Place: yazının hizalandığı kenarı ve dikeyde ortası. Shadow: açık zeminde okunsun diye altına düşen gölge. */
	void Text(const FString& String, const FVector2f& Place, float Height, const FLinearColor& Color, ERaftFont Font = ERaftFont::Text,
		ERaftAlign Align = ERaftAlign::Left, float Angle = 0.f, float Shadow = 0.6f);
	float Measure(const FString& String, float Height, ERaftFont Font = ERaftFont::Text) const;

	/** Görseli ortasından yerleştirir; yüksekliği görselin oranından gelir. */
	void Icon(ERaftIcon Icon, const FVector2f& Center, float Width, const FLinearColor& Tint = FLinearColor::White, float Angle = 0.f);

	/** Karelerden oluşan görselin bir karesini çizer. Kareler soldan sağa, sonra aşağı dizilidir. */
	void Frame(ERaftIcon Icon, const FIntPoint& Grid, int32 Index, const FVector2f& Center, const FVector2f& BoxSize, const FLinearColor& Tint = FLinearColor::White);

	/** Görselin genişliğinin yüksekliğine oranı. */
	float GetAspect(ERaftIcon Icon) const;
	void Disc(const FVector2f& Center, float Radius, const FLinearColor& Color);

	/** Köşeleri hafif yuvarlak dolu dikdörtgen. */
	void Plate(const FVector2f& Center, const FVector2f& BoxSize, const FLinearColor& Color, float Angle = 0.f);

	void Line(const FVector2f& From, const FVector2f& To, const FLinearColor& Color, float Thickness);
	void Lines(TArray<FVector2f> Points, const FLinearColor& Color, float Thickness);

	/** Burgulu halat. */
	void Rope(const TArray<FVector2f>& Points, const FLinearColor& Color, float Thickness);

	/** Bundan sonra çizilenler bu yüksekliğin altında görünmez. EndClip ile biter. */
	void ClipBelow(float Y);
	void EndClip();

	/** Yay. Açılar yukarıdan başlar. */
	void Arc(const FVector2f& Center, float Radius, float From, float To, const FLinearColor& Color, float Thickness);
	void DashedRing(const FVector2f& Center, float Radius, int32 Dashes, const FLinearColor& Color, float Thickness, float Turn = 0.f);

	/** Tuş kapağı ve yanında ne yaptığı. Toplam genişliği döndürür. bDraw kapalıysa yalnız ölçer. */
	float Key(const FString& KeyName, const FString& Action, const FVector2f& Left, float Height, const FLinearColor& Color, bool bDraw = true);

	/** Soldan sağa, verilen renkten saydama giden perde. */
	void Curtain(float From, float To, const FLinearColor& Left, const FLinearColor& Right);

	static FVector2f Direction(float Angle) { return FVector2f(FMath::Sin(Angle), -FMath::Cos(Angle)); }

private:
	struct FSlateFontInfo MakeFont(float Height, ERaftFont Font) const;
	struct FPaintGeometry Box(const FVector2f& Center, const FVector2f& BoxSize, float Angle) const;
	FLinearColor Fade(const FLinearColor& Color) const { return Color.CopyWithNewOpacity(Color.A * Alpha); }

	const FRaftUIStyle& Style;
	const FGeometry& Geometry;
	FSlateWindowElementList& Out;
	int32 Layer;

	/** Bir tasarım biriminin yerel karşılığı. */
	float Unit;
};
