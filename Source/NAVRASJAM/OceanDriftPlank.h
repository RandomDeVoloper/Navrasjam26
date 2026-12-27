#pragma once

#include "CoreMinimal.h"
#include "Containers/StaticArray.h"
#include "GameFramework/Actor.h"
#include "OceanDriftPlank.generated.h"

class ACurrentZone;
class ARaftModule;
class ARaftSocket;
class ARescueWave;
class AWaterBodyOcean;
class UCameraComponent;
class USoundBase;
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

	/** Modüllerin kuvvet uyguladığı fizik gövdesi. */
	UStaticMeshComponent* GetBody() const { return PlankMesh; }

	/** Tahtanın boyutunun yarısı (cm). */
	FVector GetHalfSize() const { return PlankSize * 0.5; }

	/** Location'da Intensity (cm/sn su yükselme hızı) kadar sert bir dalga çarpması için sıçrama sesi çalar. */
	void PlaySplash(const FVector& Location, float Intensity);

	/** Dümen kanadının dünya konumu. Dümen salı buradan döndürür. */
	FVector GetRudderLocation() const;

	/**
	 * Salın gidiş yönünün burnuna göre açısı (derece): motor kıçta 0, sağda -90, solda 90, burunda 180.
	 * Motor hangi kenardaysa ileri onun karşısıdır. Motor sökülünce son yön kalır.
	 */
	double GetHeadingYaw() const { return HeadingYaw; }

	/** Gidiş yönü, dünya, yatay. */
	FVector GetHeading() const;

	/** Gidiş yönünün sağı, dünya, yatay. */
	FVector GetHeadingRight() const;

	/**
	 * Gidiş yönünün dümencinin baktığı yöne göre açısı (derece). Gaz ve dümen tuşları buna göre döner:
	 * motor sağdayken dümen öne bakıyorsa A ileridir, dümen de sola çevrilirse W ileri olur. Dümen yoksa burun esas alınır.
	 */
	double GetStickYaw() const;

	/** Takılı dümenin baktığı yön, burna göre (derece). Dümen yoksa 0. */
	double GetHelmYaw() const { return HelmYaw; }

	/** Gaz ve dümen tuşları: "W/S", motor sağdaysa "A/D". İlk harf ileri / sola. */
	FString GetThrottleKeys() const { return GetThrottleKeysAt(GetStickYaw()); }
	FString GetSteerKeys() const;
	static FString GetThrottleKeysAt(double StickYaw);

	/**
	 * Modülün bu yuvada bakabileceği yönler, sal uzayında ve saat yönünde. Motorda pervanenin sarkacağı kenarlar,
	 * dümende dümencinin bakacağı dört yön. Yönü seçilmeyen modülde boştur.
	 */
	TArray<FVector> GetMountSides(const FTransform& Home, const ARaftModule& Module) const;

	/** Bu modül takılınca yuvanın salda duracağı yer. Toward'a en yakın yön seçilir; motorda yuva kenara kayar. */
	FTransform GetSocketPose(const FTransform& Home, const ARaftModule& Module, const FVector& Toward) const;

	/** Suya göre ileri hız (cm/sn), geri giderken eksi. Akıntıyla sürüklenmek hız sayılmaz. */
	UFUNCTION(BlueprintPure, Category = "Sürüş")
	float GetSpeedThroughWater() const;

	/** Salın ortasındaki akıntının dünya hızı (cm/sn). */
	UFUNCTION(BlueprintPure, Category = "Sürüş")
	FVector GetDriftVelocity() const;

	/** Bu noktadaki akıntının dünya hızı (cm/sn): akıntı bölgeleri, dışında okyanusun kendi akıntısı. */
	FVector GetCurrentAt(const FVector& Location) const;

	/** Salda bu modülün takılacağı boş yuva: önce son durduğu, sonra kendi türü için ayrılan, sonra herhangi biri. Yoksa null. */
	ARaftSocket* FindFreeSocket(const ARaftModule& Module) const;

	/** Salı durgun hâlde bu noktadaki suyun üstüne koyar. */
	void PlaceOnWater(const FVector& Location, float Yaw);

	/** Bu nokta güvertenin üstünde mi? Zıplayan oyuncu da sayılır. */
	bool IsOnDeck(const FVector& Location) const;

	/** Suyun yatay hızı ne kadar çabuk söndürdüğü (1/sn). Tahtanın batan kısmı kadar etkilidir. */
	float GetDragRate() const;

	/** Salı bir noktasından yana iter: burnu döner ama devrilmez, kuvvet ağırlık merkezinin hizasına alınır. */
	void PushSideways(const FVector& Force, const FVector& Location);

	/** Sala takılı modüller. Her karede yenilenir. */
	const TArray<TObjectPtr<ARaftModule>>& GetModules() const { return Modules; }

	/** Saldaki ilk T modülü, yoksa null. */
	template <typename T>
	T* FindModule() const
	{
		for (ARaftModule* Module : Modules)
		{
			if (T* Found = Cast<T>(Module))
			{
				return Found;
			}
		}
		return nullptr;
	}

protected:
	virtual void BeginPlay() override;

	/** Varsayılan küp. Mesh değişince ölçeği PlankSize'a göre ayarlanır. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Plank")
	TObjectPtr<UStaticMeshComponent> PlankMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Plank")
	TObjectPtr<USpringArmComponent> CameraBoom;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Plank")
	TObjectPtr<UCameraComponent> FollowCamera;

	/** Kıçtaki dümen kanadının braketi. Kanat salın parçasıdır: dümen sökülünce de yerinde durur. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Plank")
	TObjectPtr<UStaticMeshComponent> RudderMount;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Plank")
	TObjectPtr<UStaticMeshComponent> RudderBlade;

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
	float HorizontalDrag = 1.f;

	/** Dikey sönüm (1/sn). Düşükse tahta zıplar, yüksekse suya yapışır. */
	UPROPERTY(EditAnywhere, Category = "Drift", meta = (ClampMin = "0"))
	float VerticalDrag = 10.f;

	/** Sal suda ilerlerken yana kaymaya karşı direnç. 0 ise dönüşte buzdaymış gibi savrulur. */
	UPROPERTY(EditAnywhere, Category = "Sürüş", meta = (ClampMin = "0"))
	float KeelGrip = 0.004f;

	/** Dönüşte savrulma ivmesinin bu oranı kadar içe yatar. 0 ise yatmaz. */
	UPROPERTY(EditAnywhere, Category = "Sürüş", meta = (ClampMin = "0", ClampMax = "1"))
	float TurnLean = 0.1f;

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

	/** Dalga tahtaya sertçe çarpınca çalınan sıçrama sesi. */
	UPROPERTY(EditAnywhere, Category = "Wetness")
	TObjectPtr<USoundBase> SplashSound;

	/** Su yükselme hızı bunun üstüne çıkınca sıçrama sesi çalar (cm/sn). */
	UPROPERTY(EditAnywhere, Category = "Wetness", meta = (ClampMin = "0"))
	float SplashSoundThreshold = 70.f;

	/** İki sıçrama sesi arasındaki en kısa süre, üst üste binmesin (sn). */
	UPROPERTY(EditAnywhere, Category = "Wetness", meta = (ClampMin = "0"))
	float SplashSoundCooldown = 0.6f;

	/** Sıçrama sesinin söneceği süre (sn): dalga dosyasından kısa bir vuruş gibi kesilir. */
	UPROPERTY(EditAnywhere, Category = "Wetness", meta = (ClampMin = "0.1"))
	float SplashSoundFadeOut = 1.3f;

	/** Bu su yükselme hızında (cm/sn) sıçrama sesi en yüksek/en ince hâline ulaşır. */
	UPROPERTY(EditAnywhere, Category = "Wetness", meta = (ClampMin = "1"))
	float SplashSoundFullIntensity = 400.f;

private:
	/** Tahta boyunca x enince örnek nokta sayısı. */
	static constexpr int32 SamplesX = 4;
	static constexpr int32 SamplesY = 2;
	static constexpr int32 NumSamples = SamplesX * SamplesY;

	void ActivateFollowCamera();
	float ResolveDriftYaw() const;

	/** Takılı modülleri bulur ve çalıştırır. */
	void DriveModules(float DeltaSeconds);

	/** Dümeni ya da motoru verilmiş sal burnunu yavaşça akıntının gittiği yöne çevirir: oyuncu gittiği yeri görür, bölümden ters çıkmaz. */
	void AlignToCurrent();

	/** Salı durduran canavarı (oyuncunun sürmediği her karakter) sala karşı geçirgen yapar. */
	UFUNCTION()
	void HandleHit(UPrimitiveComponent* Mine, AActor* Other, UPrimitiveComponent* OtherComponent, FVector Impulse, const FHitResult& Hit);

	/** Gidiş yönünü motorun, tuşların yönünü dümenin duruşundan bulur; dümen kanadını motorun kenarına taşır. */
	void UpdateHeading();

	/** Salı dönüşün içine yatırır. */
	void LeanIntoTurn();

	UPROPERTY(Transient)
	TArray<TObjectPtr<ARaftModule>> Modules;

	double HeadingYaw = 0.0;
	double HelmYaw = 0.0;

	/** Islaklık haritasını oluşturur ve malzemelere bağlar. */
	void CreateWetMap();

	/** Suyun her hücrede en son nereye kadar çıktığını haritaya yazar. */
	void UpdateWetMap(const UWaterBodyComponent& Water, float DeltaSeconds);

	double LastSplashTime = -100.0;

	/** Sıçrama sesi yeniden çalabilir mi: yoğunluk eşiğin yarısına inince tekrar kurulur. */
	bool bSplashArmed = true;

	TWeakObjectPtr<AWaterBodyOcean> Ocean;
	TArray<TWeakObjectPtr<ACurrentZone>> CurrentZones;

	/** Sıkışınca gelen dalga. Suyu yükseltir, salı o kaldırır. */
	TWeakObjectPtr<ARescueWave> RescueWave;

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
