#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RaftGuide.generated.h"

class ARaftModule;
class ARaftSocket;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UStaticMeshComponent;

/**
 * Aktif görevin dünyadaki işareti. Ekran arayüzü (URaftHudRoot) oluşturur ve her karede hedefleri bildirir.
 *
 * Gereken modülün üstüne yumuşakça güçlenip sönen bir dış hat parlaması, kabul eden yuvanın üstüne de modülün
 * yarı saydam silueti ve yuvanın dış hattı biner. İşaretler modülün ve yuvanın kendi mesh'lerinin kopyalarıdır;
 * gerçek aktörlere, çarpışmalarına ya da kurallara dokunmaz. Yarı saydam malzeme derinlik sınaması yaptığı için
 * duvarın arkasında görünmez.
 */
UCLASS(NotPlaceable, Transient)
class NAVRASJAM_API ARaftGuide : public AActor
{
	GENERATED_BODY()

public:
	ARaftGuide();

	virtual void Tick(float DeltaSeconds) override;

	/**
	 * GlowModule: dış hattı parlayacak modül. GhostSource: silüeti çizilecek modül. GhostSocket: silüetin ve dış hattın bineceği yuva.
	 * Hepsi boş olabilir; boşsa ilgili işaret kaybolur.
	 */
	void SetTargets(ARaftModule* GlowModule, const ARaftModule* GhostSource, ARaftSocket* GhostSocket);

	/** Eldeki modülün silüetini salda, takılınca alacağı duruşta gösterir. Pose: yuvanın salda alacağı duruş. Source ya da Socket boşsa kaybolur. */
	void SetMount(const ARaftModule* Source, ARaftSocket* Socket, const FTransform& Pose);

private:
	bool CreateMaterials();

	/** Modülün silüetini SocketPose duruşundaki bir yuvanın üstüne çizer; SocketPose Parent'a göredir. */
	void AddGhost(const ARaftModule& Source, USceneComponent& Parent, const FTransform& SocketPose);

	/** Bir kaynak mesh bileşeninin görünür bir kopyasını verilen bileşene bağlar. */
	UStaticMeshComponent* AddProxy(const UStaticMeshComponent& Source, USceneComponent& Parent, const FTransform& Relative, UMaterialInterface& Material);

	void ClearAll();
	void RebuildGlow(ARaftModule* Module);
	void RebuildGhost(const ARaftModule* Source, ARaftSocket* Socket);

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInterface> BaseMaterial;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> GlowMaterial;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> GhostMaterial;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> GlowParts;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> GhostParts;

	TWeakObjectPtr<ARaftModule> GlowTarget;
	TWeakObjectPtr<const ARaftModule> GhostTarget;
	TWeakObjectPtr<ARaftSocket> SocketTarget;
	FTransform MountPose;

	/** 0 = görünmez, 1 = tam. Hedef gelip gidince yumuşak geçiş. */
	float Presence = 0.f;
	float Time = 0.f;
};
