#pragma once

#include "CoreMinimal.h"
#include "RaftSettings.generated.h"

/** Oyuncunun menüden değiştirdiği ayarlar. GameUserSettings.ini içinde saklanır. */
UCLASS(config = GameUserSettings)
class NAVRASJAM_API URaftSettings : public UObject
{
	GENERATED_BODY()

public:
	static URaftSettings& Get() { return *GetMutableDefault<URaftSettings>(); }

	/** Genel ses, 0..1. */
	UPROPERTY(Config)
	float Volume = 0.8f;

	/** Bakış hızının çarpanı. */
	UPROPERTY(Config)
	float LookSpeed = 1.f;

	/** Kapalıyken dümende ufuk yatmaz, kamera dönüşte savrulmaz, göstergeler dalgayla sallanmaz. */
	UPROPERTY(Config)
	bool bCameraSway = true;

	/** Görüntü kalitesi bu bilgisayar için bir kez seçildi mi? */
	UPROPERTY(Config)
	bool bQualityChosen = false;

	/** Sesi bu dünyada uygular. */
	void ApplyVolume(const UWorld& World) const;

	/** İlk açılışta bilgisayarı ölçüp kaliteyi seçer; sonrası oyuncunundur. Editörde bir şey yapmaz. */
	void ChooseQuality();
};
