#include "RaftHudWidgets.h"

#include "Blueprint/WidgetLayoutLibrary.h"
#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateColorBrush.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/Border.h"
#include "Components/BorderSlot.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/SafeZone.h"
#include "Components/SafeZoneSlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/Font.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Fonts/SlateFontInfo.h"
#include "GameFramework/PlayerController.h"
#include "OceanDriftPlank.h"
#include "RaftCharacter.h"
#include "RaftCheckpoint.h"
#include "RaftGate.h"
#include "RaftGuide.h"
#include "RaftModules.h"

using namespace RaftHud;

// --- Ortak: renkler, ikonlar, modül adları ---

namespace RaftHud
{
	FLinearColor Hex(const TCHAR* Value, float Alpha)
	{
		FLinearColor Color = FLinearColor::FromSRGBColor(FColor::FromHex(FString(Value)));
		Color.A = Alpha;
		return Color;
	}

	static UTexture2D* LoadImageAsset(const TCHAR* Name)
	{
		return LoadObject<UTexture2D>(nullptr, *FString::Printf(TEXT("/Game/Images/%s.%s"), Name, Name));
	}

	UTexture2D* LoadIcon(EKind Kind)
	{
		switch (Kind)
		{
		case EKind::Motor: return LoadImageAsset(TEXT("Engine"));
		case EKind::Rudder: return LoadImageAsset(TEXT("Dümen"));
		case EKind::Brake: return LoadImageAsset(TEXT("Fren"));
		default: return LoadImageAsset(TEXT("Charge"));
		}
	}

	UTexture2D* LoadArrow() { return LoadImageAsset(TEXT("Ok")); }
	UTexture2D* LoadCompass() { return LoadImageAsset(TEXT("Pusula")); }
}

namespace
{
	// Palet: koyu lacivert panel, kırık beyaz yazı, sınırlı pirinç. Renk tek başına anlam taşımaz, yanında etiket vardır.
	FLinearColor PanelFill() { return Hex(TEXT("14252C"), 0.88f); }
	FLinearColor Brass() { return Hex(TEXT("B8965A"), 0.60f); }
	FLinearColor TextMain() { return Hex(TEXT("F1E9D8")); }
	FLinearColor TextDim() { return Hex(TEXT("C2CBC6")); }
	FLinearColor Active() { return Hex(TEXT("63B8B0")); }
	FLinearColor Warn() { return Hex(TEXT("E4B45C")); }
	FLinearColor Loss() { return Hex(TEXT("D77973")); }
	// Yazı için daha açık ton: en kötü zeminde bile 4.5:1 üstünde. Çizgi ve çarpı (yazı değil) Loss() ile kalır.
	FLinearColor LossText() { return Hex(TEXT("EA9A94")); }
	FLinearColor GuideColor() { return Hex(TEXT("F2D58A")); }
	FLinearColor Clear() { return FLinearColor(0.f, 0.f, 0.f, 0.f); }

	const TCHAR* KindName(EKind Kind)
	{
		switch (Kind)
		{
		case EKind::Motor: return TEXT("Motor");
		case EKind::Rudder: return TEXT("Dümen");
		case EKind::Brake: return TEXT("Fren");
		default: return TEXT("Batarya");
		}
	}

	const TCHAR* KindAccusative(EKind Kind)
	{
		switch (Kind)
		{
		case EKind::Motor: return TEXT("Motoru");
		case EKind::Rudder: return TEXT("Dümeni");
		case EKind::Brake: return TEXT("Freni");
		default: return TEXT("Bataryayı");
		}
	}

	UClass* KindClass(EKind Kind)
	{
		switch (Kind)
		{
		case EKind::Motor: return ARaftMotor::StaticClass();
		case EKind::Rudder: return ARaftRudder::StaticClass();
		case EKind::Brake: return ARaftBrake::StaticClass();
		default: return ARaftBattery::StaticClass();
		}
	}

	bool KindOf(const ARaftModule* Module, EKind& Out)
	{
		for (EKind Kind : { EKind::Motor, EKind::Rudder, EKind::Brake, EKind::Battery })
		{
			if (Module && Module->IsA(KindClass(Kind)))
			{
				Out = Kind;
				return true;
			}
		}
		return false;
	}

	bool KindFromClass(const UClass* Class, EKind& Out)
	{
		for (EKind Kind : { EKind::Motor, EKind::Rudder, EKind::Brake, EKind::Battery })
		{
			if (Class && Class->IsChildOf(KindClass(Kind)))
			{
				Out = Kind;
				return true;
			}
		}
		return false;
	}

	FSlateFontInfo MakeFont(int32 Size, bool bBold)
	{
		UObject* Roboto = LoadObject<UFont>(nullptr, TEXT("/Engine/EngineFonts/Roboto.Roboto"));
		return FSlateFontInfo(Roboto, Size, bBold ? FName(TEXT("Bold")) : FName(TEXT("Regular")));
	}

	UHorizontalBoxSlot* AddH(UHorizontalBox* Box, UWidget* Child, const FMargin& Padding, EVerticalAlignment V = VAlign_Center, bool bFill = false)
	{
		UHorizontalBoxSlot* LayoutSlot = Box->AddChildToHorizontalBox(Child);
		LayoutSlot->SetPadding(Padding);
		LayoutSlot->SetVerticalAlignment(V);
		if (bFill)
		{
			LayoutSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		}
		return LayoutSlot;
	}

	UVerticalBoxSlot* AddV(UVerticalBox* Box, UWidget* Child, const FMargin& Padding, EHorizontalAlignment H = HAlign_Fill)
	{
		UVerticalBoxSlot* LayoutSlot = Box->AddChildToVerticalBox(Child);
		LayoutSlot->SetPadding(Padding);
		LayoutSlot->SetHorizontalAlignment(H);
		return LayoutSlot;
	}

	UCanvasPanelSlot* Place(UCanvasPanel* Canvas, UWidget* Child, const FVector2D& Anchor, const FVector2D& Position)
	{
		UCanvasPanelSlot* LayoutSlot = Canvas->AddChildToCanvas(Child);
		LayoutSlot->SetAnchors(FAnchors(Anchor.X, Anchor.Y));
		LayoutSlot->SetAlignment(Anchor);
		LayoutSlot->SetPosition(Position);
		LayoutSlot->SetAutoSize(true);
		return LayoutSlot;
	}

	FString SignedPercent(float Value, const TCHAR* Positive, const TCHAR* Negative, const TCHAR* Zero)
	{
		const int32 Percent = FMath::RoundToInt(Value * 100.f);
		if (Percent == 0)
		{
			return Zero;
		}
		return FString::Printf(TEXT("%s %%%d"), Percent > 0 ? Positive : Negative, FMath::Abs(Percent));
	}

	const ARaftModule* FindOfKind(const TArray<TWeakObjectPtr<ARaftModule>>& Modules, UClass* Class)
	{
		for (const TWeakObjectPtr<ARaftModule>& Module : Modules)
		{
			if (Module.IsValid() && Module->IsA(Class))
			{
				return Module.Get();
			}
		}
		return nullptr;
	}

	EPlace PlaceOf(const ARaftModule& Module, const ARaftCharacter& Player, const AOceanDriftPlank& Raft)
	{
		if (Player.GetCarriedModule() == &Module)
		{
			return EPlace::Carried;
		}
		if (Module.IsGiven())
		{
			return EPlace::Given;
		}
		for (const ARaftModule* OnRaft : Raft.GetModules())
		{
			if (OnRaft == &Module)
			{
				return EPlace::OnRaft;
			}
		}
		return EPlace::Detached;
	}
}

// --- Taban ---

void URaftHudWidget::EnsureBuilt()
{
	if (!bBuilt && WidgetTree)
	{
		bBuilt = true;
		if (!WidgetTree->RootWidget)
		{
			WidgetTree->RootWidget = BuildContent();
		}
	}
}

void URaftHudWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	EnsureBuilt();
}

TSharedRef<SWidget> URaftHudWidget::RebuildWidget()
{
	EnsureBuilt();
	return Super::RebuildWidget();
}

UTextBlock* URaftHudWidget::MakeText(const FString& Text, int32 Size, const FLinearColor& Color, bool bBold)
{
	UTextBlock* Block = WidgetTree->ConstructWidget<UTextBlock>();
	Block->SetText(FText::FromString(Text));
	Block->SetFont(MakeFont(Size, bBold));
	Block->SetColorAndOpacity(FSlateColor(Color));
	Block->SetShadowOffset(FVector2D(1.0, 1.0));
	Block->SetShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.75f));
	return Block;
}

UBorder* URaftHudWidget::MakePanel(UWidget* Content, const FMargin& Inset, const FLinearColor& Fill, const FLinearColor& Edge, float Radius, float EdgeWidth)
{
	UBorder* Panel = WidgetTree->ConstructWidget<UBorder>();
	Panel->SetBrush(FSlateRoundedBoxBrush(Fill, Radius, Edge, EdgeWidth));
	Panel->SetBrushColor(FLinearColor::White);
	Panel->SetPadding(Inset);
	if (Content)
	{
		Panel->SetContent(Content);
	}
	return Panel;
}

void URaftHudWidget::RestylePanel(UBorder* Panel, const FLinearColor& Fill, const FLinearColor& Edge, float Radius, float EdgeWidth)
{
	Panel->SetBrush(FSlateRoundedBoxBrush(Fill, Radius, Edge, EdgeWidth));
}

UImage* URaftHudWidget::MakeImage(UTexture2D* Texture, const FLinearColor& Tint)
{
	UImage* Image = WidgetTree->ConstructWidget<UImage>();
	if (Texture)
	{
		Image->SetBrushFromTexture(Texture);
	}
	Image->SetColorAndOpacity(Tint);
	return Image;
}

UImage* URaftHudWidget::MakeRect(const FLinearColor& Color)
{
	UImage* Image = WidgetTree->ConstructWidget<UImage>();
	Image->SetBrush(FSlateColorBrush(FLinearColor::White));
	Image->SetColorAndOpacity(Color);
	return Image;
}

USizeBox* URaftHudWidget::MakeBox(UWidget* Child, float Width, float Height)
{
	USizeBox* Box = WidgetTree->ConstructWidget<USizeBox>();
	if (Width > 0.f)
	{
		Box->SetWidthOverride(Width);
	}
	if (Height > 0.f)
	{
		Box->SetHeightOverride(Height);
	}
	if (Child)
	{
		Box->AddChild(Child);
	}
	return Box;
}

// --- Modül kartı ---

void URaftModuleCard::Configure(EKind InKind, const FString& InName)
{
	EnsureBuilt();
	Kind = InKind;
	NameText->SetText(FText::FromString(InName));
	if (UTexture2D* Texture = LoadIcon(Kind))
	{
		Icon->SetBrushFromTexture(Texture);
	}
}

UWidget* URaftModuleCard::BuildContent()
{
	UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>();

	Accent = MakeRect(Clear());
	AddH(Row, MakeBox(Accent, 4.f, 0.f), FMargin(0.f), VAlign_Fill);

	Icon = MakeImage(nullptr, FLinearColor::White);
	AddH(Row, MakeBox(Icon, 52.f, 52.f), FMargin(10.f, 6.f, 10.f, 6.f));

	UVerticalBox* Texts = WidgetTree->ConstructWidget<UVerticalBox>();
	NameText = MakeText(TEXT(""), 18, TextMain(), true);
	StateText = MakeText(TEXT(""), 14, TextDim());
	AddV(Texts, NameText, FMargin(0.f));
	AddV(Texts, StateText, FMargin(0.f, 1.f, 0.f, 0.f));
	AddH(Row, Texts, FMargin(0.f), VAlign_Center, true);

	// Bağlantı işareti: iç içe iki halka. Çarpı: iki çapraz çizgi. İkisi de yazısız, yanlarında durum yazısı var.
	UOverlay* Link = WidgetTree->ConstructWidget<UOverlay>();
	for (int32 Index = 0; Index < 2; ++Index)
	{
		UOverlaySlot* LayoutSlot = Link->AddChildToOverlay(MakeBox(MakePanel(nullptr, FMargin(0.f), Clear(), Warn(), 4.f, 2.f), 14.f, 9.f));
		LayoutSlot->SetPadding(FMargin(Index * 8.f, 0.f, 0.f, 0.f));
		LayoutSlot->SetHorizontalAlignment(HAlign_Left);
		LayoutSlot->SetVerticalAlignment(VAlign_Center);
	}
	LinkBadge = MakeBox(Link, 24.f, 14.f);

	UOverlay* Cross = WidgetTree->ConstructWidget<UOverlay>();
	for (float Angle : { 45.f, -45.f })
	{
		UImage* Stroke = MakeRect(Loss());
		Stroke->SetRenderTransformAngle(Angle);
		UOverlaySlot* LayoutSlot = Cross->AddChildToOverlay(MakeBox(Stroke, 18.f, 3.f));
		LayoutSlot->SetHorizontalAlignment(HAlign_Center);
		LayoutSlot->SetVerticalAlignment(VAlign_Center);
	}
	CrossBadge = MakeBox(Cross, 20.f, 20.f);

	AddH(Row, LinkBadge, FMargin(0.f, 0.f, 12.f, 0.f));
	AddH(Row, CrossBadge, FMargin(0.f, 0.f, 12.f, 0.f));
	LinkBadge->SetVisibility(ESlateVisibility::Collapsed);
	CrossBadge->SetVisibility(ESlateVisibility::Collapsed);

	Frame = MakePanel(Row, FMargin(0.f), PanelFill(), Brass());
	return MakeBox(Frame, 258.f, 66.f);
}

void URaftModuleCard::SetData(const FCardData& Data)
{
	EnsureBuilt();
	if (bHasShown && Shown == Data)
	{
		return;
	}
	bHasShown = true;
	Shown = Data;

	FString State;
	FLinearColor StateColor = TextDim();
	FLinearColor Edge = Brass();
	FLinearColor Bar = Clear();
	float IconOpacity = 1.f;
	bool bLink = false;
	bool bCross = false;

	switch (Data.Place)
	{
	case EPlace::OnRaft:
		State = !Data.Detail.IsEmpty() ? Data.Detail : Data.bActive ? TEXT("Kullanılıyor") : TEXT("Takılı");
		if (Data.bActive)
		{
			StateColor = Active();
			Edge = Active();
			Bar = Active();
		}
		break;
	case EPlace::Given:
		State = TEXT("Kapıda, döner");
		StateColor = Warn();
		Bar = Warn();
		bLink = true;
		break;
	case EPlace::Carried:
		State = TEXT("Elinde");
		StateColor = Warn();
		Bar = Warn();
		bLink = true;
		break;
	case EPlace::Detached:
		State = TEXT("Yerde, salda değil");
		StateColor = Warn();
		Bar = Warn();
		bLink = true;
		break;
	default:
		State = TEXT("Yok");
		StateColor = LossText();
		Edge = Loss();
		IconOpacity = 0.35f;
		bCross = true;
		break;
	}

	StateText->SetText(FText::FromString(State));
	StateText->SetColorAndOpacity(FSlateColor(StateColor));
	Accent->SetColorAndOpacity(Bar);
	Icon->SetColorAndOpacity(FLinearColor(1.f, 1.f, 1.f, IconOpacity));
	RestylePanel(Frame, PanelFill(), Edge, 5.f, Data.bActive ? 2.f : 1.f);
	LinkBadge->SetVisibility(bLink ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	CrossBadge->SetVisibility(bCross ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
}

// --- Dört kart ---

UWidget* URaftModuleStatus::BuildContent()
{
	UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>();
	for (EKind Kind : { EKind::Motor, EKind::Rudder, EKind::Brake, EKind::Battery })
	{
		URaftModuleCard* Card = WidgetTree->ConstructWidget<URaftModuleCard>();
		Card->Configure(Kind, KindName(Kind));
		AddV(Column, Card, FMargin(0.f, 0.f, 0.f, 6.f));
		Cards.Add(Card);
	}
	return Column;
}

void URaftModuleStatus::SetData(EKind Kind, const FCardData& Data)
{
	EnsureBuilt();
	Cards[static_cast<int32>(Kind)]->SetData(Data);
}

// --- Pusula ve akıntı ---

UWidget* URaftCurrentIndicator::BuildContent()
{
	constexpr float Size = 150.f;

	UOverlay* Dial = WidgetTree->ConstructWidget<UOverlay>();
	Dial->AddChildToOverlay(MakeBox(MakeImage(LoadCompass(), FLinearColor::White), Size, Size));

	// Bakış işareti: halkanın üstünde duran küçük çubuk, kamera yönüne göre halkayla birlikte döner.
	UOverlay* ViewLayer = WidgetTree->ConstructWidget<UOverlay>();
	UOverlaySlot* TickSlot = ViewLayer->AddChildToOverlay(MakeBox(MakeRect(Warn()), 4.f, 14.f));
	TickSlot->SetHorizontalAlignment(HAlign_Center);
	TickSlot->SetVerticalAlignment(VAlign_Top);
	TickSlot->SetPadding(FMargin(0.f, 3.f, 0.f, 0.f));
	USizeBox* Holder = MakeBox(ViewLayer, Size, Size);
	Holder->SetRenderTransformPivot(FVector2D(0.5, 0.5));
	ViewHolder = Holder;
	Dial->AddChildToOverlay(Holder);

	Arrow = MakeImage(LoadArrow(), FLinearColor::White);
	Arrow->SetRenderTransformPivot(FVector2D(0.5, 0.5));
	UOverlaySlot* ArrowSlot = Dial->AddChildToOverlay(MakeBox(Arrow, 112.f, 112.f));
	ArrowSlot->SetHorizontalAlignment(HAlign_Center);
	ArrowSlot->SetVerticalAlignment(VAlign_Center);

	UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>();
	AddV(Column, Dial, FMargin(0.f), HAlign_Center);
	AddV(Column, MakeText(TEXT("Akıntı"), 14, TextDim(), true), FMargin(0.f, 2.f, 0.f, 0.f), HAlign_Center);
	ValueText = MakeText(TEXT(""), 22, TextMain(), true);
	AddV(Column, ValueText, FMargin(0.f), HAlign_Center);

	return MakePanel(Column, FMargin(12.f, 10.f), PanelFill(), Brass());
}

void URaftCurrentIndicator::SetTargets(EState NewState, float CurrentBearing, float NewViewBearing, float MetersPerSecond)
{
	EnsureBuilt();
	ViewBearing = NewViewBearing;

	// Sakin ya da bataryasız iken ok son yönünde durur, rastgele titremez.
	if (NewState == EState::Flowing)
	{
		TargetBearing = CurrentBearing;
	}

	const int32 Tenths = FMath::RoundToInt(MetersPerSecond * 10.f);
	if (bHasState && NewState == State && (NewState != EState::Flowing || Tenths == ShownTenths))
	{
		return;
	}
	bHasState = true;
	State = NewState;
	ShownTenths = Tenths;

	switch (State)
	{
	case EState::Flowing:
		ValueText->SetText(FText::FromString(FString::Printf(TEXT("%.1f m/s"), Tenths / 10.f)));
		ValueText->SetColorAndOpacity(FSlateColor(Active()));
		Arrow->SetRenderOpacity(1.f);
		break;
	case EState::Calm:
		ValueText->SetText(FText::FromString(TEXT("Sakin")));
		ValueText->SetColorAndOpacity(FSlateColor(TextDim()));
		Arrow->SetRenderOpacity(0.25f);
		break;
	default:
		ValueText->SetText(FText::FromString(TEXT("Batarya yok")));
		ValueText->SetColorAndOpacity(FSlateColor(LossText()));
		Arrow->SetRenderOpacity(0.f);
		break;
	}
}

void URaftCurrentIndicator::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (!Arrow || !ViewHolder)
	{
		return;
	}

	// En kısa yoldan döner: 359 derece ile 0 derece arasında geri sarmaz.
	ArrowBearing = FRotator::ClampAxis(ArrowBearing + FMath::FindDeltaAngleDegrees(ArrowBearing, TargetBearing) * (1.f - FMath::Exp(-7.f * InDeltaTime)));
	if (FMath::Abs(FMath::FindDeltaAngleDegrees(ShownArrow, ArrowBearing)) > 0.05f)
	{
		ShownArrow = ArrowBearing;
		Arrow->SetRenderTransformAngle(ArrowBearing);
	}
	if (FMath::Abs(FMath::FindDeltaAngleDegrees(ShownView, ViewBearing)) > 0.05f)
	{
		ShownView = ViewBearing;
		ViewHolder->SetRenderTransformAngle(ViewBearing);
	}
}

// --- Ekipman paneli ---

void URaftEquipmentPanel::BuildRow(FRow& Row, EKind Kind, const FString& Label)
{
	UHorizontalBox* Line = WidgetTree->ConstructWidget<UHorizontalBox>();

	Row.Icon = MakeImage(LoadIcon(Kind), FLinearColor::White);
	AddH(Line, MakeBox(Row.Icon, 38.f, 38.f), FMargin(0.f, 0.f, 10.f, 0.f));

	UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>();

	UHorizontalBox* Top = WidgetTree->ConstructWidget<UHorizontalBox>();
	Row.Label = MakeText(Label, 16, TextMain(), true);
	AddH(Top, Row.Label, FMargin(0.f), VAlign_Center, true);
	Row.Key = MakeText(TEXT(""), 15, TextMain(), true);
	UBorder* Chip = MakePanel(Row.Key, FMargin(8.f, 1.f), Hex(TEXT("0C171B"), 0.9f), Brass(), 4.f);
	Row.KeyChip = Chip;
	AddH(Top, Chip, FMargin(0.f));
	AddV(Column, Top, FMargin(0.f));

	// Çubuk: iz, orta çizgi, dolgu. Dolgunun konumu ve boyu her güncellemede yazılır.
	UCanvasPanel* BarCanvas = WidgetTree->ConstructWidget<UCanvasPanel>();
	UImage* Track = MakeRect(Hex(TEXT("0C171B"), 0.9f));
	UCanvasPanelSlot* TrackSlot = BarCanvas->AddChildToCanvas(Track);
	TrackSlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
	TrackSlot->SetOffsets(FMargin(0.f));
	Row.Fill = MakeRect(Active());
	UCanvasPanelSlot* FillSlot = BarCanvas->AddChildToCanvas(Row.Fill);
	FillSlot->SetAnchors(FAnchors(0.f, 0.f, 0.f, 1.f));
	FillSlot->SetOffsets(FMargin(0.f, 0.f, 0.f, 0.f));
	UImage* Center = MakeRect(TextMain());
	UCanvasPanelSlot* CenterSlot = BarCanvas->AddChildToCanvas(Center);
	CenterSlot->SetAnchors(FAnchors(0.5f, 0.f, 0.5f, 1.f));
	CenterSlot->SetAlignment(FVector2D(0.5, 0.0));
	CenterSlot->SetOffsets(FMargin(0.f, 0.f, 2.f, 0.f));
	Row.FillSlotOwner = Center;	// Orta çizgi yalnız merkezli çubukta görünür.
	Row.Bar = MakeBox(BarCanvas, 224.f, 9.f);
	AddV(Column, Row.Bar, FMargin(0.f, 4.f, 0.f, 3.f));

	Row.Value = MakeText(TEXT(""), 16, TextDim());
	AddV(Column, Row.Value, FMargin(0.f));

	AddH(Line, Column, FMargin(0.f), VAlign_Center, true);
	Row.Container = MakeBox(Line, 292.f, 0.f);
}

UWidget* URaftEquipmentPanel::BuildContent()
{
	UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>();

	Header = MakeText(TEXT(""), 14, TextDim(), true);
	AddV(Column, Header, FMargin(0.f, 0.f, 0.f, 8.f));

	BuildRow(Rows[0], EKind::Motor, TEXT("Gaz"));
	BuildRow(Rows[1], EKind::Rudder, TEXT("Dümen"));
	BuildRow(Rows[2], EKind::Brake, TEXT("Fren"));
	for (FRow& Row : Rows)
	{
		AddV(Column, Row.Container, FMargin(0.f, 0.f, 0.f, 8.f));
	}

	SpeedText = MakeText(TEXT(""), 16, TextMain(), true);
	AddV(Column, SpeedText, FMargin(0.f, 2.f, 0.f, 0.f));

	UBorder* Panel = MakePanel(Column, FMargin(14.f, 12.f), PanelFill(), Brass());
	SetRenderOpacity(0.f);
	SetVisibility(ESlateVisibility::Collapsed);
	return Panel;
}

void URaftEquipmentPanel::SetControlled(const FString& ModuleName)
{
	EnsureBuilt();
	if (ModuleName != ShownName)
	{
		ShownName = ModuleName;
		Header->SetText(FText::FromString(ModuleName.ToUpper()));
	}
}

void URaftEquipmentPanel::SetSpeed(const FString& Text)
{
	EnsureBuilt();
	if (Text != ShownSpeed)
	{
		ShownSpeed = Text;
		SpeedText->SetText(FText::FromString(Text));
	}
}

void URaftEquipmentPanel::SetRow(EKind Kind, const FRowData& Data)
{
	EnsureBuilt();
	if (Kind == EKind::Battery)
	{
		return;
	}
	ApplyRow(Rows[static_cast<int32>(Kind)], Data);	// Motor, Dümen, Fren sırası EKind ile aynı.
}

void URaftEquipmentPanel::ApplyRow(FRow& Row, const FRowData& Data)
{
	if (Row.bHasShown && Row.Shown.bPresent == Data.bPresent && Row.Shown.bShowKey == Data.bShowKey && Row.Shown.Key == Data.Key
		&& Row.Shown.Value == Data.Value && Row.Shown.bHot == Data.bHot && Row.Shown.bCentered == Data.bCentered
		&& FMath::IsNearlyEqual(Row.Shown.Fill, Data.Fill, 0.004f))
	{
		return;
	}
	Row.bHasShown = true;
	Row.Shown = Data;

	Row.Icon->SetColorAndOpacity(FLinearColor(1.f, 1.f, 1.f, Data.bPresent ? 1.f : 0.35f));
	Row.Bar->SetVisibility(Data.bPresent ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);

	// Kayıp modülün komutları gizlenir; kayıp olduğu yazıda kalır.
	Row.KeyChip->SetVisibility(Data.bPresent && Data.bShowKey ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	Row.Key->SetText(FText::FromString(Data.Key));

	Row.Value->SetText(FText::FromString(Data.bPresent ? Data.Value : FString(TEXT("Yok"))));
	Row.Value->SetColorAndOpacity(FSlateColor(!Data.bPresent ? LossText() : Data.bHot ? Warn() : TextDim()));

	Row.FillSlotOwner->SetVisibility(Data.bCentered ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	Row.Fill->SetColorAndOpacity(Data.bHot ? Warn() : Active());

	constexpr float Width = 224.f;
	float Left = 0.f;
	float Span = 0.f;
	if (Data.bCentered)
	{
		const float Half = Width * 0.5f;
		Span = FMath::Abs(Data.Fill) * Half;
		Left = Data.Fill >= 0.f ? Half : Half - Span;
	}
	else
	{
		Span = FMath::Clamp(Data.Fill, 0.f, 1.f) * Width;
	}
	if (UCanvasPanelSlot* LayoutSlot = Cast<UCanvasPanelSlot>(Row.Fill->Slot))
	{
		LayoutSlot->SetOffsets(FMargin(Left, 0.f, Span, 0.f));
	}
}

void URaftEquipmentPanel::SetShown(bool bNewShown)
{
	EnsureBuilt();
	bShown = bNewShown;
	if (bShown && GetVisibility() == ESlateVisibility::Collapsed)
	{
		SetVisibility(ESlateVisibility::Visible);
	}
}

void URaftEquipmentPanel::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	const float Target = bShown ? 1.f : 0.f;
	if (Opacity == Target)
	{
		return;
	}
	Opacity = FMath::FInterpConstantTo(Opacity, Target, InDeltaTime, 5.f);
	SetRenderOpacity(Opacity);
	if (Opacity <= 0.f)
	{
		SetVisibility(ESlateVisibility::Collapsed);
	}
}

// --- Etkileşim ipucu ---

UWidget* URaftInteractionPrompt::BuildContent()
{
	UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>();
	ResultText = MakeText(TEXT(""), 17, TextDim());
	AddV(Column, ResultText, FMargin(0.f, 0.f, 0.f, 6.f), HAlign_Center);
	Entries = WidgetTree->ConstructWidget<UHorizontalBox>();
	AddV(Column, Entries, FMargin(0.f), HAlign_Center);

	Frame = MakePanel(Column, FMargin(18.f, 10.f), PanelFill(), Brass());
	Frame->SetVisibility(ESlateVisibility::Collapsed);
	return Frame;
}

void URaftInteractionPrompt::SetInfo(const FRaftPromptInfo& Info)
{
	EnsureBuilt();

	FString Signature;
	for (const FRaftPromptEntry& Entry : Info.Entries)
	{
		Signature += Entry.Key + TEXT("|") + Entry.Action + TEXT(";");
	}
	Signature += TEXT("#") + Info.Result + (Info.bWarning ? TEXT("!") : TEXT("."));
	if (Signature == ShownSignature)
	{
		return;
	}
	ShownSignature = Signature;

	Entries->ClearChildren();
	for (const FRaftPromptEntry& Entry : Info.Entries)
	{
		UBorder* Chip = MakePanel(MakeText(Entry.Key, 18, TextMain(), true), FMargin(9.f, 2.f), Hex(TEXT("0C171B"), 0.95f), Brass(), 4.f);
		AddH(Entries, Chip, FMargin(0.f, 0.f, 8.f, 0.f));
		AddH(Entries, MakeText(Entry.Action, 19, TextMain()), FMargin(0.f, 0.f, 26.f, 0.f));
	}

	const bool bHasResult = !Info.Result.IsEmpty();
	ResultText->SetText(FText::FromString(Info.Result));
	ResultText->SetColorAndOpacity(FSlateColor(Info.bWarning ? Warn() : TextDim()));
	ResultText->SetVisibility(bHasResult ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	Entries->SetVisibility(Info.Entries.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
	Frame->SetVisibility(bHasResult || !Info.Entries.IsEmpty() ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
}

// --- Hedef ---

UWidget* URaftObjective::BuildContent()
{
	UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>();
	AddV(Column, MakeText(TEXT("HEDEF"), 12, TextDim(), true), FMargin(0.f, 0.f, 0.f, 2.f), HAlign_Center);
	TitleText = MakeText(TEXT(""), 24, TextMain(), true);
	AddV(Column, TitleText, FMargin(0.f), HAlign_Center);
	DetailText = MakeText(TEXT(""), 15, TextDim());
	AddV(Column, DetailText, FMargin(0.f, 4.f, 0.f, 0.f), HAlign_Center);
	ConsequenceText = MakeText(TEXT(""), 15, Warn());
	AddV(Column, ConsequenceText, FMargin(0.f, 3.f, 0.f, 0.f), HAlign_Center);

	Frame = MakePanel(Column, FMargin(24.f, 10.f), PanelFill(), Brass());
	Frame->SetVisibility(ESlateVisibility::Collapsed);

	UBorder* Badge = MakePanel(MakeText(TEXT("FREN ÇEKİLİ"), 17, Warn(), true), FMargin(14.f, 3.f), PanelFill(), Warn(), 5.f, 2.f);
	Badge->SetVisibility(ESlateVisibility::Collapsed);
	BrakeBadge = Badge;

	UVerticalBox* Outer = WidgetTree->ConstructWidget<UVerticalBox>();
	AddV(Outer, MakeBox(Frame, 0.f, 0.f), FMargin(0.f), HAlign_Center);
	AddV(Outer, Badge, FMargin(0.f, 8.f, 0.f, 0.f), HAlign_Center);
	return Outer;
}

void URaftObjective::SetObjective(const FString& Title, const FString& Detail, const FString& Consequence)
{
	EnsureBuilt();
	if (Title == ShownTitle && Detail == ShownDetail && Consequence == ShownConsequence)
	{
		return;
	}
	if (Title != ShownTitle)
	{
		Fade = 0.f;	// Yeni hedef yumuşakça belirir.
	}
	ShownTitle = Title;
	ShownDetail = Detail;
	ShownConsequence = Consequence;

	TitleText->SetText(FText::FromString(Title));
	DetailText->SetText(FText::FromString(Detail));
	DetailText->SetVisibility(Detail.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
	ConsequenceText->SetText(FText::FromString(Consequence));
	ConsequenceText->SetVisibility(Consequence.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
	Frame->SetVisibility(Title.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
}

void URaftObjective::SetBrakeEngaged(bool bEngaged)
{
	EnsureBuilt();
	if (bEngaged != bBrake)
	{
		bBrake = bEngaged;
		BrakeBadge->SetVisibility(bEngaged ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	}
}

void URaftObjective::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (Frame && Fade < 1.f)
	{
		Fade = FMath::Min(Fade + InDeltaTime / 0.25f, 1.f);
		Frame->SetRenderOpacity(FMath::SmoothStep(0.f, 1.f, Fade));
	}
}

// --- Bildirim kuyruğu ---

UWidget* URaftNotificationQueue::BuildContent()
{
	UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>();
	Bar = MakeRect(Active());
	AddH(Row, MakeBox(Bar, 4.f, 0.f), FMargin(0.f), VAlign_Fill);
	Message = MakeText(TEXT(""), 19, TextMain(), true);
	AddH(Row, Message, FMargin(14.f, 8.f, 18.f, 8.f));

	Frame = MakePanel(Row, FMargin(0.f), PanelFill(), Brass());
	Frame->SetVisibility(ESlateVisibility::Collapsed);
	return Frame;
}

void URaftNotificationQueue::Push(const FNote& Note)
{
	EnsureBuilt();
	if (Note.Text.IsEmpty() || (bShowing && Current.Text == Note.Text))
	{
		return;
	}
	for (const FNote& Waiting : Pending)
	{
		if (Waiting.Text == Note.Text)
		{
			return;
		}
	}
	Pending.Add(Note);
	if (!bShowing)
	{
		ShowNext();
	}
}

void URaftNotificationQueue::Clear()
{
	EnsureBuilt();
	Pending.Reset();
	bShowing = false;
	Frame->SetVisibility(ESlateVisibility::Collapsed);
}

void URaftNotificationQueue::ShowNext()
{
	if (Pending.IsEmpty())
	{
		bShowing = false;
		Frame->SetVisibility(ESlateVisibility::Collapsed);
		return;
	}

	// Önce en önemli olan; aynı önemde önce gelen.
	int32 Best = 0;
	for (int32 Index = 1; Index < Pending.Num(); ++Index)
	{
		if (Pending[Index].Priority < Pending[Best].Priority)
		{
			Best = Index;
		}
	}
	Current = Pending[Best];
	Pending.RemoveAt(Best);

	bShowing = true;
	Age = 0.f;
	Duration = 3.f + FMath::Max(0, Current.Text.Len() - 48) * 0.04f;
	Message->SetText(FText::FromString(Current.Text));
	Bar->SetColorAndOpacity(Current.Color);
	Frame->SetRenderOpacity(0.f);
	Frame->SetVisibility(ESlateVisibility::Visible);
}

void URaftNotificationQueue::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (!bShowing)
	{
		return;
	}

	Age += InDeltaTime;
	constexpr float FadeTime = 0.2f;
	Frame->SetRenderOpacity(FMath::Clamp(FMath::Min(Age, Duration - Age) / FadeTime, 0.f, 1.f));
	if (Age >= Duration)
	{
		ShowNext();
	}
}

// --- Hedef işaretleri ---

void URaftGuideMarkers::BuildMarker(FMarker& Marker)
{
	UImage* Icon = MakeImage(nullptr, FLinearColor::White);
	Marker.Icon = Icon;
	Marker.Frame = MakePanel(MakeBox(Icon, 58.f, 58.f), FMargin(8.f), Hex(TEXT("14252C"), 0.45f), GuideColor(), 8.f, 2.f);

	UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>();
	AddV(Column, MakeBox(Marker.Frame, 76.f, 76.f), FMargin(0.f), HAlign_Center);
	Marker.Label = MakeText(TEXT(""), 15, GuideColor(), true);
	AddV(Column, Marker.Label, FMargin(0.f, 3.f, 0.f, 0.f), HAlign_Center);
	Marker.Root = Column;
	Marker.Root->SetVisibility(ESlateVisibility::Collapsed);

	Marker.Edge = MakeImage(LoadArrow(), GuideColor());
	Marker.Edge->SetRenderTransformPivot(FVector2D(0.5, 0.5));
	Marker.Edge->SetVisibility(ESlateVisibility::Collapsed);

	UCanvasPanelSlot* RootSlot = Canvas->AddChildToCanvas(Marker.Root);
	RootSlot->SetAnchors(FAnchors(0.f, 0.f));
	RootSlot->SetAlignment(FVector2D(0.5, 0.5));
	RootSlot->SetAutoSize(true);
	UCanvasPanelSlot* EdgeSlot = Canvas->AddChildToCanvas(MakeBox(Marker.Edge, 46.f, 46.f));
	EdgeSlot->SetAnchors(FAnchors(0.f, 0.f));
	EdgeSlot->SetAlignment(FVector2D(0.5, 0.5));
	EdgeSlot->SetAutoSize(true);
	Keepers.Add(Marker.Edge->GetParent());
}

UWidget* URaftGuideMarkers::BuildContent()
{
	Canvas = WidgetTree->ConstructWidget<UCanvasPanel>();
	for (FMarker& Marker : Markers)
	{
		BuildMarker(Marker);
	}
	return Canvas;
}

void URaftGuideMarkers::Update(APlayerController& Controller, const FGuideSpot& Module, const FGuideSpot& Socket, float DeltaSeconds)
{
	EnsureBuilt();
	UpdateMarker(Markers[0], Controller, Module, DeltaSeconds);
	UpdateMarker(Markers[1], Controller, Socket, DeltaSeconds);
}

void URaftGuideMarkers::UpdateMarker(FMarker& Marker, APlayerController& Controller, const FGuideSpot& Spot, float DeltaSeconds)
{
	USizeBox* EdgeBox = Cast<USizeBox>(Marker.Edge->GetParent());
	const float TargetAlpha = Spot.bValid ? 1.f : 0.f;
	Marker.Alpha = FMath::FInterpConstantTo(Marker.Alpha, TargetAlpha, DeltaSeconds, 4.f);
	if (Marker.Alpha <= 0.f)
	{
		Marker.Root->SetVisibility(ESlateVisibility::Collapsed);
		EdgeBox->SetVisibility(ESlateVisibility::Collapsed);
		return;
	}

	if (!Marker.bHasKind || Marker.ShownKind != Spot.Kind)
	{
		Marker.bHasKind = true;
		Marker.ShownKind = Spot.Kind;
		if (UTexture2D* Texture = LoadIcon(Spot.Kind))
		{
			Marker.Icon->SetBrushFromTexture(Texture);
		}
	}

	int32 ViewX = 0;
	int32 ViewY = 0;
	Controller.GetViewportSize(ViewX, ViewY);
	const float Scale = FMath::Max(UWidgetLayoutLibrary::GetViewportScale(this), 0.01f);
	const FVector2D Viewport(ViewX, ViewY);

	FVector2D Screen = FVector2D::ZeroVector;
	const bool bProjected = Controller.ProjectWorldLocationToScreen(Spot.Location, Screen, true);
	constexpr double Margin = 70.0;
	const bool bOnScreen = bProjected && Screen.X > Margin && Screen.Y > Margin && Screen.X < Viewport.X - Margin && Screen.Y < Viewport.Y - Margin;

	// Duvar arkasında kalan hedefin çerçevesi sönükleşir. Pahalı olmasın diye saniyede on kez bakılır.
	const FVector CameraLocation = Controller.PlayerCameraManager ? Controller.PlayerCameraManager->GetCameraLocation() : FVector::ZeroVector;
	const double Now = Controller.GetWorld()->GetTimeSeconds();
	if (Now - Marker.LastTrace > 0.1)
	{
		Marker.LastTrace = Now;
		FHitResult Hit;
		const bool bHit = Controller.GetWorld()->LineTraceSingleByChannel(Hit, CameraLocation, Spot.Location, ECC_Visibility);
		const AActor* Blocker = bHit ? Hit.GetActor() : nullptr;
		const bool bOwn = !Blocker || Blocker->IsA<ARaftModule>() || Blocker->IsA<ARaftSocket>() || Blocker->IsA<AOceanDriftPlank>() || Blocker->IsA<ARaftCharacter>();
		Marker.bOccluded = bHit && !bOwn && Hit.Distance < FVector::Dist(CameraLocation, Spot.Location) - 40.0;
	}

	const float Pulse = 0.82f + 0.18f * FMath::Sin(Now * 2.4);
	if (bOnScreen)
	{
		const float Visible = Marker.Alpha * (Marker.bOccluded ? 0.3f : 1.f) * Pulse;
		Marker.Root->SetRenderOpacity(Visible);
		Marker.Root->SetVisibility(ESlateVisibility::Visible);
		EdgeBox->SetVisibility(ESlateVisibility::Collapsed);
		if (UCanvasPanelSlot* LayoutSlot = Cast<UCanvasPanelSlot>(Marker.Root->Slot))
		{
			LayoutSlot->SetPosition(Screen / Scale + FVector2D(0.0, -60.0));
		}
		const int32 Meters = FMath::RoundToInt(FVector::Dist(CameraLocation, Spot.Location) / 100.f);
		Marker.Label->SetText(FText::FromString(FString::Printf(TEXT("%s  %d m"), *Spot.Label, Meters)));
		return;
	}

	// Ekran dışı: hedefin kameraya göre yönünü kenarda küçük bir okla göster.
	Marker.Root->SetVisibility(ESlateVisibility::Collapsed);
	const FRotator View = Controller.PlayerCameraManager ? Controller.PlayerCameraManager->GetCameraRotation() : FRotator::ZeroRotator;
	const FVector Local = View.UnrotateVector(Spot.Location - CameraLocation);
	FVector2D Direction(Local.Y, -Local.Z);
	if (Direction.SizeSquared() < 1.0)
	{
		Direction = FVector2D(0.0, 1.0);
	}
	Direction.Normalize();
	const FVector2D Half = Viewport * 0.5;
	const double Reach = FMath::Min(Half.X - Margin, Half.Y - Margin);
	const double Along = FMath::Min(FMath::Abs(Direction.X) > KINDA_SMALL_NUMBER ? (Half.X - Margin) / FMath::Abs(Direction.X) : Reach * 10.0,
		FMath::Abs(Direction.Y) > KINDA_SMALL_NUMBER ? (Half.Y - Margin) / FMath::Abs(Direction.Y) : Reach * 10.0);
	const FVector2D EdgePosition = Half + Direction * Along;

	EdgeBox->SetVisibility(ESlateVisibility::Visible);
	EdgeBox->SetRenderOpacity(Marker.Alpha * Pulse);
	Marker.Edge->SetRenderTransformAngle(FMath::RadiansToDegrees(FMath::Atan2(Direction.X, -Direction.Y)));
	if (UCanvasPanelSlot* LayoutSlot = Cast<UCanvasPanelSlot>(EdgeBox->Slot))
	{
		LayoutSlot->SetPosition(EdgePosition / Scale);
	}
}

// --- Kök ---

UWidget* URaftHudRoot::BuildContent()
{
	SetVisibility(ESlateVisibility::HitTestInvisible);

	UOverlay* Layers = WidgetTree->ConstructWidget<UOverlay>();

	Markers = WidgetTree->ConstructWidget<URaftGuideMarkers>();
	if (UOverlaySlot* MarkersSlot = Layers->AddChildToOverlay(Markers))
	{
		MarkersSlot->SetHorizontalAlignment(HAlign_Fill);
		MarkersSlot->SetVerticalAlignment(VAlign_Fill);
	}

	USafeZone* Safe = WidgetTree->ConstructWidget<USafeZone>();
	if (UOverlaySlot* SafeSlot = Layers->AddChildToOverlay(Safe))
	{
		SafeSlot->SetHorizontalAlignment(HAlign_Fill);
		SafeSlot->SetVerticalAlignment(VAlign_Fill);
	}

	UCanvasPanel* Canvas = WidgetTree->ConstructWidget<UCanvasPanel>();
	if (USafeZoneSlot* CanvasSlot = Cast<USafeZoneSlot>(Safe->AddChild(Canvas)))
	{
		CanvasSlot->SetHorizontalAlignment(HAlign_Fill);
		CanvasSlot->SetVerticalAlignment(VAlign_Fill);
	}

	ModuleStatus = WidgetTree->ConstructWidget<URaftModuleStatus>();
	Place(Canvas, ModuleStatus, FVector2D(0.0, 0.0), FVector2D(28.0, 28.0));

	Objective = WidgetTree->ConstructWidget<URaftObjective>();
	Place(Canvas, Objective, FVector2D(0.5, 0.0), FVector2D(0.0, 24.0));

	UVerticalBox* LeftColumn = WidgetTree->ConstructWidget<UVerticalBox>();
	Current = WidgetTree->ConstructWidget<URaftCurrentIndicator>();
	AddV(LeftColumn, Current, FMargin(0.f));
	RestartHint = MakeText(TEXT(""), 14, TextDim());
	AddV(LeftColumn, RestartHint, FMargin(2.f, 6.f, 0.f, 0.f));
	Place(Canvas, LeftColumn, FVector2D(0.0, 1.0), FVector2D(28.0, -28.0));

	Equipment = WidgetTree->ConstructWidget<URaftEquipmentPanel>();
	Place(Canvas, Equipment, FVector2D(1.0, 1.0), FVector2D(-28.0, -28.0));

	UVerticalBox* Bottom = WidgetTree->ConstructWidget<UVerticalBox>();
	Notifications = WidgetTree->ConstructWidget<URaftNotificationQueue>();
	AddV(Bottom, Notifications, FMargin(0.f, 0.f, 0.f, 10.f), HAlign_Center);
	Prompt = WidgetTree->ConstructWidget<URaftInteractionPrompt>();
	AddV(Bottom, Prompt, FMargin(0.f), HAlign_Center);
	Place(Canvas, Bottom, FVector2D(0.5, 1.0), FVector2D(0.0, -30.0));

	return Layers;
}

void URaftHudRoot::NativeDestruct()
{
	if (Guide)
	{
		Guide->Destroy();
		Guide = nullptr;
	}
	Super::NativeDestruct();
}

void URaftHudRoot::ScanModules()
{
	const double Now = GetWorld()->GetTimeSeconds();
	if (Now - LastScan < 0.5)
	{
		return;
	}
	LastScan = Now;
	Modules.Reset();
	for (TActorIterator<ARaftModule> It(GetWorld()); It; ++It)
	{
		Modules.Add(*It);
	}
}

void URaftHudRoot::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	ARaftCharacter* Player = Cast<ARaftCharacter>(GetOwningPlayerPawn());
	const AOceanDriftPlank* Raft = Player ? Player->GetRaft() : nullptr;
	if (!Player || !Raft || !GetWorld())
	{
		return;
	}

	ScanModules();
	Update(*Player, *Raft, InDeltaTime);
	UpdateGuide(*Player, *Raft, InDeltaTime);
}

void URaftHudRoot::QueueTransitions(const ARaftCharacter& Player, const AOceanDriftPlank& Raft)
{
	for (const TWeakObjectPtr<ARaftModule>& Weak : Modules)
	{
		const ARaftModule* Module = Weak.Get();
		if (!Module)
		{
			continue;
		}
		const EPlace New = PlaceOf(*Module, Player, Raft);
		const EPlace* Old = LastPlaces.Find(Weak);
		if (Old && *Old != New)
		{
			const FString Name = Module->GetModuleName();
			const FString Ability = Module->GetAbilityName();
			if (New == EPlace::Given)
			{
				Notifications->Push({ FString::Printf(TEXT("%s kapıya verildi: bölüm sonunda sala döner"), *Name), Warn(), EPriority::Critical });
			}
			else if (*Old == EPlace::OnRaft)
			{
				Notifications->Push({ Ability.IsEmpty() ? FString::Printf(TEXT("%s söküldü"), *Name) : FString::Printf(TEXT("%s söküldü: %s devre dışı"), *Name, *Ability),
					Warn(), Ability.IsEmpty() ? EPriority::Info : EPriority::Critical });
			}
			else if (New == EPlace::OnRaft && *Old == EPlace::Given)
			{
				Notifications->Push({ FString::Printf(TEXT("%s sala geri döndü"), *Name), Active(), EPriority::Info });
			}
			else if (New == EPlace::OnRaft)
			{
				Notifications->Push({ Ability.IsEmpty() ? FString::Printf(TEXT("%s takıldı"), *Name) : FString::Printf(TEXT("%s takıldı: %s geri geldi"), *Name, *Ability),
					Active(), EPriority::Info });
			}
		}
		LastPlaces.Add(Weak, New);
	}
}

void URaftHudRoot::Update(ARaftCharacter& Player, const AOceanDriftPlank& Raft, float DeltaSeconds)
{
	UWorld* World = GetWorld();
	const URaftCheckpoint* Checkpoint = World->GetSubsystem<URaftCheckpoint>();

	// Kayıt noktasına dönüşte her şey bir anda değişir: eski bildirimleri at, durumu yeni hâle göre kaydet.
	if (Checkpoint && Checkpoint->GetRestoreCount() != SeenRestoreCount)
	{
		const bool bFirst = SeenRestoreCount < 0;
		SeenRestoreCount = Checkpoint->GetRestoreCount();
		SeenCaptureCount = Checkpoint->GetCaptureCount();
		SeenNoticeSerial = Player.GetNoticeSerial();
		LastPlaces.Reset();
		Notifications->Clear();
		if (!bFirst)
		{
			Notifications->Push({ TEXT("Kayıt noktasına dönüldü"), Active(), EPriority::Objective });
		}
	}

	if (!bHintReady)
	{
		bHintReady = true;
		RestartHint->SetText(FText::FromString(FString::Printf(TEXT("%s (basılı tut)  Kayıt noktasına dön"), *Player.GetRestartKey().GetDisplayName().ToString())));
	}

	// Bildirimler: önce kayıp ve işlem hataları, sonra kayıt ve hedef.
	if (Player.GetNoticeSerial() != SeenNoticeSerial)
	{
		SeenNoticeSerial = Player.GetNoticeSerial();
		Notifications->Push({ Player.GetNotice(), Loss(), EPriority::Error });
	}
	if (Checkpoint && Checkpoint->GetCaptureCount() != SeenCaptureCount)
	{
		SeenCaptureCount = Checkpoint->GetCaptureCount();
		Notifications->Push({ TEXT("Kayıt noktası kaydedildi"), Active(), EPriority::Objective });
	}
	QueueTransitions(Player, Raft);

	// Modül kartları.
	const ARaftModule* Controls = Player.GetControls();
	for (EKind Kind : { EKind::Motor, EKind::Rudder, EKind::Brake, EKind::Battery })
	{
		const ARaftModule* Module = FindOfKind(Modules, KindClass(Kind));
		FCardData Data;
		if (Module)
		{
			Data.Place = PlaceOf(*Module, Player, Raft);
			if (Data.Place == EPlace::OnRaft)
			{
				Data.bActive = Controls == Module;
				if (const ARaftBrake* Brake = Cast<ARaftBrake>(Module); Brake && Brake->GetBrake() > 0.02f)
				{
					Data.bActive = true;
					Data.Detail = TEXT("Çekili");
				}
			}
		}
		ModuleStatus->SetData(Kind, Data);
	}

	// Akıntı. Gösterge elektriklidir: batarya yoksa değer gösterilmez.
	{
		APlayerCameraManager* CameraManager = GetOwningPlayer() ? GetOwningPlayer()->PlayerCameraManager.Get() : nullptr;
		const float ViewYaw = CameraManager ? CameraManager->GetCameraRotation().Yaw : 0.f;
		const FVector Flow = Raft.GetDriftVelocity();
		const float Speed = Flow.Size2D() / 100.f;
		bCurrentCalm = bCurrentCalm ? Speed < 0.08f : Speed < 0.04f;

		URaftCurrentIndicator::EState State = URaftCurrentIndicator::EState::Flowing;
		if (!Raft.FindModule<ARaftBattery>())
		{
			State = URaftCurrentIndicator::EState::NoBattery;
		}
		else if (bCurrentCalm)
		{
			State = URaftCurrentIndicator::EState::Calm;
		}
		Current->SetTargets(State, Flow.Rotation().Yaw, ViewYaw, Speed);
	}

	// Kumanda paneli yalnız dümenin ya da motorun başındayken.
	const bool bAtControls = Player.IsAtControls();
	if (bAtControls)
	{
		Equipment->SetControlled(Controls ? FString(Controls->GetModuleName()) + TEXT(" başında") : FString());

		URaftEquipmentPanel::FRowData MotorRow;
		if (const ARaftMotor* Motor = Raft.FindModule<ARaftMotor>())
		{
			MotorRow.bPresent = true;
			MotorRow.bShowKey = true;
			MotorRow.Key = Raft.GetThrottleKeys();
			MotorRow.Fill = Motor->GetThrottle();
			MotorRow.Value = SignedPercent(Motor->GetThrottle(), TEXT("İleri"), TEXT("Geri"), TEXT("Boşta"));
		}
		Equipment->SetRow(EKind::Motor, MotorRow);

		URaftEquipmentPanel::FRowData RudderRow;
		if (const ARaftRudder* Rudder = Raft.FindModule<ARaftRudder>())
		{
			const int32 Degrees = FMath::RoundToInt(FMath::Abs(Rudder->GetSteerAngle()));
			RudderRow.bPresent = true;
			RudderRow.bShowKey = Controls && Controls->IsA<ARaftRudder>();	// Dümen tuşları yalnız dümenin başında çalışır.
			RudderRow.Key = Raft.GetSteerKeys();
			RudderRow.Fill = Rudder->GetSteerAngle() / ARaftRudder::MaxSteerAngle;
			RudderRow.Value = Degrees == 0 ? FString(TEXT("Ortada")) : FString::Printf(TEXT("%s %d°"), Rudder->GetSteerAngle() > 0.f ? TEXT("Sancak") : TEXT("İskele"), Degrees);
		}
		Equipment->SetRow(EKind::Rudder, RudderRow);

		URaftEquipmentPanel::FRowData BrakeRow;
		if (const ARaftBrake* Brake = Raft.FindModule<ARaftBrake>())
		{
			BrakeRow.bPresent = true;
			BrakeRow.bShowKey = true;
			BrakeRow.Key = Player.GetBrakeKey().GetDisplayName().ToString();
			BrakeRow.bCentered = false;
			BrakeRow.Fill = Brake->GetBrake();
			BrakeRow.bHot = Brake->GetBrake() > 0.02f;
			BrakeRow.Value = BrakeRow.bHot ? FString::Printf(TEXT("Çekili %%%d"), FMath::RoundToInt(Brake->GetBrake() * 100.f)) : FString(TEXT("Serbest"));
		}
		Equipment->SetRow(EKind::Brake, BrakeRow);

		// Sal hızı akıntıdan ayrı bir ölçümdür: salın zemine göre hızı.
		Equipment->SetSpeed(FString::Printf(TEXT("Sal hızı  %.1f m/s"), Raft.GetVelocity().Size2D() / 100.f));
	}
	Equipment->SetShown(bAtControls);

	// Fren çekili unutulursa motor bozulmuş gibi gelir: rozet her zaman görünür.
	const ARaftBrake* Brake = Raft.FindModule<ARaftBrake>();
	Objective->SetBrakeEngaged(Brake && Brake->GetBrake() > 0.f);

	// Etkileşim ipucu, aramalar pahalı olduğundan saniyede yirmi kez.
	const double Now = World->GetTimeSeconds();
	if (Now - LastPromptTime > 0.05 || Now < LastPromptTime)
	{
		LastPromptTime = Now;
		Prompt->SetInfo(Player.GetPromptInfo());
	}

	// Hedef.
	FString Title;
	FString Detail;
	FString Consequence;
	if (const ARaftGate* Gate = ARaftGate::FindActive(*World))
	{
		const ARaftSocket* GateSocket = Gate->GetSocket();
		if (Gate->GetPhase(Player) == ERaftGatePhase::Give && GateSocket)
		{
			UClass* Wanted = GateSocket->GetAcceptedModule().Get();
			EKind WantedKind = EKind::Rudder;
			const FString Acc = KindFromClass(Wanted, WantedKind) ? FString(KindAccusative(WantedKind)) : FString(TEXT("Modülü"));
			const ARaftModule* Instance = Wanted ? FindOfKind(Modules, Wanted) : nullptr;
			const FString Ability = Instance ? Instance->GetAbilityName() : FString();

			if (!GateSocket->Accepts(Player.GetCarriedModule()))
			{
				Title = Acc + (Instance && Instance->IsInstalled() ? TEXT(" sök.") : TEXT(" al."));
				Detail = Gate->GetObjective(Player);
			}
			else
			{
				const bool bAtSocket = Player.GetSocketInReach() == GateSocket;
				Title = !bAtSocket ? Acc + TEXT(" işaretli yuvaya taşı.") : Player.IsGivePending() ? Acc + TEXT(" onayla: tekrar bas.") : Acc + TEXT(" yuvaya yerleştir.");
			}
			if (!Ability.IsEmpty())
			{
				Consequence = FString::Printf(TEXT("Verince salın %s bölüm bitene kadar devre dışı kalır."), *Ability);
			}
		}
		else
		{
			Title = Gate->GetObjective(Player);
		}
	}
	Objective->SetObjective(Title, Detail, Consequence);
}

void URaftHudRoot::UpdateGuide(ARaftCharacter& Player, const AOceanDriftPlank& Raft, float DeltaSeconds)
{
	UWorld* World = GetWorld();
	if (!Guide)
	{
		FActorSpawnParameters Params;
		Params.ObjectFlags |= RF_Transient;
		Guide = World->SpawnActor<ARaftGuide>(Params);
	}

	FGuideSpot ModuleSpot;
	FGuideSpot SocketSpot;
	ARaftModule* GlowModule = nullptr;
	ARaftSocket* GhostSocket = nullptr;

	const ARaftGate* Gate = ARaftGate::FindActive(*World);
	const ARaftSocket* GateSocket = Gate ? Gate->GetSocket() : nullptr;
	if (Gate && GateSocket && Gate->GetPhase(Player) == ERaftGatePhase::Give && !GateSocket->GetModule())
	{
		UClass* Wanted = GateSocket->GetAcceptedModule().Get();
		const ARaftModule* Instance = Wanted ? FindOfKind(Modules, Wanted) : nullptr;
		EKind Kind = EKind::Rudder;
		if (Instance && KindOf(Instance, Kind) && !Instance->IsGiven())
		{
			GlowModule = const_cast<ARaftModule*>(Instance);
			ModuleSpot.bValid = true;
			ModuleSpot.Location = Instance->GetReachPoint() + FVector(0.0, 0.0, 40.0);
			ModuleSpot.Kind = Kind;
			ModuleSpot.Label = Instance->GetModuleName();
		}
		if (Instance)
		{
			GhostSocket = const_cast<ARaftSocket*>(GateSocket);
			SocketSpot.bValid = true;
			SocketSpot.Location = GateSocket->GetActorLocation() + FVector(0.0, 0.0, 70.0);
			SocketSpot.Kind = Kind;
			SocketSpot.Label = TEXT("Yuva");
		}
	}

	if (Guide)
	{
		Guide->SetTargets(GlowModule, GlowModule, GhostSocket);
	}
	if (APlayerController* Controller = GetOwningPlayer())
	{
		Markers->Update(*Controller, ModuleSpot, SocketSpot, DeltaSeconds);
	}
}
