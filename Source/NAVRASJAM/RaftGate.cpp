#include "RaftGate.h"

#include "Components/AudioComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "FloatingDock.h"
#include "Kismet/GameplayStatics.h"
#include "OceanDriftPlank.h"
#include "RaftAudio.h"
#include "RaftCharacter.h"
#include "RaftCheckpoint.h"
#include "RaftModules.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	// Tutucu: uzaklığın bu katı kadar hızla yaklaştırır (1/sn), hıza da bu sertlikte uyar (1/sn).
	constexpr double HoldSpring = 0.6;
	constexpr double HoldDamping = 1.6;

	// Cebe en çok bu hızla çekilir (cm/sn).
	constexpr double MaxApproachSpeed = 200.0;

	// Sal cebin ortasına bu kadar yakınsa yanaşmış sayılır (cm).
	constexpr double MooredDistance = 400.0;

	// En çok dönme ivmesi (rad/sn²).
	constexpr double MaxTurn = 0.4;
	constexpr double TurnSpring = 2.0;
	constexpr double TurnDamping = 2.5;

	// Dalgada birkaç derecelik yalpa salı iskeleden uzaklaştırmasın (cm).
	constexpr double CornerSlack = 60.0;

	// İskeleye boyuna uzaklık bundan çoksa sal, uzaklığın yarısı kadar (en çok MaxClear) açıkta durur (cm).
	constexpr double MooredAlong = 60.0;
	constexpr double MaxClear = 260.0;

	// Yanaşan salın ortası iskelenin ucundan en az bu kadar içeride kalır (cm): oyuncu karşıya düz yürüsün.
	constexpr double DockInset = 150.0;

	// Kapı sesinin kaynağı, sudan yüksekliği (cm).
	constexpr double SoundHeight = 350.0;

	// Bölüm bitince bitiş yazısı bu kadar ekranda kalır (sn).
	constexpr double DoneTextTime = 7.0;
}

ARaftGate::ARaftGate()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PrePhysics;

	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));

	static ConstructorHelpers::FObjectFinder<UStaticMesh> LeafMesh(TEXT("/Game/CtrlDrift/Art/Meshes/Cevre/SM_Kapi_Kanat.SM_Kapi_Kanat"));
	const auto AddLeaf = [this](const TCHAR* Name, float Yaw)
	{
		UStaticMeshComponent* Leaf = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Leaf->SetupAttachment(GetRootComponent());
		Leaf->SetMobility(EComponentMobility::Movable);
		Leaf->SetCollisionProfileName(TEXT("BlockAllDynamic"));
		Leaf->SetCanEverAffectNavigation(false);
		Leaf->SetStaticMesh(LeafMesh.Object);
		Leaf->SetRelativeRotation(FRotator(0.f, Yaw, 0.f));
		return Leaf;
	};
	// Modelin contalı kenarı +Y tarafında; sağ kanat ters dönünce iki conta ortada buluşur.
	LeftLeaf = AddLeaf(TEXT("LeftLeaf"), 0.f);
	RightLeaf = AddLeaf(TEXT("RightLeaf"), 180.f);

	MoveSound = RaftAudio::AddSound(*this, GetRootComponent(), TEXT("MoveSound"), TEXT("SW_Kapi_Dongu"));
	MoveSound->SetRelativeLocation(FVector(0.0, 0.0, SoundHeight));
	StopSound = RaftAudio::Load(TEXT("SW_Kapi_Dur"));
}

void ARaftGate::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	UpdateLeaves();
}

void ARaftGate::BeginPlay()
{
	Super::BeginPlay();
	for (TActorIterator<AOceanDriftPlank> It(GetWorld()); It; ++It)
	{
		Raft = *It;
		break;
	}
	FindMooring();
}

void ARaftGate::FindMooring()
{
	Mooring = Berth;
	DockSide = 0.0;
	if (!Socket || !Raft.IsValid())
	{
		return;
	}
	for (TActorIterator<AFloatingDock> It(GetWorld()); It; ++It)
	{
		const FBox Bounds = It->CalculateComponentsBoundingBoxInLocalSpace();
		const FVector Spot = It->GetActorTransform().InverseTransformPosition(Socket->GetActorLocation());
		if (!Bounds.IsInsideXY(Spot))
		{
			continue;
		}
		// Dalgada iskele yatıp kalkar; yuva onunla gitsin.
		if (!Socket->GetAttachParentActor())
		{
			Socket->GetRootComponent()->SetMobility(EComponentMobility::Movable);
			Socket->AttachToActor(*It, FAttachmentTransformRules::KeepWorldTransform);
		}
		const FBox Dock = Bounds.TransformBy(It->GetActorTransform().GetRelativeTransform(GetActorTransform()));
		const double Inset = FMath::Min(DockInset, Dock.GetExtent().X);
		DockSide = Dock.GetCenter().Y > Berth.Y ? 1.0 : -1.0;
		Mooring.X = FMath::Clamp(Berth.X, Dock.Min.X + Inset, Dock.Max.X - Inset);
		Mooring.Y = (DockSide > 0.0 ? Dock.Min.Y : Dock.Max.Y) - DockSide * (Raft->GetHalfSize().Y + DockGap);
		return;
	}
}

void ARaftGate::UpdateLeaves()
{
	const double Slide = LeafSize.Y * (0.5 + FMath::SmoothStep(0.f, 1.f, State.Openness));
	for (UStaticMeshComponent* Leaf : { LeftLeaf.Get(), RightLeaf.Get() })
	{
		if (const UStaticMesh* Mesh = Leaf->GetStaticMesh())
		{
			Leaf->SetRelativeScale3D(LeafSize / Mesh->GetBoundingBox().GetSize().ComponentMax(FVector(1.0)));
		}
		Leaf->SetRelativeLocation(FVector(0.0, Leaf == LeftLeaf ? -Slide : Slide, 0.0));
	}
}

void ARaftGate::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	ARaftModule* Given = Socket ? Socket->GetModule() : nullptr;
	if (Given)
	{
		if (State.Openness < 1.f)
		{
			State.Openness = FMath::Min(State.Openness + DeltaSeconds / OpenTime, 1.f);
			UpdateLeaves();
			if (State.Openness >= 1.f)
			{
				MoveSound->FadeOut(0.5f, 0.f);
				UGameplayStatics::PlaySoundAtLocation(this, StopSound, MoveSound->GetComponentLocation(), FRotator::ZeroRotator, SoundVolume, 1.f, 0.f, MoveSound->AttenuationSettings);
			}
			else if (!MoveSound->IsPlaying())
			{
				MoveSound->FadeIn(0.4f, SoundVolume);
			}
		}
		Given->Operate(State.Openness, DeltaSeconds);
	}

	if (!Raft.IsValid() || !IsCurrent())
	{
		return;
	}

	URaftCheckpoint* Checkpoint = GetWorld()->GetSubsystem<URaftCheckpoint>();
	if (!State.bReleased)
	{
		const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
		State.bReleased = State.Openness >= 1.f && Player && Raft->IsOnDeck(Player->GetActorLocation());
		bMoored = !State.bReleased && HoldRaft(*Raft);
		if (State.bReleased && Checkpoint)
		{
			Checkpoint->Capture();
		}
	}
	else if (HasReachedGoal())
	{
		State.bDone = true;
		DoneTime = GetWorld()->GetTimeSeconds();
		ReturnModule();
		if (Checkpoint)
		{
			Checkpoint->Capture();
		}
	}
}

bool ARaftGate::HasReachedGoal() const
{
	if (!Goal)
	{
		return false;
	}
	const FVector To = (Raft->GetDeckLocation() - Goal->GetActorLocation()) * FVector(1.0, 1.0, 0.0);
	if (To.Size() < GoalRadius)
	{
		return true;
	}
	// Hedefi yandan geçen sal da bitirmiştir; yoksa oyuncu fenere varır ama oyun bitmez.
	const FVector Along = (Goal->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
	const double Past = To | Along;
	constexpr double GoalWidth = 6000.0; // Çizginin yarısı (cm): bütün kanalı ve iki yanındaki açık suyu kapsar.
	return Past > 0.0 && (To - Along * Past).Size() < GoalWidth;
}

void ARaftGate::ReturnModule()
{
	ARaftModule* Given = Socket ? Socket->GetModule() : nullptr;
	if (ARaftSocket* Home = Given ? Raft->FindFreeSocket(*Given) : nullptr)
	{
		Socket->RemoveModule();
		Home->InstallModule(Given);
	}
}

void ARaftGate::SetState(const FRaftGateState& NewState)
{
	State = NewState;
	bMoored = false;
	MoveSound->Stop();
	DoneTime = -DoneTextTime;
	if (ARaftModule* Given = Socket ? Socket->GetModule() : nullptr)
	{
		Given->Operate(State.Openness, 0.f);
	}
	UpdateLeaves();
}

const ARaftGate* ARaftGate::FindActive(const UWorld& World)
{
	const ARaftGate* Active = nullptr;
	for (TActorIterator<ARaftGate> It(&World); It; ++It)
	{
		if (It->State.bDone && World.GetTimeSeconds() - It->DoneTime < DoneTextTime)
		{
			return *It;
		}
		if (It->IsCurrent())
		{
			Active = *It;
		}
	}
	return Active;
}

bool ARaftGate::HoldRaft(const AOceanDriftPlank& HeldRaft) const
{
	const FVector Offset = GetMooring() - HeldRaft.GetDeckLocation();
	if (Offset.Size2D() > BerthRadius)
	{
		return false;
	}

	UStaticMeshComponent* Body = HeldRaft.GetBody();
	const double YawError = FMath::DegreesToRadians(FRotator::NormalizeAxis(GetActorRotation().Yaw - Body->GetComponentRotation().Yaw));

	// Sal iskelenin köşesine çarpıp dönmesin: önce açıkta hizaya girer ve kapıya döner, sonra yana kayıp yanaşır.
	const FVector Half = HeldRaft.GetHalfSize();
	const double Corner = Half.X * FMath::Abs(FMath::Sin(YawError)) + Half.Y * (FMath::Abs(FMath::Cos(YawError)) - 1.0);
	const double Along = FMath::Abs(GetActorTransform().InverseTransformVectorNoScale(Offset).X);
	const double Clear = FMath::Max3(Corner - CornerSlack, FMath::Min((Along - MooredAlong) * 0.5, MaxClear), 0.0);
	const FVector Aim = Offset + GetActorTransform().TransformVectorNoScale(FVector(0.0, -DockSide * Clear, 0.0));
	const FVector Approach = (Aim * HoldSpring).GetClampedToMaxSize2D(MaxApproachSpeed);
	// Suyun sürüklemesini de karşılar; yoksa sal akıntı yönünde kayar ve iskeleyi geçer.
	const FVector Drift = HeldRaft.GetCurrentAt(HeldRaft.GetDeckLocation()) * HeldRaft.GetDragRate();
	const FVector Pull = (Approach - Body->GetPhysicsLinearVelocity()) * HoldDamping - Drift;
	Body->AddForce(FVector(Pull.X, Pull.Y, 0.0).GetClampedToMaxSize(HoldStrength), NAME_None, /*bAccelChange=*/true);

	const double Turn = YawError * TurnSpring - Body->GetPhysicsAngularVelocityInRadians().Z * TurnDamping;
	Body->AddTorqueInRadians(FVector(0.0, 0.0, FMath::Clamp(Turn, -MaxTurn, MaxTurn)), NAME_None, /*bAccelChange=*/true);
	return Offset.Size2D() < MooredDistance;
}

ERaftGatePhase ARaftGate::GetPhase(const ARaftCharacter& Player) const
{
	if (State.bDone)
	{
		return ERaftGatePhase::Done;
	}
	if (State.bReleased)
	{
		return ERaftGatePhase::Route;
	}
	if (State.Openness > 0.f)
	{
		return ERaftGatePhase::Opening;
	}
	return bMoored || (Socket && Socket->Accepts(Player.GetCarriedModule())) ? ERaftGatePhase::Give : ERaftGatePhase::Approach;
}

FString ARaftGate::GetObjective(const ARaftCharacter& Player) const
{
	switch (GetPhase(Player))
	{
	case ERaftGatePhase::Done: return DoneText;
	case ERaftGatePhase::Route: return RouteText;
	case ERaftGatePhase::Opening: return OpenText;
	case ERaftGatePhase::Give: return GiveText;
	default: return ApproachText;
	}
}
