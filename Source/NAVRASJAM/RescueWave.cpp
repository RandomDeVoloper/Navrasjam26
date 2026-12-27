#include "RescueWave.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "CurrentZone.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "OceanDriftPlank.h"
#include "OceanWater.h"
#include "RaftCharacter.h"
#include "RaftGate.h"
#include "RaftModules.h"
#include "SwingBarrier.h"
#include "UObject/ConstructorHelpers.h"
#include "WaterBodyComponent.h"

namespace
{
	// Sal bu kadar süre ilerleyemezse dalga gelir (sn). Bundan az yer değiştirmek ilerlemek sayılmaz (cm).
	constexpr float StuckLimit = 10.f;
	constexpr double ProgressDistance = 200.0;

	// Dalga yetmediyse sayaç buradan devam eder, ikinci dalga daha çabuk gelir (sn).
	constexpr float RetryHeadStart = 4.f;

	// Çevreye bakma aralığı (sn), bakılan uzaklık, bakan kürenin yarıçapı ve değiyor sayılan boşluk (cm).
	constexpr float LookInterval = 0.25f;
	constexpr double LookDistance = 900.0;
	constexpr double LookRadius = 80.0;
	constexpr double TouchGap = 100.0;

	// Gaz bundan azsa ve akıntı bundan yavaşsa sal zaten bir yere gitmiyordur.
	constexpr float MinThrottle = 0.15f;
	constexpr double MinRouteSpeed = 40.0;

	// Dalga en çok bu kadar uzaktan çıkar; arkada kaya varsa daha yakından (cm).
	constexpr double MaxStart = 1800.0;
	constexpr double MinStart = 700.0;

	constexpr double RollSpeed = 750.0;
	constexpr double WaveHeight = 75.0;
	constexpr double HalfThickness = 260.0;
	constexpr double HalfLength = 1300.0;

	// Dalga sudan bu sürede yükselir, tepesi salı bu kadar geçince söner (sn, cm).
	constexpr float RiseTime = 0.8f;
	constexpr double FadeStart = 500.0;
	constexpr double FadeEnd = 1500.0;

	// Tepe sala bu kadar yaklaşınca itmeye başlar (cm), bu kadar iter (sn).
	constexpr double HitDistance = 650.0;
	constexpr float PushLength = 2.6f;

	// İtilen salın hızı (cm/sn) ve en büyük ivme (cm/sn²). Motorun tam gazından (~440) büyük olmalı.
	constexpr double PushSpeed = 280.0;
	constexpr double PushGain = 4.0;
	constexpr double MaxPush = 1100.0;

	// Bu kadar itildikten sonra (sn) hâlâ bu kadar kıpırdamadıysa (cm) gömülmüştür, kayadan geçirilir.
	constexpr float JamTime = 0.7f;
	constexpr double JamDistance = 40.0;

	// Dönüş hızı (rad/sn) ve ivmesi (rad/sn²).
	constexpr double TurnSpeed = 0.7;
	constexpr double TurnGain = 4.0;
	constexpr double RescueWaveMaxTurn = 2.5;

	// Aynı yerde sayılan uzaklık (cm), her yeni dalganın güç artışı ve sınırı.
	constexpr double SameSpot = 600.0;
	constexpr double StrengthStep = 0.35;
	constexpr double MaxStrength = 1.7;

	// Köpük: tepeye göre sıraların yeri (cm), sıradaki parça sayısı ve parçanın boyutu (cm).
	constexpr double FoamRows[] = { -40.0, 30.0, 110.0 };
	constexpr int32 FoamPerRow = 22;
	const FVector FoamSize(210.0, 42.0, 100.0);
	constexpr double RescueWaveFoamLift = 9.0;
}

ARescueWave::ARescueWave()
{
	PrimaryActorTick.bCanEverTick = true;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
	SetActorEnableCollision(false);

	const auto SetUp = [this](UStaticMeshComponent& Part)
	{
		Part.SetupAttachment(GetRootComponent());
		Part.SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part.SetCanEverAffectNavigation(false);
		Part.SetCastShadow(false);
		Part.SetVisibility(false);
	};
	Swell = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Swell"));
	SetUp(*Swell);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	Swell->SetStaticMesh(Sphere.Object);
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> SwellMaterial(TEXT("/Game/CtrlDrift/Art/Ocean/M_Dalga.M_Dalga"));
	Swell->SetMaterial(0, SwellMaterial.Object);

	Foam = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Foam"));
	SetUp(*Foam);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Plane(TEXT("/Engine/BasicShapes/Plane.Plane"));
	Foam->SetStaticMesh(Plane.Object);
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> FoamMaterial(TEXT("/Game/CtrlDrift/Art/Ocean/M_CurrentFoam.M_CurrentFoam"));
	Foam->SetMaterial(0, FoamMaterial.Object);
}

void ARescueWave::BeginPlay()
{
	Super::BeginPlay();
	Water = OceanWater::Find(*GetWorld());
	TArray<FTransform> Hidden;
	Hidden.Init(FTransform(FQuat::Identity, FVector::ZeroVector, FVector::ZeroVector), UE_ARRAY_COUNT(FoamRows) * FoamPerRow);
	Foam->AddInstances(Hidden, /*bShouldReturnIndices=*/false);
}

void ARescueWave::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!Raft.IsValid())
	{
		return;
	}
	if (bRolling)
	{
		Roll(DeltaSeconds);
	}
	else
	{
		UpdateStuck(DeltaSeconds);
	}
}

FVector ARescueWave::GetWay(int32 Index)
{
	return FRotator(0.0, 360.0 * Index / NumWays, 0.0).Vector();
}

FVector ARescueWave::GetRoute() const
{
	FVector Flow = FVector::ZeroVector;
	const FVector Location = Raft->GetDeckLocation();
	for (TActorIterator<ACurrentZone> It(GetWorld()); It; ++It)
	{
		Flow += It->GetFlow(Location) * It->GetWeight(Location);
	}
	return FVector(Flow.X, Flow.Y, 0.0);
}

void ARescueWave::LookAround(TStaticArray<double, NumWays>& OutRoom, bool& bOutTouching, bool& bOutWaiting) const
{
	bOutTouching = false;
	bOutWaiting = false;

	TArray<AActor*> Aboard;
	Raft->GetAttachedActors(Aboard, /*bResetArray=*/true, /*bRecursivelyIncludeAttachedActors=*/true);
	FCollisionQueryParams Params(NAME_None, /*bTraceComplex=*/false, Raft.Get());
	Params.AddIgnoredActors(Aboard);
	Params.AddIgnoredActor(UGameplayStatics::GetPlayerPawn(this, 0));

	const UStaticMeshComponent* Body = Raft->GetBody();
	const FVector Center = Body->Bounds.Origin;
	const FVector Half = Raft->GetHalfSize();
	const double Yaw = FMath::DegreesToRadians(Body->GetComponentRotation().Yaw);
	for (int32 Index = 0; Index < NumWays; ++Index)
	{
		// Salın kenarı bu yönde ortadan ne kadar uzakta.
		const FVector Way = GetWay(Index);
		const double Angle = UE_DOUBLE_TWO_PI * Index / NumWays - Yaw;
		const double Edge = FMath::Min(Half.X / FMath::Max(FMath::Abs(FMath::Cos(Angle)), 0.001), Half.Y / FMath::Max(FMath::Abs(FMath::Sin(Angle)), 0.001));

		FHitResult Hit;
		OutRoom[Index] = LookDistance;
		if (GetWorld()->SweepSingleByProfile(Hit, Center, Center + Way * (Edge + LookDistance - LookRadius), FQuat::Identity,
			Body->GetCollisionProfileName(), FCollisionShape::MakeSphere(LookRadius), Params))
		{
			OutRoom[Index] = FMath::Clamp(Hit.Distance + LookRadius - Edge, 0.0, LookDistance);
			if (OutRoom[Index] < TouchGap)
			{
				bOutTouching = true;
				const ASwingBarrier* Barrier = Cast<ASwingBarrier>(Hit.GetActor());
				const ARaftGate* Gate = Cast<ARaftGate>(Hit.GetActor());
				bOutWaiting |= (Barrier && Barrier->GetOpenness() < 1.f) || (Gate && Gate->GetOpenness() < 1.f);
			}
		}
	}
}

void ARescueWave::UpdateStuck(float DeltaSeconds)
{
	const FVector Location = Raft->GetDeckLocation();
	if (FVector::Dist2D(Location, Anchor) > ProgressDistance)
	{
		Anchor = Location;
		StuckTime = 0.f;
	}

	LookTimer += DeltaSeconds;
	if (LookTimer < LookInterval)
	{
		return;
	}
	const float Passed = LookTimer;
	LookTimer = 0.f;

	// Önce ucuz olanlar: oyuncu salda ve eli boş mu, sal bir yere gitmeye çalışıyor mu?
	const ARaftCharacter* Player = Cast<ARaftCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	const ARaftMotor* Motor = Raft->FindModule<ARaftMotor>();
	const ARaftBrake* Brake = Raft->FindModule<ARaftBrake>();
	bool bStuck = Player && Raft->IsOnDeck(Player->GetActorLocation()) && !Player->IsHandling() && !Player->GetCarriedModule()
		&& !(Brake && Brake->IsPulled())
		&& ((Motor && FMath::Abs(Motor->GetThrottle()) > MinThrottle) || GetRoute().Size2D() > MinRouteSpeed);
	for (TActorIterator<ARaftGate> It(GetWorld()); It && bStuck; ++It)
	{
		bStuck = !It->IsMoored();
	}

	TStaticArray<double, NumWays> Room(InPlace, LookDistance);
	if (bStuck)
	{
		bool bTouching = false;
		bool bWaiting = false;
		LookAround(Room, bTouching, bWaiting);
		bStuck = bTouching && !bWaiting;
	}

	// Dalgalar salı kayadan bir an ayırabilir; o yüzden sayaç sıfırlanmaz, geri sayar.
	StuckTime = bStuck ? StuckTime + Passed : FMath::Max(StuckTime - Passed, 0.f);
	if (StuckTime >= StuckLimit)
	{
		Launch(Room);
	}
}

void ARescueWave::Launch(const TStaticArray<double, NumWays>& Room)
{
	const FVector Location = Raft->GetDeckLocation();
	if (Attempt == 0 || FVector::Dist2D(Location, LastSpot) > SameSpot)
	{
		Attempt = 0;
		Tried.Reset();
	}
	++Attempt;
	LastSpot = Location;
	Strength = FMath::Min(1.0 + StrengthStep * (Attempt - 1), MaxStrength);

	// En geniş boşluk; eşitse akıntının gittiği yan. Daha önce denenen yönler geriye düşer.
	const FVector Route = GetRoute();
	const FVector RouteWay = Route.Size2D() > MinRouteSpeed ? Route.GetSafeNormal2D() : FVector::ZeroVector;
	double BestScore = -UE_DOUBLE_BIG_NUMBER;
	int32 Best = 0;
	for (int32 Index = 0; Index < NumWays; ++Index)
	{
		double Space = LookDistance;
		for (int32 Step = -2; Step <= 2; ++Step)
		{
			Space = FMath::Min(Space, Room[(Index + Step + NumWays) % NumWays]);
		}
		const FVector Way = GetWay(Index);
		double Score = Space / LookDistance + 0.4 * (Way | RouteWay);
		for (const FVector& Old : Tried)
		{
			Score -= 0.8 * FMath::Max(Way | Old, 0.0);
		}
		if (Score > BestScore)
		{
			BestScore = Score;
			Best = Index;
		}
	}
	Direction = GetWay(Best);
	Tried.Add(Direction);
	RouteYaw = (RouteWay.IsZero() ? Raft->GetHeading() : RouteWay).Rotation().Yaw;

	// Arkası kapalıysa dalga kayanın dibinden, geri çarpan su gibi çıkar.
	const double Behind = Room[(Best + NumWays / 2) % NumWays];
	Origin = Location - Direction * (Behind >= LookDistance ? MaxStart : MinStart);
	Age = 0.f;
	PushTime = 0.f;
	bHit = false;
	bLoose = false;
	bRolling = true;
	Swell->SetVisibility(true);
	Foam->SetVisibility(true);

	if (ARaftCharacter* Player = Cast<ARaftCharacter>(UGameplayStatics::GetPlayerPawn(this, 0)))
	{
		Player->Notify(Attempt <= 3 ? FString(TEXT("Sıkıştın, dalga geliyor"))
			: FString::Printf(TEXT("Kurtulamıyorsan %s tuşunu basılı tut: kayıt noktası"), *Player->GetRestartKey().GetDisplayName().ToString()));
	}
	UE_LOG(LogTemp, Log, TEXT("Kurtarma dalgası %d: sal (%.0f, %.0f), yön %.0f, güç %.2f"), Attempt, Location.X, Location.Y, Direction.Rotation().Yaw, Strength);
}

double ARescueWave::GetTravel() const
{
	return RollSpeed * Age;
}

double ARescueWave::GetHeight() const
{
	const double Start = FVector::Dist2D(Origin, LastSpot);
	return WaveHeight * Strength * FMath::SmoothStep(0.f, RiseTime, Age) * (1.0 - FMath::SmoothStep(Start + FadeStart, Start + FadeEnd, GetTravel()));
}

double ARescueWave::GetRise(const FVector& Location) const
{
	if (!bRolling)
	{
		return 0.0;
	}
	const FVector Offset = Location - Origin;
	const double Along = (Offset | Direction) - GetTravel();
	const double Across = FMath::Abs(Offset | FVector(-Direction.Y, Direction.X, 0.0));
	return GetHeight() * FMath::Exp(-FMath::Square(Along / HalfThickness)) * (1.0 - FMath::SmoothStep(HalfLength * 0.6, HalfLength, Across));
}

void ARescueWave::Roll(float DeltaSeconds)
{
	Age += DeltaSeconds;
	PushRaft(DeltaSeconds);
	Draw();

	const double Start = FVector::Dist2D(Origin, LastSpot);
	if ((GetTravel() > Start + FadeEnd && (!bHit || PushTime > PushLength)) || FVector::Dist2D(Raft->GetDeckLocation(), LastSpot) > 4.0 * LookDistance)
	{
		Finish();
	}
}

void ARescueWave::Finish()
{
	bRolling = false;
	Swell->SetVisibility(false);
	Foam->SetVisibility(false);
	if (bLoose)
	{
		Raft->GetBody()->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
	}
	Anchor = Raft->GetDeckLocation();
	StuckTime = RetryHeadStart;
	UE_LOG(LogTemp, Log, TEXT("Kurtarma dalgası bitti: sal %.0f cm yer değiştirdi%s"), FVector::Dist2D(Anchor, LastSpot), bLoose ? TEXT(", gömülüydü") : TEXT(""));
}

void ARescueWave::PushRaft(float DeltaSeconds)
{
	const FVector Location = Raft->GetDeckLocation();
	if (!bHit)
	{
		bHit = ((Location - Origin) | Direction) - GetTravel() < HitDistance;
		if (!bHit)
		{
			return;
		}
		Raft->PlaySplash(Location - Direction * HitDistance, 400.f);
	}
	PushTime += DeltaSeconds;
	const double Alpha = FMath::SmoothStep(0.f, 0.4f, PushTime) * (1.f - FMath::SmoothStep(PushLength - 0.7f, PushLength, PushTime));
	if (Alpha <= 0.0)
	{
		return;
	}

	UStaticMeshComponent* Body = Raft->GetBody();
	if (!bLoose && PushTime > JamTime && FVector::Dist2D(Location, LastSpot) < JamDistance)
	{
		// Gidilen yön zaten en boş yön; sal oraya varınca çarpışma yerine gelir.
		bLoose = true;
		Body->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Ignore);
	}
	const FVector Velocity = Body->GetPhysicsLinearVelocity();
	const FVector Pull = (Direction * PushSpeed * Strength - Velocity) * PushGain;
	Body->AddForce(FVector(Pull.X, Pull.Y, 0.0).GetClampedToMaxSize(MaxPush * Strength) * Alpha, NAME_None, /*bAccelChange=*/true);

	// Önce engelden ayrılır, sonra döner. Kırılmış dümen salı o yana kaydırır.
	const ARaftRudder* Rudder = Raft->FindModule<ARaftRudder>();
	const double Goal = RouteYaw + (Rudder ? Rudder->GetSteerAngle() : 0.f);
	const double Error = FMath::DegreesToRadians(FRotator::NormalizeAxis(Goal - Raft->GetHeading().Rotation().Yaw));
	const double Turn = (FMath::Clamp(Error * 1.5, -TurnSpeed, TurnSpeed) - Body->GetPhysicsAngularVelocityInRadians().Z) * TurnGain;
	Body->AddTorqueInRadians(FVector(0.0, 0.0, FMath::Clamp(Turn, -RescueWaveMaxTurn, RescueWaveMaxTurn) * Alpha * FMath::SmoothStep(0.4f, 0.9f, PushTime)), NAME_None, /*bAccelChange=*/true);
}

void ARescueWave::Draw()
{
	if (!Water.IsValid())
	{
		return;
	}
	const FVector Side(-Direction.Y, Direction.X, 0.0);
	const double Yaw = Direction.Rotation().Yaw;
	const double Height = GetHeight();
	FVector Crest = Origin + Direction * GetTravel();
	Crest.Z = OceanWater::GetHeight(*Water, Crest).Get(Origin.Z);

	// Küre 100 cm; yarısı suyun altında kalır, üstü dalganın sırtı olur.
	Swell->SetWorldTransform(FTransform(FRotator(0.0, Yaw, 0.0), Crest, FVector(HalfThickness * 3.4, HalfLength * 1.9, FMath::Max(Height * 1.5, 1.0)) / 100.0));

	TArray<FTransform> Instances;
	Instances.Reserve(UE_ARRAY_COUNT(FoamRows) * FoamPerRow);
	for (int32 Row = 0; Row < UE_ARRAY_COUNT(FoamRows); ++Row)
	{
		for (int32 Index = 0; Index < FoamPerRow; ++Index)
		{
			// Parçalar düzgün sıra gibi durmasın diye her birinin kendi sabit kayması var.
			const double Jitter = FMath::Frac(FMath::Sin((Row * 31 + Index) * 12.9898) * 43758.5453) - 0.5;
			const double Across = ((Index + 0.5 + Jitter * 0.7) / FoamPerRow - 0.5) * HalfLength * 1.8;
			FVector Location = Origin + Direction * (GetTravel() + FoamRows[Row] + Jitter * 90.0) + Side * Across;
			const double Rise = GetRise(Location);
			const double Slope = GetRise(Location + Direction * 40.0) - GetRise(Location - Direction * 40.0);
			Location.Z = OceanWater::GetHeight(*Water, Location).Get(Crest.Z) + Rise + RescueWaveFoamLift;
			const double Size = FMath::Clamp(Height / WaveHeight, 0.0, 1.3) * (1.0 + Jitter * 0.6) * (1.0 - FMath::SmoothStep(0.75, 1.0, FMath::Abs(Across) / HalfLength));
			const FVector Tilt = Direction * 80.0 + FVector(0.0, 0.0, Slope);
			Instances.Emplace(FRotationMatrix::MakeFromYX(Tilt, Side).ToQuat(), Location, FoamSize / 100.0 * FVector(Size, Size, 1.0));
		}
	}
	Foam->BatchUpdateInstancesTransforms(0, Instances, /*bWorldSpace=*/true, /*bMarkRenderStateDirty=*/true, /*bTeleport=*/true);
}
