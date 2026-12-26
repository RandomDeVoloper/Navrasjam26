#include "Lighthouse.h"

#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	/** Merceğin dönme ekseninin kule tabanından yüksekliği (build_fener.py içindeki ISIK_Z). */
	constexpr double LampHeight = 1112.0;
}

ALighthouse::ALighthouse()
{
	PrimaryActorTick.bCanEverTick = true;

	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));

	static ConstructorHelpers::FObjectFinder<UStaticMesh> BodyMesh(TEXT("/Game/CtrlDrift/Art/Meshes/Cevre/SM_Fener_Govde.SM_Fener_Govde"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> GlassMesh(TEXT("/Game/CtrlDrift/Art/Meshes/Cevre/SM_Fener_Cam.SM_Fener_Cam"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> LampMesh(TEXT("/Game/CtrlDrift/Art/Meshes/Cevre/SM_Fener_Isik.SM_Fener_Isik"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> BeamMesh(TEXT("/Game/CtrlDrift/Art/Meshes/Cevre/SM_Fener_Huzme.SM_Fener_Huzme"));

	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	Body->SetupAttachment(GetRootComponent());
	Body->SetStaticMesh(BodyMesh.Object);

	Lamp = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Lamp"));
	Lamp->SetupAttachment(GetRootComponent());
	Lamp->SetRelativeLocation(FVector(0.0, 0.0, LampHeight));
	Lamp->SetStaticMesh(LampMesh.Object);

	Glass = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Glass"));
	Glass->SetupAttachment(GetRootComponent());
	Glass->SetStaticMesh(GlassMesh.Object);

	Beam = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Beam"));
	Beam->SetupAttachment(Lamp);
	Beam->SetStaticMesh(BeamMesh.Object);

	// Çarpışan tek parça gövde. Cam ve hüzme gölge düşürmez.
	for (UStaticMeshComponent* Part : { Lamp.Get(), Glass.Get(), Beam.Get() })
	{
		Part->SetMobility(EComponentMobility::Movable);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCanEverAffectNavigation(false);
		Part->SetCastShadow(false);
	}

	const auto AddLight = [this](const TCHAR* Name, double Yaw)
	{
		USpotLightComponent* Light = CreateDefaultSubobject<USpotLightComponent>(Name);
		Light->SetupAttachment(Lamp);
		Light->SetMobility(EComponentMobility::Movable);
		// Işık fener odasının dışından başlar, direkler ve korkuluk önünü kesmez.
		Light->SetRelativeLocationAndRotation(FRotator(0.0, Yaw, 0.0).RotateVector(FVector(140.0, 0.0, 0.0)), FRotator(-3.0, Yaw, 0.0));
		Light->SetIntensityUnits(ELightUnits::Candelas);
		Light->SetLightColor(FLinearColor(1.f, 0.82f, 0.55f));
		Light->SetInnerConeAngle(3.f);
		Light->SetOuterConeAngle(9.f);
		Light->SetCastShadows(false);
		return Light;
	};
	FrontLight = AddLight(TEXT("FrontLight"), 0.0);
	BackLight = AddLight(TEXT("BackLight"), 180.0);
}

void ALighthouse::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	for (USpotLightComponent* Light : { FrontLight.Get(), BackLight.Get() })
	{
		Light->SetIntensity(LightIntensity);
		Light->SetAttenuationRadius(LightRange);
	}
	Beam->SetVisibility(LightIntensity > 0.f);
}

void ALighthouse::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Lamp->AddLocalRotation(FRotator(0.f, RPM * 6.f * DeltaSeconds, 0.f));
}
