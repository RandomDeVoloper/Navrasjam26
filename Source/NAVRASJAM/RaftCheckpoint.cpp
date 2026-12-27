#include "RaftCheckpoint.h"

#include "Engine/World.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "OceanDriftPlank.h"
#include "RaftCharacter.h"
#include "RaftModules.h"

bool URaftCheckpoint::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void URaftCheckpoint::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	Capture();
}

ARaftCharacter* URaftCheckpoint::GetPlayer() const
{
	return Cast<ARaftCharacter>(UGameplayStatics::GetPlayerPawn(GetWorld(), 0));
}

double URaftCheckpoint::GetAge() const
{
	return GetWorld()->GetTimeSeconds() - CaptureTime;
}

void URaftCheckpoint::Capture()
{
	const ARaftCharacter* Player = GetPlayer();
	Carried = Player ? Player->GetCarriedModule() : nullptr;
	CaptureTime = GetWorld()->GetTimeSeconds();
	++CaptureCount;

	for (TActorIterator<AOceanDriftPlank> It(GetWorld()); It; ++It)
	{
		RaftLocation = It->GetActorLocation();
		RaftYaw = It->GetActorRotation().Yaw;
		break;
	}

	Modules.Reset();
	for (TActorIterator<ARaftModule> It(GetWorld()); It; ++It)
	{
		Modules.Add({ *It, It->GetAttachParentActor(), It->GetRootComponent()->GetRelativeTransform(), It->GetToward() });
	}

	Gates.Reset();
	for (TActorIterator<ARaftGate> It(GetWorld()); It; ++It)
	{
		Gates.Emplace(*It, It->GetState());
	}
}

void URaftCheckpoint::Restore()
{
	++RestoreCount;
	ARaftCharacter* Player = GetPlayer();
	if (Player)
	{
		Player->ReleaseCarried();
	}

	for (TActorIterator<AOceanDriftPlank> It(GetWorld()); It; ++It)
	{
		It->PlaceOnWater(RaftLocation, RaftYaw);
		break;
	}

	// Önce hepsini ayırıyoruz: bir modülün eski yeri şu an başka bir modülle dolu olabilir.
	for (const FModuleState& State : Modules)
	{
		if (State.Module.IsValid())
		{
			State.Module->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
			State.Module->OnRemoved();
		}
	}
	for (const FModuleState& State : Modules)
	{
		if (State.Module.IsValid() && State.Module != Carried && State.Parent.IsValid())
		{
			State.Module->AttachToActor(State.Parent.Get(), FAttachmentTransformRules::KeepWorldTransform);
			State.Module->SetActorRelativeTransform(State.Relative);
			State.Module->SetActorEnableCollision(true);
			if (ARaftSocket* Socket = Cast<ARaftSocket>(State.Parent.Get()))
			{
				Socket->Prepare(*State.Module, State.Toward, /*bInstant=*/true);
			}
		}
	}

	for (const TPair<TWeakObjectPtr<ARaftGate>, FRaftGateState>& Gate : Gates)
	{
		if (Gate.Key.IsValid())
		{
			Gate.Key->SetState(Gate.Value);
		}
	}

	if (Player)
	{
		Player->PlaceOnRaft();
		if (Carried.IsValid())
		{
			Player->PickUp(*Carried);
		}
	}
}
