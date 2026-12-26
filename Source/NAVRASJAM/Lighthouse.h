#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Lighthouse.generated.h"

class USpotLightComponent;
class UStaticMeshComponent;

/** Deniz feneri. Merceği iki yöne ışık verir ve sürekli döner. Orijini kulenin tabanı, kapısı +X yönündedir. */
UCLASS()
class NAVRASJAM_API ALighthouse : public AActor
{
	GENERATED_BODY()

public:
	ALighthouse();

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void Tick(float DeltaSeconds) override;

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Fener")
	TObjectPtr<UStaticMeshComponent> Body;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Fener")
	TObjectPtr<UStaticMeshComponent> Glass;

	/** Dönen mercek. Işıklar ve hüzme ona bağlıdır, birlikte döner. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Fener")
	TObjectPtr<UStaticMeshComponent> Lamp;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Fener")
	TObjectPtr<UStaticMeshComponent> Beam;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Fener")
	TObjectPtr<USpotLightComponent> FrontLight;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Fener")
	TObjectPtr<USpotLightComponent> BackLight;

	/** Dönüş hızı (devir/dakika). */
	UPROPERTY(EditAnywhere, Category = "Fener", meta = (ClampMin = "0"))
	float RPM = 4.f;

	/** Işık şiddeti (kandela). 0 ise fener söner, hüzme de görünmez. */
	UPROPERTY(EditAnywhere, Category = "Fener", meta = (ClampMin = "0"))
	float LightIntensity = 60000.f;

	/** Işığın ulaştığı uzaklık (cm). */
	UPROPERTY(EditAnywhere, Category = "Fener", meta = (ClampMin = "100"))
	float LightRange = 9000.f;
};
