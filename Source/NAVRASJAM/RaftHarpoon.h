#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RaftHarpoon.generated.h"

class AFishSchool;
class AOceanDriftPlank;
class ARaftCharacter;
class UAudioComponent;
class UCableComponent;
class USoundAttenuation;
class USoundBase;
class UStaticMeshComponent;
class UWaterBodyComponent;

/** Nişangâhın gösterdiği: harpun atılsa neye değer? */
enum class EHarpoonAim : uint8
{
	/** Harpun kullanılamıyor (kumandada, eli dolu, menüde). */
	None,
	/** Atılabilir ama menzilde bir şey yok. */
	Nothing,
	/** Tutunacak kaya, iskele, direk. */
	Anchor,
	Fish
};

/**
 * Oyuncunun ipli harpunu. Haritaya konmaz, karakter oyun başlarken oluşturur; boşken sırtında durur.
 *
 * Çekme (sağ tık, basılı tutulur): harpun kayaya saplanır, tuş basılı kaldıkça ip çeker. Oyuncu saldaysa salı çeker, ama
 * zayıfça: motorun ve frenin yerini tutmaz, akıntıyı yenemez. Oyuncu salda değilse kendisi çekilir.
 * Yakalama (sol tık): harpun balığa atılır, saplanırsa balığı getirir.
 */
UCLASS(NotPlaceable, Transient)
class NAVRASJAM_API ARaftHarpoon : public AActor
{
	GENERATED_BODY()

public:
	ARaftHarpoon();

	virtual void Tick(float DeltaSeconds) override;

	void SetHolder(ARaftCharacter& InHolder);

	/** Harpunu bakılan yere atar. bPull: tutunup çekmek için, yoksa balık için. */
	void Throw(bool bPull);

	/** Çekme tuşu bırakıldı: ip çözülür, harpun geri gelir. */
	void LetGo();

	/** Harpunu hemen sırta geri koyar (oyuncu sala ışınlanınca). */
	void PutAway();

	/** Harpun elden çıktı mı? Bu sırada eller ipi tutar. */
	bool IsRoping() const { return State != EState::Ready; }

	/** Saplandığı yerden çekiyor mu? */
	bool IsPulling() const { return State == EState::Hooked; }

	/** Oyuncunun kendisini mi çekiyor? */
	bool IsPullingPlayer() const { return bPullingPlayer; }

	/** İpin gittiği yer. */
	FVector GetRopeEnd() const;

	/** İki elin ipi tuttuğu yerler, dünya uzayında; çekerken eller sırayla uzanır. */
	void GetHands(FVector& OutLeft, FVector& OutRight) const;

	EHarpoonAim GetAim() const { return Aim; }

	/** Tutulan balık sayısı. */
	UFUNCTION(BlueprintPure, Category = "Harpun")
	int32 GetCatch() const { return Catch; }

	/** İki kullanım da bir kez başarıldı mı: ipuçları ondan sonra görünmez. */
	bool HasPulled() const { return bHasPulled; }
	bool HasCaught() const { return Catch > 0; }

	AFishSchool* GetSchool() const { return School; }

	/** İpin en uzun hâli (cm). */
	static constexpr double Range = 2500.0;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Salı çekerken verdiği ivme (cm/sn²). Suyun direnci yüzünden sal suya göre en çok bunun iki katı hıza (cm/sn) çıkar. */
	UPROPERTY(EditAnywhere, Category = "Harpun")
	float RaftPull = 60.f;

	/** Oyuncuyu çekme hızı (cm/sn). */
	UPROPERTY(EditAnywhere, Category = "Harpun")
	float PlayerPull = 850.f;

	UPROPERTY(VisibleAnywhere, Category = "Harpun")
	TObjectPtr<UStaticMeshComponent> Spear;

	UPROPERTY(VisibleAnywhere, Category = "Harpun")
	TObjectPtr<UCableComponent> Rope;

	UPROPERTY(VisibleAnywhere, Category = "Harpun")
	TObjectPtr<UAudioComponent> RopeSound;

private:
	enum class EState : uint8 { Ready, Flying, Hooked, Returning };

	/** Kameranın baktığı yerdeki hedefi bulur: ilk katı yüzey, ondan önce balık varsa o. */
	void UpdateAim();

	void Fly(float DeltaSeconds);
	void Pull(float DeltaSeconds);
	void Return(float DeltaSeconds);
	void Hang();
	void DrawRope(float DeltaSeconds);

	void GoBack();
	void StopPullingPlayer(const FVector& Velocity);

	/** Işınların oyuncuyu, saldayken de salı görmemesi için. */
	FCollisionQueryParams GetIgnored() const;
	bool IsOnRaft() const;
	FVector GetChest() const;

	UPROPERTY(Transient)
	TObjectPtr<ARaftCharacter> Holder;

	UPROPERTY(Transient)
	TObjectPtr<AFishSchool> School;

	UPROPERTY()
	TObjectPtr<USoundBase> ThrowSound;

	UPROPERTY()
	TObjectPtr<USoundBase> StickSound;

	UPROPERTY()
	TObjectPtr<USoundAttenuation> SoundRange;

	TWeakObjectPtr<const UWaterBodyComponent> Water;

	EState State = EState::Ready;
	EHarpoonAim Aim = EHarpoonAim::None;
	FVector AimPoint = FVector::ZeroVector;
	int32 AimFish = INDEX_NONE;

	bool bPullThrow = false;
	bool bWantsPull = false;
	bool bPullingPlayer = false;
	bool bWet = false;
	bool bHasPulled = false;

	FVector Direction = FVector::ForwardVector;
	double Flown = 0.0;

	/** Saplandığı parça ve onun uzayındaki yeri: yüzen iskeleyle birlikte oynar. */
	TWeakObjectPtr<USceneComponent> Anchor;
	FTransform AnchorPose;
	float HookedTime = 0.f;
	float BlockedTime = 0.f;

	/** Atılan ya da getirilen balık. */
	int32 Prey = INDEX_NONE;
	bool bPreyOnSpear = false;
	int32 Catch = 0;

	/** Ellerin ip üstündeki yürüyüşü. */
	float HandPhase = 0.f;
};
