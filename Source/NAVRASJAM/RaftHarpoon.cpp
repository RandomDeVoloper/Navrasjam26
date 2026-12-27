#include "RaftHarpoon.h"

#include "CableComponent.h"
#include "Components/AudioComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "FishSchool.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "OceanDriftPlank.h"
#include "OceanWater.h"
#include "RaftAudio.h"
#include "RaftCharacter.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"
#include "WaterBodyComponent.h"

namespace HarpoonTuning
{
	// Harpunun atılma ve geri gelme hızı (cm/sn). Ucunda balık varken daha ağır gelir.
	constexpr double FlySpeed = 4200.0;
	constexpr double ReturnSpeed = 5200.0;
	constexpr double FishReturnSpeed = 1500.0;

	// Harpunun ucunun ve ip halkasının orijine göre yeri (cm). SourceArt/Cevre/build_harpun.py ile aynı.
	constexpr double Tip = 78.0;
	constexpr double Ring = -62.0;

	// Ucun kayaya girdiği derinlik, uçarken bakılan yarıçap (cm).
	constexpr double Bite = 16.0;
	constexpr float Thickness = 6.f;

	// Balık nişan çizgisine bu kadar yakınsa vurulur (cm).
	constexpr double FishRadius = 95.0;

	// Suyun bu kadar altındaki yüzeye tutunulmaz: deniz dibi değil, kaya aranıyor (cm).
	constexpr double MaxDepth = 80.0;

	// İp gerilince menzilden bu kadar fazlasına dayanır, sonra harpun kopup gelir (cm).
	constexpr double Slack = 500.0;

	// Salın kayaya dayanmaması için çekiş bu uzaklıkta söner (cm).
	constexpr double RaftStop = 560.0;
	constexpr double RaftEase = 350.0;

	// Oyuncu bu kadar yaklaşınca ya da bu kadar süre ilerleyemezse ip bırakılır (cm, sn); kenara çıksın diye yukarı atılır (cm/sn).
	constexpr double PlayerStop = 130.0;
	constexpr double PlayerNear = 200.0;
	constexpr float PlayerBlocked = 0.25f;
	constexpr double Hop = 420.0;

	// Zeminin üstünden kenara süzülürken yükselme payı ve ayağın altında zemin aranan derinlik, karakter merkezinden (cm).
	constexpr double Skim = 0.12;
	constexpr double FloorReach = 110.0;
	constexpr float BodyRadius = 42.f;

	// Göğsün karakter merkezine göre yüksekliği, ellerin ipte göğüsten uzaklığı ve uzanma payı (cm), çekiş ritmi (rad/sn).
	constexpr double ChestHeight = 34.0;
	constexpr double HandNear = 32.0;
	constexpr double HandApart = 12.0;
	constexpr double HandStroke = 11.0;
	constexpr float HandRate = 6.f;

	// Sırtta duruşu, spine_03 kemiğine göre (dünya eksenlerinde değil, karakterin uzayında; cm).
	const FVector BackPlace(-21.0, 0.0, 26.0);
	const FRotator BackTurn(58.0, 90.0, 0.0);
}

ARaftHarpoon::ARaftHarpoon()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostPhysics; // Sal ve karakter yerine oturduktan sonra ipi çizer.
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));

	Spear = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Spear"));
	Spear->SetupAttachment(GetRootComponent());
	Spear->SetUsingAbsoluteLocation(true);
	Spear->SetUsingAbsoluteRotation(true);
	Spear->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Spear->SetCanEverAffectNavigation(false);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Mesh(TEXT("/Game/CtrlDrift/Art/Meshes/Cevre/SM_Zipkin.SM_Zipkin"));
	Spear->SetStaticMesh(Mesh.Object);

	Rope = CreateDefaultSubobject<UCableComponent>(TEXT("Rope"));
	Rope->SetupAttachment(GetRootComponent());
	Rope->SetUsingAbsoluteLocation(true);
	Rope->SetUsingAbsoluteRotation(true);
	Rope->CableWidth = 3.6f;
	Rope->NumSegments = 18;
	Rope->NumSides = 6;
	Rope->SolverIterations = 6;
	Rope->bAttachEnd = true;
	Rope->EndLocation = FVector(HarpoonTuning::Ring, 0.0, 0.0);
	Rope->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Rope->SetVisibility(false);
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> RopeMaterial(TEXT("/Game/CtrlDrift/Art/Materials/MI_RaftRope.MI_RaftRope"));
	Rope->SetMaterial(0, RopeMaterial.Object);

	RopeSound = RaftAudio::AddSound(*this, GetRootComponent(), TEXT("RopeSound"), TEXT("SW_Harpun_Ip_Dongu"));
	ThrowSound = RaftAudio::Load(TEXT("SW_Harpun_At"));
	StickSound = RaftAudio::Load(TEXT("SW_Harpun_Sapla"));
	SoundRange = RaftAudio::LoadRange();
}

void ARaftHarpoon::BeginPlay()
{
	Super::BeginPlay();
	Water = OceanWater::Find(*GetWorld());
	Rope->SetAttachEndToComponent(Spear);
	School = GetWorld()->SpawnActor<AFishSchool>();
}

void ARaftHarpoon::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (School)
	{
		School->Destroy();
	}
	Super::EndPlay(EndPlayReason);
}

void ARaftHarpoon::SetHolder(ARaftCharacter& InHolder)
{
	Holder = &InHolder;
	SetOwner(&InHolder);
	AddTickPrerequisiteActor(&InHolder);
}

bool ARaftHarpoon::IsOnRaft() const
{
	return Holder->GetRaft() && Holder->GetRaft()->IsOnDeck(Holder->GetActorLocation());
}

FVector ARaftHarpoon::GetChest() const
{
	return Holder->GetActorLocation() + FVector(0.0, 0.0, HarpoonTuning::ChestHeight);
}

FVector ARaftHarpoon::GetRopeEnd() const
{
	return Spear->GetComponentTransform().TransformPositionNoScale(FVector(HarpoonTuning::Ring, 0.0, 0.0));
}

void ARaftHarpoon::GetHands(FVector& OutLeft, FVector& OutRight) const
{
	const FVector Chest = GetChest();
	const FVector Along = (GetRopeEnd() - Chest).GetSafeNormal(UE_SMALL_NUMBER, Holder->GetActorForwardVector());
	const double Stroke = State == EState::Hooked || State == EState::Returning ? HarpoonTuning::HandStroke : 0.0;
	OutLeft = Chest + Along * (HarpoonTuning::HandNear + HarpoonTuning::HandApart + Stroke * FMath::Sin(HandPhase));
	OutRight = Chest + Along * (HarpoonTuning::HandNear - Stroke * FMath::Sin(HandPhase));
}

FCollisionQueryParams ARaftHarpoon::GetIgnored() const
{
	FCollisionQueryParams Params(SCENE_QUERY_STAT(Harpoon), /*bInTraceComplex=*/false, this);
	Params.AddIgnoredActor(Holder);
	if (IsOnRaft())
	{
		TArray<AActor*> Parts;
		Holder->GetRaft()->GetAttachedActors(Parts, /*bResetArray=*/true, /*bRecursivelyIncludeAttachedActors=*/true);
		Params.AddIgnoredActors(Parts);
		Params.AddIgnoredActor(Holder->GetRaft());
	}
	return Params;
}

void ARaftHarpoon::UpdateAim()
{
	Aim = EHarpoonAim::None;
	AimFish = INDEX_NONE;
	const APlayerController* Player = Cast<APlayerController>(Holder->GetController());
	if (!Player || !Holder->CanUseHarpoon())
	{
		return;
	}
	Aim = EHarpoonAim::Nothing;

	// Üçüncü şahısta kamera ile oyuncu arasındaki şeyler hedef değildir.
	FVector Eye;
	FRotator View;
	Player->GetPlayerViewPoint(Eye, View);
	const FVector Along = View.Vector();
	const FVector Start = Eye + Along * (FMath::Max(0.0, (GetChest() - Eye) | Along) + 30.0);
	AimPoint = Start + Along * Range;

	FHitResult Hit;
	if (GetWorld()->SweepSingleByChannel(Hit, Start, AimPoint, FQuat::Identity, ECC_Visibility, FCollisionShape::MakeSphere(HarpoonTuning::Thickness), GetIgnored()))
	{
		AimPoint = Hit.ImpactPoint;
		const TOptional<double> Surface = Water.IsValid() ? OceanWater::GetHeight(*Water, AimPoint) : TOptional<double>();
		if ((!Surface || AimPoint.Z > *Surface - HarpoonTuning::MaxDepth) && FVector::Dist(AimPoint, GetChest()) < Range)
		{
			Aim = EHarpoonAim::Anchor;
		}
	}
	AimFish = School ? School->FindOnLine(Start, AimPoint, HarpoonTuning::FishRadius) : INDEX_NONE;
	if (AimFish != INDEX_NONE)
	{
		Aim = EHarpoonAim::Fish;
	}
}

void ARaftHarpoon::Throw(bool bPull)
{
	bWantsPull = bPull;
	if (State != EState::Ready || !Holder)
	{
		return;
	}
	UpdateAim();
	State = EState::Flying;
	bPullThrow = bPull;
	Prey = bPull ? INDEX_NONE : AimFish;
	bPreyOnSpear = false;
	bWet = false;
	Flown = 0.0;
	HookedTime = 0.f;
	BlockedTime = 0.f;
	const FVector From = GetChest() + FVector(0.0, 0.0, 22.0);
	Direction = ((Prey != INDEX_NONE ? School->GetFishLocation(Prey) : AimPoint) - From).GetSafeNormal(UE_SMALL_NUMBER, Holder->GetActorForwardVector());
	Spear->SetWorldLocationAndRotation(From + Direction * 40.0, Direction.ToOrientationQuat());
	Spear->SetOwnerNoSee(false);
	UGameplayStatics::PlaySoundAtLocation(this, ThrowSound, From, 0.8f, FMath::FRandRange(0.95f, 1.05f), 0.f, SoundRange);
	Holder->ApplyMovementMode();
}

void ARaftHarpoon::LetGo()
{
	bWantsPull = false;
	if (State == EState::Hooked)
	{
		GoBack();
	}
}

void ARaftHarpoon::GoBack()
{
	if (bPullingPlayer)
	{
		StopPullingPlayer(Holder->GetCharacterMovement()->Velocity * 0.6);
	}
	State = EState::Returning;
	Anchor.Reset();
	Holder->ApplyMovementMode();
}

void ARaftHarpoon::PutAway()
{
	if (bPullingPlayer)
	{
		StopPullingPlayer(FVector::ZeroVector);
	}
	if (bPreyOnSpear)
	{
		School->Drop(Prey, nullptr, GetChest());
	}
	Prey = INDEX_NONE;
	bPreyOnSpear = false;
	bWantsPull = false;
	Anchor.Reset();
	State = EState::Ready;
	Holder->ApplyMovementMode();
}

void ARaftHarpoon::StopPullingPlayer(const FVector& Velocity)
{
	bPullingPlayer = false;
	UCharacterMovementComponent* Movement = Holder->GetCharacterMovement();
	Movement->GravityScale = 1.f;
	Movement->Velocity = Velocity;
}

void ARaftHarpoon::Fly(float DeltaSeconds)
{
	// Nişan alınan balık yüzerken harpun onu biraz izler, yoksa hareketli hedefi vurmak şansa kalır.
	if (Prey != INDEX_NONE && School->IsLoose(Prey))
	{
		Direction = (School->GetFishLocation(Prey) - Spear->GetComponentLocation()).GetSafeNormal(UE_SMALL_NUMBER, Direction);
	}
	const double Step = HarpoonTuning::FlySpeed * DeltaSeconds;
	const FVector From = Spear->GetComponentLocation();
	const FVector To = From + Direction * (Step + HarpoonTuning::Tip);
	Flown += Step;

	FHitResult Hit;
	const bool bHit = GetWorld()->SweepSingleByChannel(Hit, From, To, FQuat::Identity, ECC_Visibility, FCollisionShape::MakeSphere(HarpoonTuning::Thickness), GetIgnored());
	const FVector End = bHit ? Hit.ImpactPoint : To;

	const int32 Struck = bPullThrow || !School ? INDEX_NONE : School->FindOnLine(From, End, HarpoonTuning::FishRadius);
	if (Struck != INDEX_NONE)
	{
		Prey = Struck;
		bPreyOnSpear = true;
		School->Hook(Prey);
		UGameplayStatics::PlaySoundAtLocation(this, StickSound, School->GetFishLocation(Prey), 0.35f, 1.5f, 0.f, SoundRange);
		Spear->SetWorldLocationAndRotation(School->GetFishLocation(Prey) - Direction * 50.0, Direction.ToOrientationQuat());
		GoBack();
		return;
	}

	const TOptional<double> Surface = Water.IsValid() ? OceanWater::GetHeight(*Water, End) : TOptional<double>();
	const double Depth = Surface ? *Surface - End.Z : -1.0;
	if (Depth > 0.0 && !bWet)
	{
		bWet = true;
		School->Splash(End, 0.9f);
	}
	if (bHit && Depth < HarpoonTuning::MaxDepth)
	{
		Spear->SetWorldLocationAndRotation(End + Direction * (HarpoonTuning::Bite - HarpoonTuning::Tip), Direction.ToOrientationQuat());
		UGameplayStatics::PlaySoundAtLocation(this, StickSound, End, 0.9f, bPullThrow ? 1.f : 1.2f, 0.f, SoundRange);
		if (bPullThrow && bWantsPull && Hit.GetComponent())
		{
			State = EState::Hooked;
			HookedTime = 0.f;
			Anchor = Hit.GetComponent();
			AnchorPose = Spear->GetComponentTransform().GetRelativeTransform(Anchor->GetComponentTransform());
			Holder->ApplyMovementMode();
		}
		else
		{
			GoBack();
		}
		return;
	}
	Spear->SetWorldLocationAndRotation(From + Direction * Step, Direction.ToOrientationQuat());
	if (bHit || Flown > Range || Depth > HarpoonTuning::MaxDepth)
	{
		GoBack();
	}
}

void ARaftHarpoon::Pull(float DeltaSeconds)
{
	HookedTime += FMath::Min(DeltaSeconds, 0.05f);
	if (!Anchor.IsValid() || !bWantsPull || !Holder->CanUseHarpoon())
	{
		GoBack();
		return;
	}
	const FTransform Pose = AnchorPose * Anchor->GetComponentTransform();
	Spear->SetWorldLocationAndRotation(Pose.GetLocation(), Pose.GetRotation());

	const FVector To = Pose.GetLocation() - GetChest();
	if (To.Size() > Range + HarpoonTuning::Slack)
	{
		Holder->Notify(TEXT("İp yetmedi, harpun kurtuldu"));
		GoBack();
		return;
	}

	if (IsOnRaft() && !bPullingPlayer)
	{
		// Salı oyuncunun durduğu yerden çeker: burnu da harpuna doğru döner. Kayaya yaklaşınca çekiş söner, sal dayanmaz.
		AOceanDriftPlank* Raft = const_cast<AOceanDriftPlank*>(Holder->GetRaft());
		const FVector Way = (Pose.GetLocation() - Raft->GetDeckLocation()) * FVector(1.0, 1.0, 0.0);
		const double Ease = FMath::SmoothStep(HarpoonTuning::RaftStop, HarpoonTuning::RaftStop + HarpoonTuning::RaftEase, Way.Size());
		Raft->PushSideways(Way.GetSafeNormal() * RaftPull * Raft->GetBody()->GetMass() * Ease, Holder->GetActorLocation());
		bHasPulled |= HookedTime > 1.f;
		return;
	}

	UCharacterMovementComponent* Movement = Holder->GetCharacterMovement();
	if (!bPullingPlayer)
	{
		bPullingPlayer = true;
		Movement->SetMovementMode(MOVE_Falling);
		Movement->GravityScale = 0.f;
	}
	// Tek bir uzun kare (takılma) ilerleyememe sayılmaz.
	BlockedTime = HookedTime > 0.3f && Holder->GetVelocity().Size() < PlayerPull * 0.25f ? BlockedTime + FMath::Min(DeltaSeconds, 0.05f) : 0.f;
	const FVector Feet = Holder->GetActorLocation();
	const bool bFloor = GetWorld()->SweepTestByChannel(Feet, Feet - FVector(0.0, 0.0, HarpoonTuning::FloorReach), FQuat::Identity, ECC_Visibility, FCollisionShape::MakeSphere(HarpoonTuning::BodyRadius), GetIgnored());

	// Salın üstüne ya da zeminde harpunun yanına varınca da çekiş biter.
	const bool bArrived = To.Size() < HarpoonTuning::PlayerStop || IsOnRaft() || (bFloor && To.Size2D() < HarpoonTuning::PlayerNear);
	if (bArrived || BlockedTime > HarpoonTuning::PlayerBlocked)
	{
		bHasPulled = true;
		StopPullingPlayer(To.GetSafeNormal2D() * 220.0 + FVector(0.0, 0.0, bFloor || IsOnRaft() ? 0.0 : HarpoonTuning::Hop));
		GoBack();
		return;
	}
	FVector Way = To.GetSafeNormal();
	if (bFloor && Way.Z < HarpoonTuning::Skim)
	{
		// Ayağının altında zemin varken aşağı çekilirse oraya yapışır; kenara kadar üstünden süzülür.
		Way = (Way.GetSafeNormal2D() + FVector(0.0, 0.0, HarpoonTuning::Skim)).GetSafeNormal();
	}
	Movement->Velocity = Way * PlayerPull * FMath::SmoothStep(0.f, 0.25f, HookedTime + 0.05f);
}

void ARaftHarpoon::Return(float DeltaSeconds)
{
	const FVector Hand = GetChest();
	const FVector Way = Spear->GetComponentLocation() - Hand;
	const double Left = Way.Size() - (bPreyOnSpear ? HarpoonTuning::FishReturnSpeed : HarpoonTuning::ReturnSpeed) * DeltaSeconds;
	if (Left > 90.0)
	{
		const FVector Out = Way.GetSafeNormal();
		FVector Place = Hand + Out * Left;
		if (bPreyOnSpear)
		{
			// Balık su yüzünde sürüklenir, sonra güverteye kalkar.
			Place.Z = FMath::Max(Place.Z, OceanWater::GetHeight(*Water, Place).Get(Place.Z) + 4.0);
		}
		Spear->SetWorldLocationAndRotation(Place, Out.ToOrientationQuat());
		if (bPreyOnSpear)
		{
			School->Carry(Prey, FTransform(FRotator(0.0, Out.Rotation().Yaw + 90.0 + 25.0 * FMath::Sin(GetWorld()->GetTimeSeconds() * 26.0), 0.0), Place + Out * 62.0));
		}
		return;
	}
	if (bPreyOnSpear)
	{
		++Catch;
		const FVector Side = Holder->GetActorLocation() + Holder->GetActorForwardVector() * 75.0;
		FHitResult Floor;
		const bool bFloor = GetWorld()->LineTraceSingleByChannel(Floor, Side, Side - FVector(0.0, 0.0, 190.0), ECC_Visibility, FCollisionQueryParams(SCENE_QUERY_STAT(Harpoon), false, Holder));
		School->Drop(Prey, bFloor ? Floor.GetComponent() : nullptr, bFloor ? Floor.ImpactPoint : Side - FVector(0.0, 0.0, 90.0));
		Holder->Notify(FString::Printf(TEXT("Balık tuttun: %d"), Catch));
	}
	Prey = INDEX_NONE;
	bPreyOnSpear = false;
	State = EState::Ready;
	Holder->ApplyMovementMode();
}

void ARaftHarpoon::Hang()
{
	// Sırtta çapraz durur. Gövde görünmüyorken (birinci şahıs) o da görünmez.
	const USkeletalMeshComponent* Body = Holder->GetMesh();
	const FTransform Hero = Holder->GetActorTransform();
	const FVector Sway = Hero.InverseTransformPositionNoScale(Body->GetBoneLocation(TEXT("spine_03"))) * FVector(1.0, 1.0, 0.0);
	const FTransform Pose = FTransform(HarpoonTuning::BackTurn, HarpoonTuning::BackPlace + Sway) * FTransform(Hero.GetRotation(), Hero.GetLocation());
	Spear->SetWorldLocationAndRotation(Pose.GetLocation(), Pose.GetRotation());
	Spear->SetOwnerNoSee(Body->bOwnerNoSee);
}

void ARaftHarpoon::DrawRope(float DeltaSeconds)
{
	const bool bShown = IsRoping();
	if (Rope->IsVisible() != bShown)
	{
		Rope->SetVisibility(bShown);
	}
	const bool bTight = State == EState::Hooked;
	RaftAudio::Loop(*RopeSound, bTight ? 0.5f : bPreyOnSpear ? 0.7f : 0.f);
	if (!bShown)
	{
		return;
	}
	HandPhase += DeltaSeconds * HarpoonTuning::HandRate * (bTight ? 0.6f : 1.6f);
	FVector Left, Right;
	GetHands(Left, Right);
	const FVector End = GetRopeEnd();
	const FVector Start = GetChest() + (End - GetChest()).GetSafeNormal() * 14.0;
	Rope->SetWorldLocation(Start);
	Rope->CableLength = FVector::Dist(Start, End) * (bTight ? 0.97 : 1.04);
	RopeSound->SetWorldLocation(Start);
}

void ARaftHarpoon::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!Holder || !School)
	{
		return;
	}
	switch (State)
	{
	case EState::Ready: UpdateAim(); break;
	case EState::Flying: Fly(DeltaSeconds); break;
	case EState::Hooked: Pull(DeltaSeconds); break;
	case EState::Returning: Return(DeltaSeconds); break;
	}
	if (State == EState::Ready)
	{
		Hang();
	}
	DrawRope(DeltaSeconds);
}
