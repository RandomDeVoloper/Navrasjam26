#include "RaftGuide.h"

#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "RaftModules.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	// Parlama rengi: açık pirinç. M_GuideGlow'un "Color" parametresi.
	const FLinearColor GuideColor(0.88f, 0.68f, 0.28f);

	// Yuvanın silüetinin en güçlü olduğu yakınlık ve sönükleştiği uzaklık (cm).
	constexpr double NearDistance = 400.0;
	constexpr double FarDistance = 2200.0;

	// Parlamanın yavaşça güçlenip sönme hızı (devir/sn).
	constexpr float PulseRate = 0.38f;
}

ARaftGuide::ARaftGuide()
{
	PrimaryActorTick.bCanEverTick = true;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
	SetActorEnableCollision(false);

	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Material(TEXT("/Game/CtrlDrift/Art/Materials/M_GuideGlow.M_GuideGlow"));
	BaseMaterial = Material.Object;
}

UStaticMeshComponent* ARaftGuide::AddProxy(const UStaticMeshComponent& Source, USceneComponent& Parent, const FTransform& Relative, UMaterialInterface& Material)
{
	UStaticMeshComponent* Proxy = NewObject<UStaticMeshComponent>(this);
	Proxy->SetStaticMesh(Source.GetStaticMesh());
	Proxy->SetMobility(EComponentMobility::Movable);
	Proxy->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Proxy->SetGenerateOverlapEvents(false);
	Proxy->SetCanEverAffectNavigation(false);
	Proxy->SetCastShadow(false);
	Proxy->SetReceivesDecals(false);
	Proxy->SetTranslucentSortPriority(10);
	for (int32 Slot = 0; Slot < Proxy->GetNumMaterials(); ++Slot)
	{
		Proxy->SetMaterial(Slot, &Material);
	}
	Proxy->SetupAttachment(&Parent);
	Proxy->SetRelativeTransform(Relative);
	Proxy->RegisterComponent();
	return Proxy;
}

void ARaftGuide::ClearAll()
{
	for (UStaticMeshComponent* Part : GlowParts)
	{
		if (Part)
		{
			Part->DestroyComponent();
		}
	}
	for (UStaticMeshComponent* Part : GhostParts)
	{
		if (Part)
		{
			Part->DestroyComponent();
		}
	}
	GlowParts.Reset();
	GhostParts.Reset();
}

void ARaftGuide::RebuildGlow(ARaftModule* Module)
{
	if (!Module || !GlowMaterial)
	{
		return;
	}
	TArray<UStaticMeshComponent*> Parts;
	Module->GetComponents<UStaticMeshComponent>(Parts);
	for (const UStaticMeshComponent* Part : Parts)
	{
		if (Part->GetStaticMesh() && Part->IsVisible())
		{
			// Modülün kendi parçasına bağlıdır: dönen parçalarla birlikte döner.
			GlowParts.Add(AddProxy(*Part, *const_cast<UStaticMeshComponent*>(Part), FTransform::Identity, *GlowMaterial));
		}
	}
}

void ARaftGuide::RebuildGhost(const ARaftModule* Source, ARaftSocket* Socket)
{
	if (!Socket || !GlowMaterial || !GhostMaterial)
	{
		return;
	}

	// Yuvanın dış hattı.
	TArray<UStaticMeshComponent*> SocketParts;
	Socket->GetComponents<UStaticMeshComponent>(SocketParts);
	for (const UStaticMeshComponent* Part : SocketParts)
	{
		if (Part->GetStaticMesh() && Part->IsVisible())
		{
			GhostParts.Add(AddProxy(*Part, *const_cast<UStaticMeshComponent*>(Part), FTransform::Identity, *GlowMaterial));
		}
	}

	// Modülün silüeti, takılınca duracağı yerde: yuvanın üst yüzü, ARaftSocket::InstallModule ile aynı yükseklik.
	if (!Source || !Socket->GetRootComponent())
	{
		return;
	}
	const FTransform InSocket(FRotator::ZeroRotator, FVector(0.0, 0.0, ARaftSocket::Height));
	TArray<UStaticMeshComponent*> Parts;
	Source->GetComponents<UStaticMeshComponent>(Parts);
	for (const UStaticMeshComponent* Part : Parts)
	{
		if (Part->GetStaticMesh() && Part->IsVisible())
		{
			const FTransform InModule = Part->GetComponentTransform().GetRelativeTransform(Source->GetActorTransform());
			GhostParts.Add(AddProxy(*Part, *Socket->GetRootComponent(), InModule * InSocket, *GhostMaterial));
		}
	}
}

void ARaftGuide::SetTargets(ARaftModule* GlowModule, const ARaftModule* GhostSource, ARaftSocket* GhostSocket)
{
	if (!BaseMaterial)
	{
		return;
	}
	if (!GlowMaterial)
	{
		GlowMaterial = UMaterialInstanceDynamic::Create(BaseMaterial, this);
		GlowMaterial->SetVectorParameterValue(TEXT("Color"), GuideColor);
		GlowMaterial->SetScalarParameterValue(TEXT("Base"), 0.f);
		GlowMaterial->SetScalarParameterValue(TEXT("Rim"), 1.6f);
		GlowMaterial->SetScalarParameterValue(TEXT("RimPower"), 2.2f);
		GhostMaterial = UMaterialInstanceDynamic::Create(BaseMaterial, this);
		GhostMaterial->SetVectorParameterValue(TEXT("Color"), GuideColor);
		GhostMaterial->SetScalarParameterValue(TEXT("Base"), 0.16f);
		GhostMaterial->SetScalarParameterValue(TEXT("Rim"), 0.9f);
		GhostMaterial->SetScalarParameterValue(TEXT("RimPower"), 2.5f);
	}

	const bool bChanged = GlowTarget.Get() != GlowModule || GhostTarget.Get() != GhostSource || SocketTarget.Get() != GhostSocket;
	if (!bChanged)
	{
		return;
	}
	GlowTarget = GlowModule;
	GhostTarget = GhostSource;
	SocketTarget = GhostSocket;

	ClearAll();
	RebuildGlow(GlowModule);
	RebuildGhost(GhostSource, GhostSocket);
}

void ARaftGuide::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!GlowMaterial || !GhostMaterial)
	{
		return;
	}

	const bool bAny = !GlowParts.IsEmpty() || !GhostParts.IsEmpty();
	Presence = FMath::FInterpConstantTo(Presence, bAny ? 1.f : 0.f, DeltaSeconds, 2.5f);
	Time += DeltaSeconds;

	// Yumuşak nefes: sert yanıp sönme yok.
	const float Breath = 0.5f + 0.5f * FMath::Sin(Time * PulseRate * 2.f * UE_PI);

	// Yuva yaklaştıkça belirginleşir.
	float Closeness = 1.f;
	if (const AActor* Player = UGameplayStatics::GetPlayerPawn(this, 0); Player && SocketTarget.IsValid())
	{
		const double Distance = FVector::Dist(Player->GetActorLocation(), SocketTarget->GetActorLocation());
		Closeness = FMath::GetMappedRangeValueClamped(FVector2D(NearDistance, FarDistance), FVector2D(1.0, 0.55), Distance);
	}

	GlowMaterial->SetScalarParameterValue(TEXT("Opacity"), Presence * FMath::Lerp(0.35f, 1.f, Breath));
	GhostMaterial->SetScalarParameterValue(TEXT("Opacity"), Presence * Closeness * FMath::Lerp(0.55f, 0.95f, Breath));
}
