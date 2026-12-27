#include "StormZone.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/AudioComponent.h"
#include "Components/BoxComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PostProcessComponent.h"
#include "Engine/StaticMesh.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "RaftAudio.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	// Yağmur, kenarı RainTile olan ve her yöne tekrar eden küplerden oluşur (cm).
	constexpr int32 RainLayers = 4;
	constexpr int32 DropsPerTile = 14;
	constexpr double RainTile = 800.0;

	// Şimşeğin uzaklığı, yüksekliği ve kalınlığı (cm); bakış yönünden en çok sapması (derece).
	constexpr double BoltNear = 12000.0;
	constexpr double BoltFar = 20000.0;
	constexpr double BoltHeight = 8000.0;
	constexpr double BoltWidth = 45.0;
	constexpr double BoltSpread = 45.0;
	constexpr int32 BoltSegments = 14;
	constexpr float BoltTime = 0.3f;

	// Sesin hızı (cm/sn).
	constexpr double SoundSpeed = 34000.0;

	/** A ile B arasına gerilmiş kutu. Motorun küpünün kenarı 100 cm'dir. */
	FTransform Beam(const FVector& A, const FVector& B, double Width)
	{
		return FTransform(FQuat::FindBetweenVectors(FVector::UpVector, B - A), (A + B) * 0.5, FVector(Width, Width, FVector::Dist(A, B)) / 100.0);
	}
}

AStormZone::AStormZone()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostUpdateWork;

	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));

	Area = CreateDefaultSubobject<UBoxComponent>(TEXT("Area"));
	Area->SetupAttachment(GetRootComponent());
	Area->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Area->SetCanEverAffectNavigation(false);
	Area->ShapeColor = FColor(90, 120, 200);

	Darkness = CreateDefaultSubobject<UPostProcessComponent>(TEXT("Darkness"));
	Darkness->SetupAttachment(GetRootComponent());
	Darkness->bUnbound = true;
	Darkness->Priority = 10.f;
	Darkness->BlendWeight = 0.f;
	Darkness->Settings.bOverride_ColorGain = true;
	Darkness->Settings.bOverride_ColorSaturation = true;
	Darkness->Settings.ColorSaturation = FVector4(1.0, 1.0, 1.0, 0.75);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> RainMaterial(TEXT("/Game/CtrlDrift/Art/Materials/Cevre/M_Yagmur.M_Yagmur"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> BoltMaterial(TEXT("/Game/CtrlDrift/Art/Materials/Cevre/M_Simsek.M_Simsek"));
	const auto AddInstances = [this](const FName Name, UMaterialInterface* Material)
	{
		UInstancedStaticMeshComponent* Part = CreateDefaultSubobject<UInstancedStaticMeshComponent>(Name);
		Part->SetupAttachment(GetRootComponent());
		Part->SetMobility(EComponentMobility::Movable);
		Part->SetUsingAbsoluteLocation(true);
		Part->SetUsingAbsoluteRotation(true);
		Part->SetUsingAbsoluteScale(true);
		Part->SetStaticMesh(Cube.Object);
		Part->SetMaterial(0, Material);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCanEverAffectNavigation(false);
		Part->SetCastShadow(false);
		Part->SetVisibility(false);
		return Part;
	};
	for (int32 Layer = 0; Layer < RainLayers; ++Layer)
	{
		Rain.Add(AddInstances(*FString::Printf(TEXT("Rain%d"), Layer), RainMaterial.Object));
	}
	Bolt = AddInstances(TEXT("Bolt"), BoltMaterial.Object);

	static ConstructorHelpers::FObjectFinder<USoundBase> WindSound(TEXT("/Game/Sfx/Windy_Place_002.Windy_Place_002"));
	Wind = CreateDefaultSubobject<UAudioComponent>(TEXT("Wind"));
	Wind->SetupAttachment(GetRootComponent());
	Wind->SetSound(WindSound.Object);
	Wind->bAutoActivate = false;
	Wind->bAllowSpatialization = false;

	Downpour = RaftAudio::AddSound(*this, GetRootComponent(), TEXT("Downpour"), TEXT("SW_Yagmur_Dongu"));
	Downpour->AttenuationSettings = nullptr;
	Downpour->bAllowSpatialization = false;
	for (const TCHAR* Name : { TEXT("SW_Gok_1"), TEXT("SW_Gok_2"), TEXT("SW_Gok_3") })
	{
		if (USoundBase* Sound = RaftAudio::Load(Name))
		{
			Thunders.Add(Sound);
		}
	}
}

void AStormZone::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	Area->SetBoxExtent(FVector(HalfSize.X, HalfSize.Y, 1500.0));
}

void AStormZone::BeginPlay()
{
	Super::BeginPlay();
	NextBolt = FMath::FRandRange(BoltInterval.X, BoltInterval.Y);

	const FQuat Slant = FQuat::FindBetweenVectors(FVector::UpVector, -RainVelocity);
	FRandomStream Random(26);
	for (UInstancedStaticMeshComponent* Layer : Rain)
	{
		TArray<FTransform> Drops;
		for (int32 Drop = 0; Drop < DropsPerTile; ++Drop)
		{
			const FVector Spot = FVector(Random.FRand(), Random.FRand(), Random.FRand()) * RainTile;
			const FVector Size(Random.FRandRange(0.5f, 0.9f), Random.FRandRange(0.5f, 0.9f), Random.FRandRange(35.f, 75.f));
			for (int32 X = -1; X <= 1; ++X)
			{
				for (int32 Y = -1; Y <= 1; ++Y)
				{
					for (int32 Z = -1; Z <= 1; ++Z)
					{
						Drops.Emplace(Slant, Spot + FVector(X, Y, Z) * RainTile, Size / 100.0);
					}
				}
			}
		}
		Layer->AddInstances(Drops, /*bShouldReturnIndices=*/false);
	}
}

void AStormZone::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	const APlayerCameraManager* Camera = UGameplayStatics::GetPlayerCameraManager(this, 0);
	if (!Camera)
	{
		return;
	}
	const FVector Eye = Camera->GetCameraLocation();
	const FVector Local = GetActorTransform().InverseTransformPositionNoScale(Eye);
	const double Inside = FMath::Min(HalfSize.X - FMath::Abs(Local.X), HalfSize.Y - FMath::Abs(Local.Y));
	Strength = FMath::SmoothStep(0.0, 1.0, FMath::Clamp(Inside / EdgeFade, 0.0, 1.0));

	UpdateRain(Eye, DeltaSeconds);
	UpdateBolt(Eye, Camera->GetCameraRotation().Yaw, DeltaSeconds);

	// Şimşek görüntüyü bir an aydınlatır.
	const float Gain = 1.f + 1.6f * GetFlash();
	Darkness->BlendWeight = Strength;
	Darkness->Settings.ColorGain = FVector4(Shade.R * Gain, Shade.G * Gain, Shade.B * Gain, 1.0);

	RaftAudio::Loop(*Wind, Strength * WindVolume);
	RaftAudio::Loop(*Downpour, Strength * DownpourVolume);
}

void AStormZone::UpdateRain(const FVector& Eye, float DeltaSeconds)
{
	RainOffset += RainVelocity * DeltaSeconds;

	// Küpler tekrar ettiği için kameranın içinde olduğu küpe atlamak görünmez: damlalar dünyada düşmeyi sürdürür.
	const FVector Tile = (Eye - RainOffset) / RainTile;
	const FVector Corner = FVector(FMath::FloorToDouble(Tile.X), FMath::FloorToDouble(Tile.Y), FMath::FloorToDouble(Tile.Z)) * RainTile + RainOffset;
	for (int32 Layer = 0; Layer < Rain.Num(); ++Layer)
	{
		const bool bShow = Strength > (Layer + 0.3f) / Rain.Num();
		Rain[Layer]->SetVisibility(bShow);
		if (bShow)
		{
			Rain[Layer]->SetWorldLocation(Corner);
		}
	}
}

void AStormZone::UpdateBolt(const FVector& Eye, double ViewYaw, float DeltaSeconds)
{
	BoltAge += DeltaSeconds;
	if (Strength > 0.5f)
	{
		NextBolt -= DeltaSeconds;
		if (NextBolt <= 0.f)
		{
			NextBolt = FMath::FRandRange(BoltInterval.X, BoltInterval.Y);
			Strike(Eye, ViewYaw);
		}
	}
	Bolt->SetVisibility(BoltAge < BoltTime);

	if (ThunderDelay >= 0.f)
	{
		ThunderDelay -= DeltaSeconds;
		if (ThunderDelay < 0.f && !Thunders.IsEmpty())
		{
			UGameplayStatics::PlaySound2D(this, Thunders[FMath::RandHelper(Thunders.Num())], Strength * ThunderVolume, FMath::FRandRange(0.88f, 1.08f));
		}
	}
}

void AStormZone::Strike(const FVector& Eye, double ViewYaw)
{
	const double Distance = FMath::FRandRange(BoltNear, BoltFar);
	const FVector Away = FRotator(0.0, ViewYaw + FMath::FRandRange(-BoltSpread, BoltSpread), 0.0).Vector();
	const FVector Foot(Eye.X + Away.X * Distance, Eye.Y + Away.Y * Distance, GetActorLocation().Z);

	Bolt->ClearInstances();
	FVector From = Foot + FVector(0.0, 0.0, BoltHeight);
	for (int32 Segment = 1; Segment <= BoltSegments; ++Segment)
	{
		// Aşağı indikçe incelir ve ayağına doğru toplanır.
		const double Left = 1.0 - double(Segment) / BoltSegments;
		const double Stray = 900.0 * FMath::Sqrt(Left);
		const FVector To = Foot + FVector(FMath::FRandRange(-Stray, Stray), FMath::FRandRange(-Stray, Stray), BoltHeight * Left);
		const double Width = BoltWidth * (0.4 + 0.6 * Left);
		Bolt->AddInstance(Beam(From, To, Width));
		if (Segment % 4 == 2)
		{
			const FVector Branch(FMath::FRandRange(-1400.0, 1400.0), FMath::FRandRange(-1400.0, 1400.0), -1100.0);
			Bolt->AddInstance(Beam(To, To + Branch, Width * 0.5));
		}
		From = To;
	}

	BoltAge = 0.f;
	ThunderDelay = Distance / SoundSpeed;
}

float AStormZone::GetFlash() const
{
	// Bir ana çakış ve ardından daha zayıf bir titreme; göz yormasın diye ikiden fazla değil.
	const float Second = BoltAge > 0.18f ? 0.5f * FMath::Exp(-6.f * (BoltAge - 0.18f)) : 0.f;
	return FMath::Min(FMath::Exp(-9.f * BoltAge) + Second, 1.f);
}
