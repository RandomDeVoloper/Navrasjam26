#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RaftModules.generated.h"

class UStaticMeshComponent;

/**
 * Sala takılan modüllerin ortak tabanı.
 *
 * Orijin, bağlantı yuvasının üst yüzünün ortasıdır; +X salın önü. Hareketli her parça ayrı mesh'tir
 * ve kendi mili etrafında döner. Sınıflar yalnızca görünümü sürer, oynanış değerleri dışarıdan verilir.
 */
UCLASS(Abstract)
class NAVRASJAM_API ARaftModule : public AActor
{
	GENERATED_BODY()

public:
	ARaftModule();

	virtual void OnConstruction(const FTransform& Transform) override;

protected:
	/** Parçaları güncel değerlere göre yerleştirir. */
	virtual void UpdateParts() {}

	/** Yapıcıda mesh parçası ekler. bSolid: oyuncuya çarpar. */
	UStaticMeshComponent* AddPart(const TCHAR* MeshName, const FVector& Location, bool bSolid, USceneComponent* Parent = nullptr);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Modül")
	TObjectPtr<USceneComponent> ModuleRoot;
};

/** Dıştan takma motor: bağlantı aparatı, dönen gövde, pervane. */
UCLASS()
class NAVRASJAM_API ARaftMotor : public ARaftModule
{
	GENERATED_BODY()

public:
	ARaftMotor();

	virtual void Tick(float DeltaSeconds) override;

	/** Gaz: -1 tam geri, 1 tam ileri. Pervane bu oranda döner. */
	UFUNCTION(BlueprintCallable, Category = "Modül")
	void SetThrottle(float NewThrottle);

	/** Gövdenin sağa sola dönüşü (derece). */
	UFUNCTION(BlueprintCallable, Category = "Modül")
	void SetSteerAngle(float NewAngle);

protected:
	virtual void BeginPlay() override;
	virtual void UpdateParts() override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Modül")
	TObjectPtr<UStaticMeshComponent> Mount;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Modül")
	TObjectPtr<UStaticMeshComponent> Body;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Modül")
	TObjectPtr<UStaticMeshComponent> Propeller;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Modül", meta = (ClampMin = "-1", ClampMax = "1"))
	float Throttle = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Modül", meta = (ClampMin = "-35", ClampMax = "35"))
	float SteerAngle = 0.f;

	/** Tam gazda pervane hızı (devir/dakika). */
	UPROPERTY(EditAnywhere, Category = "Modül", meta = (ClampMin = "0"))
	float MaxPropellerRPM = 900.f;
};

/** Dümen: simit, itme çubuğu ve kıçtaki yön kanadı birlikte hareket eder. */
UCLASS()
class NAVRASJAM_API ARaftRudder : public ARaftModule
{
	GENERATED_BODY()

public:
	ARaftRudder();

	/** Kanadın açısı (derece). Simit ve çubuk buna uyar. */
	UFUNCTION(BlueprintCallable, Category = "Modül")
	void SetSteerAngle(float NewAngle);

protected:
	virtual void UpdateParts() override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Modül")
	TObjectPtr<UStaticMeshComponent> Base;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Modül")
	TObjectPtr<UStaticMeshComponent> Wheel;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Modül")
	TObjectPtr<UStaticMeshComponent> Link;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Modül")
	TObjectPtr<UStaticMeshComponent> Blade;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Modül", meta = (ClampMin = "-35", ClampMax = "35"))
	float SteerAngle = 0.f;

	/** Kanat 1 derece dönerken simit kaç derece döner. */
	UPROPERTY(EditAnywhere, Category = "Modül", meta = (ClampMin = "0"))
	float WheelRatio = 8.f;
};

/** Fren: kademeli kol. */
UCLASS()
class NAVRASJAM_API ARaftBrake : public ARaftModule
{
	GENERATED_BODY()

public:
	ARaftBrake();

	/** 0 = serbest (kol öne yatık), 1 = tam fren (kol geride). */
	UFUNCTION(BlueprintCallable, Category = "Modül")
	void SetBrake(float NewBrake);

protected:
	virtual void UpdateParts() override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Modül")
	TObjectPtr<UStaticMeshComponent> Base;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Modül")
	TObjectPtr<UStaticMeshComponent> Lever;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Modül", meta = (ClampMin = "0", ClampMax = "1"))
	float Brake = 0.f;

	/** Kolun dikten öne ve geriye en çok yatışı (derece). */
	UPROPERTY(EditAnywhere, Category = "Modül", meta = (ClampMin = "0", ClampMax = "45"))
	float LeverRange = 32.f;
};

/** Batarya: beşik salda kalır, üstündeki ünite taşınabilir. */
UCLASS()
class NAVRASJAM_API ARaftBattery : public ARaftModule
{
	GENERATED_BODY()

public:
	ARaftBattery();

	/** Doluluk 0..1. Göstergenin 8 ışığı buna göre yanar, azaldıkça yeşilden kırmızıya döner. */
	UFUNCTION(BlueprintCallable, Category = "Modül")
	void SetCharge(float NewCharge);

protected:
	virtual void BeginPlay() override;
	virtual void UpdateParts() override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Modül")
	TObjectPtr<UStaticMeshComponent> Cradle;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Modül")
	TObjectPtr<UStaticMeshComponent> Pack;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Modül", meta = (ClampMin = "0", ClampMax = "1"))
	float Charge = 0.75f;
};

/**
 * Standart bağlantı yuvası. Üstüne bir modül bağlıysa kıskaçları kapanır ve ışığı yeşile döner;
 * boşken kıskaçlar açık, ışık turuncu yanıp söner.
 */
UCLASS()
class NAVRASJAM_API ARaftSocket : public AActor
{
	GENERATED_BODY()

public:
	ARaftSocket();

	virtual void Tick(float DeltaSeconds) override;

	/** Editörde de çalışsın ki modül takılıp sökülünce durum hemen görünsün. */
	virtual bool ShouldTickIfViewportsOnly() const override { return true; }

	/** Yuvadaki modül, boşsa null. */
	UFUNCTION(BlueprintPure, Category = "Yuva")
	ARaftModule* GetModule() const;

	/** Modülü yuvaya oturtur. Yuva doluysa false döner. */
	UFUNCTION(BlueprintCallable, Category = "Yuva")
	bool InstallModule(ARaftModule* Module);

	/** Modülü yuvadan ayırır ve döndürür; modül olduğu yerde kalır. */
	UFUNCTION(BlueprintCallable, Category = "Yuva")
	ARaftModule* RemoveModule();

	/** Yuvanın yüksekliği: modülün orijini güverteden bu kadar yukarıdadır (cm). */
	static constexpr double Height = 9.0;

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Yuva")
	TObjectPtr<UStaticMeshComponent> Base;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Yuva")
	TArray<TObjectPtr<UStaticMeshComponent>> Clamps;

	/** Kıskaçların açılıp kapanma süresi (sn). */
	UPROPERTY(EditAnywhere, Category = "Yuva", meta = (ClampMin = "0.01"))
	float ClampTime = 0.35f;

private:
	/** 0 = kıskaçlar açık, 1 = kilitli. */
	float Locked = -1.f;
};
