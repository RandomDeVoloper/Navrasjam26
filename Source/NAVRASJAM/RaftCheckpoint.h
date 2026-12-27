#pragma once

#include "CoreMinimal.h"
#include "RaftGate.h"
#include "Subsystems/WorldSubsystem.h"
#include "RaftCheckpoint.generated.h"

class ARaftCharacter;
class ARaftModule;

/** Kayıt noktası: salın, modüllerin ve kapıların durumunu birlikte saklar ve birlikte geri yükler. */
UCLASS()
class NAVRASJAM_API URaftCheckpoint : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	/** Oyun başında ilk kaydı alır. */
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;

	/** Şu anki durumu kayıt noktası yapar. */
	UFUNCTION(BlueprintCallable, Category = "Kayıt")
	void Capture();

	/** Son kayıt noktasına döner. Karakter güverteye konur, gaz, dümen ve fren boşa alınır. */
	UFUNCTION(BlueprintCallable, Category = "Kayıt")
	void Restore();

	/** Son kayıttan bu yana geçen süre (sn). */
	double GetAge() const;

	/** Kaç kez kayıt alındı / geri dönüldü. Ekran, değişimi izleyip eski bildirimleri temizler. */
	int32 GetCaptureCount() const { return CaptureCount; }
	int32 GetRestoreCount() const { return RestoreCount; }

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	struct FModuleState
	{
		TWeakObjectPtr<ARaftModule> Module;
		TWeakObjectPtr<AActor> Parent;
		FTransform Relative;
		FVector Toward;
	};

	ARaftCharacter* GetPlayer() const;

	TArray<FModuleState> Modules;
	TArray<TPair<TWeakObjectPtr<ARaftGate>, FRaftGateState>> Gates;
	TWeakObjectPtr<ARaftModule> Carried;
	FVector RaftLocation = FVector::ZeroVector;
	float RaftYaw = 0.f;
	double CaptureTime = 0.0;
	int32 CaptureCount = 0;
	int32 RestoreCount = 0;
};
