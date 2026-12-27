#include "RaftGate.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "OceanDriftPlank.h"
#include "RaftCharacter.h"
#include "RaftCheckpoint.h"
#include "RaftModules.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	// Tutucu: uzaklığın bu katı kadar hızla yaklaştırır (1/sn), hıza da bu sertlikte uyar (1/sn).
	constexpr double HoldSpring = 0.3;
	constexpr double HoldDamping = 1.0;

	// Cebe en çok bu hızla çekilir (cm/sn).
	constexpr double MaxApproachSpeed = 90.0;

	// Sal cebin ortasına bu kadar yakınsa yanaşmış sayılır (cm).
	constexpr double MooredDistance = 400.0;

	// En çok dönme ivmesi (rad/sn²).
	constexpr double MaxTurn = 0.15;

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
	else if (Goal && FVector::Dist2D(Raft->GetDeckLocation(), Goal->GetActorLocation()) < GoalRadius)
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
	const FVector Offset = GetActorTransform().TransformPosition(Berth) - HeldRaft.GetDeckLocation();
	if (Offset.Size2D() > BerthRadius)
	{
		return false;
	}

	UStaticMeshComponent* Body = HeldRaft.GetBody();
	const FVector Approach = (Offset * HoldSpring).GetClampedToMaxSize2D(MaxApproachSpeed);
	const FVector Pull = (Approach - Body->GetPhysicsLinearVelocity()) * HoldDamping;
	Body->AddForce(FVector(Pull.X, Pull.Y, 0.0).GetClampedToMaxSize(HoldStrength), NAME_None, /*bAccelChange=*/true);

	const double YawError = FMath::DegreesToRadians(FRotator::NormalizeAxis(GetActorRotation().Yaw - Body->GetComponentRotation().Yaw));
	const double Turn = YawError * HoldSpring - Body->GetPhysicsAngularVelocityInRadians().Z * HoldDamping;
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
