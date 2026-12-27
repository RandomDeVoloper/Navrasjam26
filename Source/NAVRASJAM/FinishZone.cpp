#include "FinishZone.h"

#include "Components/SphereComponent.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "OceanDriftPlank.h"
#include "RaftDashHUD.h"
#include "RaftGate.h"

AFinishZone::AFinishZone()
{
	PrimaryActorTick.bCanEverTick = true;

	Area = CreateDefaultSubobject<USphereComponent>(TEXT("Area"));
	SetRootComponent(Area);
	Area->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Area->SetCanEverAffectNavigation(false);
	Area->ShapeColor = FColor(255, 190, 60);
}

void AFinishZone::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	Area->SetSphereRadius(Radius);
}

void AFinishZone::BeginPlay()
{
	Super::BeginPlay();
	for (TActorIterator<AOceanDriftPlank> It(GetWorld()); It; ++It)
	{
		Raft = *It;
		break;
	}
}

void AFinishZone::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (!Raft.IsValid() || (LastGate && !LastGate->GetState().bDone)
		|| FVector::Dist2D(Raft->GetDeckLocation(), GetActorLocation()) > Radius)
	{
		return;
	}
	const APlayerController* Controller = UGameplayStatics::GetPlayerController(this, 0);
	if (ARaftDashHUD* Hud = Controller ? Cast<ARaftDashHUD>(Controller->GetHUD()) : nullptr)
	{
		// Oyun zaten bitiyorsa HUD bunu yok sayar.
		Hud->FinishGame();
	}
}
