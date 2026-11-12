#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "TGPromptWidget.generated.h"

class UTextBlock;

/**
 * 상호작용 표시
 * 대상 액터 머리 위를 매 프레임 화면으로 옮겨 따라감. 언제 띄우고 끌지는 상호작용 담당이 ATGHUD로 부름
 */
UCLASS()
class TAEGEUK_API UTGPromptWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** 대상 머리 위에 표시  */
	UFUNCTION(BlueprintCallable, Category = "UI|Interact")
	void ShowPrompt(AActor* Target, const FText& Name, const FText& Action, float HeightOffset = 40.f);

	/** 표시 끔 */
	UFUNCTION(BlueprintCallable, Category = "UI|Interact")
	void HidePrompt();

	/** 지금 표시 중인 대상 (없으면 null값) */
	UFUNCTION(BlueprintPure, Category = "UI|Interact")
	AActor* GetTarget() const;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	void BuildTree();

	TWeakObjectPtr<AActor> Target;
	float Height = 40.f;
	float ShowTime = 0.f;

	UPROPERTY()
	TObjectPtr<UWidget> PromptRoot;

	UPROPERTY()
	TObjectPtr<UTextBlock> NameText;

	UPROPERTY()
	TObjectPtr<UTextBlock> ActionText;
};
