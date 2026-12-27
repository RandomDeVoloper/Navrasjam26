#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "StormZone.generated.h"

class UAudioComponent;
class UBoxComponent;
class UInstancedStaticMeshComponent;
class UPostProcessComponent;
class USoundBase;

/**
 * Fırtına alanı. Kamera alana girdikçe hava kararır, yağmur sıklaşır, rüzgâr yükselir, şimşek çakar.
 * Sala kuvvet uygulamaz; zorluk akıntı bölgelerinden gelir.
 */
UCLASS()
class NAVRASJAM_API AStormZone : public AActor
{
	GENERATED_BODY()

public:
	AStormZone();

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void Tick(float DeltaSeconds) override;

	/** Fırtınanın kameradaki gücü, 0..1. */
	UFUNCTION(BlueprintPure, Category = "Fırtına")
	float GetStrength() const { return Strength; }

protected:
	virtual void BeginPlay() override;

	/** Yalnız editörde alanı gösterir. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Fırtına")
	TObjectPtr<UBoxComponent> Area;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Fırtına")
	TObjectPtr<UPostProcessComponent> Darkness;

	/** Yağmur katmanları: güç arttıkça sırayla açılır. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Fırtına")
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> Rain;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Fırtına")
	TObjectPtr<UInstancedStaticMeshComponent> Bolt;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Fırtına")
	TObjectPtr<UAudioComponent> Wind;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Fırtına")
	TObjectPtr<UAudioComponent> Downpour;

	/** Tam güçte ses düzeyleri. Rüzgâr kaydı kısık olduğu için 1'in üstündedir. */
	UPROPERTY(EditAnywhere, Category = "Fırtına", meta = (ClampMin = "0", ClampMax = "4"))
	float WindVolume = 2.5f;

	UPROPERTY(EditAnywhere, Category = "Fırtına", meta = (ClampMin = "0", ClampMax = "4"))
	float DownpourVolume = 0.7f;

	UPROPERTY(EditAnywhere, Category = "Fırtına", meta = (ClampMin = "0", ClampMax = "4"))
	float ThunderVolume = 1.f;

	/** Alanın ortasından kenarlarına uzaklık (cm). */
	UPROPERTY(EditAnywhere, Category = "Fırtına", meta = (ClampMin = "100"))
	FVector2D HalfSize = FVector2D(11250.0, 6000.0);

	/** Fırtınanın kenardan içeri doğru tam güce ulaştığı mesafe (cm). */
	UPROPERTY(EditAnywhere, Category = "Fırtına", meta = (ClampMin = "1"))
	float EdgeFade = 3500.f;

	/** Tam güçte görüntünün rengi ve parlaklığı bununla çarpılır. */
	UPROPERTY(EditAnywhere, Category = "Fırtına")
	FLinearColor Shade = FLinearColor(0.50f, 0.58f, 0.68f);

	/** Damlaların hızı (cm/sn). Yatay kısmı rüzgârdır. */
	UPROPERTY(EditAnywhere, Category = "Fırtına")
	FVector RainVelocity = FVector(350.0, 150.0, -1500.0);

	/** İki şimşek arası en kısa ve en uzun süre (sn). */
	UPROPERTY(EditAnywhere, Category = "Fırtına", meta = (ClampMin = "2"))
	FVector2D BoltInterval = FVector2D(6.0, 14.0);

	/** Her çakışta biri seçilir; ses uzaklığa göre gecikir. Boşsa gök sessiz çakar. */
	UPROPERTY(EditAnywhere, Category = "Fırtına")
	TArray<TObjectPtr<USoundBase>> Thunders;

private:
	/** Yağmuru kameranın çevresinde tutar. */
	void UpdateRain(const FVector& Eye, float DeltaSeconds);
	void UpdateBolt(const FVector& Eye, double ViewYaw, float DeltaSeconds);

	/** Bakılan yönde, uzakta yeni bir şimşek çizer. */
	void Strike(const FVector& Eye, double ViewYaw);

	/** Şimşeğin o anki parlaklığı, 0..1. */
	float GetFlash() const;

	float Strength = 0.f;

	/** Damlaların şimdiye kadar aldığı yol. */
	FVector RainOffset = FVector::ZeroVector;

	float BoltAge = 100.f;
	float NextBolt = 5.f;
	float ThunderDelay = -1.f;
};
