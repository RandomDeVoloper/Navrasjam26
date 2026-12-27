#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CurrentZone.generated.h"

class AOceanDriftPlank;
class ARaftGate;
class UBoxComponent;
class UInstancedStaticMeshComponent;
class UWaterBodyComponent;

/**
 * Akıntı bölgesi. Su, aktörün ileri (X) yönüne akar ve bölgenin ortasına doğru toplanır.
 * Kenarlarda etkisi azalır; üst üste binen bölgeler yumuşak geçer. Bölge dışında okyanusun kendi akıntısı sürer.
 */
UCLASS()
class NAVRASJAM_API ACurrentZone : public AActor
{
	GENERATED_BODY()

public:
	ACurrentZone();

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void Tick(float DeltaSeconds) override;

	/** Bölgenin bu noktadaki payı: 0 dışarıda, 1 içeride. Kesik akıntıda durgunken 0'a iner. */
	double GetWeight(const FVector& Location) const;

	/** Suyun bu noktadaki hızı (cm/sn). */
	FVector GetFlow(const FVector& Location) const;

	/** Akıntı kesik kesik mi akıyor? */
	bool IsIntermittent() const { return CalmTime > 0.f; }

protected:
	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Akıntı")
	TObjectPtr<UBoxComponent> Area;

	/** Akıntıyı gösteren köpük izleri. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Akıntı")
	TObjectPtr<UInstancedStaticMeshComponent> Foam;

	/** Bölgenin ortasından kenarlarına uzaklık (cm): akış boyunca, akışa dik. */
	UPROPERTY(EditAnywhere, Category = "Akıntı", meta = (ClampMin = "100"))
	FVector2D HalfSize = FVector2D(3000.0, 1600.0);

	/** Akıntı hızı (cm/sn). */
	UPROPERTY(EditAnywhere, Category = "Akıntı", meta = (ClampMin = "0"))
	float Speed = 150.f;

	/** Kenardaki suyun ortaya doğru hızı, Speed'in oranı. Salı rotada tutar. */
	UPROPERTY(EditAnywhere, Category = "Akıntı", meta = (ClampMin = "0"))
	float Convergence = 0.5f;

	/** Etkinin kenardan içeri doğru tam güce ulaştığı mesafe (cm). */
	UPROPERTY(EditAnywhere, Category = "Akıntı", meta = (ClampMin = "1"))
	float EdgeFade = 800.f;

	/** Doluysa akıntı bu kapı açıldıkça Speed'den OpenSpeed'e geçer. */
	UPROPERTY(EditAnywhere, Category = "Akıntı")
	TObjectPtr<ARaftGate> Gate;

	UPROPERTY(EditAnywhere, Category = "Akıntı", meta = (ClampMin = "0", EditCondition = "Gate != nullptr"))
	float OpenSpeed = 180.f;

	/**
	 * 0'dan büyükse akıntı kesik kesik akar: FlowTime kadar akar, CalmTime kadar durur (sn).
	 * Sal durgunken bölgeye girdiyse akıntı onun çıkmasını bekler, geçişin ortasında yakalamaz.
	 */
	UPROPERTY(EditAnywhere, Category = "Akıntı", meta = (ClampMin = "0"))
	float CalmTime = 0.f;

	UPROPERTY(EditAnywhere, Category = "Akıntı", meta = (ClampMin = "1", EditCondition = "CalmTime > 0"))
	float FlowTime = 9.f;

	/** Kaç metrekareye bir köpük izi düşer. */
	UPROPERTY(EditAnywhere, Category = "Akıntı", meta = (ClampMin = "10"))
	float AreaPerFoam = 60.f;

private:
	struct FStreak
	{
		FVector2D Position = FVector2D::ZeroVector; // Bölge uzayında (cm).
		float Age = 0.f;
		float Life = 1.f;
		float Size = 1.f;
	};

	float GetSpeed() const;

	/** Kesik akıntının saatini ilerletir. */
	void UpdatePulse(float DeltaSeconds);

	/** Kesik akıntının şu anki gücü, 0..1. Kesik değilse hep 1. */
	double GetPulse() const;
	void Respawn(FStreak& Streak) const;

	/** Kesik akıntının döngüdeki yeri ve salın geçmesi için beklediği süre (sn). */
	double PulseTime = 0.0;
	float HeldTime = 0.f;
	TWeakObjectPtr<AOceanDriftPlank> Raft;

	TArray<FStreak> Streaks;
	TWeakObjectPtr<const UWaterBodyComponent> Water;
};
