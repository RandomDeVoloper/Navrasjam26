#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RaftModules.generated.h"

class AOceanDriftPlank;
class ARaftCharacter;
class UAnimSequence;
class UAudioComponent;
class UPointLightComponent;
class USoundAttenuation;
class USoundBase;
class UStaticMeshComponent;

/** Modülü bir yerden alma ve oraya geri koyma hareketleri. Modülün izlediği yol ik_hand_gun kemiğindedir. */
USTRUCT(BlueprintType)
struct FRaftLift
{
	GENERATED_BODY()

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Tutuş")
	TObjectPtr<UAnimSequence> Take;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Tutuş")
	TObjectPtr<UAnimSequence> Put;

	/** Take içinde ellerin modülü kavradığı an (sn). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Tutuş")
	float GrabTime = 0.4f;

	/** Put içinde ellerin modülü bıraktığı an (sn). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Tutuş")
	float ReleaseTime = 0.7f;

	/** Ellerin tuttuğu yerin ortası, modülün kendi uzayında. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Tutuş")
	FVector GripPoint = FVector::ZeroVector;

	/**
	 * Modül kendi dikey ekseninde kaç derece dönük olunca da aynı tutulur (0 = hareketteki gibi).
	 * Oyuncu en yakın uygun yana geçer. Boşsa her yandan tutulur.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Tutuş")
	TArray<float> Turns;
};

/** Oyuncunun bir modülü nasıl alıp taşıdığı. Her modülün şekli farklı olduğu için her birinin ayrı. */
USTRUCT(BlueprintType)
struct FRaftGrip
{
	GENERATED_BODY()

	/** Eldeyken üst gövdenin duruşu, döngü. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Tutuş")
	TObjectPtr<UAnimSequence> Hold;

	/** Modülün sağ el kemiğine göre yeri. Hold ile birlikte hesaplandı, biri değişirse öbürü de değişmeli. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Tutuş")
	FTransform InHand;

	/** Birinci şahısta modülün ek kayması (ileri, sağ, yukarı; cm): büyük modül ufku kapatmasın. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Tutuş")
	FVector ViewShift = FVector::ZeroVector;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Tutuş")
	FRaftLift Ground;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Tutuş")
	FRaftLift Socket;

	/** Yerinden oynatmadan kullanma: Take kolu kendine çeker, Put iter. GrabTime elin kolu tuttuğu an. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Tutuş")
	FRaftLift Use;

	/** Başındayken dönen duruş. Ellerin yeri modüle göre ik_hand_l ve ik_hand_r kemiklerindedir. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Tutuş")
	TObjectPtr<UAnimSequence> Operate;
};

/** Kumandadaki bir elin tuttuğu parça. */
struct FRaftHandle
{
	/** Modülün, tutulan parça kadar dönmüş hâli, dünya uzayında. El Operate hareketindeki yerini buna göre korur. */
	FTransform Place;

	/** 1 = parmaklar açık, el kulptan kulpa geçiyor. */
	float Open = 0.f;

	/** El bu modülü tutuyor mu? */
	bool bHeld = false;
};

/**
 * Sala takılan modüllerin ortak tabanı.
 *
 * Orijin, bağlantı yuvasının üst yüzünün ortasıdır; +X salın önü. Hareketli her parça ayrı mesh'tir
 * ve kendi mili etrafında döner. Modül sala bağlı olduğu sürece işini DriveRaft içinde yapar.
 */
UCLASS(Abstract)
class NAVRASJAM_API ARaftModule : public AActor
{
	GENERATED_BODY()

public:
	ARaftModule();

	virtual void OnConstruction(const FTransform& Transform) override;

	/** Bağlı olduğu sal her karede çağırır. Modül kuvvetini burada uygular. */
	virtual void DriveRaft(AOceanDriftPlank& Raft, float DeltaSeconds) {}

	/** Yuvadan söküldü. Çalışan ne varsa o anda durur. */
	virtual void OnRemoved() {}

	/** Ekranda görünen adı. */
	virtual FString GetModuleName() const { return FString(); }

	/** Oyuncu yanındayken yapabileceği iş ("Freni çek"). Boşsa modül kullanılmaz, yalnızca sökülür. */
	virtual FString GetPrompt() const { return FString(); }

	/** Oyuncu etkileşim tuşuna bastı. */
	virtual void Interact(ARaftCharacter& Player) {}

	/** Modülü kullanan oyuncunun ayak bastığı yer, dünya konumu. */
	virtual FVector GetOperatorSpot() const { return GetActorLocation(); }

	/** Modülü kullanan oyuncunun bakacağı yön, modüle göre (derece). */
	virtual double GetOperatorYaw() const { return 0.0; }

	/** Kumandadaki elin tuttuğu parça. */
	virtual FRaftHandle GetHandle(bool bLeft) const { return FRaftHandle(); }

	/** Oyuncu kumandadayken her karede: ellerin parçadaki yerini günceller. */
	virtual void UpdateHands(float DeltaSeconds) {}

	/** Sökülünce kaybolan yetenek ("yön kontrolü"). Modülü vermeden önce oyuncuya gösterilir. */
	virtual FString GetAbilityName() const { return FString(); }

	/** Verildiği mekanizmayı çalıştırırken görünen hareketi. Alpha 0..1, mekanizma çalıştıkça her karede çağrılır. */
	virtual void Operate(float Alpha, float DeltaSeconds) {}

	/** Bir mekanizmaya verildi mi? Verilen modülü oyuncu geri sökemez. */
	UFUNCTION(BlueprintPure, Category = "Modül")
	bool IsGiven() const;

	/** Bir yuvaya takılı mı? */
	UFUNCTION(BlueprintPure, Category = "Modül")
	bool IsInstalled() const;

	/** Uzaklık ölçülen nokta: takılıysa yuvası, değilse gövdesinin ortası. */
	FVector GetReachPoint() const;

	/** Yere bırakılınca modülün hangi ekseni yukarı bakar. Büyük modüller yan yatar. */
	virtual FVector GetRestUp() const { return FVector::UpVector; }

	const FRaftGrip& GetGrip() const { return Grip; }

	/** Salda en son takıldığı yuva ve seçilen yön (sal uzayında; AOceanDriftPlank::GetMountSides). Kapıdan dönünce aynı yere takılır. */
	const ARaftSocket* GetHome() const { return Home.Get(); }
	const FVector& GetToward() const { return Toward; }
	void SetHome(const ARaftSocket* Socket, const FVector& NewToward) { Home = Socket; Toward = NewToward; }

protected:
	/** Parçaları güncel değerlere göre yerleştirir. */
	virtual void UpdateParts() {}

	/** Yapıcıda mesh parçası ekler. bSolid: oyuncuya çarpar. */
	UStaticMeshComponent* AddPart(const TCHAR* MeshName, const FVector& Location, bool bSolid, USceneComponent* Parent = nullptr);

	/** Yapıcıda görünmez bir engel kutusu ekler. */
	void AddBlocker(const TCHAR* Name, const FVector& Location, const FVector& HalfSize);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Modül")
	TObjectPtr<USceneComponent> ModuleRoot;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Modül")
	FRaftGrip Grip;

private:
	TWeakObjectPtr<const ARaftSocket> Home;
	FVector Toward = FVector::BackwardVector;
};

/** Dıştan takma motor: bağlantı aparatı, dönen gövde, pervane. Kendi gücüyle çalışır, bataryaya bağlı değildir. */
UCLASS()
class NAVRASJAM_API ARaftMotor : public ARaftModule
{
	GENERATED_BODY()

public:
	ARaftMotor();

	virtual void DriveRaft(AOceanDriftPlank& Raft, float DeltaSeconds) override;
	virtual void OnRemoved() override;
	virtual FString GetModuleName() const override { return TEXT("Motor"); }
	virtual FString GetAbilityName() const override { return TEXT("itki"); }
	virtual void Operate(float Alpha, float DeltaSeconds) override;
	virtual FString GetPrompt() const override { return TEXT("Gaz kolunu tut"); }
	virtual void Interact(ARaftCharacter& Player) override;
	virtual FVector GetOperatorSpot() const override;
	virtual double GetOperatorYaw() const override { return -45.0; }
	virtual FRaftHandle GetHandle(bool bLeft) const override;
	virtual FVector GetRestUp() const override { return FVector::RightVector; }

	/** Gaz: -1 tam geri, 1 tam ileri. */
	UFUNCTION(BlueprintCallable, Category = "Modül")
	void SetThrottle(float NewThrottle);

	UFUNCTION(BlueprintPure, Category = "Modül")
	float GetThrottle() const { return Throttle; }

	/** Gövdenin dönüşü (derece). Artı değer ileri giderken salı sağa döndürür. */
	UFUNCTION(BlueprintCallable, Category = "Modül")
	void SetSteerAngle(float NewAngle);

protected:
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

	/** Tam gazda salın suda ulaştığı hız (cm/sn). */
	UPROPERTY(EditAnywhere, Category = "Modül", meta = (ClampMin = "0"))
	float MaxSpeed = 900.f;

	/** Geri giderken motorun gücü, ileri gücünün oranı. */
	UPROPERTY(EditAnywhere, Category = "Modül", meta = (ClampMin = "0", ClampMax = "1"))
	float ReversePower = 0.6f;

	/** Pervanenin durağandan tam hıza çıkma süresi (sn). */
	UPROPERTY(EditAnywhere, Category = "Modül", meta = (ClampMin = "0.01"))
	float SpinUpTime = 1.2f;

	/** Tam gazda motorun ses düzeyi. */
	UPROPERTY(EditAnywhere, Category = "Modül", meta = (ClampMin = "0", ClampMax = "2"))
	float EngineVolume = 0.7f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Modül")
	TObjectPtr<UAudioComponent> EngineSound;

private:
	/** Pervaneyi döndürür. Power -1..1. */
	void TurnPropeller(float Power, float DeltaSeconds);

	/** Motorun sesi gücüyle yükselir ve incelir; güç kesilince söner. */
	void UpdateSound(float Power, float DeltaSeconds);

	float Loudness = 0.f;

	/** Pervanenin gerçek dönüşü, -1..1. Gazı geriden izler. */
	float Spin = 0.f;
};

/** Dümen dolabı ve simidi. Salın kıçındaki kanadı çevirir. Su akmıyorsa döndürmez. */
UCLASS()
class NAVRASJAM_API ARaftRudder : public ARaftModule
{
	GENERATED_BODY()

public:
	ARaftRudder();

	virtual void DriveRaft(AOceanDriftPlank& Raft, float DeltaSeconds) override;
	virtual void OnRemoved() override { SetSteerAngle(0.f); }
	virtual FString GetModuleName() const override { return TEXT("Dümen"); }
	virtual FString GetAbilityName() const override { return TEXT("yön kontrolü"); }
	virtual void Operate(float Alpha, float DeltaSeconds) override { SetSteerAngle(Alpha * MaxSteerAngle); }
	virtual FString GetPrompt() const override { return TEXT("Dümene geç"); }
	virtual void Interact(ARaftCharacter& Player) override;
	virtual FVector GetOperatorSpot() const override;
	virtual FRaftHandle GetHandle(bool bLeft) const override;
	virtual void UpdateHands(float DeltaSeconds) override;
	virtual FVector GetRestUp() const override { return FVector::LeftVector; }

	/** Dümen açısı (derece). Artı değer ileri giderken salı sağa döndürür; simit ve salın kıçındaki kanat buna uyar. */
	UFUNCTION(BlueprintCallable, Category = "Modül")
	void SetSteerAngle(float NewAngle);

	UFUNCTION(BlueprintPure, Category = "Modül")
	float GetSteerAngle() const { return SteerAngle; }

	/** Dümenin iki yana en çok açısı (derece). */
	static constexpr float MaxSteerAngle = 35.f;

	/** Dümenin motora verdiği açı (derece). Motor da döndüğü için sal yavaşken de çevrilir. */
	float GetMotorAngle() const { return SteerAngle * MotorRatio; }

protected:
	virtual void UpdateParts() override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Modül")
	TObjectPtr<UStaticMeshComponent> Base;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Modül")
	TObjectPtr<UStaticMeshComponent> Wheel;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Modül", meta = (ClampMin = "-35", ClampMax = "35"))
	float SteerAngle = 0.f;

	/** Kanat 1 derece dönerken simit kaç derece döner. Eller kulptan kulpa yetişebilsin diye küçük. */
	UPROPERTY(EditAnywhere, Category = "Modül", meta = (ClampMin = "0"))
	float WheelRatio = 2.5f;

	/** Dümen 1 derece dönerken motor kaç derece döner. */
	UPROPERTY(EditAnywhere, Category = "Modül", meta = (ClampMin = "0", ClampMax = "1"))
	float MotorRatio = 1.f;

	/** Kanadın suyu tutma gücü (1/sn). Yükseldikçe sal daha keskin döner. */
	UPROPERTY(EditAnywhere, Category = "Modül", meta = (ClampMin = "0"))
	float BladeGrip = 0.5f;

	/** Dümen çevrilirken rastgele seçilerek çalınan ahşap gıcırtı seslerinden biri. */
	UPROPERTY(EditAnywhere, Category = "Modül")
	TArray<TObjectPtr<USoundBase>> SteerSounds;

	/** Simit bu kadar derece dönünce bir sonraki gıcırtı sesi çalar. */
	UPROPERTY(EditAnywhere, Category = "Modül", meta = (ClampMin = "1"))
	float SteerSoundInterval = 9.4f;

private:
	/** Son gıcırtı sesinden beri simidin döndüğü toplam açı (derece). */
	float WheelRotationSinceSound = 0.f;

	/** Simidi tutan el. Simit eli uzanamayacağı yere götürünce bir sonraki kulpa geçer. */
	struct FWheelHand
	{
		/** Tuttuğu kulp, ilk tuttuğundan kaç kulp ötede. */
		int32 Spoke = 0;

		/** Bıraktığı kulpun yenisine göre açısı (derece). */
		double From = 0.0;

		/** Geçişin ne kadarı bitti, 0..1. */
		float Moved = 1.f;
	};

	/** Sol ve sağ el. */
	FWheelHand Hands[2];
};

/** Su freni: kademeli kol. Çekiliyken salı akıntıya ve motora karşı tutar. */
UCLASS()
class NAVRASJAM_API ARaftBrake : public ARaftModule
{
	GENERATED_BODY()

public:
	ARaftBrake();

	virtual void DriveRaft(AOceanDriftPlank& Raft, float DeltaSeconds) override;
	virtual void OnRemoved() override { SetBrake(0.f); }
	virtual FString GetModuleName() const override { return TEXT("Fren"); }
	virtual FString GetAbilityName() const override { return TEXT("yavaşlama kontrolü"); }
	virtual FString GetPrompt() const override;
	virtual void Interact(ARaftCharacter& Player) override;

	/** Çekiliyse bırakır, serbestse çeker. */
	UFUNCTION(BlueprintCallable, Category = "Modül")
	void Toggle();

	/** Kol çekili mi, ya da oraya mı gidiyor? */
	bool IsPulled() const { return TargetBrake > 0.5f; }

	/** Kolun bir uçtan öbürüne gitme süresi (sn). */
	float GetLeverTime() const { return LeverTime; }

	/** 0 = serbest (kol öne yatık), 1 = tam fren (kol geride). */
	UFUNCTION(BlueprintCallable, Category = "Modül")
	void SetBrake(float NewBrake);

	UFUNCTION(BlueprintPure, Category = "Modül")
	float GetBrake() const { return Brake; }

protected:
	virtual void BeginPlay() override;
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

	/** Tam frende hızın ne kadar çabuk söndüğü (1/sn). 2'de sal akıntının yaklaşık beşte biri hızla sürünür: beklenebilir ama su yenilmez. */
	UPROPERTY(EditAnywhere, Category = "Modül", meta = (ClampMin = "0"))
	float BrakeStrength = 2.f;

	/** Kolun bir uçtan öbürüne gitme süresi (sn). */
	UPROPERTY(EditAnywhere, Category = "Modül", meta = (ClampMin = "0.01"))
	float LeverTime = 0.4f;

	/** Kol çekilince ve bırakılınca çalan sesler. */
	UPROPERTY(EditAnywhere, Category = "Modül")
	TObjectPtr<USoundBase> PullSound;

	UPROPERTY(EditAnywhere, Category = "Modül")
	TObjectPtr<USoundBase> ReleaseSound;

	UPROPERTY()
	TObjectPtr<USoundAttenuation> SoundRange;

	UPROPERTY(EditAnywhere, Category = "Modül", meta = (ClampMin = "0", ClampMax = "2"))
	float LeverVolume = 0.6f;

private:
	/** Kolun gittiği yer. */
	float TargetBrake = 0.f;
};

/** Batarya: salın ışığını ve ekrandaki akıntı göstergesini besler. */
UCLASS()
class NAVRASJAM_API ARaftBattery : public ARaftModule
{
	GENERATED_BODY()

public:
	ARaftBattery();

	virtual void DriveRaft(AOceanDriftPlank& Raft, float DeltaSeconds) override;
	virtual void OnRemoved() override;
	virtual FString GetModuleName() const override { return TEXT("Batarya"); }
	virtual FString GetAbilityName() const override { return TEXT("ışık ve akıntı göstergesi"); }

	/** Doluluk 0..1. Göstergenin 8 ışığı buna göre yanar, azaldıkça yeşilden kırmızıya döner. */
	UFUNCTION(BlueprintCallable, Category = "Modül")
	void SetCharge(float NewCharge);

	UFUNCTION(BlueprintPure, Category = "Modül")
	float GetCharge() const { return Charge; }

protected:
	virtual void BeginPlay() override;
	virtual void UpdateParts() override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Modül")
	TObjectPtr<UStaticMeshComponent> Cradle;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Modül")
	TObjectPtr<UStaticMeshComponent> Pack;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Modül", meta = (ClampMin = "0", ClampMax = "1"))
	float Charge = 0.75f;

	/** Salın ışığı. Yalnızca batarya sala takılıyken yanar. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Modül")
	TObjectPtr<UPointLightComponent> Light;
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

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	/** Editörde de çalışsın ki modül takılıp sökülünce durum hemen görünsün. */
	virtual bool ShouldTickIfViewportsOnly() const override { return true; }

	/** Yuvadaki modül, boşsa null. */
	UFUNCTION(BlueprintPure, Category = "Yuva")
	ARaftModule* GetModule() const;

	/** Üstünde durduğu sal; mekanizmadaki yuvada null. */
	const AOceanDriftPlank* GetRaft() const;

	/** Salda haritaya konduğu yer ve takılan modüle göre duracağı yer. */
	const FTransform& GetRest() const { return Rest; }
	const FTransform& GetPose() const { return Pose; }

	/**
	 * Modül takılmadan önce yuvayı ona göre çevirir: motorda kenara kayar. Toward sal uzayında bakılan yön.
	 * Modül birkaç saniye içinde takılmazsa yuva yerine döner.
	 */
	void Prepare(ARaftModule& Module, const FVector& Toward, bool bInstant = false);

	/** Bu modül buraya takılabilir mi? Saldaki yuvalar her modülü alır. Yuvanın boş olup olmadığına bakmaz. */
	UFUNCTION(BlueprintPure, Category = "Yuva")
	bool Accepts(const ARaftModule* Module) const;

	/** Modülü yuvaya oturtur. Yuva doluysa ya da modül uymuyorsa false döner. */
	UFUNCTION(BlueprintCallable, Category = "Yuva")
	bool InstallModule(ARaftModule* Module);

	/** Takılan modülü oyuncu geri alamaz mı? */
	UFUNCTION(BlueprintPure, Category = "Yuva")
	bool LocksModule() const { return bLocksModule; }

	/** Yuvanın kabul ettiği modül türü. Boşsa her modül olur. Saldaki yuvada yalnızca o modülün asıl yeri demektir. */
	TSubclassOf<ARaftModule> GetAcceptedModule() const { return AcceptedModule; }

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

	/** Mekanizmada: yalnızca bu tür modül takılır. Salda: bu türün asıl yeri, ama her modül takılabilir. Boşsa her modül olur. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Yuva")
	TSubclassOf<ARaftModule> AcceptedModule;

	/** Açıksa oyuncu buraya taktığı modülü geri alamaz; bölüm bitince kapı onu sala geri verir. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Yuva")
	bool bLocksModule = false;

	/** Kıskaçların açılıp kapanma süresi (sn). */
	UPROPERTY(EditAnywhere, Category = "Yuva", meta = (ClampMin = "0.01"))
	float ClampTime = 0.35f;

	/** Modül takılınca kıskaçlar kapanırken rastgele çalınan seslerden biri. */
	UPROPERTY(EditAnywhere, Category = "Yuva")
	TArray<TObjectPtr<USoundBase>> InstallSounds;

	/** Modül sökülünce kıskaçlar açılırken rastgele çalınan seslerden biri. */
	UPROPERTY(EditAnywhere, Category = "Yuva")
	TArray<TObjectPtr<USoundBase>> RemoveSounds;

private:
	/** Yuvayı bulunması gereken yere kaydırır. */
	void Slide(float DeltaSeconds);

	/** 0 = kıskaçlar açık, 1 = kilitli. */
	float Locked = -1.f;

	/** Yuvanın salda haritaya konduğu yer ve modüle göre duracağı yer. */
	FTransform Rest;
	FTransform Pose;
	TWeakObjectPtr<ARaftModule> Prepared;
	double PreparedTime = -100.0;
};
