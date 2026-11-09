#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "TGHUD.generated.h"

class UTGHUDWidget;

/**
 * 인게임 HUD 액터 (게임모드의 HUD Class로 지정)
 * 시작할 때 WBP_TGHUD를 만들어 화면에 띄움
 * 게임 쪽은 GetHUDWidget()으로 위젯을 받아 Set… 함수로 값을 넘김
 */
UCLASS()
class TAEGEUK_API ATGHUD : public AHUD
{
	GENERATED_BODY()

public:
	ATGHUD();

	/** 화면에 띄운 HUD 위젯 (BeginPlay 전에는 비어 있음) */
	UFUNCTION(BlueprintPure, Category = "UI|HUD")
	UTGHUDWidget* GetHUDWidget() const;

protected:
	virtual void BeginPlay() override;

	/** 띄울 HUD 위젯 클래스 (기본 WBP_TGHUD) */
	UPROPERTY(EditDefaultsOnly, Category = "UI|HUD")
	TSubclassOf<UTGHUDWidget> HUDWidgetClass;

private:
	UPROPERTY()
	TObjectPtr<UTGHUDWidget> HUDWidget;
};
