#include "LightBuoy.h"

#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "OceanDriftPlank.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	// M_CevreIsik'in parametreleri ve lambanın şamandıra modelindeki malzeme yuvası.
	const TCHAR* const LampGlowParameter = TEXT("GlowStrength");
	const TCHAR* const GlowColorParameter = TEXT("Glow");
	const TCHAR* const LampSlot = TEXT("Isik");

	// Modelin üstünden lambanın ortasına uzaklık ve parıltı küresinin çapı (cm).
	constexpr double LampDepth = 38.0;
	constexpr double LampSize = 34.0;

	// Lamba hiç sönmez: iki parlama arasında bu kadarı kalır, şamandıra karanlıkta kaybolmaz.
	constexpr float Dim = 0.22f;

	// Bir parlamanın sönme hızı (1/sn).
	constexpr float Fade = 2.6f;

	// Sal bu kadar yaklaşınca itilmeye başlar (cm); yerine bu hızla gider ve döner (1/sn).
	constexpr double PushRoom = 250.0;
	constexpr float PushRate = 2.5f;
}

ALightBuoy::ALightBuoy()
{
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Buoy(TEXT("/Game/CtrlDrift/Art/Meshes/Cevre/SM_Samandira.SM_Samandira"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> LampMaterial(TEXT("/Game/CtrlDrift/Art/Materials/Cevre/MI_Cev_Isik.MI_Cev_Isik"));

	// Yol gösterir, yolu kapatmaz: üstüne sürülen sal takılmaz.
	Body->SetStaticMesh(Buoy.Object);
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	if (Buoy.Object)
	{
		Size = Buoy.Object->GetBoundingBox().GetSize();
		Freeboard = Buoy.Object->GetBoundingBox().Max.Z;
	}

	Lamp = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Lamp"));
	Lamp->SetupAttachment(Deck);
	Lamp->SetStaticMesh(Sphere.Object);
	Lamp->SetMaterial(0, LampMaterial.Object);
	Lamp->SetRelativeLocation(FVector(0.0, 0.0, -LampDepth));
	Lamp->SetRelativeScale3D(FVector(LampSize / 100.0));
	Lamp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Lamp->SetCanEverAffectNavigation(false);
	Lamp->SetCastShadow(false);

	Light = CreateDefaultSubobject<UPointLightComponent>(TEXT("Light"));
	Light->SetupAttachment(Lamp);
	Light->SetMobility(EComponentMobility::Movable);
	Light->SetIntensityUnits(ELightUnits::Candelas);
	Light->SetCastShadows(false);
}

void ALightBuoy::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	Light->SetLightColor(Color);
	Light->SetAttenuationRadius(Range);
	Light->SetIntensity(Intensity);
}

void ALightBuoy::BeginPlay()
{
	Super::BeginPlay();
	Home = GetActorLocation();
	TActorIterator<AOceanDriftPlank> Found(GetWorld());
	Raft = Found ? *Found : nullptr;
	const int32 Slot = Body->GetMaterialIndex(LampSlot);
	for (UMaterialInstanceDynamic* Material : { Lamp->CreateDynamicMaterialInstance(0), Slot != INDEX_NONE ? Body->CreateDynamicMaterialInstance(Slot) : nullptr })
	{
		if (Material)
		{
			Material->SetVectorParameterValue(GlowColorParameter, Color);
			GlowMaterials.Add(Material);
		}
	}
}

FVector ALightBuoy::GetPush() const
{
	if (!Raft.IsValid())
	{
		return FVector::ZeroVector;
	}
	const FVector Velocity = Raft->GetBody()->GetPhysicsLinearVelocity();
	const FVector Forward = Velocity.Size2D() > 50.0 ? Velocity.GetSafeNormal2D() : Raft->GetActorForwardVector().GetSafeNormal2D();
	const FVector Right(-Forward.Y, Forward.X, 0.0);
	const FVector Offset = Home - Raft->GetDeckLocation();
	const double Room = Raft->GetHalfSize().Size2D() * 0.85 + Size.X * 0.5;
	const double Side = Offset | Right;
	const double Need = FMath::Max(Room - FMath::Abs(Side), 0.0);
	const double Near = FMath::SmoothStep(0.0, PushRoom, Room + PushRoom - FMath::Abs(Offset | Forward));
	return Right * (Side < 0.0 ? -Need : Need) * Near;
}

void ALightBuoy::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	Push = FMath::VInterpTo(Push, GetPush(), DeltaSeconds, PushRate);
	SetActorLocation(FVector(Home.X + Push.X, Home.Y + Push.Y, GetActorLocation().Z));

	const double Since = FMath::Fmod(GetWorld()->GetTimeSeconds() - Order * StepTime + Period * 100.0, static_cast<double>(Period));
	const float Flash = FMath::Max(Dim, FMath::SmoothStep(0.f, 0.12f, static_cast<float>(Since)) * FMath::Exp(-Fade * static_cast<float>(Since)));
	Light->SetIntensity(Intensity * Flash);
	for (UMaterialInstanceDynamic* Material : GlowMaterials)
	{
		Material->SetScalarParameterValue(LampGlowParameter, Glow * Flash);
	}
}
