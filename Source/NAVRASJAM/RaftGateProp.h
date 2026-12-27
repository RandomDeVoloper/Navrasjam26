#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RaftGateProp.generated.h"

class ARaftGate;
class UAudioComponent;
class UMaterialInstanceDynamic;
class UPointLightComponent;
class UStaticMeshComponent;

/**
 * Bağlı kapı açıldıkça hareket eden parça: vinç tamburu döner, çapa kalkar, jeneratör çekirdeği parlar.
 * Duruşu yalnız kapının açıklığına bağlıdır, bu yüzden kayıt noktasına dönünce kendiliğinden doğru yere gelir.
 */
UCLASS()
class NAVRASJAM_API ARaftGateProp : public AActor
{
	GENERATED_BODY()

public:
	ARaftGateProp();

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;

	/** Hareket eden parça. Orijini dönme eksenindedir. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Parça")
	TObjectPtr<UStaticMeshComponent> Part;

	/** Halatın parçadan makaraya ve makaradan tambura giden kısımları. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Halat")
	TObjectPtr<UStaticMeshComponent> RopeToPulley;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Halat")
	TObjectPtr<UStaticMeshComponent> RopeToDrum;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Parıltı")
	TObjectPtr<UPointLightComponent> Light;

	UPROPERTY(EditAnywhere, Category = "Parça")
	TObjectPtr<ARaftGate> Gate;

	/** Hareketin kapı açıklığının hangi aralığında olduğu. */
	UPROPERTY(EditAnywhere, Category = "Parça", meta = (ClampMin = "0", ClampMax = "1"))
	float StartAt = 0.f;

	UPROPERTY(EditAnywhere, Category = "Parça", meta = (ClampMin = "0", ClampMax = "1"))
	float EndAt = 1.f;

	/** Kapı açılana kadar kendi X ekseninde attığı tur. Eksi değer ters yöne döner. */
	UPROPERTY(EditAnywhere, Category = "Parça")
	float Turns = 0.f;

	/** Kapı açılınca gittiği yer, başladığı yere göre (cm). */
	UPROPERTY(EditAnywhere, Category = "Parça")
	FVector Travel = FVector::ZeroVector;

	/** Parça ile tambur arasında, makaradan geçen halat çizer. */
	UPROPERTY(EditAnywhere, Category = "Halat")
	bool bRope = false;

	UPROPERTY(EditAnywhere, Category = "Halat", meta = (EditCondition = "bRope", MakeEditWidget))
	FVector Pulley = FVector(0.0, 0.0, 1800.0);

	UPROPERTY(EditAnywhere, Category = "Halat", meta = (EditCondition = "bRope", MakeEditWidget))
	FVector Drum = FVector(-1500.0, 0.0, 200.0);

	UPROPERTY(EditAnywhere, Category = "Halat", meta = (EditCondition = "bRope", ClampMin = "1"))
	float RopeWidth = 8.f;

	/** Parçanın ışıklı materyalleri kapı kapalıyken söner, açılınca yanar. */
	UPROPERTY(EditAnywhere, Category = "Parıltı")
	bool bGlow = false;

	/** Çevresine verdiği ışık (kandela). */
	UPROPERTY(EditAnywhere, Category = "Parıltı", meta = (EditCondition = "bGlow", ClampMin = "0"))
	float LightIntensity = 400.f;

	UPROPERTY(EditAnywhere, Category = "Parıltı", meta = (EditCondition = "bGlow", ClampMin = "100"))
	float LightRange = 2500.f;

	/** Parlayan parçanın uğultusu; ışıkla birlikte yükselir. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Parıltı")
	TObjectPtr<UAudioComponent> Hum;

	UPROPERTY(EditAnywhere, Category = "Parıltı", meta = (EditCondition = "bGlow", ClampMin = "0", ClampMax = "4"))
	float HumVolume = 1.f;

private:
	/** Alpha: 0 = kapı kapalı, 1 = açık. */
	void Apply(float Alpha);
	void StretchRope(UStaticMeshComponent& Rope, const FVector& From, const FVector& To) const;

	/** Parlayan materyaller ve tam parlaklıkları. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> GlowMaterials;

	TArray<float> GlowStrengths;
	float LastAlpha = -1.f;
};
