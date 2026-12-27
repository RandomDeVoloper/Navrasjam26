#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "RaftModules.h"
#include "RaftAnimInstance.generated.h"

/** Modülün bu karede nerede durduğu. Karakter doldurur, animasyon modülü ve elleri buna göre yerleştirir. */
struct FRaftHandOver
{
	/** Eldeki modülün bağlandığı kemik. Derisi yoktur, yeri her karede pozla birlikte hesaplanır. */
	static const FName ModuleBone;

	/** Modülün sağ ele göre yeri. */
	FTransform InHand;

	/** Alındığı ya da konacağı yer, karakter mesh'inin uzayında. */
	FTransform Place;

	/** 1 = yerinde duruyor, 0 = ellerle birlikte gidiyor. */
	float PlaceAlpha = 0.f;

	/** Ellerin modülün gerçek yerine uzanma ağırlığı. */
	float Reach = 0.f;

	/** Eller modülü kendi dikey ekseninde bu kadar dönük sayar (radyan). */
	double Turn = 0.0;

	/** Modülün ele göre yolu oynayan hareketten mi okunsun? */
	bool bFromMotion = false;

	/** Kumandadaki sol ve sağ elin tuttuğu parça, karakter mesh'inin uzayında. */
	FRaftHandle Handles[2];

	/** Kumandayı tutma ağırlığı. */
	float HoldAlpha = 0.f;

	/** Gövdenin kumandayla birlikte sağa yatması (derece). */
	float Lean = 0.f;

	bool bActive = false;

	/** Eller harpunun ipini mi tutuyor, sol ve sağ elin yeri (karakter mesh'inin uzayında). */
	bool bRope = false;
	FVector RopeHands[2] = { FVector::ZeroVector, FVector::ZeroVector };
};

/** ABP_Mira'nın üst sınıfı. Oyun durumunu animasyon grafiğinin okuyacağı değerlere çevirir, elleri modüle oturtur. */
UCLASS()
class NAVRASJAM_API URaftAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

public:
	virtual void NativeUpdateAnimation(float DeltaSeconds) override;

protected:
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;

	/** Üst gövdedeki taşıma pozunun ağırlığı: 0 = eller boş, 1 = modül elde. */
	UPROPERTY(BlueprintReadOnly, Category = "Sal")
	float CarryAlpha = 0.f;

	/** Eldeki modülün tutuşu. Bırakınca son hâlinde kalır ki poz yumuşak sönsün. */
	UPROPERTY(BlueprintReadOnly, Category = "Sal")
	TObjectPtr<UAnimSequenceBase> CarryPose;

	/** Taşıma pozuna girme ve çıkma süresi (sn). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Sal", meta = (ClampMin = "0"))
	float CarryBlendTime = 0.2f;

private:
	/** Yürürken gövdenin adımla salınma ağırlığı. */
	float Sway = 0.f;

	/** Yan adımda bacakların gövdeye göre dönüşü (derece). */
	float LegTurn = 0.f;

	/** Ellerin ipe uzanma ağırlığı ve bırakırken son yerleri. */
	float RopeAlpha = 0.f;
	FVector RopeHands[2] = { FVector::ZeroVector, FVector::ZeroVector };
};
