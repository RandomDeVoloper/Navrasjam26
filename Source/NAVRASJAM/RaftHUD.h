#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "RaftHUD.generated.h"

class URaftHudRoot;

/**
 * Ekran arayüzünün tek sahibi. Çizimi UMG yapar (RaftHudWidgets.*): modül kartları, pusula ve akıntı, hedef,
 * ekipman paneli, etkileşim ipucu, bildirimler ve görev işaretleri. Aynı bilgiyi Canvas ile ikinci kez çizmez.
 * PawnClientRestart yeni bir HUD aktörü kurar; eski HUD yok olurken widget'ı da kaldırır, böylece çoğalmaz.
 */
UCLASS()
class NAVRASJAM_API ARaftHUD : public AHUD
{
	GENERATED_BODY()

public:
	ARaftHUD();

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	UPROPERTY(Transient)
	TObjectPtr<URaftHudRoot> Root;
};
