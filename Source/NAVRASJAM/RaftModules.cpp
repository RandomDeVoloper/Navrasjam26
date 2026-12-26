#include "RaftModules.h"

#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"

// Ölçüler SourceArt/Modules/build_modules.py ile aynı olmalı.
namespace
{
	// Motor ve dümenin düşey mili modül merkezinin bu kadar gerisinde, salın dışında (cm).
	constexpr double SteerAxisX = -115.0;

	const FVector PropellerLocation(-46.0, 0.0, -68.0);
	const FVector WheelLocation(-23.0, 0.0, 88.0);
	const FVector LeverLocation(0.0, 0.0, 12.0);
	const FVector PackLocation(0.0, 0.0, 4.0);

	// Dümen kolu: milden çubuk pimine uzaklık ve yükseklik.
	const FVector TillerPin(0.0, 26.0, 9.0);

	// Çubuğun dişli kutusuna girdiği nokta.
	const FVector LinkGuide(-20.0, 26.0, 9.0);

	// Açık kıskacın geriye kayması (cm).
	constexpr double ClampTravel = 5.4;

	void SetUpMesh(UStaticMeshComponent& Component, const TCHAR* MeshName, bool bSolid)
	{
		const FString Path = FString::Printf(TEXT("/Game/CtrlDrift/Art/Meshes/Modules/%s.%s"), MeshName, MeshName);
		Component.SetStaticMesh(LoadObject<UStaticMesh>(nullptr, *Path));
		Component.SetMobility(EComponentMobility::Movable);
		Component.SetGenerateOverlapEvents(false);
		Component.SetCanEverAffectNavigation(false);

		// Yalnızca sorgu: karakter çarpar ama sala fizik olarak eklenmez, salın kütlesi ve yüzüşü değişmez.
		Component.BodyInstance.bAutoWeld = false;
		Component.SetCollisionObjectType(ECC_WorldDynamic);
		Component.SetCollisionResponseToAllChannels(ECR_Block);
		Component.SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
		Component.SetCollisionEnabled(bSolid ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision);
	}
}

// --- Ortak taban ---

ARaftModule::ARaftModule()
{
	PrimaryActorTick.bCanEverTick = false;

	ModuleRoot = CreateDefaultSubobject<USceneComponent>(TEXT("ModuleRoot"));
	ModuleRoot->SetMobility(EComponentMobility::Movable);
	SetRootComponent(ModuleRoot);
}

UStaticMeshComponent* ARaftModule::AddPart(const TCHAR* MeshName, const FVector& Location, bool bSolid, USceneComponent* Parent)
{
	UStaticMeshComponent* Part = CreateDefaultSubobject<UStaticMeshComponent>(MeshName);
	Part->SetupAttachment(Parent ? Parent : ModuleRoot.Get());
	Part->SetRelativeLocation(Location);
	SetUpMesh(*Part, MeshName, bSolid);
	return Part;
}

void ARaftModule::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	UpdateParts();
}

// --- Motor ---

ARaftMotor::ARaftMotor()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;

	Mount = AddPart(TEXT("SM_Motor_Mount"), FVector::ZeroVector, true);
	Body = AddPart(TEXT("SM_Motor_Body"), FVector(SteerAxisX, 0.0, 0.0), true);
	Propeller = AddPart(TEXT("SM_Motor_Propeller"), PropellerLocation, false, Body);
}

void ARaftMotor::BeginPlay()
{
	Super::BeginPlay();
	SetThrottle(Throttle);
}

void ARaftMotor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Propeller->AddLocalRotation(FRotator(0.f, 0.f, Throttle * MaxPropellerRPM * 6.f * DeltaSeconds));
}

void ARaftMotor::SetThrottle(float NewThrottle)
{
	Throttle = FMath::Clamp(NewThrottle, -1.f, 1.f);
	SetActorTickEnabled(!FMath::IsNearlyZero(Throttle));
}

void ARaftMotor::SetSteerAngle(float NewAngle)
{
	SteerAngle = FMath::Clamp(NewAngle, -35.f, 35.f);
	UpdateParts();
}

void ARaftMotor::UpdateParts()
{
	Body->SetRelativeRotation(FRotator(0.f, SteerAngle, 0.f));
}

// --- Dümen ---

ARaftRudder::ARaftRudder()
{
	Base = AddPart(TEXT("SM_Rudder_Base"), FVector::ZeroVector, true);
	Wheel = AddPart(TEXT("SM_Rudder_Wheel"), WheelLocation, false);
	Blade = AddPart(TEXT("SM_Rudder_Blade"), FVector(SteerAxisX, 0.0, 0.0), false);
	Link = AddPart(TEXT("SM_Rudder_Link"), FVector(SteerAxisX, 0.0, 0.0) + TillerPin, false);
}

void ARaftRudder::SetSteerAngle(float NewAngle)
{
	SteerAngle = FMath::Clamp(NewAngle, -35.f, 35.f);
	UpdateParts();
}

void ARaftRudder::UpdateParts()
{
	const FRotator BladeRotation(0.f, SteerAngle, 0.f);
	Blade->SetRelativeRotation(BladeRotation);
	Wheel->SetRelativeRotation(FRotator(0.f, 0.f, SteerAngle * WheelRatio));

	// Çubuğun bir ucu kolun piminde, öbür ucu dişli kutusunun körüğünde.
	const FVector Pin = FVector(SteerAxisX, 0.0, 0.0) + BladeRotation.RotateVector(TillerPin);
	Link->SetRelativeLocationAndRotation(Pin, (LinkGuide - Pin).Rotation());
}

// --- Fren ---

ARaftBrake::ARaftBrake()
{
	Base = AddPart(TEXT("SM_Brake_Base"), FVector::ZeroVector, true);
	Lever = AddPart(TEXT("SM_Brake_Lever"), LeverLocation, false);
}

void ARaftBrake::SetBrake(float NewBrake)
{
	Brake = FMath::Clamp(NewBrake, 0.f, 1.f);
	UpdateParts();
}

void ARaftBrake::UpdateParts()
{
	Lever->SetRelativeRotation(FRotator(FMath::Lerp(-LeverRange, LeverRange, Brake), 0.f, 0.f));
}

// --- Batarya ---

ARaftBattery::ARaftBattery()
{
	Cradle = AddPart(TEXT("SM_Battery_Cradle"), FVector::ZeroVector, true);
	Pack = AddPart(TEXT("SM_Battery_Pack"), PackLocation, true);
}

void ARaftBattery::BeginPlay()
{
	Super::BeginPlay();
	UpdateParts();
}

void ARaftBattery::SetCharge(float NewCharge)
{
	Charge = FMath::Clamp(NewCharge, 0.f, 1.f);
	UpdateParts();
}

void ARaftBattery::UpdateParts()
{
	// M_ModuleGlow'daki "Fill" parametresi.
	Pack->SetCustomPrimitiveDataFloat(0, Charge);
}

// --- Bağlantı yuvası ---

ARaftSocket::ARaftSocket()
{
	PrimaryActorTick.bCanEverTick = true;

	Base = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("SM_Socket_Base"));
	SetRootComponent(Base);
	SetUpMesh(*Base, TEXT("SM_Socket_Base"), true);

	for (int32 Index = 0; Index < 4; ++Index)
	{
		UStaticMeshComponent* Clamp = CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("Clamp%d"), Index));
		Clamp->SetupAttachment(Base);
		Clamp->SetRelativeRotation(FRotator(0.f, 45.f + 90.f * Index, 0.f));
		SetUpMesh(*Clamp, TEXT("SM_Socket_Clamp"), false);
		Clamps.Add(Clamp);
	}
}

void ARaftSocket::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// İlk karede (Locked < 0) doğrudan son duruma geçer, sonra değişimleri yumuşak yapar.
	const float Target = GetModule() ? 1.f : 0.f;
	if (Locked == Target)
	{
		return;
	}
	Locked = Locked < 0.f ? Target : FMath::FInterpConstantTo(Locked, Target, DeltaSeconds, 1.f / ClampTime);

	Base->SetCustomPrimitiveDataFloat(0, Locked);
	for (UStaticMeshComponent* Clamp : Clamps)
	{
		Clamp->SetRelativeLocation(Clamp->GetRelativeRotation().Vector() * ClampTravel * (1.0 - FMath::SmoothStep(0.f, 1.f, Locked)));
	}
}

ARaftModule* ARaftSocket::GetModule() const
{
	TArray<AActor*> Attached;
	GetAttachedActors(Attached);
	for (AActor* Actor : Attached)
	{
		if (ARaftModule* Module = Cast<ARaftModule>(Actor))
		{
			return Module;
		}
	}
	return nullptr;
}

bool ARaftSocket::InstallModule(ARaftModule* Module)
{
	if (!Module || GetModule())
	{
		return false;
	}
	Module->AttachToActor(this, FAttachmentTransformRules::SnapToTargetNotIncludingScale);
	Module->SetActorRelativeLocation(FVector(0.0, 0.0, Height));
	return true;
}

ARaftModule* ARaftSocket::RemoveModule()
{
	ARaftModule* Module = GetModule();
	if (Module)
	{
		Module->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
	}
	return Module;
}
