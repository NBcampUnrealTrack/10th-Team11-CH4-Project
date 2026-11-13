#include "UI/TGMainMenuGameMode.h"
#include "UI/TGMainMenuWidget.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "GameFramework/PlayerController.h"

ATGMainMenuHUD::ATGMainMenuHUD()
{
	MenuWidgetClass = UTGMainMenuWidget::StaticClass();
}

void ATGMainMenuHUD::BeginPlay()
{
	Super::BeginPlay();
	APlayerController* PlayerController = GetOwningPlayerController();
	if (!PlayerController || !MenuWidgetClass)
	{
		return;
	}
	MenuWidget = CreateWidget<UTGMainMenuWidget>(PlayerController, MenuWidgetClass);
	if (!MenuWidget)
	{
		return;
	}
	MenuWidget->AddToViewport();
	UWidgetBlueprintLibrary::SetInputMode_UIOnlyEx(PlayerController, MenuWidget, EMouseLockMode::DoNotLock);
	PlayerController->SetShowMouseCursor(true);
}

ATGMainMenuGameMode::ATGMainMenuGameMode()
{
	DefaultPawnClass = nullptr;
	HUDClass = ATGMainMenuHUD::StaticClass();
}
