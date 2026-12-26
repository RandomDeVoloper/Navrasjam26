#include "RaftGameMode.h"

#include "RaftCharacter.h"
#include "RaftDashHUD.h"

ARaftGameMode::ARaftGameMode()
{
	DefaultPawnClass = ARaftCharacter::StaticClass();
	HUDClass = ARaftDashHUD::StaticClass();
}
