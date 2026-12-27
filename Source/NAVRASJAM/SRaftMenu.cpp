#include "SRaftMenu.h"

#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/GameUserSettings.h"
#include "Kismet/KismetSystemLibrary.h"
#include "RaftDashHUD.h"
#include "RaftModules.h"
#include "RaftSettings.h"
#include "RaftUIStyle.h"

namespace
{
	constexpr float Margin = 128.f;
	constexpr float ItemHeight = 47.f;
	constexpr float RowStep = 70.f;
	constexpr float RowWidth = 560.f;

	// Ayar değerinin yazıldığı ve kaydırıcının uzandığı yer.
	constexpr float ValueX = Margin + 370.f;
	constexpr float SliderLength = 230.f;

	constexpr float MinLookSpeed = 0.25f;
	constexpr float MaxLookSpeed = 2.5f;

	const TCHAR* const QualityNames[] = { TEXT("Düşük"), TEXT("Orta"), TEXT("Yüksek"), TEXT("Epik") };

	bool IsConfirmKey(const FKey& Key)
	{
		return Key == EKeys::Enter || Key == EKeys::SpaceBar || Key == EKeys::E || Key == EKeys::Gamepad_FaceButton_Bottom;
	}

	// Render ölçeği yüzdeleri; 0 = motor ekrana göre seçer. Kare sınırında 0 = sınırsız.
	constexpr float RenderScales[] = { 0.f, 50.f, 60.f, 70.f, 80.f, 90.f, 100.f };
	constexpr float FrameLimits[] = { 30.f, 45.f, 60.f, 90.f, 120.f, 144.f, 0.f };

	// Son değişiklikten bu kadar sonra uygulanır (sn).
	constexpr float VideoApplyDelay = 0.7f;

	template <typename T, int32 Count>
	T Cycle(const T (&Values)[Count], T Current, int32 Step)
	{
		int32 Nearest = 0;
		for (int32 Index = 1; Index < Count; ++Index)
		{
			Nearest = FMath::Abs(Values[Index] - Current) < FMath::Abs(Values[Nearest] - Current) ? Index : Nearest;
		}
		return Values[(Nearest + Step + Count) % Count];
	}

	/** Seçilebilen çözünürlükler, küçükten büyüğe. Pencere masaüstünden küçük olmalı. */
	TArray<FIntPoint> GetResolutions(const UGameUserSettings& Video, bool bWindowed)
	{
		constexpr int32 MinHeight = 600;
		const FIntPoint Desktop = Video.GetDesktopResolution();
		TArray<FIntPoint> Supported;
		UKismetSystemLibrary::GetSupportedFullscreenResolutions(Supported);
		Supported.Append({ FIntPoint(1280, 720), FIntPoint(1600, 900), Desktop });
		TArray<FIntPoint> Result;
		for (const FIntPoint& Size : Supported)
		{
			const bool bFits = bWindowed ? Size.X < Desktop.X && Size.Y < Desktop.Y : Size.X <= Desktop.X && Size.Y <= Desktop.Y;
			if (bFits && Size.Y >= MinHeight && Size.X > Size.Y)
			{
				Result.AddUnique(Size);
			}
		}
		Result.Sort([](const FIntPoint& A, const FIntPoint& B) { return A.X != B.X ? A.X < B.X : A.Y < B.Y; });
		return Result;
	}

	/** Masaüstü boyutundaki tam ekran kenarlıksız penceredir (alt-tab sorunsuz), küçüğü ekranın kipini değiştirir. */
	void SetScreen(UGameUserSettings& Video, const FIntPoint& Size, bool bWindowed)
	{
		Video.SetScreenResolution(Size);
		Video.SetFullscreenMode(bWindowed ? EWindowMode::Windowed : Size == Video.GetDesktopResolution() ? EWindowMode::WindowedFullscreen : EWindowMode::Fullscreen);
	}

	/** Bütün gruplar aynıysa kalite düzeyi, değilse -1. Render ölçeği ayrı seçildiği için sayılmaz. */
	int32 GetQuality(const UGameUserSettings& Video)
	{
		const int32 Level = Video.GetGlobalIlluminationQuality();
		const bool bSame = Video.GetShadowQuality() == Level && Video.GetReflectionQuality() == Level && Video.GetPostProcessingQuality() == Level
			&& Video.GetTextureQuality() == Level && Video.GetVisualEffectQuality() == Level && Video.GetFoliageQuality() == Level;
		return bSame ? FMath::Min(Level, 3) : INDEX_NONE;
	}

	float GetRenderScale(const UGameUserSettings& Video)
	{
		float Normalized = 0.f, Value = 0.f, Min = 0.f, Max = 0.f;
		Video.GetResolutionScaleInformationEx(Normalized, Value, Min, Max);
		return Value;
	}

	// Kalite ve pencere ayarı editörde editörün kendisini değiştirir; orada dokunmuyoruz.
	bool CanChangeVideo()
	{
		return !GIsEditor && GEngine && GEngine->GetGameUserSettings();
	}
}

void SRaftMenu::Construct(const FArguments& Args)
{
	HUD = Args._HUD;
	Style = Args._Style;
	SetCanTick(true);
	ForceVolatile(true);
	OpenMain();
}

bool SRaftMenu::IsMainMenu() const
{
	return HUD.IsValid() && (HUD->GetPhase() == ARaftDashHUD::EPhase::Menu || HUD->GetPhase() == ARaftDashHUD::EPhase::Leaving);
}

bool SRaftMenu::IsOpen() const
{
	return HUD.IsValid() && (HUD->GetPhase() == ARaftDashHUD::EPhase::Menu || HUD->GetPhase() == ARaftDashHUD::EPhase::Paused);
}

void SRaftMenu::OpenMain()
{
	OpenPage(EPage::Main, IsMainMenu() ? EItem::Start : EItem::Resume);
}

void SRaftMenu::OpenPage(EPage NewPage, EItem Select)
{
	Page = NewPage;
	PageAge = 0.f;
	SelectAge = 0.f;
	Pressed = INDEX_NONE;
	if (Page == EPage::Settings)
	{
		Items = { { EItem::Volume, TEXT("Ses") }, { EItem::LookSpeed, TEXT("Bakış hızı") }, { EItem::Sway, TEXT("Kamera sallantısı") },
			{ EItem::Video, TEXT("Görüntü") }, { EItem::Back, TEXT("Geri") } };
	}
	else if (Page == EPage::Video)
	{
		Items = { { EItem::Resolution, TEXT("Çözünürlük") }, { EItem::FullScreen, TEXT("Tam ekran") }, { EItem::Quality, TEXT("Kalite") },
			{ EItem::RenderScale, TEXT("Render ölçeği") }, { EItem::FrameLimit, TEXT("Kare sınırı") }, { EItem::VSync, TEXT("Dikey eşitleme") }, { EItem::Back, TEXT("Geri") } };
	}
	else if (Page == EPage::Controls)
	{
		Items = { { EItem::Back, TEXT("Geri") } };
	}
	else if (IsMainMenu())
	{
		Items = { { EItem::Start, TEXT("Yola çık") }, { EItem::Controls, TEXT("Kontroller") }, { EItem::Settings, TEXT("Ayarlar") }, { EItem::Quit, TEXT("Çıkış") } };
	}
	else
	{
		Items = { { EItem::Resume, TEXT("Devam et") }, { EItem::Checkpoint, TEXT("Kayıt noktasına dön") }, { EItem::Controls, TEXT("Kontroller") },
			{ EItem::Settings, TEXT("Ayarlar") }, { EItem::MainMenu, TEXT("Ana menüye dön") } };
	}
	Selected = FMath::Max(Items.IndexOfByPredicate([Select](const FItem& Item) { return Item.Id == Select; }), 0);
	Weights.Init(0.f, Items.Num());
}

void SRaftMenu::Tick(const FGeometry& Geometry, const double Now, const float RealDelta)
{
	const float DeltaSeconds = FMath::Min(RealDelta, 0.1f);
	SetVisibility(IsOpen() ? EVisibility::Visible : EVisibility::HitTestInvisible);
	Time += DeltaSeconds;
	PageAge += DeltaSeconds;
	SelectAge += DeltaSeconds;
	Grip = FMath::FInterpTo(Grip, Pressed != INDEX_NONE ? 1.f : 0.f, DeltaSeconds, 9.f);
	if (VideoDelay >= 0.f && (VideoDelay -= DeltaSeconds) < 0.f)
	{
		ApplyVideo();
	}
	for (int32 Index = 0; Index < Weights.Num(); ++Index)
	{
		Weights[Index] = FMath::FInterpTo(Weights[Index], Index == Selected ? 1.f : 0.f, DeltaSeconds, 12.f);
	}
}

// Seçme ve çalıştırma

void SRaftMenu::Select(int32 Index)
{
	if (Items.IsValidIndex(Index) && Index != Selected)
	{
		Selected = Index;
		SelectAge = 0.f;
		HUD->PlayUISound(ARaftDashHUD::ESound::Move);
	}
}

void SRaftMenu::Press(int32 Index)
{
	Pressed = Index;
	HUD->SetGrip(true);
	HUD->PlayUISound(ARaftDashHUD::ESound::Press);
}

void SRaftMenu::Release(bool bActivate)
{
	const int32 Index = Pressed;
	Pressed = INDEX_NONE;
	HUD->SetGrip(false);
	if (bActivate && Items.IsValidIndex(Index))
	{
		HUD->PlayUISound(ARaftDashHUD::ESound::Release);
		Activate(Items[Index].Id);
	}
}

void SRaftMenu::Activate(EItem Item)
{
	switch (Item)
	{
	case EItem::Start: HUD->StartGame(); break;
	case EItem::Resume: HUD->ClosePause(); break;
	case EItem::Checkpoint: HUD->ReturnToCheckpoint(); break;
	case EItem::Controls: OpenPage(EPage::Controls, EItem::Back); break;
	case EItem::Settings: OpenPage(EPage::Settings, EItem::Volume); break;
	case EItem::Video: OpenPage(EPage::Video, EItem::Resolution); break;
	case EItem::MainMenu: HUD->ReturnToMainMenu(); break;
	case EItem::Quit: HUD->QuitGame(); break;
	case EItem::Back:
		if (Page == EPage::Video)
		{
			if (VideoDelay >= 0.f)
			{
				ApplyVideo();
			}
			OpenPage(EPage::Settings, EItem::Video);
		}
		else
		{
			OpenPage(EPage::Main, Page == EPage::Controls ? EItem::Controls : EItem::Settings);
		}
		break;
	default:
		if (IsSetting(Item) && !IsSlider(Item))
		{
			Adjust(Item, 1);
		}
		break;
	}
}

float SRaftMenu::GetSlider(EItem Item) const
{
	const URaftSettings& Settings = URaftSettings::Get();
	return Item == EItem::Volume ? Settings.Volume : FMath::GetRangePct(MinLookSpeed, MaxLookSpeed, Settings.LookSpeed);
}

void SRaftMenu::SetSlider(EItem Item, float Value)
{
	URaftSettings& Settings = URaftSettings::Get();
	const float Snapped = FMath::Clamp(FMath::RoundToFloat(Value * 20.f) / 20.f, 0.f, 1.f);
	if (Item == EItem::Volume)
	{
		Settings.Volume = Snapped;
		Settings.ApplyVolume(*HUD->GetWorld());
	}
	else
	{
		Settings.LookSpeed = FMath::Lerp(MinLookSpeed, MaxLookSpeed, Snapped);
	}
	Settings.SaveConfig();
}

void SRaftMenu::Adjust(EItem Item, int32 Step)
{
	URaftSettings& Settings = URaftSettings::Get();
	if (IsSlider(Item))
	{
		SetSlider(Item, GetSlider(Item) + Step * 0.05f);
	}
	else if (Item == EItem::Sway)
	{
		Settings.bCameraSway = !Settings.bCameraSway;
		Settings.SaveConfig();
	}
	else if (IsVideo(Item) && CanChangeVideo())
	{
		AdjustVideo(Item, Step);
	}
}

void SRaftMenu::AdjustVideo(EItem Item, int32 Step)
{
	UGameUserSettings& Video = *GEngine->GetGameUserSettings();
	const bool bWindowed = Video.GetFullscreenMode() == EWindowMode::Windowed;
	const FIntPoint Size = Video.GetScreenResolution();
	if (Item == EItem::Resolution)
	{
		const TArray<FIntPoint> Sizes = GetResolutions(Video, bWindowed);
		const int32 Current = Sizes.IndexOfByKey(Size);
		if (!Sizes.IsEmpty())
		{
			SetScreen(Video, Current == INDEX_NONE ? Sizes.Last() : Sizes[(Current + Step + Sizes.Num()) % Sizes.Num()], bWindowed);
		}
	}
	else if (Item == EItem::FullScreen)
	{
		// Pencereye geçerken ekrandan taşmasın; tam ekrana dönerken masaüstü çözünürlüğü açılır.
		const TArray<FIntPoint> Sizes = GetResolutions(Video, true);
		SetScreen(Video, bWindowed || Sizes.IsEmpty() ? Video.GetDesktopResolution() : Sizes.Contains(Size) ? Size : Sizes.Last(), !bWindowed);
	}
	else if (Item == EItem::Quality)
	{
		// Kalite render ölçeğini de sıfırlar; oyuncunun seçtiği ölçek kalsın.
		const float Scale = GetRenderScale(Video);
		const int32 Level = GetQuality(Video);
		Video.SetOverallScalabilityLevel(Level == INDEX_NONE ? 1 : (Level + Step + 4) % 4);
		Video.SetResolutionScaleValueEx(Scale);
	}
	else if (Item == EItem::RenderScale)
	{
		Video.SetResolutionScaleValueEx(Cycle(RenderScales, GetRenderScale(Video), Step));
	}
	else if (Item == EItem::FrameLimit)
	{
		Video.SetFrameRateLimit(Cycle(FrameLimits, Video.GetFrameRateLimit(), Step));
	}
	else if (Item == EItem::VSync)
	{
		Video.SetVSyncEnabled(!Video.IsVSyncEnabled());
	}
	VideoDelay = VideoApplyDelay;
}

void SRaftMenu::ApplyVideo()
{
	VideoDelay = -1.f;
	UGameUserSettings& Video = *GEngine->GetGameUserSettings();
	Video.ApplySettings(false);
	Video.ConfirmVideoMode();
	Video.SaveSettings();
}

FString SRaftMenu::GetValue(EItem Item) const
{
	const URaftSettings& Settings = URaftSettings::Get();
	if (Item == EItem::Volume)
	{
		return FString::Printf(TEXT("%%%d"), FMath::RoundToInt(Settings.Volume * 100.f));
	}
	if (Item == EItem::LookSpeed)
	{
		return FString::Printf(TEXT("%.1f kat"), Settings.LookSpeed).Replace(TEXT("."), TEXT(","));
	}
	if (Item == EItem::Sway)
	{
		return Settings.bCameraSway ? TEXT("Açık") : TEXT("Kapalı");
	}
	if (!CanChangeVideo())
	{
		return TEXT("Editörde değişmez");
	}
	const UGameUserSettings& Video = *GEngine->GetGameUserSettings();
	switch (Item)
	{
	case EItem::Resolution: return FString::Printf(TEXT("%d x %d"), Video.GetScreenResolution().X, Video.GetScreenResolution().Y);
	case EItem::Quality: return GetQuality(Video) == INDEX_NONE ? TEXT("Özel") : QualityNames[GetQuality(Video)];
	case EItem::RenderScale: return GetRenderScale(Video) <= 0.f ? FString(TEXT("Otomatik")) : FString::Printf(TEXT("%%%d"), FMath::RoundToInt(GetRenderScale(Video)));
	case EItem::FrameLimit: return Video.GetFrameRateLimit() <= 0.f ? FString(TEXT("Sınırsız")) : FString::Printf(TEXT("%d"), FMath::RoundToInt(Video.GetFrameRateLimit()));
	case EItem::VSync: return Video.IsVSyncEnabled() ? TEXT("Açık") : TEXT("Kapalı");
	default: return Video.GetFullscreenMode() == EWindowMode::Windowed ? TEXT("Kapalı") : TEXT("Açık");
	}
}

// Girdi

FReply SRaftMenu::OnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
	if (!IsOpen())
	{
		return FReply::Unhandled();
	}
	const FKey Key = Event.GetKey();
	if (IsConfirmKey(Key))
	{
		if (!Event.IsRepeat() && Pressed == INDEX_NONE)
		{
			Press(Selected);
		}
		return FReply::Handled();
	}
	if (Pressed != INDEX_NONE)
	{
		return FReply::Handled();
	}
	const int32 Down = Key == EKeys::Down || Key == EKeys::S || Key == EKeys::Gamepad_DPad_Down || Key == EKeys::Gamepad_LeftStick_Down ? 1
		: Key == EKeys::Up || Key == EKeys::W || Key == EKeys::Gamepad_DPad_Up || Key == EKeys::Gamepad_LeftStick_Up ? -1 : 0;
	const int32 Side = Key == EKeys::Right || Key == EKeys::D || Key == EKeys::Gamepad_DPad_Right || Key == EKeys::Gamepad_LeftStick_Right ? 1
		: Key == EKeys::Left || Key == EKeys::A || Key == EKeys::Gamepad_DPad_Left || Key == EKeys::Gamepad_LeftStick_Left ? -1 : 0;
	if (Down != 0)
	{
		Select((Selected + Down + Items.Num()) % Items.Num());
	}
	else if (Side != 0 && IsSetting(Items[Selected].Id))
	{
		Adjust(Items[Selected].Id, Side);
		HUD->PlayUISound(ARaftDashHUD::ESound::Move);
	}
	else if (!Event.IsRepeat() && (Key == EKeys::Escape || Key == EKeys::P || Key == EKeys::Gamepad_FaceButton_Right || Key == EKeys::Gamepad_Special_Right))
	{
		if (Page != EPage::Main)
		{
			Activate(EItem::Back);
		}
		else if (!IsMainMenu())
		{
			HUD->ClosePause();
		}
	}
	return FReply::Handled();
}

FReply SRaftMenu::OnKeyUp(const FGeometry& Geometry, const FKeyEvent& Event)
{
	if (IsConfirmKey(Event.GetKey()) && Pressed != INDEX_NONE)
	{
		Release(true);
		return FReply::Handled();
	}
	return FReply::Unhandled();
}

FReply SRaftMenu::OnMouseMove(const FGeometry& Geometry, const FPointerEvent& Event)
{
	if (!IsOpen())
	{
		return FReply::Unhandled();
	}
	if (Pressed != INDEX_NONE)
	{
		if (IsSlider(Items[Pressed].Id))
		{
			SetSlider(Items[Pressed].Id, (ToDesign(Geometry, Event.GetScreenSpacePosition()).X - ValueX) / SliderLength);
		}
	}
	else if (!Event.GetCursorDelta().IsNearlyZero())
	{
		Select(FindRow(Geometry, Event.GetScreenSpacePosition()));
	}
	return FReply::Handled();
}

FReply SRaftMenu::OnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event)
{
	if (!IsOpen())
	{
		return FReply::Unhandled();
	}
	const int32 Row = FindRow(Geometry, Event.GetScreenSpacePosition());
	if (Event.GetEffectingButton() != EKeys::LeftMouseButton || Row == INDEX_NONE || Pressed != INDEX_NONE)
	{
		return FReply::Handled().SetUserFocus(AsShared());
	}
	Select(Row);
	Press(Row);
	if (IsSlider(Items[Row].Id))
	{
		OnMouseMove(Geometry, Event);
	}
	return FReply::Handled().CaptureMouse(AsShared()).SetUserFocus(AsShared());
}

FReply SRaftMenu::OnMouseButtonUp(const FGeometry& Geometry, const FPointerEvent& Event)
{
	if (Event.GetEffectingButton() != EKeys::LeftMouseButton || Pressed == INDEX_NONE)
	{
		return FReply::Unhandled();
	}
	// Satırın dışında bırakmak vazgeçmektir.
	Release(IsOpen() && FindRow(Geometry, Event.GetScreenSpacePosition()) == Pressed);
	return FReply::Handled().ReleaseMouseCapture();
}

FCursorReply SRaftMenu::OnCursorQuery(const FGeometry& Geometry, const FPointerEvent& Event) const
{
	const bool bOnRow = IsOpen() && FindRow(Geometry, Event.GetScreenSpacePosition()) != INDEX_NONE;
	return FCursorReply::Cursor(bOnRow ? EMouseCursor::Hand : EMouseCursor::Default);
}

// Yerleşim

FVector2f SRaftMenu::ToDesign(const FGeometry& Geometry, const FVector2D& Screen) const
{
	const FVector2f Local(Geometry.GetLocalSize());
	const float Unit = FMath::Max(FMath::Min(Local.Y / 1080.f, Local.X / 1600.f), 0.01f);
	return FVector2f(Geometry.AbsoluteToLocal(Screen)) / Unit;
}

float SRaftMenu::GetRowY(int32 Index) const
{
	if (Page == EPage::Controls)
	{
		return 940.f;
	}
	const float First = Page == EPage::Main && IsMainMenu() ? 560.f : 450.f;
	const bool bBack = Items.IsValidIndex(Index) && Items[Index].Id == EItem::Back;
	return First + RowStep * Index + (bBack ? 28.f : 0.f);
}

int32 SRaftMenu::FindRow(const FGeometry& Geometry, const FVector2D& Screen) const
{
	const FVector2f Spot = ToDesign(Geometry, Screen);
	for (int32 Index = 0; Index < Items.Num(); ++Index)
	{
		if (Spot.X > Margin - 40.f && Spot.X < Margin + RowWidth && FMath::Abs(Spot.Y - GetRowY(Index)) < RowStep * 0.5f)
		{
			return Index;
		}
	}
	return INDEX_NONE;
}

// Çizim

int32 SRaftMenu::OnPaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Clip, FSlateWindowElementList& Out,
	int32 Layer, const FWidgetStyle& WidgetStyle, bool bParentEnabled) const
{
	const ARaftDashHUD* Owner = HUD.Get();
	if (!Owner || Owner->GetPhase() == ARaftDashHUD::EPhase::Playing || Owner->GetPhase() == ARaftDashHUD::EPhase::Finished)
	{
		return Layer;
	}
	const bool bLeaving = Owner->GetPhase() == ARaftDashHUD::EPhase::Leaving;
	const float Leave = bLeaving ? Owner->GetLeaveTime() : 0.f;

	FRaftPainter Pen(*Style, Geometry, Out, Layer);

	// Yazının altındaki perde. Sal sağda açıkta kalır; oyunda ise bütün ekran biraz kararır.
	Pen.Alpha = 1.f - FMath::SmoothStep(0.2f, 1.6f, Leave);
	if (!IsMainMenu())
	{
		Pen.Plate(Pen.Size * 0.5f, Pen.Size * 1.1f, RaftColor::Deep.CopyWithNewOpacity(0.45f));
		Pen.NextLayer();
	}
	const bool bWide = Page == EPage::Controls;
	Pen.Curtain(0.f, FMath::Min(Pen.Size.X * (bWide ? 1.f : 0.66f), bWide ? 2000.f : 1250.f), RaftColor::Deep.CopyWithNewOpacity(Page == EPage::Main ? 0.86f : 0.95f),
		RaftColor::Deep.CopyWithNewOpacity(bWide ? 0.62f : 0.f));
	Pen.NextLayer();

	Pen.Alpha = 1.f;
	PaintTitle(Pen);
	Pen.NextLayer();
	Pen.NextLayer();

	Pen.Alpha = 1.f - FMath::SmoothStep(0.f, 0.35f, Leave);
	if (Page == EPage::Main && IsMainMenu())
	{
		PaintTether(Pen);
	}
	if (Page == EPage::Controls)
	{
		PaintControls(Pen);
	}
	PaintItems(Pen);
	return Pen.GetLayer() + 4;
}

void SRaftMenu::PaintTitle(FRaftPainter& Pen) const
{
	const bool bBig = IsMainMenu() && Page == EPage::Main;
	const bool bLeaving = HUD->GetPhase() == ARaftDashHUD::EPhase::Leaving;
	const float Leave = bLeaving ? HUD->GetLeaveTime() : 0.f;
	// Imported brand title; retain the original departure animation below.
	if (!bLeaving && Style->Icons.IsValidIndex(int32(ERaftIcon::BrandLogo))
		&& Style->Icons[int32(ERaftIcon::BrandLogo)].GetResourceObject())
	{
		const float Width = bBig ? 920.f : 470.f;
		Pen.Icon(ERaftIcon::BrandLogo, FVector2f(Margin + Width * 0.5f, bBig ? 270.f : 205.f), Width);
		if (bBig)
		{
			Pen.Text(TEXT("İlerlemek için kontrolü bırakmalısın."), FVector2f(Margin + 2.f, 430.f), 36.f, RaftColor::Bone);
		}
		else
		{
			const TCHAR* Heading = Page == EPage::Settings ? TEXT("Ayarlar") : Page == EPage::Video ? TEXT("Görüntü") : Page == EPage::Controls ? TEXT("Kontroller") : TEXT("Duraklatıldı");
			Pen.Text(Heading, FVector2f(Margin + 2.f, 332.f), 40.f, RaftColor::Current, ERaftFont::Strong);
		}
		return;
	}

	const float Height = bBig ? 172.f : 84.f;
	const float Gap = Height * 0.055f;
	const float Loose = 1.f - Grip * 0.92f;
	const float Kept = Pen.Alpha;

	// Su çizgisi: harflerin altında. CTRL onun üstünde cıvatalı durur, DRIFT içinde yüzer.
	const float Water = bBig ? 352.f : 246.f;

	// CTRL metaldir: tuş bırakılınca kopar, suya düşer ve batar.
	constexpr ERaftIcon Metal[] = { ERaftIcon::CtrlC, ERaftIcon::CtrlT, ERaftIcon::CtrlR, ERaftIcon::CtrlL };
	constexpr ERaftIcon Wood[] = { ERaftIcon::DriftD, ERaftIcon::DriftR, ERaftIcon::DriftI, ERaftIcon::DriftF, ERaftIcon::DriftT };
	float X = Margin - 4.f;

	// Gölge başlığı gökyüzünden ayırır.
	const auto Letter = [&Pen, Height](ERaftIcon Icon, const FVector2f& Center, float Width, float Angle)
	{
		Pen.Icon(Icon, Center + FVector2f(Height * 0.022f, Height * 0.035f), Width, RaftColor::Deep.CopyWithNewOpacity(0.7f), Angle);
		Pen.NextLayer();
		Pen.Icon(Icon, Center, Width, FLinearColor::White, Angle);
	};
	Pen.ClipBelow(Water + 4.f);
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(Metal); ++Index)
	{
		const float Width = Height * Pen.GetAspect(Metal[Index]);
		const float Fall = FMath::Max(Leave - 0.12f - Index * 0.13f, 0.f);
		const float Drop = 420.f * Fall * Fall * (Height / 172.f);
		if (Drop < Height * 1.5f)
		{
			const float Lean = (Index % 2 ? 0.16f : -0.13f) * FMath::Min(Fall * 2.2f, 1.f);
			Letter(Metal[Index], FVector2f(X + Width * 0.5f, Water - Height * 0.53f + Drop), Width, Lean);
		}
		X += Width + Gap;
	}

	// Aradaki eğik çizgi salın fren koludur: basılıyken geri çekilir, bırakınca devrilir ve o da batar.
	const float LeverWidth = Height * 1.12f * Pen.GetAspect(ERaftIcon::Lever);
	const float Thrown = FMath::Max(Leave, 0.f);
	const float LeverAngle = Thrown > 0.f ? FMath::Lerp(0.34f, -1.25f, FMath::InterpEaseIn(0.f, 1.f, FMath::Min(Thrown / 0.45f, 1.f), 1.8f)) : FMath::Lerp(0.24f, 0.34f, Grip);
	const float LeverDrop = 420.f * FMath::Square(FMath::Max(Thrown - 0.45f, 0.f)) * (Height / 172.f);
	const FVector2f Pivot(X + Height * 0.17f, Water + LeverDrop);
	Pen.NextLayer();
	Letter(ERaftIcon::Lever, Pivot + FRaftPainter::Direction(LeverAngle) * Height * 0.56f, LeverWidth, LeverAngle);
	Pen.EndClip();
	X += Height * 0.62f;
	Pen.NextLayer();

	// DRIFT ahşaptır: dalgayla sallanır; yola çıkınca akıntıyla sürüklenip gider.
	const float DriftStart = X;
	const float Away = 150.f * Leave * Leave;
	Pen.Alpha = Kept * (1.f - FMath::SmoothStep(1.7f, 2.5f, Leave));
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(Wood); ++Index)
	{
		const float Width = Height * Pen.GetAspect(Wood[Index]);
		const float Phase = Time * 1.25f - Index * 0.62f;
		const FVector2f Bob(Away, Height * 0.042f * Loose * FMath::Sin(Phase));
		Letter(Wood[Index], FVector2f(X + Width * 0.5f, Water - Height * 0.41f) + Bob, Width, 0.055f * Loose * FMath::Cos(Phase));
		X += Width + Gap;
	}
	Pen.NextLayer();

	// Köpük: başta yalnız yüzen harfleri sarar.
	constexpr int32 FoamFrames = 8;
	const float FoamLength = (X - DriftStart) + Height * 0.75f;
	Pen.Frame(ERaftIcon::Foam, FIntPoint(1, FoamFrames), int32(Time * 10.f) % FoamFrames, FVector2f((DriftStart + X - Gap) * 0.5f + Away, Water + Height * 0.05f),
		FVector2f(FoamLength, Height * 0.34f), RaftColor::Bone);

	// Batan harflerin sıçraması.
	Pen.Alpha = Kept;
	X = Margin - 4.f;
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(Metal) && Leave > 0.f; ++Index)
	{
		constexpr int32 SplashFrames = 16;
		const float Width = Height * Pen.GetAspect(Metal[Index]);
		const int32 Frame = FMath::FloorToInt((Leave - 0.18f - Index * 0.13f) * 22.f);
		if (Frame >= 0 && Frame < SplashFrames)
		{
			// Görselde su çizgisi karenin yüzde 80'indedir.
			const float Side = Height * (1.55f + 0.2f * (Index % 2));
			Pen.Frame(ERaftIcon::Splash, FIntPoint(4, 4), Frame, FVector2f(X + Width * 0.5f, Water + 6.f - Side * 0.3f), FVector2f(Side, Side), RaftColor::Bone);
		}
		X += Width + Gap;
	}

	if (bBig)
	{
		const float Shown = 1.f - FMath::SmoothStep(0.f, 0.6f, Leave);
		Pen.Text(TEXT("İlerlemek için kontrolü bırakmalısın."), FVector2f(Margin + 2.f, 430.f), 36.f, RaftColor::Bone.CopyWithNewOpacity(Shown), ERaftFont::Text);
	}
	else
	{
		const TCHAR* Heading = Page == EPage::Settings ? TEXT("Ayarlar") : Page == EPage::Video ? TEXT("Görüntü") : Page == EPage::Controls ? TEXT("Kontroller") : TEXT("Duraklatıldı");
		Pen.Text(Heading, FVector2f(Margin + 2.f, 332.f), 40.f, RaftColor::Current, ERaftFont::Strong);
	}
}

void SRaftMenu::PaintItems(FRaftPainter& Pen) const
{
	const float Kept = Pen.Alpha;
	for (int32 Index = 0; Index < Items.Num(); ++Index)
	{
		const FItem& Item = Items[Index];
		const float Weight = Weights[Index];
		const bool bPressed = Index == Pressed;

		// Satırlar sırayla soldan gelir.
		const float Appear = FMath::InterpEaseOut(0.f, 1.f, FMath::Clamp((PageAge - Index * 0.05f) * 4.f, 0.f, 1.f), 3.f);
		Pen.Alpha = Kept * Appear;
		const FVector2f Row(Margin + 26.f * Weight - 40.f * (1.f - Appear) - (bPressed ? 8.f : 0.f), GetRowY(Index));

		// Seçili satırın önündeki işaret: basılıyken doluyor.
		Pen.Plate(FVector2f(Margin - 2.f - 40.f * (1.f - Appear), Row.Y + 1.f), FVector2f(8.f, 40.f * Weight + (bPressed ? 6.f : 0.f)), bPressed ? RaftColor::Amber : RaftColor::Current.CopyWithNewOpacity(Weight));

		const FString Label = Item.Id == EItem::Start && bPressed ? TEXT("Şimdi bırak") : Item.Label;
		const FLinearColor Color = bPressed ? RaftColor::Amber : FMath::Lerp(RaftColor::Bone.CopyWithNewOpacity(0.78f), RaftColor::Bone, Weight);
		Pen.Text(Label, Row, ItemHeight, Color, Weight > 0.5f ? ERaftFont::Strong : ERaftFont::Text);

		if (IsSetting(Item.Id))
		{
			const bool bLocked = IsVideo(Item.Id) && !CanChangeVideo();
			const FLinearColor ValueColor = bLocked ? RaftColor::Bone.CopyWithNewOpacity(0.5f) : FMath::Lerp(RaftColor::Bone, RaftColor::Current, Weight);
			if (IsSlider(Item.Id))
			{
				const float Value = GetSlider(Item.Id);
				const FVector2f Start(ValueX, Row.Y + 2.f);
				Pen.Line(Start, Start + FVector2f(SliderLength, 0.f), RaftColor::Bone.CopyWithNewOpacity(0.35f), 4.f);
				Pen.Line(Start, Start + FVector2f(SliderLength * Value, 0.f), ValueColor, 4.f);
				Pen.NextLayer();
				Pen.Disc(Start + FVector2f(SliderLength * Value, 0.f), bPressed ? 14.f : 11.f, bPressed ? RaftColor::Amber : RaftColor::Bone);
				Pen.Text(GetValue(Item.Id), Start + FVector2f(SliderLength + 34.f, -2.f), 32.f, ValueColor, ERaftFont::Strong);
			}
			else
			{
				Pen.Text(GetValue(Item.Id), FVector2f(ValueX - 4.f, Row.Y), bLocked ? 30.f : 38.f, ValueColor, bLocked ? ERaftFont::Text : ERaftFont::Strong);
			}
		}
	}
	Pen.Alpha = Kept;

	// Alt satır: nasıl gezilir.
	FVector2f Hint(Margin, 1012.f);
	const FLinearColor HintColor = RaftColor::Bone.CopyWithNewOpacity(0.8f);
	if (Page != EPage::Controls)
	{
		Hint.X += Pen.Key(TEXT("W S"), TEXT("Seç"), Hint, 22.f, HintColor) + 30.f;
	}
	if (Page == EPage::Settings || Page == EPage::Video)
	{
		Hint.X += Pen.Key(TEXT("A D"), TEXT("Değiştir"), Hint, 22.f, HintColor) + 30.f;
	}
	Hint.X += Pen.Key(TEXT("Enter"), Page == EPage::Main && IsMainMenu() ? TEXT("Tut ve bırak") : TEXT("Onayla"), Hint, 22.f, HintColor) + 30.f;
	if (Page != EPage::Main || !IsMainMenu())
	{
		Pen.Key(TEXT("P"), Page == EPage::Main ? TEXT("Oyuna dön") : TEXT("Geri"), Hint, 22.f, HintColor);
	}
}

void SRaftMenu::PaintTether(FRaftPainter& Pen) const
{
	if (!Items.IsValidIndex(Selected))
	{
		return;
	}
	const EItem Item = Items[Selected].Id;
	const UClass* Module = Item == EItem::Start ? ARaftRudder::StaticClass() : Item == EItem::Controls ? ARaftMotor::StaticClass()
		: Item == EItem::Settings ? ARaftBattery::StaticClass() : ARaftBrake::StaticClass();
	FVector2f Part;
	if (!HUD->ProjectModule(*Module, Part))
	{
		return;
	}
	const FVector2f Target = Part * Pen.Size;
	const bool bHeld = Pressed != INDEX_NONE;
	const FString Label = Item == EItem::Start && bHeld ? TEXT("Şimdi bırak") : Items[Selected].Label;
	const FVector2f Start(Margin + 26.f + Pen.Measure(Label, ItemHeight, ERaftFont::Strong) + 26.f, GetRowY(Selected) + 2.f);
	const float Reach = FMath::InterpEaseInOut(0.f, 1.f, FMath::Min(SelectAge * 2.6f, 1.f), 2.5f);
	const FLinearColor Color = bHeld ? RaftColor::Amber : RaftColor::Current;

	// Gevşek halat ağırlığıyla sarkar ve sallanır; tuş basılıyken gerilir.
	constexpr float RingRadius = 40.f;
	const FVector2f End = Target - (Target - Start).GetSafeNormal() * RingRadius;
	const float Sag = (FVector2f::Distance(Start, End) * 0.13f + 7.f * FMath::Sin(Time * 1.4f)) * (1.f - Grip);
	TArray<FVector2f> Points;
	constexpr int32 Steps = 40;
	for (int32 Step = 0; Step <= Steps; ++Step)
	{
		const float Part01 = Reach * Step / Steps;
		Points.Add(FMath::Lerp(Start, End, Part01) + FVector2f(0.f, 4.f * Part01 * (1.f - Part01) * Sag));
	}
	Pen.Rope(Points, bHeld ? RaftColor::Amber : RaftColor::Rope, 6.f);
	Pen.Disc(Start, 8.f, RaftColor::Deep);
	Pen.NextLayer();
	Pen.Disc(Start, 5.f, Color);

	const float Ring = FMath::SmoothStep(0.75f, 1.f, Reach);
	const float Radius = RingRadius + 14.f * (1.f - Ring) - 5.f * Grip;
	TArray<FVector2f> Loop;
	for (int32 Step = 0; Step <= 36; ++Step)
	{
		Loop.Add(Target + FRaftPainter::Direction(UE_TWO_PI * Step / 36.f) * Radius);
	}
	Pen.Rope(Loop, (bHeld ? RaftColor::Amber : RaftColor::Rope).CopyWithNewOpacity(Ring), 6.f);
}

void SRaftMenu::PaintControls(FRaftPainter& Pen) const
{
	struct FRow { const TCHAR* Key; const TCHAR* Action; };
	static const FRow Deck[] = {
		{ TEXT("W A S D"), TEXT("Yürü") }, { TEXT("Space"), TEXT("Zıpla") }, { TEXT("C"), TEXT("Bakışı değiştir") },
		{ TEXT("E"), TEXT("Dümene ya da motora geç, freni çek") }, { TEXT("F"), TEXT("Modülü sök, al, yere bırak") },
		{ TEXT("R"), TEXT("Elindeki modülü tak ya da ver") }, { TEXT("Tekerlek"), TEXT("Takmadan önce yönünü çevir") }, { TEXT("T"), TEXT("Basılı tut: kayıt noktasına dön") }, { TEXT("P"), TEXT("Duraklat") } };
	static const FRow HelmRows[] = {
		{ TEXT("W S"), TEXT("İleri ve geri gaz") }, { TEXT("A D"), TEXT("Dümeni çevir") }, { TEXT("Shift"), TEXT("Freni çek, bırak") }, { TEXT("E"), TEXT("Kumandayı bırak") } };
	static const FRow HarpoonRows[] = { { TEXT("Sağ tık"), TEXT("Basılı tut: tutunduğun yere çekil") }, { TEXT("Sol tık"), TEXT("Balık yakala") } };

	const float Kept = Pen.Alpha;
	Pen.Alpha *= FMath::SmoothStep(0.f, 0.3f, PageAge);
	const auto Column = [&Pen](const TCHAR* Heading, TConstArrayView<FRow> Rows, float X, float Top)
	{
		constexpr float KeyColumn = 138.f;
		Pen.Text(Heading, FVector2f(X, Top), 32.f, RaftColor::Bone.CopyWithNewOpacity(0.75f), ERaftFont::Text);
		float Y = Top + 60.f;
		for (const FRow& Row : Rows)
		{
			const float Cap = Pen.Key(Row.Key, FString(), FVector2f::ZeroVector, 27.f, RaftColor::Bone, false) - 13.5f;
			Pen.Key(Row.Key, FString(), FVector2f(X + KeyColumn - Cap, Y), 27.f, RaftColor::Bone);
			Pen.Text(Row.Action, FVector2f(X + KeyColumn + 20.f, Y), 30.f, RaftColor::Bone);
			Y += 50.f;
		}
	};
	Column(TEXT("Güvertede"), Deck, Margin, 400.f);
	Column(TEXT("Dümende ve motorda"), HelmRows, Margin + 620.f, 400.f);
	Column(TEXT("Harpun"), HarpoonRows, Margin + 620.f, 700.f);
	Pen.Alpha = Kept;
}
