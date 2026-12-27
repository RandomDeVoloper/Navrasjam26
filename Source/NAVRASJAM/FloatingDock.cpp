#include "FloatingDock.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "OceanWater.h"
#include "UObject/ConstructorHelpers.h"
#include "WaterBodyComponent.h"

AFloatingDock::AFloatingDock()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PrePhysics;

	Deck = CreateDefaultSubobject<USceneComponent>(TEXT("Deck"));
	SetRootComponent(Deck);
	Deck->SetMobility(EComponentMobility::Movable);

	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	Body->SetupAttachment(Deck);
	Body->SetCollisionProfileName(TEXT("BlockAllDynamic"));
	Body->SetCanEverAffectNavigation(false);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	Body->SetStaticMesh(Cube.Object);
}

void AFloatingDock::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	if (const UStaticMesh* Mesh = Body->GetStaticMesh())
	{
		const FBox Bounds = Mesh->GetBoundingBox();
		const FVector Scale = Size / Bounds.GetSize().ComponentMax(FVector(1.0));
		const FVector Top(Bounds.GetCenter().X, Bounds.GetCenter().Y, Bounds.Max.Z);
		Body->SetRelativeScale3D(Scale);
		Body->SetRelativeLocation(-Top * Scale);
	}
}

TOptional<double> AFloatingDock::GetHeightAboveDeck(const FVector& Location) const
{
	const FVector Local = GetActorTransform().InverseTransformPositionNoScale(Location);
	return FMath::Abs(Local.X) < Size.X * 0.5 && FMath::Abs(Local.Y) < Size.Y * 0.5 ? TOptional<double>(Local.Z) : TOptional<double>();
}

void AFloatingDock::BeginPlay()
{
	Super::BeginPlay();
	Water = OceanWater::Find(*GetWorld());
	Heading = FRotator(0.f, GetActorRotation().Yaw, 0.f);
}

void AFloatingDock::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!Water.IsValid())
	{
		return;
	}

	// Dört köşeye yakın noktalardan suyun ortalama yüksekliği ve eğimi.
	const FVector Location = GetActorLocation();
	const FVector Forward = Heading.RotateVector(FVector::ForwardVector);
	const FVector Right = Heading.RotateVector(FVector::RightVector);
	const double ReachX = Size.X * 0.3;
	const double ReachY = Size.Y * 0.3;
	double Height = 0.0;
	double SlopeX = 0.0;
	double SlopeY = 0.0;
	for (const double SignX : { -1.0, 1.0 })
	{
		for (const double SignY : { -1.0, 1.0 })
		{
			const TOptional<double> Sample = OceanWater::GetHeight(*Water, Location + Forward * ReachX * SignX + Right * ReachY * SignY);
			if (!Sample)
			{
				return;
			}
			Height += *Sample / 4.0;
			SlopeX += *Sample * SignX / (4.0 * ReachX);
			SlopeY += *Sample * SignY / (4.0 * ReachY);
		}
	}

	const FVector Up = FVector::UpVector - Forward * SlopeX - Right * SlopeY;
	SetActorLocationAndRotation(FVector(Location.X, Location.Y, Height + Freeboard), FRotationMatrix::MakeFromZX(Up, Forward).ToQuat());
}
