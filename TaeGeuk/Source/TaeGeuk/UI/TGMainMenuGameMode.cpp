#include "UI/TGMainMenuGameMode.h"
#include "UI/TGMainMenuWidget.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "GameFramework/PlayerController.h"
#include "UObject/ConstructorHelpers.h"

ATGMainMenuHUD::ATGMainMenuHUD()
{
	MenuWidgetClass = UTGMainMenuWidget::StaticClass();
	// 11/17: 제목 배치 · 연출 값을 가진 위젯 블루프린트(WBP_TGMainMenu). 화면은 C++이 그 값으로 만듦
	static ConstructorHelpers::FClassFinder<UTGMainMenuWidget> MenuFinder(TEXT("/Game/Taegeuk/UI/Widgets/WBP_TGMainMenu.WBP_TGMainMenu_C"));
	if (MenuFinder.Succeeded())
	{
		MenuWidgetClass = MenuFinder.Class;
	}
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
