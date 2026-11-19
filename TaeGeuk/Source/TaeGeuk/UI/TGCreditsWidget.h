#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "TGCreditsWidget.generated.h"

class UBorder;
class UCanvasPanel;
class UTextBlock;
class UVerticalBox;

/**
 * 제작진 (엔딩 크레딧)
 * 먹 바탕 위로 제목 · 팀 · 역할 · 쓴 애셋이 천천히 올라가고, 마지막 인사가 가운데 오면 멈춤
 * Space · Enter · 마우스를 누르는 동안 빨라지고 ESC로 닫음 (끝나면 몇 초 뒤 저절로 닫힘)
 * 글 내용은 TGCreditsWidget.cpp의 TGCredits::Entries 한곳에서 고침 (메인 메뉴 아래 버전 · 저작권 줄도 여기)
 */
UCLASS()
class TAEGEUK_API UTGCreditsWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** 닫힌 뒤 알림 (메인 메뉴가 포커스를 되찾음) */
	FSimpleDelegate OnClosed;

	/** 닫음 (어두워진 뒤 화면에서 빠짐) */
	UFUNCTION(BlueprintCallable, Category = "UI|Credits")
	void Close();

	/** 메인 메뉴 아래 작은 글: 버전 */
	static FText GetVersionText();

	/** 메인 메뉴 아래 작은 글: 저작권 · 팀 */
	static FText GetCopyrightText();

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;
	virtual FReply NativeOnKeyUp(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual FReply NativeOnMouseButtonUp(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;

	/** 올라가는 빠르기 (1080p 기준 Slate 단위/초) */
	UPROPERTY(EditDefaultsOnly, Category = "UI|Credits")
	float ScrollSpeed = 70.f;

	/** Space · Enter · 마우스를 누르는 동안 빠르기 배율 */
	UPROPERTY(EditDefaultsOnly, Category = "UI|Credits")
	float FastMultiplier = 5.f;

	/** 마지막 인사가 멈춘 뒤 저절로 닫히기까지 (초) */
	UPROPERTY(EditDefaultsOnly, Category = "UI|Credits")
	float EndHoldSeconds = 5.f;

private:
	void BuildTree();

	float Elapsed = 0.f;
	float Offset = 0.f;
	float EndTime = -1.f;
	float CloseTime = -1.f;
	bool bFastKey = false;
	bool bFastMouse = false;

	UPROPERTY()
	TObjectPtr<UVerticalBox> Roll;

	UPROPERTY()
	TObjectPtr<UWidget> LastEntry;

	UPROPERTY()
	TObjectPtr<UBorder> Fade;

	UPROPERTY()
	TObjectPtr<UTextBlock> Hint;
};
