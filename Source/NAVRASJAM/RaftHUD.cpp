#include "RaftHUD.h"

#include "CanvasItem.h"
#include "Engine/Canvas.h"
#include "Engine/Font.h"
#include "EngineUtils.h"
#include "Fonts/SlateFontInfo.h"
#include "GameFramework/PlayerController.h"
#include "OceanDriftPlank.h"
#include "RaftCharacter.h"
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
	DrawModules(*Player, *Raft);

	// Akıntı göstergesi elektriklidir: batarya gidince kaybolur.
	if (Raft->FindModule<ARaftBattery>())
	{
		DrawCurrent(*Raft);
	}

	if (Player->IsAtControls())
	{
		const ARaftMotor* Motor = Raft->FindModule<ARaftMotor>();
		const FString Throttle = Motor ? FString::Printf(TEXT("Gaz %%%d"), FMath::RoundToInt(Motor->GetThrottle() * 100.f)) : FString(TEXT("Motor yok"));
		DrawLabel(FString::Printf(TEXT("%s      Hız %.1f m/s"), *Throttle, Raft->GetVelocity().Size2D() / 100.f), 0.5f, 0.84f, 24, FLinearColor::White, true);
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
			if (!It->IsInstalled())
			{
				State = *It == Player.GetCarriedModule() ? TEXT("elinde") : TEXT("yerde");
				Color = Held;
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
