#include "SwingBarrier.h"

#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "OceanDriftPlank.h"
#include "OceanWater.h"
#include "UObject/ConstructorHelpers.h"
#include "WaterBodyComponent.h"

namespace
{
	// SM_Bariyer_Kol'un boyu ve kapalıyken aktöre göre açısı (cm, derece). Açıkken kol akış yönünde durur.
	constexpr double ArmLength = 1850.0;
	constexpr double ClosedYaw = 90.0;

	// Duvarın suya göre altı ve üstü (cm). Salın gövdesini de güvertesini de keser.
	constexpr double BlockerBottom = -80.0;
	constexpr double BlockerTop = 110.0;
	constexpr double BlockerStart = 110.0;

	// Salın ortasından köşesine uzaklığı, biraz payla (cm).
	constexpr double RaftReach = 750.0;

	// Kolun bileziği direğe girmesin diye eğim sınırı (derece).
	constexpr double MaxPitch = 5.0;
}

ASwingBarrier::ASwingBarrier()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PrePhysics;

	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));

	static ConstructorHelpers::FObjectFinder<UStaticMesh> BuoyMesh(TEXT("/Game/CtrlDrift/Art/Meshes/Cevre/SM_Samandira.SM_Samandira"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> ArmMesh(TEXT("/Game/CtrlDrift/Art/Meshes/Cevre/SM_Bariyer_Kol.SM_Bariyer_Kol"));

	const auto AddMesh = [this](const TCHAR* Name, USceneComponent* Parent, UStaticMesh* Mesh)
	{
		UStaticMeshComponent* Part = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Part->SetupAttachment(Parent);
		Part->SetMobility(EComponentMobility::Movable);
		Part->SetStaticMesh(Mesh);
		Part->SetCollisionProfileName(TEXT("BlockAllDynamic"));
		Part->SetCanEverAffectNavigation(false);
		return Part;
	};
	Post = AddMesh(TEXT("Post"), GetRootComponent(), BuoyMesh.Object);
	Latch = AddMesh(TEXT("Latch"), GetRootComponent(), BuoyMesh.Object);

	Hinge = CreateDefaultSubobject<USceneComponent>(TEXT("Hinge"));
	Hinge->SetupAttachment(GetRootComponent());
	Hinge->SetMobility(EComponentMobility::Movable);

	Arm = AddMesh(TEXT("Arm"), Hinge, ArmMesh.Object);
	Arm->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	Blocker = CreateDefaultSubobject<UBoxComponent>(TEXT("Blocker"));
	Blocker->SetupAttachment(Hinge);
	Blocker->SetMobility(EComponentMobility::Movable);
	Blocker->SetCollisionProfileName(TEXT("BlockAllDynamic"));
	Blocker->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	Blocker->SetCanEverAffectNavigation(false);
	Blocker->SetBoxExtent(FVector((ArmLength - BlockerStart) * 0.5, 30.0, (BlockerTop - BlockerBottom) * 0.5));
	Blocker->SetRelativeLocation(FVector((ArmLength + BlockerStart) * 0.5, 0.0, (BlockerTop + BlockerBottom) * 0.5));
}

void ASwingBarrier::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	Clock = FMath::Fmod(Phase, 1.f) * GetCycle();
	Post->SetRelativeLocation(FVector(0.0, -HalfGap, 0.0));
	Latch->SetRelativeLocation(FVector(0.0, HalfGap, 0.0));
	UpdateArm(0.0);
}

void ASwingBarrier::BeginPlay()
{
	Super::BeginPlay();
	Clock = FMath::Fmod(Phase, 1.f) * GetCycle();
	Water = OceanWater::Find(*GetWorld());
	for (TActorIterator<AOceanDriftPlank> It(GetWorld()); It; ++It)
	{
		Raft = *It;
		break;
	}
}

float ASwingBarrier::GetOpenness() const
{
	const float Closing = OpenTime + SwingTime;
	const float Opening = Closing + ClosedTime;
	const float Linear = Clock < OpenTime ? 1.f
		: Clock < Closing ? 1.f - (Clock - OpenTime) / SwingTime
		: Clock < Opening ? 0.f
		: (Clock - Opening) / SwingTime;
	return FMath::SmoothStep(0.f, 1.f, Linear);
}

bool ASwingBarrier::IsRaftInTheWay() const
{
	if (!Raft.IsValid())
	{
		return false;
	}
	const FVector Local = GetActorTransform().InverseTransformPosition(Raft->GetDeckLocation());
	return Local.X > -RaftReach && Local.X < ArmLength + RaftReach && FMath::Abs(Local.Y) < HalfGap + RaftReach;
}

void ASwingBarrier::UpdateArm(double Pitch)
{
	Hinge->SetRelativeLocationAndRotation(Post->GetRelativeLocation(), FRotator(Pitch, ClosedYaw * (1.0 - GetOpenness()), 0.0));
}

double ASwingBarrier::Float()
{
	if (!Water.IsValid())
	{
		return 0.0;
	}
	for (UStaticMeshComponent* Buoy : { Post.Get(), Latch.Get() })
	{
		FVector Location = Buoy->GetComponentLocation();
		Location.Z = OceanWater::GetHeight(*Water, Location).Get(Location.Z);
		Buoy->SetWorldLocation(Location);
	}

	const FVector Base = Post->GetComponentLocation();
	const FVector Tip = Base + Hinge->GetForwardVector().GetSafeNormal2D() * ArmLength;
	const double Rise = OceanWater::GetHeight(*Water, Tip).Get(Base.Z) - Base.Z;
	return FMath::Clamp(FMath::RadiansToDegrees(FMath::Atan2(Rise, ArmLength)), -MaxPitch, MaxPitch);
}

void ASwingBarrier::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	const bool bClosing = Clock >= OpenTime && Clock < OpenTime + SwingTime;
	if (bClosing && IsRaftInTheWay())
	{
		Clock = FMath::Max(Clock - DeltaSeconds, OpenTime);
	}
	else
	{
		Clock = FMath::Fmod(Clock + DeltaSeconds, GetCycle());
	}
	UpdateArm(Float());
}
