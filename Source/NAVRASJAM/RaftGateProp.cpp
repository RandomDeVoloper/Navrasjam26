#include "RaftGateProp.h"

#include "Components/AudioComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "RaftAudio.h"
#include "RaftGate.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	// M_CevreIsik'in parlaklık parametresi.
	const TCHAR* const GlowParameter = TEXT("GlowStrength");

	// Motorun silindiri: çapı ve boyu 100 cm, ortası orijinde.
	constexpr double CylinderSize = 100.0;
}

ARaftGateProp::ARaftGateProp()
{
	PrimaryActorTick.bCanEverTick = true;

	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));

	// Çarpışması yok: kalkan çapa salı fırlatmasın.
	const auto AddMesh = [this](const TCHAR* Name)
	{
		UStaticMeshComponent* Mesh = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Mesh->SetupAttachment(GetRootComponent());
		Mesh->SetMobility(EComponentMobility::Movable);
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->SetCanEverAffectNavigation(false);
		return Mesh;
	};
	Part = AddMesh(TEXT("Part"));

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> RopeMaterial(TEXT("/Game/CtrlDrift/Art/Materials/Cevre/MI_Cev_Halat.MI_Cev_Halat"));
	RopeToPulley = AddMesh(TEXT("RopeToPulley"));
	RopeToDrum = AddMesh(TEXT("RopeToDrum"));
	for (UStaticMeshComponent* Rope : { RopeToPulley.Get(), RopeToDrum.Get() })
	{
		Rope->SetStaticMesh(Cylinder.Object);
		Rope->SetMaterial(0, RopeMaterial.Object);
	}

	Light = CreateDefaultSubobject<UPointLightComponent>(TEXT("Light"));
	Light->SetupAttachment(Part);
	Light->SetMobility(EComponentMobility::Movable);
	Light->SetIntensityUnits(ELightUnits::Candelas);
	Light->SetLightColor(FLinearColor(0.1f, 0.8f, 1.f));
	Light->SetCastShadows(false);

	Hum = RaftAudio::AddSound(*this, Part, TEXT("Hum"), TEXT("SW_Jenerator_Dongu"));
}

void ARaftGateProp::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	RopeToPulley->SetVisibility(bRope);
	RopeToDrum->SetVisibility(bRope);
	Light->SetVisibility(bGlow);
	Light->SetAttenuationRadius(LightRange);
	if (const UStaticMesh* Mesh = Part->GetStaticMesh())
	{
		Light->SetRelativeLocation(Mesh->GetBoundingBox().GetCenter());
	}
	Apply(0.f);
}

void ARaftGateProp::BeginPlay()
{
	Super::BeginPlay();

	if (bGlow)
	{
		for (int32 Index = 0; Index < Part->GetNumMaterials(); ++Index)
		{
			UMaterialInstanceDynamic* Material = Part->CreateDynamicMaterialInstance(Index);
			const float Strength = Material ? Material->K2_GetScalarParameterValue(GlowParameter) : 0.f;
			if (Strength > 0.f)
			{
				GlowMaterials.Add(Material);
				GlowStrengths.Add(Strength);
			}
		}
	}
	Apply(0.f);
}

void ARaftGateProp::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	const float Openness = Gate ? Gate->GetOpenness() : 0.f;
	const float Alpha = FMath::Clamp((Openness - StartAt) / FMath::Max(EndAt - StartAt, 0.01f), 0.f, 1.f);
	if (Alpha != LastAlpha)
	{
		Apply(Alpha);
	}
}

void ARaftGateProp::Apply(float Alpha)
{
	LastAlpha = Alpha;
	const float Smooth = FMath::SmoothStep(0.f, 1.f, Alpha);

	const FQuat Turn(FVector::ForwardVector, UE_DOUBLE_TWO_PI * Turns * Smooth);
	Part->SetRelativeLocationAndRotation(Travel * Smooth, Turn);

	if (bRope)
	{
		StretchRope(*RopeToPulley, Part->GetRelativeLocation(), Pulley);
		StretchRope(*RopeToDrum, Pulley, Drum);
	}
	if (bGlow)
	{
		Light->SetIntensity(LightIntensity * Smooth);
		if (HasActorBegunPlay())
		{
			RaftAudio::Loop(*Hum, HumVolume * Smooth);
		}
		for (int32 Index = 0; Index < GlowMaterials.Num(); ++Index)
		{
			GlowMaterials[Index]->SetScalarParameterValue(GlowParameter, GlowStrengths[Index] * Smooth);
		}
	}
}

void ARaftGateProp::StretchRope(UStaticMeshComponent& Rope, const FVector& From, const FVector& To) const
{
	const FVector Span = To - From;
	const double Length = FMath::Max(Span.Size(), 1.0);
	const double Width = RopeWidth / CylinderSize;
	Rope.SetRelativeTransform(FTransform(FQuat::FindBetweenVectors(FVector::UpVector, Span), (From + To) * 0.5, FVector(Width, Width, Length / CylinderSize)));
}
