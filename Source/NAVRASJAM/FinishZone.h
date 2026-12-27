#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FinishZone.generated.h"

class AOceanDriftPlank;
class ARaftGate;
class USphereComponent;

/** Bitiş. Son bölüm tamamlandıktan sonra sal buraya varınca bitiş yazısı çıkar ve ana menüye dönülür. */
UCLASS()
class NAVRASJAM_API AFinishZone : public AActor
{
	GENERATED_BODY()

public:
	AFinishZone();

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;

	/** Yalnız editörde alanı gösterir. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Bitiş")
	TObjectPtr<USphereComponent> Area;

	/** Bu kapının bölümü bitmeden bitiş çalışmaz. Boşsa salın varması yeter. */
	UPROPERTY(EditAnywhere, Category = "Bitiş")
	TObjectPtr<ARaftGate> LastGate;

	/** Salın ortası bu kadar yaklaşınca oyun biter (cm). */
	UPROPERTY(EditAnywhere, Category = "Bitiş", meta = (ClampMin = "100"))
	float Radius = 1200.f;

private:
	TWeakObjectPtr<AOceanDriftPlank> Raft;
};
