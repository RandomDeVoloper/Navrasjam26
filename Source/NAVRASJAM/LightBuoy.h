#pragma once

#include "CoreMinimal.h"
#include "FloatingDock.h"
#include "LightBuoy.generated.h"

class UMaterialInstanceDynamic;
class AOceanDriftPlank;
class UPointLightComponent;

/**
 * Lambası yanıp sönen şamandıra. Doğru rotanın iki yanına sırayla dizilir: ışık gidilecek yöne doğru koşar,
 * böylece batarya yokken de fırtınada hangi kolun doğru olduğu görünür. Salı durdurmaz: üstüne gelen sal onu kenara iter.
 */
UCLASS()
class NAVRASJAM_API ALightBuoy : public AFloatingDock
{
	GENERATED_BODY()

public:
	ALightBuoy();

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Işık")
	TObjectPtr<UPointLightComponent> Light;

	/** Lambanın uzaktan görünen parıltısı. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Işık")
	TObjectPtr<UStaticMeshComponent> Lamp;

	UPROPERTY(EditAnywhere, Category = "Işık")
	FLinearColor Color = FLinearColor(0.05f, 1.f, 0.22f);

	/** Rotadaki sırası: 0'dan başlar, her sonraki şamandıra biraz geç yanar. */
	UPROPERTY(EditAnywhere, Category = "Işık", meta = (ClampMin = "0"))
	int32 Order = 0;

	/** Işığın bir şamandıradan ötekine geçme süresi ve bütün turun süresi (sn). */
	UPROPERTY(EditAnywhere, Category = "Işık", meta = (ClampMin = "0.05"))
	float StepTime = 0.35f;

	UPROPERTY(EditAnywhere, Category = "Işık", meta = (ClampMin = "0.5"))
	float Period = 2.8f;

	/** Çevresine verdiği ışık (kandela) ve uzaklığı (cm). */
	UPROPERTY(EditAnywhere, Category = "Işık", meta = (ClampMin = "0"))
	float Intensity = 350.f;

	UPROPERTY(EditAnywhere, Category = "Işık", meta = (ClampMin = "100"))
	float Range = 1800.f;

	/** Lambanın en parlak hâli. */
	UPROPERTY(EditAnywhere, Category = "Işık", meta = (ClampMin = "0"))
	float Glow = 9.f;

private:
	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> GlowMaterials;

	/** Salın yolundaysa kenara çekilmesi gereken yer değiştirme (cm). */
	FVector GetPush() const;

	TWeakObjectPtr<const AOceanDriftPlank> Raft;
	FVector Home = FVector::ZeroVector;
	FVector Push = FVector::ZeroVector;
};
