#include "TGHUD.h"
#include "TGHUDWidget.h"
#include "UObject/ConstructorHelpers.h"

ATGHUD::ATGHUD()
{
	// 기본 HUD 위젯 지정
	static ConstructorHelpers::FClassFinder<UTGHUDWidget> 
		WidgetFinder(TEXT("/Game/Taegeuk/UI/Widgets/WBP_TGHUD.WBP_TGHUD_C"));
	HUDWidgetClass = WidgetFinder.Class;
}

UTGHUDWidget* ATGHUD::GetHUDWidget() const
{
	return HUDWidget;
}

void ATGHUD::BeginPlay()
{
	Super::BeginPlay();

	APlayerController* PlayerController = GetOwningPlayerController();
	if (!PlayerController || !HUDWidgetClass)
	{
		return;
	}

	HUDWidget = CreateWidget<UTGHUDWidget>(PlayerController, HUDWidgetClass);
	if (HUDWidget)
	{
		HUDWidget->AddToViewport();
	}
}
