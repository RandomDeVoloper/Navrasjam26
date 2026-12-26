#include "RaftUIStyle.h"

#include "Brushes/SlateRoundedBoxBrush.h"
#include "Engine/FontFace.h"
#include "Engine/Texture2D.h"
#include "Fonts/CompositeFont.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Rendering/DrawElements.h"

FRaftUIStyle::FRaftUIStyle(const TArray<TObjectPtr<UTexture2D>>& InIcons, const TArray<TObjectPtr<UFontFace>>& InFonts)
	: Disc(FSlateRoundedBoxBrush(FLinearColor::White))
	, Plate(FSlateRoundedBoxBrush(FLinearColor::White, 5.f))
{
	for (UTexture2D* Texture : InIcons)
	{
		FSlateBrush& Brush = Icons.AddDefaulted_GetRef();
		Brush.DrawAs = Texture ? ESlateBrushDrawType::Image : ESlateBrushDrawType::NoDrawType;
		Brush.SetResourceObject(Texture);
		Brush.ImageSize = Texture ? FVector2f(Texture->GetSizeX(), Texture->GetSizeY()) : FVector2f(1.f, 1.f);
	}
	for (const UFontFace* Face : InFonts)
	{
		TSharedRef<FStandaloneCompositeFont> Font = MakeShared<FStandaloneCompositeFont>();
		FTypefaceEntry& Entry = Font->DefaultTypeface.Fonts.Emplace_GetRef(FName("Regular"));
		Entry.Font = FFontData(Face);
		Fonts.Add(Font);
	}
}

FRaftPainter::FRaftPainter(const FRaftUIStyle& InStyle, const FGeometry& InGeometry, FSlateWindowElementList& InOut, int32 InLayer)
	: Style(InStyle), Geometry(InGeometry), Out(InOut), Layer(InLayer)
{
	// Dar ekranda köşeler üst üste binmesin diye küçülür.
	const FVector2f Local(Geometry.GetLocalSize());
	Unit = FMath::Max(FMath::Min(Local.Y / 1080.f, Local.X / 1600.f), 0.01f);
	Size = Local / Unit;
}

FSlateFontInfo FRaftPainter::MakeFont(float Height, ERaftFont Font) const
{
	// Slate boyutu punto ister: 96 dpi'da 1 piksel 0.75 punto.
	return FSlateFontInfo(Style.Fonts[int32(Font)], FMath::Max(Height * Unit * 0.75f, 1.f), FName("Regular"));
}

FPaintGeometry FRaftPainter::Box(const FVector2f& Center, const FVector2f& BoxSize, float Angle) const
{
	return Geometry.ToPaintGeometry(BoxSize * Unit, FSlateLayoutTransform((Center + Offset - BoxSize * 0.5f) * Unit), FSlateRenderTransform(FQuat2D(Angle)), FVector2f(0.5f, 0.5f));
}

float FRaftPainter::Measure(const FString& String, float Height, ERaftFont Font) const
{
	return FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(String, MakeFont(Height, Font)).X / Unit;
}

void FRaftPainter::Text(const FString& String, const FVector2f& Place, float Height, const FLinearColor& Color, ERaftFont Font, ERaftAlign Align, float Angle, float Shadow)
{
	if (String.IsEmpty() || Alpha * Color.A <= 0.004f)
	{
		return;
	}
	const FSlateFontInfo Info = MakeFont(Height, Font);
	const FVector2f TextSize = FVector2f(FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(String, Info)) / Unit;
	const float Shift = Align == ERaftAlign::Left ? 0.5f : Align == ERaftAlign::Center ? 0.f : -0.5f;
	const FVector2f Center = Place + FVector2f(TextSize.X * Shift, 0.f);
	if (Shadow > 0.f)
	{
		const FVector2f Drop(0.f, FMath::Clamp(Height * 0.05f, 1.f, 5.f));
		FSlateFontInfo Halo = Info;
		Halo.OutlineSettings.OutlineSize = FMath::Clamp(FMath::RoundToInt(Height * Unit * 0.06f), 1, 4);
		Halo.OutlineSettings.OutlineColor = Fade(RaftColor::Deep.CopyWithNewOpacity(Shadow * Color.A * 0.55f));
		FSlateDrawElement::MakeText(Out, Layer, Box(Center + Drop, TextSize, Angle), String, Halo, ESlateDrawEffect::None, Fade(RaftColor::Deep.CopyWithNewOpacity(Shadow * Color.A)));
	}
	FSlateDrawElement::MakeText(Out, Layer + 1, Box(Center, TextSize, Angle), String, Info, ESlateDrawEffect::None, Fade(Color));
}

void FRaftPainter::Icon(ERaftIcon Icon, const FVector2f& Center, float Width, const FLinearColor& Tint, float Angle)
{
	const FSlateBrush& Brush = Style.Icons[int32(Icon)];
	if (Brush.DrawAs != ESlateBrushDrawType::NoDrawType)
	{
		FSlateDrawElement::MakeBox(Out, Layer + 1, Box(Center, FVector2f(Width, Width / GetAspect(Icon)), Angle), &Brush, ESlateDrawEffect::None, Fade(Tint));
	}
}

void FRaftPainter::Frame(ERaftIcon Icon, const FIntPoint& Grid, int32 Index, const FVector2f& Center, const FVector2f& BoxSize, const FLinearColor& Tint)
{
	FSlateBrush Brush = Style.Icons[int32(Icon)];
	if (Brush.DrawAs != ESlateBrushDrawType::NoDrawType)
	{
		const FVector2f Cell(1.f / Grid.X, 1.f / Grid.Y);
		const FVector2f Corner((Index % Grid.X) * Cell.X, (Index / Grid.X) * Cell.Y);
		Brush.SetUVRegion(FBox2f(Corner, Corner + Cell));
		FSlateDrawElement::MakeBox(Out, Layer + 1, Box(Center, BoxSize, 0.f), &Brush, ESlateDrawEffect::None, Fade(Tint));
	}
}

float FRaftPainter::GetAspect(ERaftIcon Icon) const
{
	const FVector2f Image(Style.Icons[int32(Icon)].ImageSize);
	return Image.Y > 0.f ? Image.X / Image.Y : 1.f;
}

void FRaftPainter::Disc(const FVector2f& Center, float Radius, const FLinearColor& Color)
{
	FSlateDrawElement::MakeBox(Out, Layer, Box(Center, FVector2f(Radius * 2.f, Radius * 2.f), 0.f), &Style.Disc, ESlateDrawEffect::None, Fade(Color));
}

void FRaftPainter::Plate(const FVector2f& Center, const FVector2f& BoxSize, const FLinearColor& Color, float Angle)
{
	FSlateDrawElement::MakeBox(Out, Layer, Box(Center, BoxSize, Angle), &Style.Plate, ESlateDrawEffect::None, Fade(Color));
}

void FRaftPainter::Line(const FVector2f& From, const FVector2f& To, const FLinearColor& Color, float Thickness)
{
	Lines({ From, To }, Color, Thickness);
}

void FRaftPainter::Lines(TArray<FVector2f> Points, const FLinearColor& Color, float Thickness)
{
	if (Points.Num() < 2 || Alpha * Color.A <= 0.004f)
	{
		return;
	}
	for (FVector2f& Point : Points)
	{
		Point = (Point + Offset) * Unit;
	}
	FSlateDrawElement::MakeLines(Out, Layer, Geometry.ToPaintGeometry(), MoveTemp(Points), ESlateDrawEffect::None, Fade(Color), true, FMath::Max(Thickness * Unit, 1.f));
}

void FRaftPainter::Rope(const TArray<FVector2f>& Points, const FLinearColor& Color, float Thickness)
{
	Lines(Points, RaftColor::Deep.CopyWithNewOpacity(0.75f * Color.A), Thickness + 3.f);
	++Layer;
	Lines(Points, Color, Thickness);
	++Layer;

	// Burgu: halat boyunca eşit aralıklı eğik çizgiler.
	const float Step = Thickness * 1.5f;
	float Left = Step * 0.5f;
	for (int32 Index = 1; Index < Points.Num(); ++Index)
	{
		const FVector2f Along = Points[Index] - Points[Index - 1];
		const float Length = Along.Size();
		const FVector2f Way = Along.GetSafeNormal();
		const FVector2f Side(-Way.Y, Way.X);
		for (; Left < Length; Left += Step)
		{
			const FVector2f Place = Points[Index - 1] + Way * Left;
			const FVector2f Slant = (Way * 0.45f + Side * 0.5f) * Thickness * 0.9f;
			Line(Place - Slant, Place + Slant, RaftColor::Deep.CopyWithNewOpacity(0.5f * Color.A), Thickness * 0.24f);
		}
		Left -= Length;
	}
}

void FRaftPainter::ClipBelow(float Y)
{
	Out.PushClip(FSlateClippingZone(Geometry.ToPaintGeometry(FVector2f(Size.X, FMath::Max(Y, 0.f)) * Unit, FSlateLayoutTransform())));
}

void FRaftPainter::EndClip()
{
	Out.PopClip();
}

void FRaftPainter::Arc(const FVector2f& Center, float Radius, float From, float To, const FLinearColor& Color, float Thickness)
{
	const int32 Steps = FMath::Max(FMath::CeilToInt(FMath::Abs(To - From) * FMath::Sqrt(Radius) * 1.3f), 1);
	TArray<FVector2f> Points;
	for (int32 Step = 0; Step <= Steps; ++Step)
	{
		Points.Add(Center + Direction(FMath::Lerp(From, To, float(Step) / Steps)) * Radius);
	}
	Lines(MoveTemp(Points), Color, Thickness);
}

void FRaftPainter::DashedRing(const FVector2f& Center, float Radius, int32 Dashes, const FLinearColor& Color, float Thickness, float Turn)
{
	const float Step = UE_TWO_PI / Dashes;
	for (int32 Dash = 0; Dash < Dashes; ++Dash)
	{
		Arc(Center, Radius, Turn + Dash * Step, Turn + (Dash + 0.55f) * Step, Color, Thickness);
	}
}

float FRaftPainter::Key(const FString& KeyName, const FString& Action, const FVector2f& Left, float Height, const FLinearColor& Color, bool bDraw)
{
	const float CapHeight = Height * 1.42f;
	const float CapWidth = KeyName.IsEmpty() ? 0.f : FMath::Max(Measure(KeyName, Height * 0.92f, ERaftFont::Strong) + Height * 0.8f, CapHeight);
	const float Gap = KeyName.IsEmpty() ? 0.f : Height * 0.5f;
	if (bDraw)
	{
		if (!KeyName.IsEmpty())
		{
			// Kapağın altındaki koyu pay tuşa kalınlık verir.
			const FVector2f Cap(Left.X + CapWidth * 0.5f, Left.Y);
			Plate(Cap + FVector2f(0.f, Height * 0.13f), FVector2f(CapWidth, CapHeight), RaftColor::Deep.CopyWithNewOpacity(0.8f * Color.A));
			++Layer;
			Plate(Cap, FVector2f(CapWidth, CapHeight), Color);
			Text(KeyName, Cap, Height * 0.92f, RaftColor::Deep.CopyWithNewOpacity(Color.A), ERaftFont::Strong, ERaftAlign::Center, 0.f, 0.f);
			--Layer;
		}
		Text(Action, FVector2f(Left.X + CapWidth + Gap, Left.Y), Height, Color, ERaftFont::Text, ERaftAlign::Left, 0.f, 0.75f);
	}
	return CapWidth + Gap + Measure(Action, Height);
}

void FRaftPainter::Curtain(float From, float To, const FLinearColor& Left, const FLinearColor& Right)
{
	const FVector2f BoxSize(To - From, Size.Y);
	TArray<FSlateGradientStop> Stops;
	// Doğrusal geçiş kenarda belli olur; yumuşak bir eğri birkaç durakla kurulur.
	for (int32 Step = 0; Step <= 6; ++Step)
	{
		const float Part = Step / 6.f;
		Stops.Emplace(FVector2f(BoxSize.X * Part * Unit, 0.f), Fade(FMath::Lerp(Left, Right, FMath::SmoothStep(0.f, 1.f, Part))));
	}
	const FVector2f Kept = Offset;
	Offset = FVector2f::ZeroVector;
	FSlateDrawElement::MakeGradient(Out, Layer, Box(FVector2f((From + To) * 0.5f, Size.Y * 0.5f), BoxSize, 0.f), MoveTemp(Stops), Orient_Vertical);
	Offset = Kept;
}
