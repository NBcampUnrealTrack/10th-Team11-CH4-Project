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
	/** 대상 머리 위에 표시 */
	UFUNCTION(BlueprintCallable, Category = "UI|Interact")
	void ShowPrompt(AActor* Target, const FText& Name, const FText& Action, float HeightOffset = 40.f);

	/** 액터에 붙은 부품 머리 위에 표시 */
	UFUNCTION(BlueprintCallable, Category = "UI|Interact")
	void ShowPromptAt(USceneComponent* Target, const FText& Name, const FText& Action, float HeightOffset = 20.f);

	/** 표시 끔 */
	UFUNCTION(BlueprintCallable, Category = "UI|Interact")
	void HidePrompt();

	/** 지금 표시 중인 대상 (없으면 nullptr, 부품이면 그 부품의 액터) */
	UFUNCTION(BlueprintPure, Category = "UI|Interact")
	AActor* GetTarget() const;

	/** 이 액터나 부품을 표시 중인지 여부 */
	UFUNCTION(BlueprintPure, Category = "UI|Interact")
	bool IsShowingFor(const UObject* InTarget) const;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	void BuildTree();
	void ApplyText(const FText& Name, const FText& Action, float HeightOffset);

	TWeakObjectPtr<AActor> Target;
	TWeakObjectPtr<USceneComponent> TargetComponent;
	float Height = 40.f;
	float ShowTime = 0.f;

	UPROPERTY()
	TObjectPtr<UWidget> PromptRoot;

	UPROPERTY()
	TObjectPtr<UTextBlock> NameText;

	UPROPERTY()
	TObjectPtr<UTextBlock> ActionText;
};
