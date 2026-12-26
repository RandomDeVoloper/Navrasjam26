#pragma once

#include "CoreMinimal.h"
#include "Containers/StaticArray.h"
#include "GameFramework/Actor.h"
#include "OceanDriftPlank.generated.h"

class AWaterBodyOcean;
class UCameraComponent;
class USpringArmComponent;
class UStaticMeshComponent;
class UTexture2D;
class UWaterBodyComponent;

/**
 * Okyanusta yüzen ve dalgalarla sürüklenen tahta.
 *
 * Tahtanın altına yayılmış noktalarda su yüksekliği okunur, her noktaya ayrı kuvvet uygulanır.
 * Bir uç dalganın tepesinde, diğeri çukurundayken tahta kendiliğinden yatar ve döner.
 */
UCLASS()
class NAVRASJAM_API AOceanDriftPlank : public AActor
{
	GENERATED_BODY()

public:
	AOceanDriftPlank();

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void Tick(float DeltaSeconds) override;

	/** Güvertenin ortası, dünya konumu. */
	FVector GetDeckLocation() const;

protected:
	virtual void BeginPlay() override;

	/** Varsayılan küp. Mesh değişince ölçeği PlankSize'a göre ayarlanır. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Plank")
	TObjectPtr<UStaticMeshComponent> PlankMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Plank")
	TObjectPtr<USpringArmComponent> CameraBoom;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Plank")
	TObjectPtr<UCameraComponent> FollowCamera;

	/** Tahtanın boyutu (cm). */
	UPROPERTY(EditAnywhere, Category = "Plank", meta = (ClampMin = "1"))
	FVector PlankSize = FVector(400.0, 160.0, 24.0);

	/** Yoğunluk (kg/m³). Çam ~500, su 1025. Yükseldikçe tahta suya daha çok batar. */
	UPROPERTY(EditAnywhere, Category = "Plank", meta = (ClampMin = "50", ClampMax = "1000"))
	float WoodDensity = 500.f;

	/** Akıntı hızı (cm/sn). Dalga eğimi buna ek olarak tahtayı ileri geri iter. */
	UPROPERTY(EditAnywhere, Category = "Drift", meta = (ClampMin = "0"))
	float DriftSpeed = 120.f;

	/** Açıksa tahta okyanusun hakim dalga yönüne gider, kapalıysa DriftYaw kullanılır. */
	UPROPERTY(EditAnywhere, Category = "Drift")
	bool bFollowWaveDirection = true;

	/** Sürüklenme yönü, dünya yaw'ı (derece). */
	UPROPERTY(EditAnywhere, Category = "Drift", meta = (EditCondition = "!bFollowWaveDirection"))
	float DriftYaw = 0.f;

	/** Suyun tahtayı yatayda ne kadar sıkı tuttuğu (1/sn). */
	UPROPERTY(EditAnywhere, Category = "Drift", meta = (ClampMin = "0"))
	float HorizontalDrag = 0.6f;

	/** Dikey sönüm (1/sn). Düşükse tahta zıplar, yüksekse suya yapışır. */
	UPROPERTY(EditAnywhere, Category = "Drift", meta = (ClampMin = "0"))
	float VerticalDrag = 10.f;

	/** Play'de kamera tahtayı takip etsin mi. */
	UPROPERTY(EditAnywhere, Category = "Camera")
	bool bUseFollowCamera = true;

	/** Suyun kendi seviyesinin üstünde ıslattığı pay (cm). Kenarlarda tam, ortada daha az uygulanır. */
	UPROPERTY(EditAnywhere, Category = "Wetness", meta = (ClampMin = "0"))
	float SplashHeight = 20.f;

	/** Su hızlı yükseliyorsa sıçrama bu oranda büyür (cm, her cm/sn için). */
	UPROPERTY(EditAnywhere, Category = "Wetness", meta = (ClampMin = "0"))
	float SplashPerSpeed = 0.2f;

	/** Kuruma hızı: ıslaklık sınırının saniyede kaç cm indiği. */
	UPROPERTY(EditAnywhere, Category = "Wetness", meta = (ClampMin = "0"))
	float DryingSpeed = 1.5f;

private:
	/** Tahta boyunca x enince örnek nokta sayısı. */
	static constexpr int32 SamplesX = 4;
	static constexpr int32 SamplesY = 2;
	static constexpr int32 NumSamples = SamplesX * SamplesY;

	void ActivateFollowCamera();
	float ResolveDriftYaw() const;

	/** Islaklık haritasını oluşturur ve malzemelere bağlar. */
	void CreateWetMap();

	/** Suyun her hücrede en son nereye kadar çıktığını haritaya yazar. */
	void UpdateWetMap(const UWaterBodyComponent& Water, float DeltaSeconds);

	TWeakObjectPtr<AWaterBodyOcean> Ocean;

	/** Su yüzeyinin dikey hızını bulmak için bir önceki karedeki yükseklikler. */
	TStaticArray<double, NumSamples> LastWaterZ;
	bool bHasLastWaterZ = false;

	/** Islaklık haritasının bir kenarındaki hücre sayısı. */
	static constexpr int32 WetGridSize = 16;

	/** Her piksel: o hücrede ıslaklığın ulaştığı yükseklik (mesh uzayında Z, cm). */
	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> WetMap;

	TArray<float> WetLine;
	TArray<float> LastWaterLine;
};
