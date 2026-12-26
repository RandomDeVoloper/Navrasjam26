#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "RaftGameMode.generated.h"

/**
 * Ana menüyü ve yeni göstergeleri getiren oyun modu.
 * Bir haritada açmak için: World Settings > GameMode Override > RaftGameMode. Haritaya başka bir şey eklemek gerekmez.
 */
UCLASS()
class NAVRASJAM_API ARaftGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ARaftGameMode();
};
