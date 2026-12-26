#include "RaftHUD.h"

#include "Blueprint/UserWidget.h"
#include "GameFramework/PlayerController.h"
#include "RaftHudWidgets.h"

ARaftHUD::ARaftHUD()
{
	PrimaryActorTick.bCanEverTick = false;
}

void ARaftHUD::BeginPlay()
{
	Super::BeginPlay();

	APlayerController* LocalController = GetOwningPlayerController();
	if (LocalController && LocalController->IsLocalController())
	{
		Root = CreateWidget<URaftHudRoot>(LocalController, URaftHudRoot::StaticClass());
		if (Root)
		{
			Root->AddToViewport(0);
		}
	}
}

void ARaftHUD::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (Root)
	{
		Root->RemoveFromParent();
		Root = nullptr;
	}
	Super::EndPlay(EndPlayReason);
}
