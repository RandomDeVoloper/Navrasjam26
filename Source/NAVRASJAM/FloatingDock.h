#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FloatingDock.generated.h"

class UStaticMeshComponent;
class UWaterBodyComponent;

/** Yerinde duran ama dalgayla inip çıkan ve yatan yüzer iskele. Şamandıra gibi küçük şeyler için de kullanılabilir. */
UCLASS()
class NAVRASJAM_API AFloatingDock : public AActor
{
	GENERATED_BODY()

public:
	AFloatingDock();

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void Tick(float DeltaSeconds) override;

	/** Bu nokta iskelenin üstünde ya da altındaysa üst yüzeye göre yüksekliğini (cm) verir; yanındaysa boştur. */
	TOptional<double> GetHeightAboveDeck(const FVector& Location) const;

protected:
	virtual void BeginPlay() override;

	/** Üst yüzeyin ortası. Ölçeksizdir, yuva gibi şeyler buna bağlanır. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "İskele")
	TObjectPtr<USceneComponent> Deck;

	/** Gövde. Mesh değişince ölçeği Size'a göre ayarlanır. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "İskele")
	TObjectPtr<UStaticMeshComponent> Body;

	/** Gövdenin boyutu (cm). */
	UPROPERTY(EditAnywhere, Category = "İskele")
	FVector Size = FVector(900.0, 340.0, 120.0);

	/** Üst yüzeyin sudan yüksekliği (cm). Salın güvertesiyle aynı olursa iskeleye düz yürünür. */
	UPROPERTY(EditAnywhere, Category = "İskele")
	float Freeboard = 36.f;

private:
	TWeakObjectPtr<const UWaterBodyComponent> Water;
	FRotator Heading = FRotator::ZeroRotator;
};
