#include "FishSchool.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "OceanDriftPlank.h"
#include "OceanWater.h"
#include "RaftAudio.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"
#include "WaterBodyComponent.h"

namespace FishTuning
{
	// Balıklar saldan bu uzaklıkta belirir, bundan uzakta kalınca öne taşınır (cm).
	constexpr double SpawnNear = 900.0;
	constexpr double SpawnFar = 2100.0;
	constexpr double LeashDistance = 2800.0;

	// Yüzme derinliği (cm): sırt yüzgeci suya değecek kadar yakın.
	constexpr double Depth = 13.0;

	// Hız (cm/sn), dönme hızı (derece/sn), kuyruk vuruşu (1/sn) ve gövdenin ona uyması (derece).
	constexpr double Pace = 150.0;
	constexpr double TurnRate = 90.0;
	constexpr double TailRate = 17.0;
	constexpr double TailSwing = 11.0;

	// Sala bu kadar yaklaşınca uzaklaşır (cm).
	constexpr double ShyDistance = 750.0;

	// Sıçrama: çıkış hızı (cm/sn) ve iki sıçrama arası (sn).
	constexpr double JumpSpeed = 430.0;
	constexpr float JumpMin = 4.f;
	constexpr float JumpMax = 11.f;

	// Güvertede çırpınma süresi ve en son küçülerek kaybolması (sn).
	constexpr float FlopTime = 2.4f;
	constexpr float FadeTime = 0.3f;

	constexpr float RingTime = 0.8f;
	constexpr double Scale = 1.25;
}

AFishSchool::AFishSchool()
{
	PrimaryActorTick.bCanEverTick = true;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
	SetActorEnableCollision(false);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Body(TEXT("/Game/CtrlDrift/Art/Meshes/Cevre/SM_Balik.SM_Balik"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Plane(TEXT("/Engine/BasicShapes/Plane.Plane"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> FoamMaterial(TEXT("/Game/CtrlDrift/Art/Ocean/M_CurrentFoam.M_CurrentFoam"));
	const auto AddPart = [this](const FString& Name, UStaticMesh* Mesh)
	{
		UStaticMeshComponent* Part = CreateDefaultSubobject<UStaticMeshComponent>(*Name);
		Part->SetupAttachment(GetRootComponent());
		Part->SetUsingAbsoluteLocation(true);
		Part->SetUsingAbsoluteRotation(true);
		Part->SetUsingAbsoluteScale(true);
		Part->SetStaticMesh(Mesh);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCanEverAffectNavigation(false);
		Part->SetVisibility(false);
		return Part;
	};
	for (int32 Index = 0; Index < NumFish; ++Index)
	{
		Bodies.Add(AddPart(FString::Printf(TEXT("Fish%d"), Index), Body.Object));
	}
	for (int32 Index = 0; Index < NumRings; ++Index)
	{
		UStaticMeshComponent* Foam = AddPart(FString::Printf(TEXT("Foam%d"), Index), Plane.Object);
		Foam->SetMaterial(0, FoamMaterial.Object);
		Foam->SetCastShadow(false);
		Foams.Add(Foam);
	}
	SplashSound = RaftAudio::Load(TEXT("SW_Suya_Dalis"));
	SoundRange = RaftAudio::LoadRange();
}

void AFishSchool::BeginPlay()
{
	Super::BeginPlay();
	Water = OceanWater::Find(*GetWorld());
	for (TActorIterator<AOceanDriftPlank> It(GetWorld()); It; ++It)
	{
		Raft = *It;
		break;
	}
	for (FFish& One : Fish)
	{
		One.Phase = FMath::FRandRange(0.0, 6.0);
		One.JumpTimer = FMath::FRandRange(1.f, FishTuning::JumpMax);
		One.LookTimer = FMath::FRandRange(0.f, 1.f);
	}
}

bool AFishSchool::IsOpenWater(const FVector& Location) const
{
	const TOptional<double> Height = Water.IsValid() ? OceanWater::GetHeight(*Water, Location) : TOptional<double>();
	if (!Height)
	{
		return false;
	}
	FHitResult Hit;
	return !GetWorld()->SweepSingleByChannel(Hit, FVector(Location.X, Location.Y, *Height + 300.0), FVector(Location.X, Location.Y, *Height - 60.0),
		FQuat::Identity, ECC_Visibility, FCollisionShape::MakeSphere(70.f));
}

bool AFishSchool::PlaceNear(FFish& One) const
{
	const FVector Center = Raft->GetDeckLocation();
	const FVector Ahead = Raft->GetVelocity();

	// Giden salın önüne, duran salın her yanına.
	const double Yaw = Ahead.Size2D() > 60.0 ? Ahead.Rotation().Yaw + FMath::FRandRange(-80.0, 80.0) : FMath::FRandRange(-180.0, 180.0);
	const FVector Spot = Center + FRotator(0.0, Yaw, 0.0).Vector() * FMath::FRandRange(FishTuning::SpawnNear, FishTuning::SpawnFar);
	if (!IsOpenWater(Spot))
	{
		return false;
	}
	One.Location = Spot;
	One.Yaw = One.WantedYaw = FMath::FRandRange(-180.0, 180.0);
	return true;
}

int32 AFishSchool::FindOnLine(const FVector& From, const FVector& To, double Radius) const
{
	int32 Best = INDEX_NONE;
	double Nearest = TNumericLimits<double>::Max();
	for (int32 Index = 0; Index < NumFish; ++Index)
	{
		const FVector Point = FMath::ClosestPointOnSegment(Fish[Index].Location, From, To);
		const double Along = FVector::Dist(From, Point);
		if (IsLoose(Index) && FVector::Dist(Point, Fish[Index].Location) < Radius && Along < Nearest)
		{
			Best = Index;
			Nearest = Along;
		}
	}
	return Best;
}

int32 AFishSchool::FindNearest(const FVector& Location) const
{
	int32 Best = INDEX_NONE;
	for (int32 Index = 0; Index < NumFish; ++Index)
	{
		if (IsLoose(Index) && (Best == INDEX_NONE || FVector::DistSquared(Fish[Index].Location, Location) < FVector::DistSquared(Fish[Best].Location, Location)))
		{
			Best = Index;
		}
	}
	return Best;
}

void AFishSchool::Hook(int32 Index)
{
	Splash(Fish[Index].Location, 1.3f);
	Fish[Index].State = EState::Hooked;
	Fish[Index].Age = 0.f;
}

void AFishSchool::Carry(int32 Index, const FTransform& Pose)
{
	Fish[Index].Location = Pose.GetLocation();
	Bodies[Index]->SetWorldTransform(FTransform(Pose.GetRotation(), Pose.GetLocation(), FVector(FishTuning::Scale)));
}

void AFishSchool::Drop(int32 Index, USceneComponent* Ground, const FVector& Location)
{
	Fish[Index].State = EState::Flopping;
	Fish[Index].Age = 0.f;
	Fish[Index].Yaw = FMath::FRandRange(-180.0, 180.0);
	UStaticMeshComponent* Body = Bodies[Index];
	Body->SetUsingAbsoluteLocation(false);
	Body->SetUsingAbsoluteRotation(false);
	if (Ground)
	{
		Body->AttachToComponent(Ground, FAttachmentTransformRules::KeepWorldTransform);
	}
	Body->SetWorldLocation(Location);
	Fish[Index].Location = Body->GetRelativeLocation();
}

void AFishSchool::Splash(const FVector& Location, float Size)
{
	const TOptional<double> Height = Water.IsValid() ? OceanWater::GetHeight(*Water, Location) : TOptional<double>();
	FRing& Ring = Rings[NextRing];
	NextRing = (NextRing + 1) % NumRings;
	Ring.Location = FVector(Location.X, Location.Y, Height.Get(Location.Z) + 6.0);
	Ring.Age = 0.f;
	Ring.Size = Size;
	UGameplayStatics::PlaySoundAtLocation(this, SplashSound, Ring.Location, 0.35f + 0.3f * Size, FMath::FRandRange(0.92f, 1.1f), 0.f, SoundRange);
}

void AFishSchool::Swim(FFish& One, float DeltaSeconds)
{
	const FVector Away = One.Location - Raft->GetDeckLocation();
	One.LookTimer -= DeltaSeconds;
	if (One.LookTimer < 0.f)
	{
		One.LookTimer = FMath::FRandRange(0.5f, 0.9f);
		One.WantedYaw += FMath::FRandRange(-35.0, 35.0);
		if (Away.Size2D() < FishTuning::ShyDistance)
		{
			One.WantedYaw = Away.Rotation().Yaw + FMath::FRandRange(-40.0, 40.0);
		}
		if (!IsOpenWater(One.Location + FRotator(0.0, One.WantedYaw, 0.0).Vector() * 260.0))
		{
			One.WantedYaw += FMath::RandBool() ? 110.0 : -110.0;
		}
	}
	const double Turn = FRotator::NormalizeAxis(One.WantedYaw - One.Yaw);
	One.Yaw += FMath::Clamp(Turn, -FishTuning::TurnRate * DeltaSeconds, FishTuning::TurnRate * DeltaSeconds);
	One.Location += (FRotator(0.0, One.Yaw, 0.0).Vector() * FishTuning::Pace + Raft->GetCurrentAt(One.Location)) * DeltaSeconds;

	const double Surface = OceanWater::GetHeight(*Water, One.Location).Get(One.Location.Z + FishTuning::Depth);
	if (One.State == EState::Jumping)
	{
		One.VerticalSpeed += GetWorld()->GetGravityZ() * DeltaSeconds;
		One.Location.Z += One.VerticalSpeed * DeltaSeconds;
		One.Pitch = FMath::RadiansToDegrees(FMath::Atan2(One.VerticalSpeed, FishTuning::Pace * 1.6));
		if (One.VerticalSpeed < 0.0 && One.Location.Z < Surface - FishTuning::Depth)
		{
			One.State = EState::Swimming;
			One.JumpTimer = FMath::FRandRange(FishTuning::JumpMin, FishTuning::JumpMax);
			Splash(One.Location, 1.f);
		}
		return;
	}
	One.Location.Z = Surface - FishTuning::Depth;
	One.Pitch = FMath::FInterpTo(One.Pitch, 0.0, DeltaSeconds, 5.0);
	One.JumpTimer -= DeltaSeconds;
	if (One.JumpTimer < 0.f)
	{
		One.State = EState::Jumping;
		One.VerticalSpeed = FishTuning::JumpSpeed * FMath::FRandRange(0.85, 1.1);
		Splash(One.Location, 0.7f);
	}
}

void AFishSchool::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!Raft.IsValid() || !Water.IsValid())
	{
		return;
	}
	for (int32 Index = 0; Index < NumFish; ++Index)
	{
		FFish& One = Fish[Index];
		UStaticMeshComponent* Body = Bodies[Index];
		One.Age += DeltaSeconds;
		One.Phase += DeltaSeconds * FishTuning::TailRate;
		if (One.State == EState::Hooked)
		{
			continue;
		}
		if (One.State == EState::Flopping)
		{
			// Yan yatmış, kuyruğunu vura vura zıplar.
			const double Beat = FMath::Abs(FMath::Sin(One.Age * 9.0)) * FMath::Max(0.0, 1.0 - One.Age / FishTuning::FlopTime);
			const double Size = FishTuning::Scale * FMath::Clamp((FishTuning::FlopTime + FishTuning::FadeTime - One.Age) / FishTuning::FadeTime, 0.f, 1.f);
			Body->SetRelativeLocationAndRotation(One.Location + FVector(0.0, 0.0, 6.0 + 26.0 * Beat),
				FRotator(18.0 * Beat * FMath::Sin(One.Age * 23.0), One.Yaw + 30.0 * One.Age + 22.0 * FMath::Sin(One.Age * 27.0), 90.0));
			Body->SetWorldScale3D(FVector(FMath::Max(Size, 0.01)));
			if (One.Age > FishTuning::FlopTime + FishTuning::FadeTime)
			{
				Body->SetUsingAbsoluteLocation(true);
				Body->SetUsingAbsoluteRotation(true);
				Body->AttachToComponent(GetRootComponent(), FAttachmentTransformRules::KeepWorldTransform);
				Body->SetVisibility(false);
				One.State = EState::Hidden;
				One.LookTimer = 1.f;
			}
			continue;
		}
		if (One.State == EState::Hidden || FVector::Dist2D(One.Location, Raft->GetDeckLocation()) > FishTuning::LeashDistance)
		{
			// Yer aramayı karelere yayar: her balık saniyede birkaç kez dener.
			One.State = EState::Hidden;
			Body->SetVisibility(false);
			One.LookTimer -= DeltaSeconds;
			if (One.LookTimer > 0.f)
			{
				continue;
			}
			One.LookTimer = 0.25f;
			if (!PlaceNear(One))
			{
				continue;
			}
			One.State = EState::Swimming;
			Body->SetVisibility(true);
		}
		Swim(One, DeltaSeconds);
		const double Wag = FMath::Sin(One.Phase) * FishTuning::TailSwing;
		Body->SetWorldTransform(FTransform(FRotator(One.Pitch, One.Yaw + Wag, 0.0), One.Location, FVector(FishTuning::Scale)));
	}
	for (int32 Index = 0; Index < NumRings; ++Index)
	{
		FRing& Ring = Rings[Index];
		Ring.Age += DeltaSeconds;
		const bool bShown = Ring.Age < FishTuning::RingTime;
		Foams[Index]->SetVisibility(bShown);
		if (bShown)
		{
			const double Life = Ring.Age / FishTuning::RingTime;
			Foams[Index]->SetWorldTransform(FTransform(FRotator(0.0, Index * 57.0, 0.0), Ring.Location, FVector(Ring.Size * (0.4 + Life) * FMath::Sin(UE_DOUBLE_PI * FMath::Max(Life, 0.05)))));
		}
	}
}
