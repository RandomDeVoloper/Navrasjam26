#include "SRaftDash.h"

#include "Components/StaticMeshComponent.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "OceanDriftPlank.h"
#include "RaftCharacter.h"
#include "RaftCheckpoint.h"
#include "RaftDashHUD.h"
#include "RaftGate.h"
#include "RaftHarpoon.h"
#include "RaftModules.h"
#include "RaftSettings.h"
#include "RaftUIStyle.h"

namespace
{
	const TCHAR* const ModuleNames[] = { TEXT("Dümen"), TEXT("Motor"), TEXT("Fren"), TEXT("Batarya") };

	// Sol üstteki modül sırası.
	constexpr float FirstDisc = 88.f;
	constexpr float DiscStep = 112.f;
	constexpr float DiscY = 88.f;
	constexpr float DiscRadius = 43.f;

	// Verilen modülün göstergesinin sürüklenip kaybolma süresi, dönenin yerine oturma süresi (sn).
	constexpr float LeaveTime = 4.f;
	constexpr float ArriveTime = 0.9f;

	// Modül adı durum değişince bu kadar görünür kalır (sn).
	constexpr float NameTime = 6.f;

	float Approach(float Value, float Target, float Rate, float DeltaSeconds)
	{
		return FMath::Lerp(Value, Target, 1.f - FMath::Exp(-Rate * DeltaSeconds));
	}

	float ApproachAngle(float Value, float Target, float Rate, float DeltaSeconds)
	{
		return Value + FMath::FindDeltaAngleRadians(Value, Target) * (1.f - FMath::Exp(-Rate * DeltaSeconds));
	}
}

void SRaftDash::Construct(const FArguments& Args)
{
	HUD = Args._HUD;
	Style = Args._Style;
	SetCanTick(true);
	SetVisibility(EVisibility::HitTestInvisible);
	ForceVolatile(true);
}

void SRaftDash::Tick(const FGeometry& Geometry, const double Now, const float RealDelta)
{
	const ARaftDashHUD* Owner = HUD.Get();
	const UWorld* World = Owner ? Owner->GetWorld() : nullptr;
	const ARaftCharacter* Player = Owner ? Owner->GetPlayer() : nullptr;
	const AOceanDriftPlank* Raft = Owner ? Owner->GetRaft() : nullptr;
	Alpha = Raft && Player ? Owner->GetDashAlpha() : 0.f;
	if (Alpha <= 0.f || World->IsPaused())
	{
		return;
	}

	const float DeltaSeconds = FMath::Min(World->GetDeltaSeconds(), 0.1f);
	Time += DeltaSeconds;
	PlayTime += DeltaSeconds;

	UpdateModules(*Owner, DeltaSeconds);
	UpdateCurrent(*Owner, DeltaSeconds);

	const FRotator Tilt = Raft->GetActorRotation();
	const FVector2f SwayTarget = URaftSettings::Get().bCameraSway
		? FVector2f(FMath::Clamp(Tilt.Roll, -8.0, 8.0) * 1.4, FMath::Clamp(Tilt.Pitch, -8.0, 8.0) * 1.4) : FVector2f::ZeroVector;
	Sway = FMath::Lerp(Sway, SwayTarget, 1.f - FMath::Exp(-3.f * DeltaSeconds));

	const ARaftRudder* Rudder = Raft->FindModule<ARaftRudder>();
	const ARaftMotor* Motor = Raft->FindModule<ARaftMotor>();
	const ARaftBrake* BrakeModule = Raft->FindModule<ARaftBrake>();
	Helm = Approach(Helm, Player->IsAtControls() ? 1.f : 0.f, 7.f, DeltaSeconds);
	Steer = Rudder ? Rudder->GetSteerAngle() / ARaftRudder::MaxSteerAngle : 0.f;
	Throttle = Motor ? Motor->GetThrottle() : 0.f;
	Brake = BrakeModule ? BrakeModule->GetBrake() : 0.f;
	Speed = Raft->GetVelocity().Size2D() / 100.0;

	const ARaftGate* Gate = ARaftGate::FindActive(*World);
	const FString NewObjective = Gate ? Gate->GetObjective(*Player) : FString();
	ObjectiveAge += DeltaSeconds;
	if (NewObjective != Objective)
	{
		Objective = NewObjective;
		ObjectiveAge = 0.f;
	}

	const ARaftHarpoon* Harpoon = Player->GetHarpoon();
	const EHarpoonAim Target = Harpoon ? Harpoon->GetAim() : EHarpoonAim::None;
	Aim = Approach(Aim, Target != EHarpoonAim::None && !Harpoon->IsRoping() ? 1.f : 0.f, 10.f, DeltaSeconds);
	AimOn = Approach(AimOn, Target == EHarpoonAim::Anchor || Target == EHarpoonAim::Fish ? 1.f : 0.f, 14.f, DeltaSeconds);
	AimFish = Approach(AimFish, Target == EHarpoonAim::Fish ? 1.f : 0.f, 14.f, DeltaSeconds);
	Catch = Harpoon ? Harpoon->GetCatch() : 0;

	Prompt = Player->GetPrompt();
	const FString NewWarning = Player->GetWarning();
	if (!NewWarning.IsEmpty())
	{
		Warning = NewWarning;
	}
	WarningAlpha = Approach(WarningAlpha, NewWarning.IsEmpty() ? 0.f : 1.f, 12.f, DeltaSeconds);

	Restart = Player->GetRestartAlpha();
	const URaftCheckpoint* Checkpoint = World->GetSubsystem<URaftCheckpoint>();
	SavedAge = Checkpoint ? Checkpoint->GetAge() : 100.f;
}

void SRaftDash::UpdateModules(const ARaftDashHUD& Owner, float DeltaSeconds)
{
	const UClass* const Classes[NumModules] = { ARaftRudder::StaticClass(), ARaftMotor::StaticClass(), ARaftBrake::StaticClass(), ARaftBattery::StaticClass() };
	EState States[NumModules] = { EState::None, EState::None, EState::None, EState::None };
	for (TActorIterator<ARaftModule> It(Owner.GetWorld()); It; ++It)
	{
		for (int32 Index = 0; Index < NumModules; ++Index)
		{
			if (It->IsA(Classes[Index]))
			{
				States[Index] = It->IsGiven() ? EState::Given
					: It->IsInstalled() && It->IsAttachedTo(Owner.GetRaft()) ? EState::Installed
					: *It == Owner.GetPlayer()->GetCarriedModule() ? EState::Carried : EState::Ground;
			}
		}
	}

	for (int32 Index = 0; Index < NumModules; ++Index)
	{
		FModuleGauge& Gauge = Modules[Index];
		Gauge.Age += DeltaSeconds;
		if (Gauge.State != States[Index])
		{
			Gauge.State = States[Index];
			Gauge.Age = 0.f;
		}
		const bool bGone = Gauge.State == EState::Given || Gauge.State == EState::None;
		Gauge.Here = FMath::FInterpConstantTo(Gauge.Here, bGone ? 0.f : 1.f, DeltaSeconds, 1.f / (bGone ? LeaveTime : ArriveTime));
	}
}

void SRaftDash::UpdateCurrent(const ARaftDashHUD& Owner, float DeltaSeconds)
{
	const FVector Flow = Owner.GetRaft()->GetDriftVelocity();
	const APlayerController* Controller = Owner.GetOwningPlayerController();
	const double ViewYaw = Controller ? Controller->GetControlRotation().Yaw : 0.0;
	const bool bPowered = Owner.GetRaft()->FindModule<ARaftBattery>() != nullptr;

	NorthAngle = FMath::UnwindRadians(FMath::DegreesToRadians(-ViewYaw));
	CurrentSpeed = Approach(CurrentSpeed, Flow.Size2D() / 100.0, 3.f, DeltaSeconds);
	Power = Approach(Power, bPowered ? 1.f : 0.f, bPowered ? 4.f : 1.6f, DeltaSeconds);

	if (bPowered)
	{
		CurrentAngle = ApproachAngle(CurrentAngle, FMath::DegreesToRadians(Flow.Rotation().Yaw - ViewYaw), 6.f, DeltaSeconds);
		CurrentTurn = 0.f;
	}
	else
	{
		// Elektriği kesilen ibre ağırlığıyla aşağı düşer ve salınarak durur.
		CurrentTurn += (FMath::Sin(CurrentAngle) * 14.f - CurrentTurn * 1.8f) * DeltaSeconds;
		CurrentAngle = FMath::UnwindRadians(CurrentAngle + CurrentTurn * DeltaSeconds);
	}
}

int32 SRaftDash::OnPaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Clip, FSlateWindowElementList& Out,
	int32 Layer, const FWidgetStyle& WidgetStyle, bool bParentEnabled) const
{
	const ARaftDashHUD* Owner = HUD.Get();
	if (!Owner || Owner->GetPhase() == ARaftDashHUD::EPhase::Paused)
	{
		return Layer;
	}
	FRaftPainter Pen(*Style, Geometry, Out, Layer);
	if (Owner->GetPhase() == ARaftDashHUD::EPhase::Finished)
	{
		PaintFinish(Pen, Owner->GetFinishTime());
		return Pen.GetLayer() + 4;
	}
	if (Alpha <= 0.f)
	{
		return Layer;
	}

	// Göstergeler oyuna girerken kenarlardan yerine kayar.
	const float Entry = 1.f - FMath::InterpEaseOut(0.f, 1.f, Alpha, 3.f);

	Pen.Alpha = Alpha;
	Pen.Offset = Sway + FVector2f(0.f, -120.f * Entry);
	PaintModules(Pen);
	Pen.Offset = Sway + FVector2f(-180.f * Entry, 60.f * Entry);
	PaintCurrent(Pen);

	Pen.Offset = FVector2f(0.f, -60.f * Entry);
	PaintObjective(Pen);
	Pen.Offset = FVector2f(0.f, 60.f * Entry);
	PaintHelm(Pen);
	Pen.Alpha = Alpha;
	Pen.Offset = FVector2f::ZeroVector;
	PaintAim(Pen);
	Pen.Offset = FVector2f(0.f, 60.f * Entry);
	PaintPrompt(Pen);
	PaintCheckpoint(Pen);
	return Pen.GetLayer() + 4;
}

void SRaftDash::PaintFinish(FRaftPainter& Pen, float FinishTime) const
{
	const FVector2f Middle = Pen.Size * 0.5f;

	// Yazı okunsun diye önce hafif perde, sonunda tam karanlık.
	const float Veil = 0.45f * FMath::SmoothStep(0.3f, 1.6f, FinishTime);
	const float Black = FMath::SmoothStep(6.2f, 8.4f, FinishTime);
	Pen.Plate(Middle, Pen.Size * 1.1f, RaftColor::Deep.CopyWithNewOpacity(Veil));
	Pen.NextLayer();

	const float Title = FMath::SmoothStep(0.8f, 1.8f, FinishTime);
	const float Line = FMath::SmoothStep(2.2f, 3.2f, FinishTime);
	Pen.Text(TEXT("Fenere ulaştın"), Middle + FVector2f(0.f, -40.f + 24.f * (1.f - Title)), 104.f, RaftColor::Bone.CopyWithNewOpacity(Title), ERaftFont::Strong, ERaftAlign::Center);
	Pen.Text(TEXT("Kontrolü bıraktın, akıntı seni getirdi."), Middle + FVector2f(0.f, 52.f), 38.f, RaftColor::Current.CopyWithNewOpacity(Line), ERaftFont::Text, ERaftAlign::Center);
	if (Catch > 0)
	{
		const float Tally = FMath::SmoothStep(3.0f, 4.0f, FinishTime);
		Pen.Text(FString::Printf(TEXT("Yolda tuttuğun balık: %d"), Catch), Middle + FVector2f(0.f, 112.f), 30.f, RaftColor::Bone.CopyWithNewOpacity(0.85f * Tally), ERaftFont::Text, ERaftAlign::Center);
	}
	Pen.NextLayer();
	Pen.NextLayer();
	Pen.Plate(Middle, Pen.Size * 1.1f, FLinearColor(0.f, 0.f, 0.f, Black));
}

void SRaftDash::PaintModules(FRaftPainter& Pen) const
{
	// Diskler bir halata dizili; verilen modülün yerinde halat açıkta kalır.
	const float RopeEnd = FirstDisc + DiscStep * (NumModules - 1);
	TArray<FVector2f> Points;
	for (float X = -10.f; X <= RopeEnd; X += 14.f)
	{
		Points.Emplace(X, DiscY + 2.5f * FMath::Sin(X * 0.03f + Time * 1.3f));
	}
	Pen.Rope(Points, RaftColor::Rope, 5.f);
	Pen.NextLayer();

	for (int32 Index = 0; Index < NumModules; ++Index)
	{
		const FModuleGauge& Gauge = Modules[Index];
		const FVector2f Slot(FirstDisc + DiscStep * Index, DiscY + 2.f * FMath::Sin(Time * 1.3f + Index));
		const bool bGone = Gauge.State == EState::Given || Gauge.State == EState::None;
		const bool bLoose = Gauge.State == EState::Carried || Gauge.State == EState::Ground;
		const bool bPulled = Index == int32(ERaftIcon::Brake) && Brake > 0.f;

		// Boş yuva: kopan göstergenin yeri kesikli çemberle kalır.
		if (Gauge.Here < 1.f || bGone)
		{
			const float Empty = Pen.Alpha;
			Pen.Alpha *= 1.f - Gauge.Here * 0.9f;
			Pen.DashedRing(Slot, DiscRadius - 3.f, 9, RaftColor::Deep.CopyWithNewOpacity(0.6f), 7.f);
			Pen.NextLayer();
			Pen.DashedRing(Slot, DiscRadius - 3.f, 9, RaftColor::Bone, 3.f);
			Pen.Alpha = Empty;
		}
		Pen.NextLayer();

		// Gösterge: verilince akıntının ekrandaki yönüne sürüklenir, dönerek uzaklaşır.
		if (Gauge.Here > 0.f)
		{
			const float Gone = bGone ? 1.f - Gauge.Here : 0.f;
			const float Arrive = bGone ? 0.f : 1.f - FMath::InterpEaseOut(0.f, 1.f, Gauge.Here, 3.f);
			FVector2f Away = FRaftPainter::Direction(CurrentAngle);
			Away = (Away + FVector2f(0.5f, 0.7f)).GetSafeNormal(); // Köşedeyiz: ekranın içine doğru gitsin ki görülsün.
			FVector2f Center = Slot + Away * (520.f * Gone * Gone + 90.f * Gone) + FVector2f(0.f, 16.f * FMath::Sin(Gone * 11.f) * FMath::Min(Gone * 4.f, 1.f));
			Center += FVector2f(-160.f, 0.f) * Arrive;

			// Eldeki modülün göstergesi yuvasından kalkar.
			const float Lift = bLoose ? FMath::InterpEaseOut(0.f, 1.f, FMath::Min(Gauge.Age * 4.f, 1.f), 2.f) : 0.f;
			Center.Y -= Lift * (Gauge.State == EState::Carried ? 9.f : 0.f);

			const float Kept = Pen.Alpha;
			Pen.Alpha *= FMath::Clamp(Gauge.Here * 2.2f, 0.f, 1.f);
			float Turn = Gone * 2.4f;
			Pen.Icon(ERaftIcon::Bezel, Center, DiscRadius * 2.f, FLinearColor::White, Turn);
			Pen.NextLayer();
			Pen.NextLayer();
			if (bPulled)
			{
				Pen.Disc(Center, DiscRadius * 0.8f, RaftColor::Coral.CopyWithNewOpacity(0.9f * Brake));
				Pen.NextLayer();
			}
			// Durum yalnız renkle değil biçimle de okunur: elindeyken tam halka, yerdeyken dönen kesikli halka.
			if (Gauge.State == EState::Ground)
			{
				Pen.DashedRing(Center, DiscRadius + 5.f, 10, RaftColor::Amber, 4.f, Time * 0.4f);
			}
			else if (Gauge.State == EState::Carried)
			{
				Pen.Arc(Center, DiscRadius + 5.f, 0.f, UE_TWO_PI, RaftColor::Amber, 4.f);
			}

			FVector2f Shake = FVector2f::ZeroVector;
			if (Index == int32(ERaftIcon::Rudder))
			{
				Turn += Steer * 1.5f;
			}
			else if (Index == int32(ERaftIcon::Motor))
			{
				Shake = FVector2f(FMath::Sin(Time * 61.f), FMath::Cos(Time * 47.f)) * 1.3f * FMath::Abs(Throttle);
			}
			const FLinearColor Tint = bLoose ? RaftColor::Amber : FLinearColor::White;
			Pen.Icon(ERaftIcon(Index), Center + Shake, DiscRadius * 1.14f, Tint, Turn);
			Pen.Alpha = Kept;
		}

		// Ad ve durum: takılıyken yalnız yeni takıldığında, yoksa hep görünür.
		const bool bInstalled = Gauge.State == EState::Installed;
		const float NameAlpha = bPulled || !bInstalled ? 1.f : FMath::Clamp(NameTime - Gauge.Age, 0.f, 1.f);
		const TCHAR* State = bPulled ? TEXT("çekili") : Gauge.State == EState::Carried ? TEXT("elinde") : Gauge.State == EState::Ground ? TEXT("yerde")
			: Gauge.State == EState::Given ? TEXT("verildi") : Gauge.State == EState::None ? TEXT("yok") : TEXT("");
		const FLinearColor StateColor = bPulled ? RaftColor::Coral : bLoose ? RaftColor::Amber : RaftColor::Bone;
		const FVector2f Label(Slot.X, DiscY + DiscRadius + 19.f);
		Pen.Text(ModuleNames[Index], Label, 21.f, RaftColor::Bone.CopyWithNewOpacity(NameAlpha), ERaftFont::Text, ERaftAlign::Center, 0.f, 0.85f);
		Pen.Text(State, Label + FVector2f(0.f, 23.f), 21.f, StateColor.CopyWithNewOpacity(NameAlpha), ERaftFont::Strong, ERaftAlign::Center, 0.f, 0.85f);
	}
}

void SRaftDash::PaintCurrent(FRaftPainter& Pen) const
{
	constexpr float Radius = 78.f;
	const FVector2f Center(150.f, Pen.Size.Y - 148.f);
	const float Kept = Pen.Alpha;

	Pen.Icon(ERaftIcon::Bezel, Center, (Radius + 40.f) * 2.f);
	Pen.NextLayer();
	Pen.NextLayer();
	Pen.Alpha = Kept * FMath::Lerp(0.35f, 1.f, Power);
	Pen.Icon(ERaftIcon::Compass, Center, Radius * 2.38f, FLinearColor::White, NorthAngle);
	Pen.NextLayer();

	// İbre akıntı hızlandıkça uzar.
	const float Length = FMath::GetMappedRangeValueClamped(FVector2f(0.f, 3.f), FVector2f(0.66f, 0.98f), CurrentSpeed);
	Pen.Icon(ERaftIcon::Arrow, Center, Radius * 2.f * Length, FMath::Lerp(FLinearColor(0.35f, 0.35f, 0.35f, 1.f), FLinearColor::White, Power), CurrentAngle);
	Pen.Alpha = Kept;

	const FVector2f Side(Center.X + Radius + 58.f, Center.Y);
	if (Power > 0.5f)
	{
		const float Shown = (Power - 0.5f) * 2.f;
		Pen.Text(FString::Printf(TEXT("%.1f"), CurrentSpeed), Side + FVector2f(0.f, -10.f), 50.f, RaftColor::Current.CopyWithNewOpacity(Shown), ERaftFont::Strong, ERaftAlign::Left, 0.f, 0.8f);
		Pen.Text(TEXT("m/s akıntı"), Side + FVector2f(0.f, 27.f), 21.f, RaftColor::Bone.CopyWithNewOpacity(Shown), ERaftFont::Text, ERaftAlign::Left, 0.f, 0.85f);
	}
	else
	{
		Pen.Text(TEXT("batarya yok"), Side, 22.f, RaftColor::Bone.CopyWithNewOpacity((0.5f - Power) * 1.8f), ERaftFont::Text, ERaftAlign::Left, 0.f, 0.85f);
	}
}

void SRaftDash::PaintHelm(FRaftPainter& Pen) const
{
	if (Helm < 0.01f)
	{
		return;
	}
	const float Kept = Pen.Alpha;
	Pen.Alpha *= Helm;
	const FVector2f Center(Pen.Size.X * 0.5f, Pen.Size.Y - 196.f + 40.f * (1.f - Helm));
	const FModuleGauge& Rudder = Modules[int32(ERaftIcon::Rudder)];
	const FModuleGauge& Motor = Modules[int32(ERaftIcon::Motor)];

	// Zemin: üç göstergenin altında tek bir koyu omurga.
	Pen.Plate(Center + FVector2f(0.f, 6.f), FVector2f(420.f, 92.f), RaftColor::Deep.CopyWithNewOpacity(0.55f));
	Pen.Disc(Center, 78.f, RaftColor::Deep.CopyWithNewOpacity(0.55f));
	Pen.NextLayer();

	// Dümen: simit gerçek dümenle döner, üstündeki boncuk kanadın açısını gösterir.
	constexpr float Sweep = 1.05f;
	constexpr float ArcRadius = 92.f;
	if (Rudder.State == EState::Installed)
	{
		Pen.Arc(Center, ArcRadius, -Sweep, Sweep, RaftColor::Deep.CopyWithNewOpacity(0.6f), 9.f);
		Pen.NextLayer();
		Pen.Arc(Center, ArcRadius, -Sweep, Sweep, RaftColor::Bone.CopyWithNewOpacity(0.8f), 3.f);
		for (const float Tick : { -1.f, -0.5f, 0.f, 0.5f, 1.f })
		{
			const FVector2f Along = FRaftPainter::Direction(Tick * Sweep);
			Pen.Line(Center + Along * (ArcRadius - 5.f), Center + Along * (ArcRadius + (Tick == 0.f ? 11.f : 5.f)), RaftColor::Bone, 3.f);
		}
		if (FMath::Abs(Steer) > 0.01f)
		{
			Pen.Arc(Center, ArcRadius, 0.f, Steer * Sweep, RaftColor::Amber, 6.f);
		}
		Pen.NextLayer();
		Pen.Disc(Center + FRaftPainter::Direction(Steer * Sweep) * ArcRadius, 9.f, RaftColor::Amber);
		Pen.Icon(ERaftIcon::Rudder, Center, 124.f, FLinearColor::White, Steer * 1.527f);
	}
	else
	{
		Pen.DashedRing(Center, 56.f, 16, RaftColor::Bone.CopyWithNewOpacity(0.6f), 2.5f);
		Pen.Text(TEXT("yön akıntıda"), Center, 23.f, RaftColor::Bone, ERaftFont::Text, ERaftAlign::Center);
	}

	// Hız.
	const FVector2f SpeedPlace(Center.X - 104.f, Center.Y);
	Pen.Text(FString::Printf(TEXT("%.1f"), Speed), SpeedPlace + FVector2f(0.f, -6.f), 52.f, RaftColor::Bone, ERaftFont::Strong, ERaftAlign::Right);
	Pen.Text(TEXT("m/s hız"), SpeedPlace + FVector2f(0.f, 32.f), 20.f, RaftColor::Bone.CopyWithNewOpacity(0.85f), ERaftFont::Text, ERaftAlign::Right);

	// Gaz: makine telgrafı gibi dikey kol. Ortası boş, üstü ileri, altı geri.
	const FVector2f Lever(Center.X + 122.f, Center.Y + 6.f);
	constexpr float Travel = 34.f;
	if (Motor.State == EState::Installed)
	{
		Pen.Line(Lever - FVector2f(0.f, Travel), Lever + FVector2f(0.f, Travel), RaftColor::Bone.CopyWithNewOpacity(0.7f), 4.f);
		Pen.Line(Lever - FVector2f(9.f, 0.f), Lever + FVector2f(9.f, 0.f), RaftColor::Bone, 2.5f);
		Pen.Line(Lever, Lever - FVector2f(0.f, Travel * Throttle), RaftColor::Amber, 6.f);
		Pen.NextLayer();
		const bool bIdle = FMath::Abs(Throttle) < 0.005f;
		Pen.Plate(Lever - FVector2f(0.f, Travel * Throttle), FVector2f(30.f, 11.f), bIdle ? RaftColor::Bone : RaftColor::Amber);
		Pen.Text(bIdle ? TEXT("Boşta") : Throttle > 0.f ? TEXT("İleri") : TEXT("Geri"), Lever + FVector2f(26.f, bIdle ? 0.f : -13.f), 23.f, RaftColor::Bone, ERaftFont::Text);
		if (!bIdle)
		{
			Pen.Text(FString::Printf(TEXT("%%%d"), FMath::Abs(FMath::RoundToInt(Throttle * 100.f))), Lever + FVector2f(26.f, 13.f), 26.f, RaftColor::Amber, ERaftFont::Strong);
		}
	}
	else
	{
		Pen.Text(TEXT("motor yok"), Lever + FVector2f(-12.f, 0.f), 22.f, RaftColor::Bone.CopyWithNewOpacity(0.85f));
	}
	Pen.Alpha = Kept;
}

void SRaftDash::PaintObjective(FRaftPainter& Pen) const
{
	if (Objective.IsEmpty())
	{
		return;
	}
	const float Kept = Pen.Alpha;
	const float Fresh = 1.f - FMath::SmoothStep(1.5f, 4.f, ObjectiveAge);
	const float Appear = FMath::SmoothStep(0.f, 0.45f, ObjectiveAge);
	Pen.Alpha *= Appear;

	// Uzun hedef iki satıra bölünür: ortaya en yakın boşluktan.
	constexpr float Height = 29.f;
	TArray<FString> Rows = { Objective };
	if (Pen.Measure(Objective, Height) > 640.f)
	{
		int32 Split = INDEX_NONE;
		for (int32 Index = 0; Index < Objective.Len(); ++Index)
		{
			if (Objective[Index] == TEXT(' ') && (Split == INDEX_NONE || FMath::Abs(Index - Objective.Len() / 2) < FMath::Abs(Split - Objective.Len() / 2)))
			{
				Split = Index;
			}
		}
		if (Split != INDEX_NONE)
		{
			Rows = { Objective.Left(Split), Objective.Mid(Split + 1) };
		}
	}

	const FLinearColor Color = FMath::Lerp(RaftColor::Bone, RaftColor::Amber, Fresh * 0.85f);
	FVector2f Spot(Pen.Size.X * 0.5f, 62.f - 14.f * (1.f - Appear));
	for (const FString& Row : Rows)
	{
		Pen.Text(Row, Spot, Height, Color, ERaftFont::Text, ERaftAlign::Center, 0.f, 0.9f);
		Spot.Y += Height * 1.18f;
	}

	// Altındaki su çizgisi: yeni hedefte dalgalanır, sonra durulur.
	TArray<FVector2f> Points;
	const float Width = 70.f + 70.f * Fresh;
	for (float X = -Width; X <= Width; X += 6.f)
	{
		Points.Emplace(Spot.X + X, Spot.Y + (1.5f + 5.f * Fresh) * FMath::Sin(X * 0.09f - Time * 2.6f) * FMath::Cos(X / Width * UE_HALF_PI));
	}
	Pen.Lines(Points, RaftColor::Deep.CopyWithNewOpacity(0.45f), 6.f);
	Pen.Lines(MoveTemp(Points), RaftColor::Current, 2.5f);
	Pen.Alpha = Kept;
}

void SRaftDash::PaintAim(FRaftPainter& Pen) const
{
	if (Aim < 0.01f)
	{
		return;
	}
	const FVector2f Middle = Pen.Size * 0.5f;
	const FLinearColor Color = FMath::Lerp(RaftColor::Bone, RaftColor::Coral, AimFish);
	Pen.NextLayer();
	Pen.Disc(Middle, 4.5f, RaftColor::Deep.CopyWithNewOpacity(0.55f * Aim));
	Pen.NextLayer();
	Pen.Disc(Middle, 2.8f, Color.CopyWithNewOpacity((0.55f + 0.45f * AimOn) * Aim));
	if (AimOn > 0.01f)
	{
		const float Radius = 26.f - 10.f * AimOn;
		Pen.Arc(Middle, Radius, 0.f, UE_TWO_PI, RaftColor::Deep.CopyWithNewOpacity(0.45f * AimOn * Aim), 5.f);
		Pen.NextLayer();
		Pen.Arc(Middle, Radius, 0.f, UE_TWO_PI, Color.CopyWithNewOpacity(AimOn * Aim), 2.5f);
	}
}

void SRaftDash::PaintPrompt(FRaftPainter& Pen) const
{
	Pen.NextLayer();
	const float Middle = Pen.Size.X * 0.5f;

	// GetPrompt satırı "tuş  iş      tuş  iş" biçiminde gelir; tuşları kapağa çeviriyoruz.
	TArray<TPair<FString, FString>> Keys;
	TArray<FString> Parts;
	Prompt.ParseIntoArray(Parts, TEXT("      "));
	for (FString& Part : Parts)
	{
		FString Name;
		FString Action;
		Part.TrimStartAndEndInline();
		if (!Part.Split(TEXT("  "), &Name, &Action))
		{
			Action = Part;
		}
		Name.ReplaceInline(TEXT("Left Shift"), TEXT("Shift"));
		Keys.Emplace(Name, Action.TrimStart());
	}

	constexpr float Height = 25.f;
	constexpr float Gap = 34.f;
	float Total = Gap * FMath::Max(Keys.Num() - 1, 0);
	for (const TPair<FString, FString>& Key : Keys)
	{
		Total += Pen.Key(Key.Key, Key.Value, FVector2f::ZeroVector, Height, RaftColor::Bone, /*bDraw=*/false);
	}
	FVector2f Spot(Middle - Total * 0.5f, Pen.Size.Y - 66.f);
	for (const TPair<FString, FString>& Key : Keys)
	{
		Spot.X += Pen.Key(Key.Key, Key.Value, Spot, Height, RaftColor::Bone) + Gap;
	}

	// Uyarılar kumanda göstergesinin üstünde durur. Çekili fren unutulunca motor bozulmuş gibi gelir, o yüzden hep yazılır.
	const float Kept = Pen.Alpha;
	float Row = Pen.Size.Y - 146.f - 190.f * Helm;
	const auto Sign = [&](const FString& Text, float Shown)
	{
		constexpr float SignHeight = 29.f;
		const float Width = Pen.Measure(Text, SignHeight, ERaftFont::Strong);
		Pen.Alpha = Kept * Shown;
		Pen.Plate(FVector2f(Middle, Row), FVector2f(Width + 52.f, 50.f), RaftColor::Deep.CopyWithNewOpacity(0.78f));
		Pen.NextLayer();
		Pen.Plate(FVector2f(Middle - Width * 0.5f - 21.f, Row), FVector2f(6.f, 34.f), RaftColor::Coral);
		Pen.Text(Text, FVector2f(Middle + 4.f, Row), SignHeight, RaftColor::Bone, ERaftFont::Strong, ERaftAlign::Center, 0.f, 0.f);
		Row -= 60.f * Shown;
	};
	if (Brake > 0.f)
	{
		Sign(TEXT("Fren çekili"), Brake);
	}
	if (WarningAlpha > 0.01f)
	{
		Sign(Warning, WarningAlpha);
	}
	Pen.Alpha = Kept;
}

void SRaftDash::PaintCheckpoint(FRaftPainter& Pen) const
{
	const float Kept = Pen.Alpha;
	const float Right = Pen.Size.X - 52.f;
	const float Bottom = Pen.Size.Y - 66.f;
	constexpr float Height = 22.f;

	// Kısa süre tam görünür, sonra göz almasın diye solar; tuşa basılınca geri gelir.
	const float Calm = FMath::Lerp(1.f, 0.55f, FMath::SmoothStep(10.f, 14.f, PlayTime));
	Pen.Alpha = Kept * FMath::Max(Calm, FMath::Min(Restart * 4.f, 1.f));

	const FString Label = TEXT("Kayıt noktasına dön");
	const float LabelWidth = Pen.Measure(Label, Height);
	const FVector2f Ring(Right - LabelWidth - 36.f, Bottom);
	Pen.Text(Label, FVector2f(Right, Bottom), Height, RaftColor::Bone, ERaftFont::Text, ERaftAlign::Right, 0.f, 0.85f);
	Pen.Disc(Ring, 20.f, RaftColor::Deep.CopyWithNewOpacity(0.7f));
	Pen.NextLayer();
	Pen.Arc(Ring, 20.f, 0.f, UE_TWO_PI, RaftColor::Bone.CopyWithNewOpacity(0.5f), 2.f);
	Pen.Text(TEXT("T"), Ring, 24.f, RaftColor::Bone, ERaftFont::Strong, ERaftAlign::Center, 0.f, 0.f);
	if (Restart > 0.f)
	{
		Pen.Arc(Ring, 20.f, 0.f, UE_TWO_PI * Restart, RaftColor::Amber, 5.f);
	}

	const FString Pause = TEXT("Duraklat");
	const float PauseWidth = Pen.Measure(Pause, Height);
	Pen.Text(Pause, FVector2f(Right, Bottom - 48.f), Height, RaftColor::Bone, ERaftFont::Text, ERaftAlign::Right, 0.f, 0.85f);
	const FVector2f PauseKey(Right - PauseWidth - 36.f, Bottom - 48.f);
	Pen.Disc(PauseKey, 20.f, RaftColor::Deep.CopyWithNewOpacity(0.7f));
	Pen.NextLayer();
	Pen.Arc(PauseKey, 20.f, 0.f, UE_TWO_PI, RaftColor::Bone.CopyWithNewOpacity(0.5f), 2.f);
	Pen.Text(TEXT("P"), PauseKey, 24.f, RaftColor::Bone, ERaftFont::Strong, ERaftAlign::Center, 0.f, 0.f);

	// Oyunun başındaki ilk kayıt sessiz geçer.
	if (SavedAge < 3.f && PlayTime > 4.f)
	{
		Pen.Alpha = Kept * FMath::Min(1.f, FMath::Min(SavedAge * 5.f, (3.f - SavedAge) * 2.f));
		Pen.Text(TEXT("Kaydedildi"), FVector2f(Right, Bottom - 98.f), 28.f, RaftColor::Amber, ERaftFont::Strong, ERaftAlign::Right, 0.f, 0.9f);
	}
	Pen.Alpha = Kept;
}
