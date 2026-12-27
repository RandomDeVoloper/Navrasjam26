#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FishSchool.generated.h"

class AOceanDriftPlank;
class USoundAttenuation;
class USoundBase;
class UStaticMeshComponent;
class UWaterBodyComponent;

/**
 * Salın çevresinde yüzen balıklar. Haritaya konmaz, harpun oyun başlarken oluşturur.
 *
 * Balıklar su yüzeyinin hemen altında, sırt yüzgeçleri görünecek kadar yakın yüzer ve arada bir sıçrar. Sal ilerledikçe
 * geride kalanlar öne taşınır, böylece bütün yol boyunca aynı birkaç balık yeter.
 */
UCLASS(NotPlaceable, Transient)
class NAVRASJAM_API AFishSchool : public AActor
{
	GENERATED_BODY()

public:
	AFishSchool();

	virtual void Tick(float DeltaSeconds) override;

	/** From'dan To'ya giden doğruya Radius'tan yakın ilk balık, yoksa INDEX_NONE. */
	int32 FindOnLine(const FVector& From, const FVector& To, double Radius) const;

	/** Location'a en yakın yüzen balık, yoksa INDEX_NONE. */
	int32 FindNearest(const FVector& Location) const;

	bool IsLoose(int32 Index) const { return Index >= 0 && Index < NumFish && (Fish[Index].State == EState::Swimming || Fish[Index].State == EState::Jumping); }
	FVector GetFishLocation(int32 Index) const { return Fish[Index].Location; }

	/** Harpun balığa saplandı: bundan sonra yerini Carry verir. */
	void Hook(int32 Index);
	void Carry(int32 Index, const FTransform& Pose);

	/** Balık Ground'un üstüne düşer, biraz çırpınır; sonra denizde yeni bir balık olur. */
	void Drop(int32 Index, USceneComponent* Ground, const FVector& Location);

	/** Suda kabaran köpük halkası ve şıpırtı. */
	void Splash(const FVector& Location, float Size);

protected:
	virtual void BeginPlay() override;

private:
	static constexpr int32 NumFish = 12;
	static constexpr int32 NumRings = 6;

	enum class EState : uint8 { Hidden, Swimming, Jumping, Hooked, Flopping };

	struct FFish
	{
		EState State = EState::Hidden;
		FVector Location = FVector::ZeroVector;

		/** Yüzdüğü yön ve dönmek istediği yön (derece). */
		double Yaw = 0.0;
		double WantedYaw = 0.0;
		double Pitch = 0.0;
		double Phase = 0.0;
		double VerticalSpeed = 0.0;

		/** Bir sonraki sıçramaya ve bir sonraki etrafa bakışa kalan süre (sn). */
		float JumpTimer = 0.f;
		float LookTimer = 0.f;

		/** Bu hâlde geçen süre (sn). */
		float Age = 0.f;
	};

	struct FRing
	{
		FVector Location = FVector::ZeroVector;
		float Age = 100.f;
		float Size = 1.f;
	};

	/** Balığı salın çevresinde açık suya koyar; yer bulamazsa false döner. */
	bool PlaceNear(FFish& One) const;

	/** Bu noktada su açık ve yeterince derin mi? */
	bool IsOpenWater(const FVector& Location) const;

	void Swim(FFish& One, float DeltaSeconds);

	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Bodies;

	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Foams;

	UPROPERTY()
	TObjectPtr<USoundBase> SplashSound;

	UPROPERTY()
	TObjectPtr<USoundAttenuation> SoundRange;

	FFish Fish[NumFish];
	FRing Rings[NumRings];
	int32 NextRing = 0;

	TWeakObjectPtr<AOceanDriftPlank> Raft;
	TWeakObjectPtr<const UWaterBodyComponent> Water;
};
