#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "RaftHUD.generated.h"

class AOceanDriftPlank;
class ARaftCharacter;
class ARaftRudder;
class ARaftModule;

/** Ekran yazıları: modüllerin durumu, basılabilecek tuşlar ve bataryanın beslediği akıntı göstergesi. */
UCLASS()
class NAVRASJAM_API ARaftHUD : public AHUD
{
	GENERATED_BODY()

public:
	ARaftHUD();

	virtual void DrawHUD() override;

private:
	void DrawModules(const ARaftCharacter& Player, const AOceanDriftPlank& Raft);
	void DrawCurrent(const AOceanDriftPlank& Raft);

	/** Dümenin ortadan ne kadar çevrildiğini gösteren çubuk. */
	void DrawRudder(const ARaftRudder& Rudder);

	/** X ve Y ekranın oranı (0..1), FontSize 1080p'ye göre. */
	void DrawLabel(const FString& Text, float X, float Y, int32 FontSize, const FLinearColor& Color, bool bCentered);

	UPROPERTY()
	TObjectPtr<UFont> LabelFont;
};
