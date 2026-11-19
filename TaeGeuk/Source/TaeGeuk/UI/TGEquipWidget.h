#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "TGEquipWidget.generated.h"

class UBorder;
class UButton;
class UCanvasPanel;
class UImage;
class UTextBlock;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FTGEquipWindowAction);

/**
 * 장비 창
 * 왼쪽 능력치(레벨 · 경험치 · 체력 · 공격력 · 스태미나, 장비)
 * 가운데 주인공 그림에 세 부위를 점선으로 잇고, 오른쪽 부위 탭에 1차 · 2차 · 3차 장비
 * 아래 세트 줄은 지금 맞춘 세트만 먹으로 채움. 가진 장비 카드를 누르면 그 부위를 바꿔 입음
 * 열고 닫기 · 게임 멈춤은 ATGHUD가 맡음. 화면 구성은 이 클래스가 직접 만듦
 */
UCLASS()
class TAEGEUK_API UTGEquipWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** 창을 보이게 하고 지금 값으로 채움 */
	UFUNCTION(BlueprintCallable, Category = "UI|Equipment")
	void OpenWindow();

	/** 창 숨김 */
	UFUNCTION(BlueprintCallable, Category = "UI|Equipment")
	void CloseWindow();

	UFUNCTION(BlueprintPure, Category = "UI|Equipment")
	bool IsOpen() const;

	/** 캐릭터 · 장비 · 레벨 값을 다시 읽어 채움 */
	UFUNCTION(BlueprintCallable, Category = "UI|Equipment")
	void Refresh();

	/** 부위 탭을 고름 (0 팔목보호대, 1 반지, 2 목걸이) */
	UFUNCTION(BlueprintCallable, Category = "UI|Equipment")
	void SelectSlotTab(int32 Index);

	/** 지금 탭의 차수 카드를 눌러 입기. 가진 장비일 때만 */
	UFUNCTION(BlueprintCallable, Category = "UI|Equipment")
	bool EquipCard(int32 CardIndex);

	/** 오른쪽 위 'I 닫기'를 눌렀을 때 */
	UPROPERTY(BlueprintAssignable, Category = "UI|Equipment")
	FTGEquipWindowAction OnCloseRequested;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	UFUNCTION()
	void HandleTab0();

	UFUNCTION()
	void HandleTab1();

	UFUNCTION()
	void HandleTab2();

	UFUNCTION()
	void HandleCard0();

	UFUNCTION()
	void HandleCard1();

	UFUNCTION()
	void HandleCard2();

	UFUNCTION()
	void HandleCloseClicked();

	void BuildTree();

	bool bOpen = false;
	int32 SelectedTab = 0;

	UPROPERTY()
	TArray<TObjectPtr<UTextBlock>> StatValues;

	UPROPERTY()
	TArray<TObjectPtr<UTextBlock>> StatBonuses;

	UPROPERTY()
	TArray<TObjectPtr<UImage>> SlotIcons;

	UPROPERTY()
	TArray<TObjectPtr<UTextBlock>> SlotDetails;

	UPROPERTY()
	TObjectPtr<UButton> CloseButton;

	UPROPERTY()
	TArray<TObjectPtr<UButton>> TabButtons;

	UPROPERTY()
	TArray<TObjectPtr<UBorder>> TabFrames;

	UPROPERTY()
	TArray<TObjectPtr<UTextBlock>> TabTexts;

	UPROPERTY()
	TArray<TObjectPtr<UButton>> CardButtons;

	UPROPERTY()
	TArray<TObjectPtr<UBorder>> CardFrames;

	UPROPERTY()
	TArray<TObjectPtr<UImage>> CardIcons;

	UPROPERTY()
	TArray<TObjectPtr<UTextBlock>> CardTiers;

	UPROPERTY()
	TArray<TObjectPtr<UTextBlock>> CardNames;

	UPROPERTY()
	TArray<TObjectPtr<UTextBlock>> CardStats;

	UPROPERTY()
	TArray<TObjectPtr<UBorder>> CardTags;

	UPROPERTY()
	TArray<TObjectPtr<UTextBlock>> CardTagTexts;

	UPROPERTY()
	TArray<TObjectPtr<UTextBlock>> CardConditions;

	UPROPERTY()
	TArray<TObjectPtr<UBorder>> SetFrames;

	UPROPERTY()
	TArray<TObjectPtr<UTextBlock>> SetTiers;

	UPROPERTY()
	TArray<TObjectPtr<UTextBlock>> SetNames;

	UPROPERTY()
	TArray<TObjectPtr<UTextBlock>> SetStatuses;

	UPROPERTY()
	TArray<TObjectPtr<UTextBlock>> SetEffects;

	/** 세트마다 마름모 3개 */
	UPROPERTY()
	TArray<TObjectPtr<UImage>> SetDiamonds;

	/** 카드에 놓인 아이템 ID와 입을 수 있는지 확인 */
	TArray<FName> CardItems;
	TArray<bool> CardEquippable;
};
