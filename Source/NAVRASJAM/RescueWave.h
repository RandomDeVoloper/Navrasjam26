#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RescueWave.generated.h"

class AOceanDriftPlank;
class ARaftCharacter;
class UInstancedStaticMeshComponent;
class UStaticMeshComponent;
class UWaterBodyComponent;

/**
 * Sıkışan salı kurtaran dalga. Haritaya konmaz, sal oyun başlarken oluşturur.
 *
 * Sal bir engele dayalıyken StuckLimit saniye ilerleyemezse boş yöne doğru bir dalga gönderir. Dalga salı kaldırıp
 * iter, burnunu akıntının yönüne çevirir; oyuncu dümeni kırdıysa o yana kaydırır. Yetmezse sonraki dalga daha güçlüdür
 * ve başka bir yön dener. Kapıda, kapalı bariyerde ya da frende bilerek bekleyen sala dokunmaz.
 */
UCLASS(NotPlaceable, Transient)
class NAVRASJAM_API ARescueWave : public AActor
{
	GENERATED_BODY()

public:
	ARescueWave();

	virtual void Tick(float DeltaSeconds) override;

	void SetRaft(AOceanDriftPlank& InRaft) { Raft = &InRaft; }

	/** Dalganın bu noktada suyu ne kadar yükselttiği (cm). */
	double GetRise(const FVector& Location) const;

	/** Salın ne kadardır sıkışık olduğu (sn). */
	UFUNCTION(BlueprintPure, Category = "Dalga")
	float GetStuckTime() const { return StuckTime; }

	UFUNCTION(BlueprintPure, Category = "Dalga")
	bool IsRolling() const { return bRolling; }

	/** Aynı yerde üst üste gelen dalga sayısı. */
	UFUNCTION(BlueprintPure, Category = "Dalga")
	int32 GetAttempt() const { return Attempt; }

protected:
	virtual void BeginPlay() override;

	/** Dalganın su gövdesi. */
	UPROPERTY(VisibleAnywhere, Category = "Dalga")
	TObjectPtr<UStaticMeshComponent> Swell;

	/** Tepesindeki ve önündeki köpük. */
	UPROPERTY(VisibleAnywhere, Category = "Dalga")
	TObjectPtr<UInstancedStaticMeshComponent> Foam;

private:
	/** Bakılan yön sayısı: komşu iki yön arasından iskele direği kaçmasın. */
	static constexpr int32 NumWays = 24;

	static FVector GetWay(int32 Index);

	/** Salın her yanında ne kadar boş su olduğunu ölçer. Sal kapalı bir kapıya ya da bariyere dayalıysa bOutWaiting. */
	void LookAround(TStaticArray<double, NumWays>& OutRoom, bool& bOutTouching, bool& bOutWaiting) const;

	/** Salın bulunduğu yerdeki akıntı bölgelerinin hızı, bölge yoksa sıfır. */
	FVector GetRoute() const;

	void UpdateStuck(float DeltaSeconds);
	void Launch(const TStaticArray<double, NumWays>& Room);
	void Roll(float DeltaSeconds);
	void PushRaft(float DeltaSeconds);

	/** Dalga biter: görüntüsü kaybolur, salın çarpışması yerine gelir, sayaç yeniden başlar. */
	void Finish();
	void Draw();

	/** Dalga tepesinin çıktığı yerden ne kadar ilerlediği (cm). */
	double GetTravel() const;

	/** Dalganın o anki yüksekliği (cm): sudan yükselir, sonunda söner. */
	double GetHeight() const;

	TWeakObjectPtr<AOceanDriftPlank> Raft;
	TWeakObjectPtr<const UWaterBodyComponent> Water;

	/** Salın en son ilerlediği yer. */
	FVector Anchor = FVector::ZeroVector;
	float StuckTime = 0.f;
	float LookTimer = 0.f;

	bool bRolling = false;
	int32 Attempt = 0;
	FVector LastSpot = FVector::ZeroVector;
	TArray<FVector> Tried;

	/** Dalganın çıktığı nokta, gittiği yön ve yaşı. */
	FVector Origin = FVector::ZeroVector;
	FVector Direction = FVector::ForwardVector;
	double RouteYaw = 0.0;
	double Strength = 1.0;
	float Age = 0.f;
	float PushTime = 0.f;
	bool bHit = false;

	/** Sal kayanın içine gömülmüş, itmek yetmedi: dalga geçene kadar kayalardan geçer. */
	bool bLoose = false;
};
