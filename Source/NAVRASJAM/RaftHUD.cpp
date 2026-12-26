#include "RaftHUD.h"

#include "CanvasItem.h"
#include "Engine/Canvas.h"
#include "Engine/Font.h"
#include "EngineUtils.h"
#include "Fonts/SlateFontInfo.h"
#include "GameFramework/PlayerController.h"
#include "OceanDriftPlank.h"
#include "RaftCharacter.h"
#include "RaftCheckpoint.h"
#include "RaftGate.h"
#include "RaftModules.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	const FLinearColor Lost(1.f, 0.35f, 0.12f);
	const FLinearColor Held(1.f, 0.8f, 0.25f);
}

ARaftHUD::ARaftHUD()
{
	static ConstructorHelpers::FObjectFinder<UFont> Roboto(TEXT("/Engine/EngineFonts/Roboto.Roboto"));
	LabelFont = Roboto.Object;
}

void ARaftHUD::DrawHUD()
{
	Super::DrawHUD();

	const ARaftCharacter* Player = Cast<ARaftCharacter>(GetOwningPawn());
	const AOceanDriftPlank* Raft = Player ? Player->GetRaft() : nullptr;
	if (!Raft || !Canvas)
	{
		return;
	}

	DrawLabel(Player->GetPrompt(), 0.5f, 0.9f, 20, FLinearColor::White, true);
	DrawLabel(Player->GetWarning(), 0.5f, 0.78f, 24, Lost, true);
	DrawModules(*Player, *Raft);

	if (const ARaftGate* Gate = ARaftGate::FindActive(*GetWorld()))
	{
		DrawLabel(Gate->GetObjective(*Player), 0.5f, 0.16f, 20, FLinearColor::White, true);
	}

	// Çekili fren unutulunca motor bozulmuş gibi gelir, bu yüzden her zaman görünür.
	const ARaftBrake* Brake = Raft->FindModule<ARaftBrake>();
	if (Brake && Brake->GetBrake() > 0.f)
	{
		DrawLabel(TEXT("FREN ÇEKİLİ"), 0.5f, 0.73f, 26, Lost, true);
	}

	const URaftCheckpoint* Checkpoint = GetWorld()->GetSubsystem<URaftCheckpoint>();
	const bool bJustSaved = Checkpoint && Checkpoint->GetAge() < 3.0;
	DrawLabel(bJustSaved ? TEXT("Kaydedildi") : TEXT("T (basılı tut)  Kayıt noktasına dön"), 0.03f, 0.94f, 15,
		bJustSaved ? Held : FLinearColor(0.75f, 0.75f, 0.75f), false);

	// Akıntı göstergesi elektriklidir: batarya gidince kaybolur.
	if (Raft->FindModule<ARaftBattery>())
	{
		DrawCurrent(*Raft);
	}

	if (Player->IsAtControls())
	{
		const ARaftMotor* Motor = Raft->FindModule<ARaftMotor>();
		const int32 Percent = Motor ? FMath::RoundToInt(Motor->GetThrottle() * 100.f) : 0;
		const FString Throttle = !Motor ? FString(TEXT("Motor yok")) : Percent == 0 ? FString(TEXT("Boşta"))
			: FString::Printf(TEXT("%s %%%d"), Percent > 0 ? TEXT("İleri") : TEXT("Geri"), FMath::Abs(Percent));
		DrawLabel(FString::Printf(TEXT("%s      Hız %.1f m/s"), *Throttle, Raft->GetVelocity().Size2D() / 100.f), 0.5f, 0.83f, 24, FLinearColor::White, true);
		if (const ARaftRudder* Rudder = Raft->FindModule<ARaftRudder>())
		{
			DrawRudder(*Rudder);
		}
	}
}

void ARaftHUD::DrawModules(const ARaftCharacter& Player, const AOceanDriftPlank& Raft)
{
	float Y = 0.05f;
	const auto Row = [&](const TCHAR* Name, const ARaftModule* Installed, UClass* Class)
	{
		const TCHAR* State = Installed ? TEXT("takılı") : TEXT("YOK");
		FLinearColor Color = Installed ? FLinearColor::White : Lost;
		for (TActorIterator<ARaftModule> It(GetWorld(), Class); It && !Installed; ++It)
		{
			if (It->IsGiven())
			{
				State = TEXT("verildi");
			}
			else if (!It->IsInstalled())
			{
				State = *It == Player.GetCarriedModule() ? TEXT("elinde") : TEXT("yerde");
				Color = Held;
			}
			else if (It->IsAttachedTo(&Raft))
			{
				// Sal modül listesini kendi karesinde yeniler; yeni takılan bir kare "YOK" görünmesin.
				State = TEXT("takılı");
				Color = FLinearColor::White;
			}
		}
		DrawLabel(Name, 0.03f, Y, 18, FLinearColor::White, false);
		DrawLabel(State, 0.09f, Y, 18, Color, false);
		Y += 0.035f;
	};
	Row(TEXT("Dümen"), Raft.FindModule<ARaftRudder>(), ARaftRudder::StaticClass());
	Row(TEXT("Motor"), Raft.FindModule<ARaftMotor>(), ARaftMotor::StaticClass());
	Row(TEXT("Fren"), Raft.FindModule<ARaftBrake>(), ARaftBrake::StaticClass());
	Row(TEXT("Batarya"), Raft.FindModule<ARaftBattery>(), ARaftBattery::StaticClass());
}

void ARaftHUD::DrawCurrent(const AOceanDriftPlank& Raft)
{
	// Ok, akıntının kameraya göre yönünü gösterir: yukarı = baktığın yöne akıyor.
	const FVector Current = Raft.GetDriftVelocity();
	const float Angle = FMath::DegreesToRadians(Current.Rotation().Yaw - PlayerOwner->GetControlRotation().Yaw);
	const FVector2D Along(FMath::Sin(Angle), -FMath::Cos(Angle));
	const FVector2D Side(-Along.Y, Along.X);

	const float Scale = Canvas->SizeY / 1080.f;
	const FVector2D Center(Canvas->SizeX * 0.5f, 70.f * Scale);
	const FVector2D Tip = Center + Along * 34.f * Scale;
	const FVector2D Tail = Center - Along * 34.f * Scale;
	const FVector2D Head = Tip - Along * 20.f * Scale;

	const FLinearColor Color(0.35f, 0.9f, 1.f);
	const auto Line = [&](const FVector2D& From, const FVector2D& To) { DrawLine(From.X, From.Y, To.X, To.Y, Color, 5.f * Scale); };
	Line(Tail, Tip);
	Line(Tip, Head + Side * 15.f * Scale);
	Line(Tip, Head - Side * 15.f * Scale);

	DrawLabel(FString::Printf(TEXT("Akıntı %.1f m/s"), Current.Size2D() / 100.f), 0.5f, 0.11f, 16, Color, true);
}

void ARaftHUD::DrawRudder(const ARaftRudder& Rudder)
{
	const float Scale = Canvas->SizeY / 1080.f;
	const FVector2D Center(Canvas->SizeX * 0.5f, Canvas->SizeY * 0.878f);
	const float HalfWidth = 130.f * Scale;
	const float Offset = HalfWidth * Rudder.GetSteerAngle() / ARaftRudder::MaxSteerAngle;

	const auto Tick = [&](float X, float HalfHeight, const FLinearColor& Color, float Thickness)
	{
		DrawLine(Center.X + X, Center.Y - HalfHeight * Scale, Center.X + X, Center.Y + HalfHeight * Scale, Color, Thickness * Scale);
	};
	const FLinearColor Track(1.f, 1.f, 1.f, 0.45f);
	DrawLine(Center.X - HalfWidth, Center.Y, Center.X + HalfWidth, Center.Y, Track, 3.f * Scale);
	Tick(-HalfWidth, 6.f, Track, 3.f);
	Tick(HalfWidth, 6.f, Track, 3.f);
	Tick(0.f, 6.f, Track, 3.f);
	DrawLine(Center.X, Center.Y, Center.X + Offset, Center.Y, Held, 7.f * Scale);
	Tick(Offset, 11.f, Held, 7.f);
}

void ARaftHUD::DrawLabel(const FString& Text, float X, float Y, int32 FontSize, const FLinearColor& Color, bool bCentered)
{
	if (Text.IsEmpty() || !LabelFont)
	{
		return;
	}

	FCanvasTextItem Item(FVector2D(Canvas->SizeX * X, Canvas->SizeY * Y), FText::FromString(Text), LabelFont, Color);
	Item.SlateFontInfo = FSlateFontInfo(LabelFont, FMath::Max(FontSize * Canvas->SizeY / 1080.f, 9.f), TEXT("Bold"));
	Item.bCentreX = bCentered;
	Item.EnableShadow(FLinearColor(0.f, 0.f, 0.f, 0.8f));
	Canvas->DrawItem(Item);
}
