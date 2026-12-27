#include "OceanDriftPlank.h"

#include "Camera/CameraComponent.h"
#include "Components/AudioComponent.h"
#include "Components/StaticMeshComponent.h"
#include "CurrentZone.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "GerstnerWaterWaves.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "OceanWater.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "RaftModules.h"
#include "RescueWave.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"
#include "WaterBodyComponent.h"
#include "WaterBodyOceanActor.h"
#include "WaterBodyTypes.h"
#include "WaterWaves.h"

namespace
{
	// Unreal cm kullanır: 1 m³ = 1.000.000 cm³.
	constexpr double KgPerM3ToKgPerCm3 = 1.0e-6;
	constexpr double SeaWaterDensity = 1025.0;

	// Kare düşüşlerinde hesaplanan su hızı patlamasın diye üst sınır (cm/sn).
	constexpr double MaxWaterVerticalSpeed = 600.0;

	// Bu hızın üstünde sıçrama daha da büyümez (cm/sn).
	constexpr float MaxSplashSpeed = 250.f;

	// Dümen kanadının mili, salın ortasına göre: kıç kenarının hemen dışında, motorun yanında (cm).
	const FVector RudderLocation(-500.0, 280.0, 29.0);

	// Kanat başka bir kenara geçince o kenardan bu kadar dışarıda durur (cm).
	constexpr double RudderGap = 15.0;

	// Motorun takıldığı yuva kenardan bu kadar içeride durur; pervane ancak o zaman suya sarkar (cm).
	// Yuva oraya en çok MaxSlide kayar, daha uzaktaki kenara motor takılmaz.
	constexpr double MotorReach = 100.0;
	constexpr double MaxSlide = 110.0;

	// Dümenin arkasındaki kenardan en az uzaklığı: dümenci arkasında durur (cm).
	constexpr double HelmRoom = 150.0;

	/** Açıyı en yakın dik açıya yuvarlar: -90, 0, 90 ya da 180. */
	double SnapToRightAngle(double Yaw)
	{
		const double Snapped = FRotator::NormalizeAxis(FMath::RoundToDouble(FRotator::NormalizeAxis(Yaw) / 90.0) * 90.0);
		return Snapped < -135.0 ? 180.0 : Snapped;
	}

	// Dönüşte en çok bu kadar yatar, yoksa güverte suya dalar (radyan, ~3 derece).
	constexpr double MaxLean = 0.05;

	// Kayadan çıkma hızı (cm/sn), en hızlı dönme (derece/sn) ve en hızlı yükselme (cm/sn): dalgalar bunların çok altında kalır.
	constexpr float MaxExitSpeed = 120.f;
	constexpr float MaxSpin = 110.f;
	constexpr float HullFriction = 0.06f;
	constexpr double MaxRiseSpeed = 420.0;

	// Sürüklenen salın akıntıya dönmesi: yay (1/sn²), sönüm (1/sn), en çok ivme (rad/sn²).
	// Akıntı AlignFlowMin'den yavaşsa dönmez, AlignFlowMax'ta tam güçle döner (cm/sn).
	constexpr double AlignSpring = 0.25;
	constexpr double AlignDamping = 0.6;
	constexpr double MaxAlign = 0.12;
	constexpr double AlignFlowMin = 40.0;
	constexpr double AlignFlowMax = 120.0;

	// Güvertenin ortasına ulaşan sıçramanın kenardakine oranı.
	constexpr float CenterSplash = 0.3f;
}

AOceanDriftPlank::AOceanDriftPlank()
	: LastWaterZ(InPlace, 0.0)
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PrePhysics;

	PlankMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PlankMesh"));
	SetRootComponent(PlankMesh);
	PlankMesh->SetMobility(EComponentMobility::Movable);
	PlankMesh->SetCollisionProfileName(TEXT("PhysicsActor"));
	PlankMesh->SetSimulatePhysics(true);
	PlankMesh->SetAngularDamping(0.5f);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (CubeMesh.Succeeded())
	{
		PlankMesh->SetStaticMesh(CubeMesh.Object);
	}

	const auto AddRudderPart = [this](const TCHAR* MeshName, USceneComponent* Parent)
	{
		const FString Path = FString::Printf(TEXT("/Game/CtrlDrift/Art/Meshes/Modules/%s.%s"), MeshName, MeshName);
		ConstructorHelpers::FObjectFinder<UStaticMesh> Mesh(*Path);
		UStaticMeshComponent* Part = CreateDefaultSubobject<UStaticMeshComponent>(MeshName);
		Part->SetupAttachment(Parent);
		Part->SetStaticMesh(Mesh.Object);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetGenerateOverlapEvents(false);
		Part->SetCanEverAffectNavigation(false);
		return Part;
	};
	RudderMount = AddRudderPart(TEXT("SM_Rudder_Mount"), PlankMesh);
	RudderMount->SetRelativeLocation(RudderLocation);
	RudderBlade = AddRudderPart(TEXT("SM_Rudder_Blade"), RudderMount);

	static ConstructorHelpers::FObjectFinder<USoundBase> SplashFinder(TEXT("/Game/Audio/SFX/SW_Splash.SW_Splash"));
	if (SplashFinder.Succeeded())
	{
		SplashSound = SplashFinder.Object;
	}

	// Kamera tahtanın konumunu izler ama yatmasını ve ölçeğini almaz, yoksa ufuk da sallanır.
	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(PlankMesh);
	CameraBoom->SetUsingAbsoluteRotation(true);
	CameraBoom->SetUsingAbsoluteScale(true);
	CameraBoom->SetRelativeRotation(FRotator(-16.f, 30.f, 0.f));
	CameraBoom->TargetArmLength = 1100.f;
	CameraBoom->bDoCollisionTest = false;
	CameraBoom->bEnableCameraLag = true;
	CameraBoom->CameraLagSpeed = 2.f;

	FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
	FollowCamera->SetupAttachment(CameraBoom);
}

void AOceanDriftPlank::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	if (const UStaticMesh* Mesh = PlankMesh->GetStaticMesh())
	{
		const FVector MeshSize = Mesh->GetBoundingBox().GetSize().ComponentMax(FVector(1.0));
		PlankMesh->SetWorldScale3D(PlankSize / MeshSize);
	}
}

void AOceanDriftPlank::BeginPlay()
{
	Super::BeginPlay();

	const double VolumeCm3 = PlankSize.X * PlankSize.Y * PlankSize.Z;
	PlankMesh->SetMassOverrideInKg(NAME_None, VolumeCm3 * WoodDensity * KgPerM3ToKgPerCm3, true);

	// Kurtarma dalgası salı kayanın içinden geçirebilir; çarpışma geri gelince fizik onu fırlatmasın, yavaşça çıkarsın.
	PlankMesh->BodyInstance.SetMaxDepenetrationVelocity(MaxExitSpeed);
	PlankMesh->SetPhysicsMaxAngularVelocityInDegrees(MaxSpin);

	// Kayaya yaslanan sal takılmasın, akıntıyla kenarından kayıp gitsin.
	UPhysicalMaterial* Slick = NewObject<UPhysicalMaterial>(this);
	Slick->Friction = Slick->StaticFriction = HullFriction;
	Slick->bOverrideFrictionCombineMode = true;
	Slick->FrictionCombineMode = EFrictionCombineMode::Min;
	PlankMesh->SetPhysMaterialOverride(Slick);

	PlankMesh->SetNotifyRigidBodyCollision(true);
	PlankMesh->OnComponentHit.AddDynamic(this, &AOceanDriftPlank::HandleHit);

	for (TActorIterator<AWaterBodyOcean> It(GetWorld()); It; ++It)
	{
		Ocean = *It;
		break;
	}

	for (TActorIterator<ACurrentZone> It(GetWorld()); It; ++It)
	{
		CurrentZones.Add(*It);
	}

	if (!Ocean.IsValid())
	{
		UE_LOG(LogTemp, Warning, TEXT("%s: haritada WaterBodyOcean yok, tahta yüzemez."), *GetName());
	}

	CreateWetMap();

	RescueWave = GetWorld()->SpawnActor<ARescueWave>();
	if (RescueWave.IsValid())
	{
		RescueWave->SetRaft(*this);
	}

	if (bUseFollowCamera)
	{
		// Oyuncu pawn'ı bu karede kamerayı kendine alıyor, o yüzden bir kare bekliyoruz.
		GetWorldTimerManager().SetTimerForNextTick(this, &AOceanDriftPlank::ActivateFollowCamera);
	}
}

void AOceanDriftPlank::ActivateFollowCamera()
{
	if (APlayerController* PlayerController = GetWorld()->GetFirstPlayerController())
	{
		PlayerController->SetViewTarget(this);
	}
}

FVector AOceanDriftPlank::GetDeckLocation() const
{
	return PlankMesh->Bounds.Origin + PlankMesh->GetUpVector() * (PlankSize.Z * 0.5);
}

FVector AOceanDriftPlank::GetRudderLocation() const
{
	return RudderBlade->GetComponentLocation();
}

float AOceanDriftPlank::ResolveDriftYaw() const
{
	if (bFollowWaveDirection && Ocean.IsValid())
	{
		const UWaterWavesBase* WavesBase = Ocean->GetWaterWaves();
		const UGerstnerWaterWaves* Waves = WavesBase ? Cast<UGerstnerWaterWaves>(WavesBase->GetWaterWaves()) : nullptr;
		if (Waves)
		{
			if (const UGerstnerWaterWaveGeneratorSimple* Generator = Cast<UGerstnerWaterWaveGeneratorSimple>(Waves->GerstnerWaveGenerator))
			{
				return Generator->WindAngleDeg;
			}
		}
	}
	return DriftYaw;
}

FVector AOceanDriftPlank::GetDriftVelocity() const
{
	return GetCurrentAt(PlankMesh->Bounds.Origin);
}

FVector AOceanDriftPlank::GetCurrentAt(const FVector& Location) const
{
	FVector Flow = FVector::ZeroVector;
	double Total = 0.0;
	for (const TWeakObjectPtr<ACurrentZone>& Zone : CurrentZones)
	{
		const double Weight = Zone.IsValid() ? Zone->GetWeight(Location) : 0.0;
		if (Weight > 0.0)
		{
			Flow += Zone->GetFlow(Location) * Weight;
			Total += Weight;
		}
	}
	if (Total >= 1.0)
	{
		return Flow / Total;
	}
	return Flow + FRotator(0.f, ResolveDriftYaw(), 0.f).Vector() * DriftSpeed * (1.0 - Total);
}

ARaftSocket* AOceanDriftPlank::FindFreeSocket(const ARaftModule& Module) const
{
	TArray<AActor*> Attached;
	GetAttachedActors(Attached);
	ARaftSocket* Best = nullptr;
	int32 BestRank = 0;
	for (AActor* Actor : Attached)
	{
		ARaftSocket* Socket = Cast<ARaftSocket>(Actor);
		if (Socket && !Socket->GetModule() && Socket->Accepts(&Module))
		{
			const int32 Rank = Socket == Module.GetHome() ? 3 : Socket->GetAcceptedModule() && Module.IsA(Socket->GetAcceptedModule()) ? 2 : 1;
			if (Rank > BestRank)
			{
				Best = Socket;
				BestRank = Rank;
			}
		}
	}
	return Best;
}

FVector AOceanDriftPlank::GetHeading() const
{
	return FRotator(0.0, PlankMesh->GetComponentRotation().Yaw + HeadingYaw, 0.0).Vector();
}

FVector AOceanDriftPlank::GetHeadingRight() const
{
	const FVector Heading = GetHeading();
	return FVector(-Heading.Y, Heading.X, 0.0);
}

double AOceanDriftPlank::GetStickYaw() const
{
	return SnapToRightAngle(HeadingYaw - HelmYaw);
}

FString AOceanDriftPlank::GetThrottleKeysAt(double StickYaw)
{
	const double Yaw = SnapToRightAngle(StickYaw);
	return Yaw < -45.0 ? TEXT("A/D") : Yaw > 135.0 ? TEXT("S/W") : Yaw > 45.0 ? TEXT("D/A") : TEXT("W/S");
}

FString AOceanDriftPlank::GetSteerKeys() const
{
	const double Yaw = GetStickYaw();
	return Yaw < -45.0 ? TEXT("S/W") : Yaw > 135.0 ? TEXT("D/A") : Yaw > 45.0 ? TEXT("W/S") : TEXT("A/D");
}

TArray<FVector> AOceanDriftPlank::GetMountSides(const FTransform& Home, const ARaftModule& Module) const
{
	const FVector Clockwise[] = { FVector::ForwardVector, FVector::RightVector, FVector::BackwardVector, FVector::LeftVector };
	TArray<FVector> Sides;
	if (Module.IsA<ARaftRudder>())
	{
		Sides.Append(Clockwise);
	}
	else if (Module.IsA<ARaftMotor>())
	{
		for (const FVector& Edge : Clockwise)
		{
			if ((GetHalfSize() | Edge.GetAbs()) - MotorReach - (Home.GetLocation() | Edge) <= MaxSlide)
			{
				Sides.Add(Edge);
			}
		}
	}
	return Sides;
}

FTransform AOceanDriftPlank::GetSocketPose(const FTransform& Home, const ARaftModule& Module, const FVector& Toward) const
{
	const TArray<FVector> Sides = GetMountSides(Home, Module);
	if (Sides.IsEmpty())
	{
		return Home;
	}
	FVector Side = Sides[0];
	for (const FVector& Other : Sides)
	{
		Side = (Toward | Other) > (Toward | Side) ? Other : Side;
	}

	const FVector Location = Home.GetLocation();
	const double Along = Location | Side;
	const double Edge = GetHalfSize() | Side.GetAbs();
	if (Module.IsA<ARaftRudder>())
	{
		// Dümencinin arkasında duracağı yer kalsın.
		return FTransform(FRotator(0.0, Side.Rotation().Yaw, 0.0), Location + Side * FMath::Max(HelmRoom - Edge - Along, 0.0));
	}
	// Motorun arkası kenara bakar, pervane sudan sarkar.
	return FTransform(FRotator(0.0, (-Side).Rotation().Yaw, 0.0), Location + Side * (Edge - MotorReach - Along));
}

void AOceanDriftPlank::PlaceOnWater(const FVector& Location, float Yaw)
{
	FVector Target = Location;
	if (Ocean.IsValid())
	{
		// Yüzerken batan kısım yoğunluk oranı kadardır.
		const double Draft = PlankSize.Z * (0.5 - WoodDensity / SeaWaterDensity);
		Target.Z = OceanWater::GetHeight(*Ocean->GetWaterBodyComponent(), Location).Get(Location.Z - Draft) + Draft;
	}
	PlankMesh->SetWorldLocationAndRotation(Target, FRotator(0.f, Yaw, 0.f), false, nullptr, ETeleportType::ResetPhysics);
	PlankMesh->SetPhysicsLinearVelocity(FVector::ZeroVector);
	PlankMesh->SetPhysicsAngularVelocityInRadians(FVector::ZeroVector);
	bHasLastWaterZ = false;
	LastWaterLine.Reset();
}

bool AOceanDriftPlank::IsOnDeck(const FVector& Location) const
{
	const FVector Local = PlankMesh->GetComponentQuat().UnrotateVector(Location - PlankMesh->Bounds.Origin);
	return FMath::Abs(Local.X) < PlankSize.X * 0.5 && FMath::Abs(Local.Y) < PlankSize.Y * 0.5 && Local.Z > 0.0 && Local.Z < 400.0;
}

float AOceanDriftPlank::GetSpeedThroughWater() const
{
	return (PlankMesh->GetPhysicsLinearVelocity() - GetDriftVelocity()) | GetHeading();
}

float AOceanDriftPlank::GetDragRate() const
{
	return HorizontalDrag * WoodDensity / SeaWaterDensity;
}

void AOceanDriftPlank::HandleHit(UPrimitiveComponent* Mine, AActor* Other, UPrimitiveComponent* OtherComponent, FVector Impulse, const FHitResult& Hit)
{
	const APawn* Creature = Cast<APawn>(Other);
	if (Creature && OtherComponent && !Creature->IsPlayerControlled())
	{
		OtherComponent->SetCollisionResponseToChannel(Mine->GetCollisionObjectType(), ECR_Ignore);
		OtherComponent->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore); // Altından geçerken güvertedeki oyuncuyu itmesin.
	}
}

void AOceanDriftPlank::AlignToCurrent()
{
	const FVector Current = GetDriftVelocity();
	const double Pull = FMath::SmoothStep(AlignFlowMin, AlignFlowMax, Current.Size2D());
	const double Error = FMath::DegreesToRadians(FRotator::NormalizeAxis(Current.Rotation().Yaw - GetHeading().Rotation().Yaw));
	const double Turn = Error * AlignSpring - PlankMesh->GetPhysicsAngularVelocityInRadians().Z * AlignDamping;
	PlankMesh->AddTorqueInRadians(FVector(0.0, 0.0, FMath::Clamp(Turn, -MaxAlign, MaxAlign) * Pull), NAME_None, /*bAccelChange=*/true);
}

void AOceanDriftPlank::DriveModules(float DeltaSeconds)
{
	TArray<AActor*> Attached;
	GetAttachedActors(Attached, /*bResetArray=*/true, /*bRecursivelyIncludeAttachedActors=*/true);

	Modules.Reset();
	for (AActor* Actor : Attached)
	{
		ARaftModule* Module = Cast<ARaftModule>(Actor);
		if (Module && Module->IsInstalled())
		{
			Modules.Add(Module);
		}
	}
	UpdateHeading();

	// Kanat ve motor simidi izler. Dümen takılı değilse ortada dururlar.
	const ARaftRudder* Rudder = FindModule<ARaftRudder>();
	RudderBlade->SetRelativeRotation(FRotator(0.f, Rudder ? -Rudder->GetSteerAngle() : 0.f, 0.f));
	if (ARaftMotor* Motor = FindModule<ARaftMotor>())
	{
		Motor->SetSteerAngle(Rudder ? Rudder->GetMotorAngle() : 0.f);
	}

	for (ARaftModule* Module : Modules)
	{
		Module->DriveRaft(*this, DeltaSeconds);
	}
	LeanIntoTurn();
	if (!Rudder || !FindModule<ARaftMotor>())
	{
		AlignToCurrent();
	}

	// İlerleyen gövde yana kaymaya direnir, böylece sal motorun ittiği yöne gider.
	// Kuvvet suya göre hıza diktir: hızı yalnızca döndürür, dönüşte fren yapmaz.
	const FVector Forward = GetHeading();
	const FVector Right = GetHeadingRight();
	const FVector Flow = PlankMesh->GetPhysicsLinearVelocity() - GetDriftVelocity();
	const double Ahead = Flow | Forward;
	const double Side = Flow | Right;
	const double Speed = FMath::Sqrt(Ahead * Ahead + Side * Side);
	if (Speed > 1.0)
	{
		const double Grip = FMath::Min(KeelGrip * FMath::Abs(Ahead), 2.0) * Side / Speed;
		PlankMesh->AddForce((Forward * Side * FMath::Sign(Ahead) - Right * FMath::Abs(Ahead)) * Grip, NAME_None, /*bAccelChange=*/true);
	}
}

void AOceanDriftPlank::PushSideways(const FVector& Force, const FVector& Location)
{
	const FVector Up = PlankMesh->GetUpVector();
	const FVector Level = Location + Up * ((PlankMesh->GetCenterOfMass() - Location) | Up);
	PlankMesh->AddForceAtLocation(Force, Level);
}

void AOceanDriftPlank::UpdateHeading()
{
	const ARaftRudder* Helm = FindModule<ARaftRudder>();
	HelmYaw = Helm ? SnapToRightAngle(Helm->GetActorRotation().Yaw - PlankMesh->GetComponentRotation().Yaw) : 0.0;

	const ARaftMotor* Motor = FindModule<ARaftMotor>();
	if (!Motor)
	{
		return;
	}
	const FTransform ToRaft(PlankMesh->GetComponentQuat(), PlankMesh->GetComponentLocation());
	const double Snapped = SnapToRightAngle(Motor->GetActorRotation().Yaw - PlankMesh->GetComponentRotation().Yaw);

	// Kanat motorla aynı kenardadır, pervaneye değmesin diye motorun boş yanında.
	const FQuat Turn = FRotator(0.0, Snapped, 0.0).Quaternion();
	const double Beside = Turn.UnrotateVector(ToRaft.InverseTransformPosition(Motor->GetActorLocation())).Y;
	const double Lateral = Beside > RudderLocation.Y * 0.5 ? -RudderLocation.Y : RudderLocation.Y;
	const double Edge = GetHalfSize() | Turn.GetForwardVector().GetAbs();
	const FVector Place = Snapped == 0.0 && Lateral > 0.0 ? RudderLocation : Turn.RotateVector(FVector(-Edge - RudderGap, Lateral, RudderLocation.Z));
	if (HeadingYaw != Snapped || !RudderMount->GetRelativeLocation().Equals(Place, 1.0))
	{
		HeadingYaw = Snapped;
		RudderMount->SetRelativeLocationAndRotation(Place, Turn);
	}
}

void AOceanDriftPlank::LeanIntoTurn()
{
	// Yanlamasına giderken yatmaz: sal o yana daha uzun ve ağır döner.
	const double Along = FMath::Cos(FMath::DegreesToRadians(HeadingYaw));
	if (FMath::Abs(Along) < 0.5)
	{
		return;
	}

	const double Gravity = -GetWorld()->GetGravityZ();
	const double Turn = GetSpeedThroughWater() * PlankMesh->GetPhysicsAngularVelocityInRadians().Z;
	double Lean = FMath::Clamp(TurnLean * Turn / Gravity, -MaxLean, MaxLean);

	// Dalga salı zaten o yana yatırdıysa bırakır. Yoksa kenar suya gömülünce doğrultan kuvvet yetmez, sal devrilir.
	const double Tilt = -PlankMesh->GetRightVector().Z * Along * FMath::Sign(Lean);
	Lean *= 1.0 - FMath::Clamp(Tilt / (2.0 * MaxLean), 0.0, 1.0);

	// Suyun 1 radyan yatışı geri doğrultma ivmesi: örnek noktalar genişliğin çeyreğinde durur,
	// (g·ρsu·L·W·(W/4)²) / (ρtahta·L·W·H·W²/12) = 0.75·g·ρsu / (ρtahta·H).
	const double Stiffness = 0.75 * Gravity * SeaWaterDensity / (WoodDensity * PlankSize.Z);
	PlankMesh->AddTorqueInRadians(-PlankMesh->GetForwardVector() * Along * Lean * Stiffness, NAME_None, /*bAccelChange=*/true);
}

void AOceanDriftPlank::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	const UWaterBodyComponent* Water = Ocean.IsValid() ? Ocean->GetWaterBodyComponent() : nullptr;
	if (!Water || !PlankMesh->IsSimulatingPhysics() || DeltaSeconds < UE_SMALL_NUMBER)
	{
		return;
	}

	const double Gravity = -GetWorld()->GetGravityZ();
	const double PointVolume = PlankSize.X * PlankSize.Y * PlankSize.Z / NumSamples;
	const double PointMass = PlankMesh->GetMass() / NumSamples;
	const double PointBuoyancy = SeaWaterDensity * KgPerM3ToKgPerCm3 * PointVolume * Gravity;
	const FVector Center = PlankMesh->Bounds.Origin;
	const FQuat Rotation = PlankMesh->GetComponentQuat();

	constexpr EWaterBodyQueryFlags QueryFlags =
		EWaterBodyQueryFlags::ComputeLocation | EWaterBodyQueryFlags::ComputeNormal |
		EWaterBodyQueryFlags::ComputeDepth | EWaterBodyQueryFlags::IncludeWaves;

	bool bAllSampled = true;
	for (int32 Index = 0; Index < NumSamples; ++Index)
	{
		const double AlongX = ((Index % SamplesX) + 0.5) / SamplesX - 0.5;
		const double AlongY = ((Index / SamplesX) + 0.5) / SamplesY - 0.5;
		const FVector Point = Center + Rotation.RotateVector(FVector(AlongX * PlankSize.X, AlongY * PlankSize.Y, 0.0));

		const auto Query = Water->TryQueryWaterInfoClosestToWorldLocation(Point, QueryFlags);
		if (!Query.HasValue())
		{
			bAllSampled = false;
			continue;
		}

		const double WaterZ = Query.GetValue().GetWaterSurfaceLocation().Z + (RescueWave.IsValid() ? RescueWave->GetRise(Point) : 0.0);
		const FVector Normal = Query.GetValue().GetWaterSurfaceNormal();

		const double WaterVerticalSpeed = bHasLastWaterZ
			? FMath::Clamp((WaterZ - LastWaterZ[Index]) / DeltaSeconds, -MaxWaterVerticalSpeed, MaxWaterVerticalSpeed)
			: 0.0;
		LastWaterZ[Index] = WaterZ;

		// 0 = tamamen havada, 1 = tamamen suda.
		const double Submerged = FMath::Clamp((WaterZ - Point.Z) / PlankSize.Z + 0.5, 0.0, 1.0);
		if (Submerged <= 0.0)
		{
			continue;
		}

		// Arşimet: batan hacmin suyunun ağırlığı kadar itme. Yüzey eğikse itme de eğik olur;
		// tahtayı dalganın yamacından aşağı kaydıran budur.
		const FVector Slope = Normal / FMath::Max(Normal.Z, 0.2);
		FVector Force = Slope * PointBuoyancy * Submerged;

		// Sürtünme: noktanın hızını suyun hızına yaklaştırır.
		const FVector Current = GetCurrentAt(Point);
		const FVector WaterVelocity(Current.X, Current.Y, WaterVerticalSpeed);
		const FVector RelativeVelocity = WaterVelocity - PlankMesh->GetPhysicsLinearVelocityAtPoint(Point);
		Force += RelativeVelocity * FVector(HorizontalDrag, HorizontalDrag, VerticalDrag) * PointMass * Submerged;

		PlankMesh->AddForceAtLocation(Force, Point);
	}
	bHasLastWaterZ = bAllSampled;

	const FVector Velocity = PlankMesh->GetPhysicsLinearVelocity();
	if (Velocity.Z > MaxRiseSpeed)
	{
		PlankMesh->SetPhysicsLinearVelocity(FVector(Velocity.X, Velocity.Y, MaxRiseSpeed));
	}

	DriveModules(DeltaSeconds);
	UpdateWetMap(*Water, DeltaSeconds);
}

void AOceanDriftPlank::CreateWetMap()
{
	const UStaticMesh* Mesh = PlankMesh->GetStaticMesh();
	WetMap = UTexture2D::CreateTransient(WetGridSize, WetGridSize, PF_R16F);
	if (!Mesh || !WetMap)
	{
		return;
	}

	WetMap->SRGB = false;
	WetMap->NeverStream = true;
	WetMap->CompressionSettings = TC_HalfFloat;
	WetMap->Filter = TF_Bilinear;
	WetMap->AddressX = TA_Clamp;
	WetMap->AddressY = TA_Clamp;
	WetMap->UpdateResource();

	// Başlangıçta kuru: sınır mesh'in altında.
	const FVector MeshSize = Mesh->GetBoundingBox().GetSize();
	WetLine.Init(-MeshSize.Z, WetGridSize * WetGridSize);
	LastWaterLine.Reset();

	for (int32 Slot = 0; Slot < PlankMesh->GetNumMaterials(); ++Slot)
	{
		if (UMaterialInstanceDynamic* Material = PlankMesh->CreateDynamicMaterialInstance(Slot))
		{
			Material->SetTextureParameterValue(TEXT("WetMap"), WetMap);
			Material->SetVectorParameterValue(TEXT("RaftSize"), FLinearColor(MeshSize.X, MeshSize.Y, MeshSize.Z));
			Material->SetScalarParameterValue(TEXT("DynamicWet"), 1.f);
		}
	}
}

void AOceanDriftPlank::UpdateWetMap(const UWaterBodyComponent& Water, float DeltaSeconds)
{
	const UWaterWavesBase* Waves = Water.GetWaterWaves();
	if (!Waves || !WetMap || WetLine.IsEmpty())
	{
		return;
	}

	const FVector Center = PlankMesh->Bounds.Origin;
	const FQuat Rotation = PlankMesh->GetComponentQuat();
	const double UpZ = FMath::Max(Rotation.GetUpVector().Z, 0.2);
	const double ScaleZ = FMath::Max(PlankMesh->GetComponentScale().Z, 0.01);
	const double SeaLevel = Water.GetConstantSurfaceZ();
	const float WaveTime = Water.GetWaveReferenceTime();

	const bool bHasHistory = LastWaterLine.Num() == WetLine.Num();
	LastWaterLine.SetNumZeroed(WetLine.Num());

	// Çizim iş parçacığı veriyi sonra okur; iş bitince aşağıdaki lambda siler.
	FFloat16* Pixels = new FFloat16[WetLine.Num()];

	float BestSplashIntensity = 0.f;
	FVector BestSplashPoint = Center;

	for (int32 Index = 0; Index < WetLine.Num(); ++Index)
	{
		const double AlongX = (Index % WetGridSize + 0.5) / WetGridSize - 0.5;
		const double AlongY = (Index / WetGridSize + 0.5) / WetGridSize - 0.5;
		const FVector Point = Center + Rotation.RotateVector(FVector(AlongX * PlankSize.X, AlongY * PlankSize.Y, 0.0));

		FVector Normal;
		const double WaterZ = SeaLevel + Waves->GetWaveHeightAtPosition(Point, /*InWaterDepth=*/10000.f, WaveTime, Normal);
		const float WaterLine = (WaterZ - Point.Z) / UpZ / ScaleZ;

		const float RiseSpeed = bHasHistory ? FMath::Clamp((WaterLine - LastWaterLine[Index]) / DeltaSeconds, 0.f, MaxSplashSpeed) : 0.f;
		LastWaterLine[Index] = WaterLine;

		const float Edge = 2.f * FMath::Max(FMath::Abs(AlongX), FMath::Abs(AlongY));
		const float EdgeWeight = FMath::Lerp(CenterSplash, 1.f, FMath::SmoothStep(0.6f, 0.95f, Edge));
		const float Splash = (SplashHeight + SplashPerSpeed * RiseSpeed) * EdgeWeight;

		WetLine[Index] = FMath::Max(WetLine[Index] - DryingSpeed * DeltaSeconds, WaterLine + Splash);
		Pixels[Index] = WetLine[Index];

		// RiseSpeed mesh uzayında: gerçek dünya cm/sn'ye çevrilir ki eşik tahtanın ölçeğinden bağımsız olsun.
		const float SplashIntensity = RiseSpeed * ScaleZ * static_cast<float>(UpZ) * EdgeWeight;
		if (SplashIntensity > BestSplashIntensity)
		{
			BestSplashIntensity = SplashIntensity;
			BestSplashPoint = Point;
		}
	}

	// Eşiği yukarı doğru geçtiğinde çalar; tekrar tetiklenebilmesi için önce yarısına kadar inmesi gerekir.
	// Yoksa uzun bir dalga yükselişi boyunca aynı sıçrama cooldown süresi kadar sık sık üst üste biner.
	if (!bSplashArmed && BestSplashIntensity < SplashSoundThreshold * 0.5f)
	{
		bSplashArmed = true;
	}

	if (bSplashArmed && BestSplashIntensity > SplashSoundThreshold)
	{
		const double Now = GetWorld()->GetTimeSeconds();
		if (Now - LastSplashTime > SplashSoundCooldown)
		{
			LastSplashTime = Now;
			bSplashArmed = false;
			PlaySplash(BestSplashPoint, BestSplashIntensity);
		}
	}

	const FUpdateTextureRegion2D* Region = new FUpdateTextureRegion2D(0, 0, 0, 0, WetGridSize, WetGridSize);
	WetMap->UpdateTextureRegions(0, 1, Region, WetGridSize * sizeof(FFloat16), sizeof(FFloat16), reinterpret_cast<uint8*>(Pixels),
		[](uint8* Data, const FUpdateTextureRegion2D* Regions)
		{
			delete[] reinterpret_cast<FFloat16*>(Data);
			delete Regions;
		});
}

void AOceanDriftPlank::PlaySplash(const FVector& Location, float Intensity)
{
	if (!SplashSound)
	{
		return;
	}

	// 0 = eşiğe yakın hafif sıçrama, 1 = en sert çarpma: daha yüksek ve daha ince (tiz) çalar,
	// sanki dalga üstümüze su fırlatmış gibi.
	const float Range = FMath::Max(SplashSoundFullIntensity - SplashSoundThreshold, 1.f);
	const float Strength = FMath::Clamp((Intensity - SplashSoundThreshold) / Range, 0.f, 1.f);
	const float Volume = FMath::Lerp(0.7f, 1.5f, Strength);
	const float Pitch = FMath::Lerp(1.15f, 1.5f, Strength);
	const float StartTime = FMath::FRandRange(2.f, 40.f);

	UE_LOG(LogTemp, Log, TEXT("%s: dalga sıçraması, yoğunluk=%.0f cm/sn, güç=%.2f"), *GetName(), Intensity, Strength);

	UAudioComponent* Audio = UGameplayStatics::SpawnSoundAtLocation(
		this, SplashSound, Location, FRotator::ZeroRotator, Volume, Pitch, StartTime);
	if (!Audio)
	{
		return;
	}

	// Dalga dosyası uzun: kısa bir vuruş gibi duyulması için az sonra söndürüyoruz.
	const float PlayDuration = FMath::Lerp(0.45f, 1.0f, Strength);
	const float FadeOut = SplashSoundFadeOut;
	TWeakObjectPtr<UAudioComponent> WeakAudio = Audio;
	FTimerHandle FadeTimer;
	GetWorldTimerManager().SetTimer(FadeTimer, [WeakAudio, FadeOut]()
	{
		if (UAudioComponent* FadingAudio = WeakAudio.Get())
		{
			FadingAudio->FadeOut(FadeOut, 0.f);
		}
	}, PlayDuration, /*bLoop=*/false);
}
