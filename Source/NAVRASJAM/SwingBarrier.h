#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SwingBarrier.generated.h"

class AOceanDriftPlank;
class UBoxComponent;
class UStaticMeshComponent;
class UWaterBodyComponent;

/**
 * İki şamandıra arasında açılıp kapanan bariyer. Akıntı aktörün ileri (X) yönüne akmalıdır.
 * Kol akış yönüne doğru açılır; kapalıyken sal ona yaslanıp bekler. Sal yolun üstündeyken kapanmaz, geri açılır.
 */
UCLASS()
class NAVRASJAM_API ASwingBarrier : public AActor
{
	GENERATED_BODY()

public:
	ASwingBarrier();

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void Tick(float DeltaSeconds) override;

	/** 0 = kapalı, 1 = tamamen açık. */
	UFUNCTION(BlueprintPure, Category = "Bariyer")
	float GetOpenness() const;

protected:
	virtual void BeginPlay() override;

	/** Kolun döndüğü şamandıra. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Bariyer")
	TObjectPtr<UStaticMeshComponent> Post;

	/** Kapalı kolun ucunun geldiği şamandıra. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Bariyer")
	TObjectPtr<UStaticMeshComponent> Latch;

	/** Kolun dönme noktası. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Bariyer")
	TObjectPtr<USceneComponent> Hinge;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Bariyer")
	TObjectPtr<UStaticMeshComponent> Arm;

	/** Salı tutan görünmez duvar. Kol güverteden yüksekte kaldığı için sal ona değil buna yaslanır. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Bariyer")
	TObjectPtr<UBoxComponent> Blocker;

	/** İki şamandıranın ortadan uzaklığı (cm). Kolun boyu 1850 cm'dir. */
	UPROPERTY(EditAnywhere, Category = "Bariyer", meta = (ClampMin = "950"))
	float HalfGap = 1000.f;

	/** Açık ve kapalı bekleme süreleri, kolun bir yönde dönme süresi (sn). */
	UPROPERTY(EditAnywhere, Category = "Bariyer", meta = (ClampMin = "0"))
	float OpenTime = 10.f;

	UPROPERTY(EditAnywhere, Category = "Bariyer", meta = (ClampMin = "0"))
	float ClosedTime = 8.f;

	UPROPERTY(EditAnywhere, Category = "Bariyer", meta = (ClampMin = "0.5"))
	float SwingTime = 4.f;

	/** Döngünün başladığı yer: 0 = yeni açıldı, 0.5 = ters faz. */
	UPROPERTY(EditAnywhere, Category = "Bariyer", meta = (ClampMin = "0", ClampMax = "1"))
	float Phase = 0.f;

private:
	float GetCycle() const { return FMath::Max(OpenTime + ClosedTime + 2.f * SwingTime, 1.f); }
	bool IsRaftInTheWay() const;
	void UpdateArm(double Pitch);

	/** Şamandıraları dalgaya oturtur, kolun iki ucu arasındaki eğimi döndürür (derece). */
	double Float();

	TWeakObjectPtr<const UWaterBodyComponent> Water;
	TWeakObjectPtr<AOceanDriftPlank> Raft;

	/** Döngüdeki yerimiz (sn): açık, kapanıyor, kapalı, açılıyor. */
	float Clock = 0.f;
};
