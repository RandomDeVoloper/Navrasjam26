#include "RaftModules.h"

#include "Animation/AnimSequence.h"
#include "Components/AudioComponent.h"
#include "Components/BoxComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Kismet/GameplayStatics.h"
#include "OceanDriftPlank.h"
#include "RaftAudio.h"
#include "RaftCharacter.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

// Ölçüler SourceArt/Modules/build_modules.py ile aynı olmalı.
namespace
{
	// Motorun düşey mili modül merkezinin bu kadar gerisinde, salın dışında (cm).
	constexpr double SteerAxisX = -115.0;

	const FVector PropellerLocation(-46.0, 0.0, -68.0);
	const FVector WheelLocation(-23.0, 0.0, 88.0);
	const FVector LeverLocation(0.0, 0.0, 12.0);
	const FVector PackLocation(0.0, 0.0, 4.0);

	// Dümencinin bastığı tırtıklı sacın üstü.
	const FVector HelmStand(-59.0, 0.0, 7.5);

	// Simidin kulpları arasındaki açı ve elin tuttuğu kulpla aşağı ve yukarı ne kadar gidebildiği (derece).
	constexpr double SpokeStep = 45.0;
	constexpr double HandDown = 20.0;
	constexpr double HandUp = 35.0;

	// El kulptan kulpa bu sürede (sn), simitten bu kadar ayrılarak (cm) geçer.
	constexpr float RegripTime = 0.15f;
	constexpr double RegripLift = 6.0;

	// Gaz kolunun tutulan yeri, ekseni ve tam gazda bileğin dönüşü (derece).
	const FVector TillerGrip(-60.0, 0.0, 43.4);
	const FVector TillerAxis(1.0, 0.0, 0.13);
	constexpr double TillerTwist = 35.0;

	// Gaz kolunun yanı, güverte üstü.
	const FVector ThrottleStand(-46.0, 47.0, -ARaftSocket::Height);

	// Yuva kenara bu hızla kayar ve döner (cm/sn, rad/sn). Beklenen modül bu sürede (sn) takılmazsa yerine döner.
	constexpr float SlideSpeed = 250.f;
	constexpr float SlideTurn = 6.f;
	constexpr double PrepareTime = 5.0;

	// Açık kıskacın geriye kayması (cm).
	constexpr double ClampTravel = 5.4;

	// Yalnızca sorgu: karakter çarpar ama sala fizik olarak eklenmez, salın kütlesi ve yüzüşü değişmez.
	void SetUpCollision(UPrimitiveComponent& Component, bool bSolid)
	{
		Component.SetMobility(EComponentMobility::Movable);
		Component.SetGenerateOverlapEvents(false);
		Component.SetCanEverAffectNavigation(false);
		Component.BodyInstance.bAutoWeld = false;
		Component.SetCollisionObjectType(ECC_WorldDynamic);
		Component.SetCollisionResponseToAllChannels(ECR_Block);
		Component.SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
		Component.SetCollisionEnabled(bSolid ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision);
	}

	void SetUpMesh(UStaticMeshComponent& Component, const TCHAR* MeshName, bool bSolid)
	{
		const FString Path = FString::Printf(TEXT("/Game/CtrlDrift/Art/Meshes/Modules/%s.%s"), MeshName, MeshName);
		Component.SetStaticMesh(LoadObject<UStaticMesh>(nullptr, *Path));
		SetUpCollision(Component, bSolid);
	}

	UAnimSequence* LoadMotion(const TCHAR* Name)
	{
		return LoadObject<UAnimSequence>(nullptr, *FString::Printf(TEXT("/Game/Characters/MechanicGirl/Carry/Carry_%s.Carry_%s"), Name, Name));
	}

	// Point'ten geçen eksende dönüş.
	FTransform TurnAround(const FVector& Point, const FQuat& Rotation)
	{
		return FTransform(Rotation, Point - Rotation.RotateVector(Point));
	}

	FRaftLift LoadLift(const TCHAR* Take, float GrabTime, const TCHAR* Put, float ReleaseTime, const FVector& GripPoint, TArray<float> Turns = {})
	{
		FRaftLift Lift;
		Lift.Take = LoadMotion(Take);
		Lift.GrabTime = GrabTime;
		Lift.Put = LoadMotion(Put);
		Lift.ReleaseTime = ReleaseTime;
		Lift.GripPoint = GripPoint;
		Lift.Turns = MoveTemp(Turns);
		return Lift;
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

void ARaftModule::AddBlocker(const TCHAR* Name, const FVector& Location, const FVector& HalfSize)
{
	UBoxComponent* Box = CreateDefaultSubobject<UBoxComponent>(Name);
	Box->SetupAttachment(ModuleRoot);
	Box->SetRelativeLocation(Location);
	Box->SetBoxExtent(HalfSize);
	SetUpCollision(*Box, true);
}

bool ARaftModule::IsInstalled() const
{
	return Cast<ARaftSocket>(GetAttachParentActor()) != nullptr;
}

bool ARaftModule::IsGiven() const
{
	const ARaftSocket* Socket = Cast<ARaftSocket>(GetAttachParentActor());
	return Socket && Socket->LocksModule();
}

FVector ARaftModule::GetReachPoint() const
{
	return IsInstalled() ? GetActorLocation()
		: GetActorTransform().TransformPosition(CalculateComponentsBoundingBoxInLocalSpace(/*bNonColliding=*/true).GetCenter());
}

void ARaftModule::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	UpdateParts();
}

// --- Motor ---

ARaftMotor::ARaftMotor()
{
	Mount = AddPart(TEXT("SM_Motor_Mount"), FVector::ZeroVector, true);
	Body = AddPart(TEXT("SM_Motor_Body"), FVector(SteerAxisX, 0.0, 0.0), true);
	Propeller = AddPart(TEXT("SM_Motor_Propeller"), PropellerLocation, false, Body);

	// Kirişinden, iki elle alttan. Yuvada da yerde de taşırken de aynı yerden.
	Grip.Hold = LoadMotion(TEXT("Motor_Hold"));
	Grip.InHand = FTransform(FQuat(-0.24628, -0.54441, -0.62291, 0.50492), FVector(-26.602, -13.656, 18.694));
	Grip.ViewShift = FVector(14.0, -4.0, -34.0);
	Grip.Ground = LoadLift(TEXT("Motor_PickUp"), 0.6f, TEXT("Motor_PutDown"), 1.192f, FVector(-49.0, 11.0, 3.0), {0.f});
	Grip.Socket = LoadLift(TEXT("Motor_Unmount"), 0.6f, TEXT("Motor_Mount"), 1.154f, FVector(-49.0, 11.0, 3.0), {0.f});
	Grip.Operate = LoadMotion(TEXT("Motor_Use"));

	EngineSound = RaftAudio::AddSound(*this, Body, TEXT("EngineSound"), TEXT("SW_Motor_Dongu"));
}

void ARaftMotor::TurnPropeller(float Power, float DeltaSeconds)
{
	Propeller->AddLocalRotation(FRotator(0.f, 0.f, Power * MaxPropellerRPM * 6.f * DeltaSeconds));
}

void ARaftMotor::Operate(float Alpha, float DeltaSeconds)
{
	TurnPropeller(Alpha, DeltaSeconds);
	UpdateSound(Alpha, DeltaSeconds);
}

void ARaftMotor::UpdateSound(float Power, float DeltaSeconds)
{
	const float Strength = FMath::Abs(Power);
	Loudness = FMath::FInterpTo(Loudness, Strength > 0.f ? FMath::Lerp(0.4f, 1.f, Strength) : 0.f, DeltaSeconds, 5.f);
	EngineSound->SetPitchMultiplier(FMath::Lerp(0.75f, 1.4f, Strength));
	RaftAudio::Loop(*EngineSound, Loudness * EngineVolume);
}

void ARaftMotor::DriveRaft(AOceanDriftPlank& Raft, float DeltaSeconds)
{
	Spin = FMath::FInterpConstantTo(Spin, Throttle, DeltaSeconds, 1.f / SpinUpTime);
	UpdateSound(Spin, DeltaSeconds);
	if (Spin == 0.f)
	{
		return;
	}

	TurnPropeller(Spin, DeltaSeconds);

	// İtme, suyun direnciyle MaxSpeed'de dengelenecek kadardır.
	UStaticMeshComponent* RaftBody = Raft.GetBody();
	const double Power = Spin < 0.f ? Spin * ReversePower : Spin;
	const double Force = Power * MaxSpeed * Raft.GetDragRate() * RaftBody->GetMass();
	const FVector Push = Propeller->GetForwardVector().GetSafeNormal2D() * Force;
	const FVector Ahead = Push.ProjectOnToNormal(Raft.GetHeading());

	// Köşedeki motor salı kendi çevresinde döndürmesin diye itme salın ortasından geçer; yönü yalnızca dümen verir.
	const FVector Right = Raft.GetHeadingRight();
	const FVector Location = Propeller->GetComponentLocation() + Right * ((RaftBody->GetCenterOfMass() - Propeller->GetComponentLocation()) | Right);
	RaftBody->AddForceAtLocation(Ahead, Location);
	Raft.PushSideways(Push - Ahead, Location);
}

void ARaftMotor::SetThrottle(float NewThrottle)
{
	Throttle = FMath::Clamp(NewThrottle, -1.f, 1.f);
}

void ARaftMotor::OnRemoved()
{
	SetThrottle(0.f);
	SetSteerAngle(0.f);
	Spin = 0.f;
	Loudness = 0.f;
	EngineSound->Stop();
}

void ARaftMotor::Interact(ARaftCharacter& Player)
{
	Player.TakeControls(*this);
}

FVector ARaftMotor::GetOperatorSpot() const
{
	return GetActorTransform().TransformPosition(ThrottleStand);
}

FRaftHandle ARaftMotor::GetHandle(bool bLeft) const
{
	FRaftHandle Handle;
	Handle.bHeld = bLeft; // Sağ el dizde durur.
	Handle.Place = TurnAround(TillerGrip, FQuat(TillerAxis.GetSafeNormal(), FMath::DegreesToRadians(Throttle * TillerTwist)))
		* TurnAround(FVector(SteerAxisX, 0.0, 0.0), Body->GetRelativeRotation().Quaternion()) * GetActorTransform();
	return Handle;
}

void ARaftMotor::SetSteerAngle(float NewAngle)
{
	SteerAngle = FMath::Clamp(NewAngle, -35.f, 35.f);
	UpdateParts();
}

void ARaftMotor::UpdateParts()
{
	Body->SetRelativeRotation(FRotator(0.f, -SteerAngle, 0.f));
}

// --- Dümen ---

ARaftRudder::ARaftRudder()
{
	SetHome(nullptr, FVector::ForwardVector);

	// Kaidenin çarpışması kutularla: dümenci basamağa çıkabilsin, direğe çarpsın.
	Base = AddPart(TEXT("SM_Rudder_Base"), FVector::ZeroVector, false);
	AddBlocker(TEXT("PostBlocker"), FVector(0.0, 0.0, 50.0), FVector(16.0, 16.0, 50.0));
	AddBlocker(TEXT("StepBlocker"), FVector(-72.5, -2.0, -1.0), FVector(28.5, 21.5, 8.2));
	Wheel = AddPart(TEXT("SM_Rudder_Wheel"), WheelLocation, false);

	// Direğinden, yan yatık.
	Grip.Hold = LoadMotion(TEXT("Rudder_Hold"));
	Grip.InHand = FTransform(FQuat(-0.96798, -0.09790, -0.16273, 0.16415), FVector(-16.030, 9.722, 15.715));
	Grip.ViewShift = FVector(8.0, 0.0, -24.0);
	Grip.Ground = LoadLift(TEXT("Rudder_PickUp"), 0.47f, TEXT("Rudder_PutDown"), 0.869f, FVector(8.0, 15.0, 40.0), {0.f});
	Grip.Socket = LoadLift(TEXT("Rudder_Unmount"), 0.45f, TEXT("Rudder_Mount"), 0.93f, FVector(0.0, 0.0, 50.0), {0.f}); // Simidin ve sacın olmadığı yan.
	Grip.Operate = LoadMotion(TEXT("Rudder_Use"));

	static ConstructorHelpers::FObjectFinder<USoundBase> SteerSoundA(TEXT("/Game/Sfx/SW_Dumen.SW_Dumen"));
	static ConstructorHelpers::FObjectFinder<USoundBase> SteerSoundB(TEXT("/Game/Sfx/SW_Dumen_Spin.SW_Dumen_Spin"));
	for (USoundBase* Sound : {SteerSoundA.Object.Get(), SteerSoundB.Object.Get()})
	{
		if (Sound)
		{
			SteerSounds.Add(Sound);
		}
	}
}

void ARaftRudder::DriveRaft(AOceanDriftPlank& Raft, float DeltaSeconds)
{
	// Kanadı iten, yüzüne dik gelen sudur. Sal dönmeye başlayınca kıç yana savrulur, su kanada daha düz gelir
	// ve dönüş kendini sınırlar. Ortadaki kanat da kıçın savrulmasını tutar, sal dümen bırakılınca çabuk doğrulur.
	UStaticMeshComponent* RaftBody = Raft.GetBody();
	const FVector BladeLocation = Raft.GetRudderLocation();
	const FVector Forward = Raft.GetHeading();
	const FVector Right = Raft.GetHeadingRight();
	// Hız kıçın ortasında ölçülür. Kanadın kendi yerinde ölçülürse sal bir yana ötekinden hızlı döner.
	const FVector Stern = BladeLocation + Right * ((RaftBody->GetCenterOfMass() - BladeLocation) | Right);
	const FVector Flow = RaftBody->GetPhysicsLinearVelocityAtPoint(Stern) - Raft.GetCurrentAt(BladeLocation);
	const double Angle = FMath::DegreesToRadians(SteerAngle);
	const double Facing = (Flow | Forward) * FMath::Sin(Angle) + (Flow | Right) * FMath::Cos(Angle);
	Raft.PushSideways(-Right * Facing * BladeGrip * RaftBody->GetMass(), BladeLocation);
}

void ARaftRudder::Interact(ARaftCharacter& Player)
{
	Player.TakeControls(*this);
}

FVector ARaftRudder::GetOperatorSpot() const
{
	return GetActorTransform().TransformPosition(HelmStand);
}

void ARaftRudder::UpdateHands(float DeltaSeconds)
{
	for (FWheelHand& Hand : Hands)
	{
		Hand.Moved = FMath::Min(1.f, Hand.Moved + DeltaSeconds / RegripTime);
	}
	for (int32 Index = 0; Index < 2; ++Index)
	{
		// Artı açı saat yönü: sol el yukarı, sağ el aşağı gider. İki el aynı anda bırakmaz.
		const bool bLeft = Index == 0;
		FWheelHand& Hand = Hands[Index];
		const double Angle = SteerAngle * WheelRatio - Hand.Spoke * SpokeStep;
		const double Step = Angle > (bLeft ? HandUp : HandDown) ? 1.0 : Angle < (bLeft ? -HandDown : -HandUp) ? -1.0 : 0.0;
		if (Step != 0.0 && Hand.Moved >= 1.f && Hands[1 - Index].Moved >= 1.f)
		{
			Hand.Spoke += FMath::RoundToInt32(Step);
			Hand.From = Step * SpokeStep;
			Hand.Moved = 0.f;
		}
	}
}

FRaftHandle ARaftRudder::GetHandle(bool bLeft) const
{
	const FWheelHand& Hand = Hands[bLeft ? 0 : 1];
	const double Off = FMath::Sin(UE_DOUBLE_PI * Hand.Moved);
	const double Angle = SteerAngle * WheelRatio - Hand.Spoke * SpokeStep + Hand.From * (1.0 - FMath::SmoothStep(0.0, 1.0, static_cast<double>(Hand.Moved)));
	FRaftHandle Handle;
	Handle.bHeld = true;
	Handle.Open = Off;
	Handle.Place = TurnAround(WheelLocation, FRotator(0.0, 0.0, Angle).Quaternion()) * FTransform(FVector(-RegripLift * Off, 0.0, 0.0)) * GetActorTransform();
	return Handle;
}

void ARaftRudder::SetSteerAngle(float NewAngle)
{
	const float OldAngle = SteerAngle;
	SteerAngle = FMath::Clamp(NewAngle, -MaxSteerAngle, MaxSteerAngle);
	UpdateParts();

	// Simidin döndüğü açı kadar biriktir; belli bir dönüşten sonra ahşap gıcırtısı çal.
	WheelRotationSinceSound += FMath::Abs(SteerAngle - OldAngle) * WheelRatio;
	if (WheelRotationSinceSound >= SteerSoundInterval && !SteerSounds.IsEmpty())
	{
		WheelRotationSinceSound = 0.f;
		UGameplayStatics::PlaySoundAtLocation(this, SteerSounds[FMath::RandHelper(SteerSounds.Num())], Wheel->GetComponentLocation());
	}
}

void ARaftRudder::UpdateParts()
{
	Wheel->SetRelativeRotation(FRotator(0.f, 0.f, SteerAngle * WheelRatio));
}

// --- Fren ---

ARaftBrake::ARaftBrake()
{
	Base = AddPart(TEXT("SM_Brake_Base"), FVector::ZeroVector, true);
	Lever = AddPart(TEXT("SM_Brake_Lever"), LeverLocation, false);

	// Tablasının altından, tepsi gibi.
	Grip.Hold = LoadMotion(TEXT("Brake_Hold"));
	Grip.InHand = FTransform(FQuat(-0.22421, -0.39896, -0.59186, 0.66352), FVector(-8.450, 16.929, -16.399));
	Grip.ViewShift = FVector(6.0, 0.0, -18.0);
	Grip.Ground = LoadLift(TEXT("Brake_PickUp"), 0.53f, TEXT("Brake_PutDown"), 0.977f, FVector(0.0, 7.6, -5.7));
	Grip.Socket = Grip.Ground;

	// Kolun iki yanından da çekilir; karşı yanda çekmek itmeye döner.
	Grip.Use = LoadLift(TEXT("Brake_Pull"), 0.42f, TEXT("Brake_Push"), 0.42f, FVector(0.0, 0.0, 70.0), {0.f, 180.f});

	PullSound = RaftAudio::Load(TEXT("SW_Fren_Cek"));
	ReleaseSound = RaftAudio::Load(TEXT("SW_Fren_Birak"));
	SoundRange = RaftAudio::LoadRange();
}

void ARaftBrake::Interact(ARaftCharacter& Player)
{
	Player.PullLever(*this);
}

void ARaftBrake::BeginPlay()
{
	Super::BeginPlay();
	TargetBrake = Brake;
}

void ARaftBrake::DriveRaft(AOceanDriftPlank& Raft, float DeltaSeconds)
{
	if (Brake != TargetBrake)
	{
		Brake = FMath::FInterpConstantTo(Brake, TargetBrake, DeltaSeconds, 1.f / LeverTime);
		UpdateParts();
	}

	const FVector Velocity = Raft.GetBody()->GetPhysicsLinearVelocity();
	Raft.GetBody()->AddForce(-FVector(Velocity.X, Velocity.Y, 0.0) * BrakeStrength * Brake, NAME_None, /*bAccelChange=*/true);
}

FString ARaftBrake::GetPrompt() const
{
	return TargetBrake > 0.5f ? TEXT("Freni bırak") : TEXT("Freni çek");
}

void ARaftBrake::Toggle()
{
	TargetBrake = TargetBrake > 0.5f ? 0.f : 1.f;
	UGameplayStatics::PlaySoundAtLocation(this, IsPulled() ? PullSound : ReleaseSound, Lever->GetComponentLocation(), FRotator::ZeroRotator,
		LeverVolume, FMath::FRandRange(0.96f, 1.04f), 0.f, SoundRange);
}

void ARaftBrake::SetBrake(float NewBrake)
{
	Brake = TargetBrake = FMath::Clamp(NewBrake, 0.f, 1.f);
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

	// Sağ el üst kulpta, sol el gövdenin altında.
	Grip.Hold = LoadMotion(TEXT("Battery_Hold"));
	Grip.InHand = FTransform(FQuat(0.41439, -0.73377, 0.47997, 0.24390), FVector(-9.731, 76.555, 30.965));
	Grip.Ground = LoadLift(TEXT("Battery_PickUp"), 0.42f, TEXT("Battery_PutDown"), 0.933f, FVector(0.0, 0.0, 45.0), {0.f, 180.f});
	Grip.Socket = Grip.Ground;

	Light = CreateDefaultSubobject<UPointLightComponent>(TEXT("Light"));
	Light->SetupAttachment(ModuleRoot);
	Light->SetRelativeLocation(FVector(0.0, 0.0, 110.0));
	Light->SetIntensityUnits(ELightUnits::Lumens);
	Light->SetIntensity(700.f);
	Light->SetLightColor(FLinearColor(1.f, 0.82f, 0.55f));
	Light->SetAttenuationRadius(900.f);
	Light->SetCastShadows(false);
	Light->SetVisibility(false);
}

void ARaftBattery::BeginPlay()
{
	Super::BeginPlay();
	UpdateParts();
}

void ARaftBattery::DriveRaft(AOceanDriftPlank& Raft, float DeltaSeconds)
{
	Light->SetVisibility(true);
}

void ARaftBattery::OnRemoved()
{
	Light->SetVisibility(false);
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

	static ConstructorHelpers::FObjectFinder<USoundBase> InstallSoundA(TEXT("/Game/Sfx/Electrical_Box_Switch_A.Electrical_Box_Switch_A"));
	static ConstructorHelpers::FObjectFinder<USoundBase> InstallSoundB(TEXT("/Game/Sfx/Electrical_Box_Switch_B.Electrical_Box_Switch_B"));
	static ConstructorHelpers::FObjectFinder<USoundBase> InstallSoundC(TEXT("/Game/Sfx/Electrical_Box_Switch_C.Electrical_Box_Switch_C"));
	static ConstructorHelpers::FObjectFinder<USoundBase> InstallSoundD(TEXT("/Game/Sfx/Electrical_Box_Switch_D.Electrical_Box_Switch_D"));
	static ConstructorHelpers::FObjectFinder<USoundBase> InstallSoundE(TEXT("/Game/Sfx/Electrical_Box_Switch_E.Electrical_Box_Switch_E"));
	for (USoundBase* Sound : {InstallSoundA.Object.Get(), InstallSoundB.Object.Get(), InstallSoundC.Object.Get(), InstallSoundD.Object.Get(), InstallSoundE.Object.Get()})
	{
		if (Sound)
		{
			InstallSounds.Add(Sound);
		}
	}

	static ConstructorHelpers::FObjectFinder<USoundBase> RemoveSoundA(TEXT("/Game/Sfx/Electrical_Box_Switch_Off_A.Electrical_Box_Switch_Off_A"));
	static ConstructorHelpers::FObjectFinder<USoundBase> RemoveSoundB(TEXT("/Game/Sfx/Electrical_Box_Switch_Off_B.Electrical_Box_Switch_Off_B"));
	static ConstructorHelpers::FObjectFinder<USoundBase> RemoveSoundC(TEXT("/Game/Sfx/Electrical_Box_Switch_Off_C.Electrical_Box_Switch_Off_C"));
	static ConstructorHelpers::FObjectFinder<USoundBase> RemoveSoundD(TEXT("/Game/Sfx/Electrical_Box_Switch_Off_D.Electrical_Box_Switch_Off_D"));
	static ConstructorHelpers::FObjectFinder<USoundBase> RemoveSoundE(TEXT("/Game/Sfx/Electrical_Box_Switch_Off_E.Electrical_Box_Switch_Off_E"));
	for (USoundBase* Sound : {RemoveSoundA.Object.Get(), RemoveSoundB.Object.Get(), RemoveSoundC.Object.Get(), RemoveSoundD.Object.Get(), RemoveSoundE.Object.Get()})
	{
		if (Sound)
		{
			RemoveSounds.Add(Sound);
		}
	}
}

void ARaftSocket::BeginPlay()
{
	Super::BeginPlay();
	Rest = Base->GetRelativeTransform();
	Pose = Rest;
}

const AOceanDriftPlank* ARaftSocket::GetRaft() const
{
	return Cast<AOceanDriftPlank>(GetAttachParentActor());
}

void ARaftSocket::Prepare(ARaftModule& Module, const FVector& Toward, bool bInstant)
{
	if (const AOceanDriftPlank* Raft = GetRaft())
	{
		Module.SetHome(Module.GetHome(), Toward);
		Pose = Raft->GetSocketPose(Rest, Module, Toward);
		Prepared = &Module;
		PreparedTime = GetWorld()->GetTimeSeconds();
		if (bInstant)
		{
			Base->SetRelativeLocationAndRotation(Pose.GetLocation(), Pose.GetRotation());
		}
	}
}

void ARaftSocket::Slide(float DeltaSeconds)
{
	if (!HasActorBegunPlay() || !GetRaft())
	{
		return;
	}
	if (!GetModule() && GetWorld()->GetTimeSeconds() - PreparedTime > PrepareTime)
	{
		Pose = Rest;
		Prepared.Reset();
	}
	const FVector Location = Base->GetRelativeLocation();
	const FQuat Rotation = Base->GetRelativeRotation().Quaternion();
	if (!Location.Equals(Pose.GetLocation(), 0.1) || Rotation.AngularDistance(Pose.GetRotation()) > 0.005)
	{
		Base->SetRelativeLocationAndRotation(FMath::VInterpConstantTo(Location, Pose.GetLocation(), DeltaSeconds, SlideSpeed),
			FMath::QInterpConstantTo(Rotation, Pose.GetRotation(), DeltaSeconds, SlideTurn));
	}
}

void ARaftSocket::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Slide(DeltaSeconds);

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

bool ARaftSocket::Accepts(const ARaftModule* Module) const
{
	return Module && (!AcceptedModule || Module->IsA(AcceptedModule) || GetRaft());
}

bool ARaftSocket::InstallModule(ARaftModule* Module)
{
	if (!Accepts(Module) || GetModule())
	{
		return false;
	}
	if (GetRaft())
	{
		// Oyuncunun taktığı için yuva çoktan döndü; kapıdan dönen modül eski yönüne takılır.
		if (Prepared != Module)
		{
			Prepare(*Module, Module->GetToward(), /*bInstant=*/true);
		}
		Module->SetHome(this, Module->GetToward());
	}
	Module->AttachToActor(this, FAttachmentTransformRules::SnapToTargetNotIncludingScale);
	Module->SetActorRelativeLocation(FVector(0.0, 0.0, Height));
	Module->SetActorEnableCollision(true);
	if (!InstallSounds.IsEmpty())
	{
		UGameplayStatics::PlaySoundAtLocation(this, InstallSounds[FMath::RandHelper(InstallSounds.Num())], GetActorLocation());
	}
	return true;
}

ARaftModule* ARaftSocket::RemoveModule()
{
	ARaftModule* Module = GetModule();
	if (Module)
	{
		Module->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
		Module->OnRemoved();
		if (!RemoveSounds.IsEmpty())
		{
			UGameplayStatics::PlaySoundAtLocation(this, RemoveSounds[FMath::RandHelper(RemoveSounds.Num())], GetActorLocation());
		}
	}
	return Module;
}
