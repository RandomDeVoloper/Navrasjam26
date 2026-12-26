#include "WaterWheel.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "RaftGate.h"
#include "UObject/ConstructorHelpers.h"

AWaterWheel::AWaterWheel()
{
	PrimaryActorTick.bCanEverTick = true;

	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));

	// Çarpışması yok: dönen kanat salı ya da oyuncuyu fırlatmasın.
	Wheel = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Wheel"));
	Wheel->SetupAttachment(GetRootComponent());
	Wheel->SetMobility(EComponentMobility::Movable);
	Wheel->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Wheel->SetCanEverAffectNavigation(false);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	Wheel->SetStaticMesh(Cube.Object);
}

void AWaterWheel::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	// Küpün kenarı 100 cm, ölçek = boyut / 100.
	const auto AddBox = [this](const FQuat& Rotation, const FVector& Offset, const FVector& Size)
	{
		Wheel->AddInstance(FTransform(Rotation, Rotation.RotateVector(Offset), Size / 100.0));
	};

	Wheel->ClearInstances();
	AddBox(FQuat::Identity, FVector::ZeroVector, FVector(50.0, Width + 160.0, 50.0));
	for (int32 Index = 0; Index < Paddles; ++Index)
	{
		const FQuat Rotation(FVector::RightVector, UE_DOUBLE_TWO_PI * Index / Paddles);
		AddBox(Rotation, FVector(0.0, 0.0, Radius * 0.84), FVector(12.0, Width, Radius * 0.32));
		for (const double Side : { -0.42, 0.42 })
		{
			AddBox(Rotation, FVector(0.0, Width * Side, Radius * 0.42), FVector(14.0, 14.0, Radius * 0.84));
		}
	}
}

void AWaterWheel::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (Gate)
	{
		Wheel->AddLocalRotation(FRotator(-MaxRPM * 6.f * Gate->GetOpenness() * DeltaSeconds, 0.f, 0.f));
	}
}
