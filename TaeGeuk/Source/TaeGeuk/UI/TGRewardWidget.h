#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "UI/TGItemData.h"
#include "TGRewardWidget.generated.h"

class UBorder;
class UButton;
class UImage;
class UTextBlock;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FTGRewardAction);

/**
 * 보상 획득 창
 * 고르는 창이 아니라 받는 창: 차수 줄(1차 → 2차 → 3차와 지금 위치), 세 부위 카드(지금 입은 것과 비교), 세트 효과
 * 받을 때 고름: F 바로 장착 / ESC 보관하기(입지 않고 가진 장비로 두어 장비 창에서 언제든 입음)
 */
UCLASS()
class TAEGEUK_API UTGRewardWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** 받은 세트로 채우고 보이게 함  */
	UFUNCTION(BlueprintCallable, Category = "UI|Reward")
	void ShowReward(ETGEquipSet Set, const FText& QuestName);

	/** 창 숨김 */
	UFUNCTION(BlueprintCallable, Category = "UI|Reward")
	void CloseWindow();

	UFUNCTION(BlueprintPure, Category = "UI|Reward")
	bool IsOpen() const;

	/** 지금 띄운 세트 */
	UFUNCTION(BlueprintPure, Category = "UI|Reward")
	ETGEquipSet GetRewardSet() const;

	/** 받은 세 부위의 아이템 이름 (팔목보호대 · 반지 · 목걸이) */
	UFUNCTION(BlueprintPure, Category = "UI|Reward")
	TArray<FName> GetRewardItems() const;

	/** 'F 바로 장착'을 눌렀을 때 */
	UPROPERTY(BlueprintAssignable, Category = "UI|Reward")
	FTGRewardAction OnEquipRequested;

	/** 'ESC 보관하기'를 눌렀을 때 */
	UPROPERTY(BlueprintAssignable, Category = "UI|Reward")
	FTGRewardAction OnKeepRequested;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	UFUNCTION()
	void HandleEquipClicked();

	UFUNCTION()
	void HandleKeepClicked();

	void BuildTree();

	bool bOpen = false;
	ETGEquipSet RewardSet = ETGEquipSet::None;
	TArray<FName> RewardItems;

	UPROPERTY()
	TObjectPtr<UTextBlock> HeaderText;

	UPROPERTY()
	TObjectPtr<UTextBlock> TitleText;

	/** 차수 줄: 마다 체크 */
	UPROPERTY()
	TArray<TObjectPtr<UImage>> NodeChecks;

	UPROPERTY()
	TArray<TObjectPtr<UImage>> NodeRings;

	UPROPERTY()
	TArray<TObjectPtr<UImage>> NodeDots;

	UPROPERTY()
	TArray<TObjectPtr<UImage>> NodeLines;

	UPROPERTY()
	TArray<TObjectPtr<UTextBlock>> NodeNames;

	UPROPERTY()
	TArray<TObjectPtr<UTextBlock>> NodeSubs;

	UPROPERTY()
	TArray<TObjectPtr<UImage>> CardIcons;

	UPROPERTY()
	TArray<TObjectPtr<UTextBlock>> CardNames;

	UPROPERTY()
	TArray<TObjectPtr<UTextBlock>> CardStats;

	UPROPERTY()
	TArray<TObjectPtr<UTextBlock>> CardCompares;

	UPROPERTY()
	TObjectPtr<UTextBlock> EffectText;

	UPROPERTY()
	TObjectPtr<UTextBlock> LostText;

	UPROPERTY()
	TObjectPtr<UButton> EquipButton;

	UPROPERTY()
	TObjectPtr<UButton> KeepButton;
};
