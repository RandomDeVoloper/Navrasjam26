#include "CurrentZone.h"

#include "Components/BoxComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "OceanDriftPlank.h"
#include "OceanWater.h"
#include "RaftGate.h"
#include "UObject/ConstructorHelpers.h"
#include "WaterBodyComponent.h"

namespace
{
	// İz, dalganın içine gömülmesin diye suyun bu kadar üstünde durur (cm).
	constexpr double FoamLift = 6.0;

	constexpr double FoamWidth = 70.0;
	constexpr double StillFoamLength = 90.0;

	// Akıntı hızlandıkça iz uzar: her cm/sn için cm.
	constexpr double FoamStretch = 2.6;

	// Kameradan bu kadar uzaktaki bölgenin izleri güncellenmez, su sorgusu pahalıdır (cm).
	constexpr double FoamRange = 9000.0;

	// Kesik akıntının başlama ve durma süresi (sn).
	constexpr double PulseRamp = 1.5;

	// Akıntı, geçmekte olan salı en çok bu kadar bekler (sn).
	constexpr float MaxPulseHold = 14.f;
}

ACurrentZone::ACurrentZone()
{
	PrimaryActorTick.bCanEverTick = true;

	Area = CreateDefaultSubobject<UBoxComponent>(TEXT("Area"));
	SetRootComponent(Area);
	Area->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Area->SetGenerateOverlapEvents(false);
	Area->SetCanEverAffectNavigation(false);
	Area->ShapeColor = FColor(60, 200, 255);

	Foam = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Foam"));
	Foam->SetupAttachment(Area);
	Foam->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Foam->SetCanEverAffectNavigation(false);
	Foam->SetCastShadow(false);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Plane(TEXT("/Engine/BasicShapes/Plane.Plane"));
	Foam->SetStaticMesh(Plane.Object);
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> FoamMaterial(TEXT("/Game/CtrlDrift/Art/Ocean/M_CurrentFoam.M_CurrentFoam"));
	Foam->SetMaterial(0, FoamMaterial.Object);
}

void ACurrentZone::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	Area->SetBoxExtent(FVector(HalfSize, 150.0));
}

void ACurrentZone::BeginPlay()
{
	Super::BeginPlay();

	Water = OceanWater::Find(*GetWorld());
	for (TActorIterator<AOceanDriftPlank> It(GetWorld()); It; ++It)
	{
		Raft = *It;
		break;
	}

	// Alan cm² olduğu için 10.000'e bölüyoruz.
	Streaks.SetNum(FMath::CeilToInt(4.0 * HalfSize.X * HalfSize.Y / (AreaPerFoam * 10000.0)));
	TArray<FTransform> Hidden;
	for (FStreak& Streak : Streaks)
	{
		Respawn(Streak);
		Streak.Age = FMath::FRandRange(0.f, Streak.Life);
		Hidden.Add(FTransform(FQuat::Identity, FVector::ZeroVector, FVector::ZeroVector));
	}
	Foam->AddInstances(Hidden, /*bShouldReturnIndices=*/false);
}

float ACurrentZone::GetSpeed() const
{
	return Gate ? FMath::Lerp(Speed, OpenSpeed, Gate->GetOpenness()) : Speed;
}

double ACurrentZone::GetPulse() const
{
	if (CalmTime <= 0.f)
	{
		return 1.0;
	}
	return FMath::SmoothStep(0.0, PulseRamp, PulseTime) * (1.0 - FMath::SmoothStep(FlowTime - PulseRamp, static_cast<double>(FlowTime), PulseTime));
}

void ACurrentZone::UpdatePulse(float DeltaSeconds)
{
	const double Cycle = FlowTime + CalmTime;
	const double Next = PulseTime + DeltaSeconds;
	if (Next < Cycle)
	{
		PulseTime = Next;
		return;
	}
	const FVector Local = Raft.IsValid() ? GetActorTransform().InverseTransformPositionNoScale(Raft->GetDeckLocation()) : FVector(HalfSize, 0.0);
	if (HeldTime < MaxPulseHold && FMath::Abs(Local.X) < HalfSize.X && FMath::Abs(Local.Y) < HalfSize.Y)
	{
		HeldTime += DeltaSeconds;
		return;
	}
	PulseTime = Next - Cycle;
	HeldTime = 0.f;
}

double ACurrentZone::GetWeight(const FVector& Location) const
{
	const FVector Local = GetActorTransform().InverseTransformPositionNoScale(Location);
	const double Inside = FMath::Min(HalfSize.X - FMath::Abs(Local.X), HalfSize.Y - FMath::Abs(Local.Y));
	return FMath::SmoothStep(0.0, static_cast<double>(EdgeFade), Inside) * GetPulse();
}

FVector ACurrentZone::GetFlow(const FVector& Location) const
{
	const FVector Local = GetActorTransform().InverseTransformPositionNoScale(Location);
	const double Side = FMath::Clamp(Local.Y / HalfSize.Y, -1.0, 1.0);
	return GetActorRotation().RotateVector(FVector(1.0, -Side * Convergence, 0.0) * GetSpeed());
}

void ACurrentZone::Respawn(FStreak& Streak) const
{
	Streak.Position = FVector2D(FMath::FRandRange(-HalfSize.X, HalfSize.X), FMath::FRandRange(-HalfSize.Y, HalfSize.Y));
	Streak.Age = 0.f;
	Streak.Life = FMath::FRandRange(5.f, 10.f);
	Streak.Size = FMath::FRandRange(0.6f, 1.3f);
}

void ACurrentZone::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (IsIntermittent())
	{
		UpdatePulse(DeltaSeconds);
	}
	if (!Water.IsValid() || Streaks.IsEmpty())
	{
		return;
	}

	const FTransform ToWorld(GetActorQuat(), GetActorLocation());
	if (const APlayerCameraManager* Camera = UGameplayStatics::GetPlayerCameraManager(this, 0))
	{
		const FVector Eye = ToWorld.InverseTransformPosition(Camera->GetCameraLocation());
		if (FMath::Abs(Eye.X) > HalfSize.X + FoamRange || FMath::Abs(Eye.Y) > HalfSize.Y + FoamRange)
		{
			return;
		}
	}
	TArray<FTransform> Instances;
	Instances.Reserve(Streaks.Num());
	for (FStreak& Streak : Streaks)
	{
		Streak.Age += DeltaSeconds;
		if (Streak.Age > Streak.Life)
		{
			Respawn(Streak);
		}

		FVector Location = ToWorld.TransformPosition(FVector(Streak.Position, 0.0));
		const FVector Flow = GetFlow(Location);
		Streak.Position += FVector2D(ToWorld.InverseTransformVector(Flow)) * DeltaSeconds;

		// İz akış yönüne uzanır ve iki ucundaki su yüksekliğine göre yatar.
		const FVector Along = Flow.IsNearlyZero(1.0) ? GetActorForwardVector() : Flow.GetSafeNormal2D();
		const double Fade = FMath::Sin(UE_DOUBLE_PI * Streak.Age / Streak.Life) * GetWeight(Location);
		const double Length = (StillFoamLength + Flow.Size2D() * FoamStretch) * Streak.Size * Fade;
		const FVector Reach = Along * FMath::Max(Length, 20.0) * 0.4;
		const TOptional<double> Front = OceanWater::GetHeight(*Water, Location + Reach);
		const TOptional<double> Back = OceanWater::GetHeight(*Water, Location - Reach);
		if (!Front || !Back)
		{
			Instances.Emplace(FQuat::Identity, Location, FVector::ZeroVector);
			continue;
		}

		Location.Z = (*Front + *Back) * 0.5 + FoamLift;
		const FVector Slope = Reach * 2.0 + FVector(0.0, 0.0, *Front - *Back);
		Instances.Emplace(Slope.ToOrientationQuat(), Location, FVector(Length, FoamWidth * Streak.Size * Fade, 100.0) / 100.0);
	}
	Foam->BatchUpdateInstancesTransforms(0, Instances, /*bWorldSpace=*/true, /*bMarkRenderStateDirty=*/true, /*bTeleport=*/true);
}
