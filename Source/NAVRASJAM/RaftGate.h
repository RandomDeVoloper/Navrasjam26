#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RaftGate.generated.h"

class AOceanDriftPlank;
class ARaftCharacter;
class ARaftSocket;
class UStaticMeshComponent;

/** Kapının kayıt noktasında saklanan durumu. */
struct FRaftGateState
{
	/** 0 = kapalı, 1 = tamamen açık. */
	float Openness = 0.f;

	/** Sal kapıdan geçmek üzere bırakıldı. */
	bool bReleased = false;

	/** Sal bitişe ulaştı, bölüm tamam. */
	bool bDone = false;
};

/** Oyuncunun kapıyla ilgili aşaması. Hedef yazısı ve ekrandaki yönlendirme aynı sıralamayı kullanır. */
enum class ERaftGatePhase : uint8
{
	Approach,	// Salı kapının önündeki iskeleye yanaştır.
	Give,		// Salı cepte ya da elinde kabul edilen modül var: modülü yuvaya ver.
	Opening,	// Modül verildi, kapı açılıyor.
	Route,		// Sal serbest, akıntı götürüyor.
	Done,		// Bölüm bitti.
};

/**
 * Su kapısı. Yuvasına doğru modül verilince iki kanadı yanlara açılır.
 * Kapalıyken önündeki cepte salı hafifçe tutar; kapı açılıp oyuncu sala dönünce bırakır.
 * Sal bitişe ulaşınca verilen modül sala geri döner.
 */
UCLASS()
class NAVRASJAM_API ARaftGate : public AActor
{
	GENERATED_BODY()

public:
	ARaftGate();

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void Tick(float DeltaSeconds) override;

	/** 0 = kapalı, 1 = tamamen açık. */
	UFUNCTION(BlueprintPure, Category = "Kapı")
	float GetOpenness() const { return State.Openness; }

	/** Oyuncunun şu an uğraştığı kapı. Yeni biten bölüm, bitiş yazısı okunsun diye birkaç saniye daha döner. */
	static const ARaftGate* FindActive(const UWorld& World);

	/** Sal şu an bu kapının önündeki cepte mi tutuluyor? */
	bool IsMoored() const { return bMoored; }

	const FRaftGateState& GetState() const { return State; }
	void SetState(const FRaftGateState& NewState);

	/** Oyuncuya gösterilecek küçük hedef yazısı. */
	FString GetObjective(const ARaftCharacter& Player) const;

	/** GetObjective'in baktığı aşama. */
	ERaftGatePhase GetPhase(const ARaftCharacter& Player) const;

	/** Kapıyı açan yuva, ayarlanmamışsa null. */
	const ARaftSocket* GetSocket() const { return Socket.Get(); }

protected:
	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Kapı")
	TObjectPtr<UStaticMeshComponent> LeftLeaf;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Kapı")
	TObjectPtr<UStaticMeshComponent> RightLeaf;

	/** Tek kanadın boyutu (cm): kalınlık, genişlik, yükseklik. */
	UPROPERTY(EditAnywhere, Category = "Kapı")
	FVector LeafSize = FVector(80.0, 900.0, 700.0);

	/** Kapıyı açan yuva. Modülü kilitlemeli (bLocksModule) ve modül türü seçilmiş olmalı. */
	UPROPERTY(EditAnywhere, Category = "Kapı")
	TObjectPtr<ARaftSocket> Socket;

	/** Açılma süresi (sn). */
	UPROPERTY(EditAnywhere, Category = "Kapı", meta = (ClampMin = "0.1"))
	float OpenTime = 6.f;

	/** Salın tutulduğu yer, kapıya göre (cm). */
	UPROPERTY(EditAnywhere, Category = "Kapı")
	FVector Berth = FVector(-1000.0, 0.0, 0.0);

	/** Sal bu kadar yaklaşınca tutulur (cm). */
	UPROPERTY(EditAnywhere, Category = "Kapı", meta = (ClampMin = "0"))
	float BerthRadius = 2200.f;

	/**
	 * En çok tutma ivmesi (cm/sn²). Kapı açılınca cepte başlayan akıntının çekişinden (akıntı hızının yaklaşık yarısı)
	 * büyük olmalı, yoksa sal oyuncuyu iskelede bırakıp gider. Motorun tam gazı bunun birkaç katıdır, yani sal istenirse çıkabilir.
	 */
	UPROPERTY(EditAnywhere, Category = "Kapı", meta = (ClampMin = "0"))
	float HoldStrength = 120.f;

	/** Önceki bölümün kapısı. O bölüm bitmeden bu kapı devreye girmez. */
	UPROPERTY(EditAnywhere, Category = "Görev")
	TObjectPtr<ARaftGate> Previous;

	/** Sal buraya varınca bölüm biter ve modül geri döner. */
	UPROPERTY(EditAnywhere, Category = "Görev")
	TObjectPtr<AActor> Goal;

	UPROPERTY(EditAnywhere, Category = "Görev", meta = (ClampMin = "0"))
	float GoalRadius = 1500.f;

	UPROPERTY(EditAnywhere, Category = "Görev")
	FString ApproachText = TEXT("Salı kapının önündeki iskeleye yanaştır");

	UPROPERTY(EditAnywhere, Category = "Görev")
	FString GiveText = TEXT("Kapının kolu eksik. Dümeni sök, iskeledeki yuvaya götür");

	UPROPERTY(EditAnywhere, Category = "Görev")
	FString OpenText = TEXT("Kapı açılıyor. Sala dön");

	UPROPERTY(EditAnywhere, Category = "Görev")
	FString RouteText = TEXT("Seni artık akıntı yönlendiriyor. Motor ve frenle zamanla, kanalın sonuna ulaş");

	UPROPERTY(EditAnywhere, Category = "Görev")
	FString DoneText = TEXT("Bölüm tamam. Dümen sala geri döndü");

private:
	void UpdateLeaves();

	/** Sırası geldi mi: önceki bölüm bitti, bu bitmedi. */
	bool IsCurrent() const { return !State.bDone && (!Previous || Previous->State.bDone); }

	/** Verilen modülü saldaki yuvasına geri takar. */
	void ReturnModule();

	/** Yakındaki salı cebe doğru çeker ve kapıya çevirir. Sal cebe oturduysa true döner. */
	bool HoldRaft(const AOceanDriftPlank& Raft) const;

	TWeakObjectPtr<AOceanDriftPlank> Raft;
	FRaftGateState State;
	bool bMoored = false;
	double DoneTime = -100.0;
};
