#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/HUD.h"
#include "TGMainMenuGameMode.generated.h"

class UTGMainMenuWidget;

/**
 * 메인메뉴 레벨의 HUD
 * 메뉴 위젯을 띄우고 마우스로 고르게 함
 */
UCLASS()
class TAEGEUK_API ATGMainMenuHUD : public AHUD
{
	GENERATED_BODY()

public:
	ATGMainMenuHUD();

protected:
	virtual void BeginPlay() override;

	/** 띄울 메뉴 위젯 */
	UPROPERTY(EditDefaultsOnly, Category = "UI|MainMenu")
	TSubclassOf<UTGMainMenuWidget> MenuWidgetClass;

private:
	UPROPERTY()
	TObjectPtr<UTGMainMenuWidget> MenuWidget;
};

/**
 * 메인메뉴 레벨의 게임 모드 (캐릭터 없이 메뉴 HUD만)
 */
UCLASS()
class TAEGEUK_API ATGMainMenuGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ATGMainMenuGameMode();
};
