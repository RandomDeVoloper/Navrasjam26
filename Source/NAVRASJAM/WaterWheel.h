#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "WaterWheel.generated.h"

class ARaftGate;
class UInstancedStaticMeshComponent;

/** Su çarkı. Bağlı olduğu kapının yuvasına motor verilince döner, kapıyı o kaldırıyormuş gibi görünür. Mil Y yönündedir. */
UCLASS()
class NAVRASJAM_API AWaterWheel : public AActor
{
	GENERATED_BODY()

public:
	AWaterWheel();

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void Tick(float DeltaSeconds) override;

protected:
	/** Mil, kollar ve kanatlar. Hepsi birlikte döner. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Çark")
	TObjectPtr<UInstancedStaticMeshComponent> Wheel;

	/** Bu kapı açıldıkça çark hızlanır. */
	UPROPERTY(EditAnywhere, Category = "Çark")
	TObjectPtr<ARaftGate> Gate;

	UPROPERTY(EditAnywhere, Category = "Çark", meta = (ClampMin = "10"))
	float Radius = 230.f;

	UPROPERTY(EditAnywhere, Category = "Çark", meta = (ClampMin = "10"))
	float Width = 260.f;

	UPROPERTY(EditAnywhere, Category = "Çark", meta = (ClampMin = "3", ClampMax = "24"))
	int32 Paddles = 10;

	/** Kapı tamamen açıkken dönüş hızı (devir/dakika). */
	UPROPERTY(EditAnywhere, Category = "Çark", meta = (ClampMin = "0"))
	float MaxRPM = 9.f;
};
