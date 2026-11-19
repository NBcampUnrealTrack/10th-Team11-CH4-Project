#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "TGVictoryWidget.generated.h"

class UBorder;
class UImage;
class UTextBlock;
class UTexture2D;
class UVerticalBox;

/**
 * 획득 창 한 줄 (아이콘이 있으면 장비 줄, 없으면 기록 줄)
 */
USTRUCT(BlueprintType)
struct TAEGEUK_API FTGVictoryLine
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Victory")
	FText Label;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Victory")
	FText Value;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Victory")
	TSoftObjectPtr<UTexture2D> Icon;
};

/**
 * 보스 처치 연출
 * 화면 가운데 부드러운 먹 띠에 큰 글자(예: 교주 토벌)가 떠올랐다 사라지고, 그 사이 아래에 작은 획득 창이 떠서 키를 누를 때까지 남음
 * 획득 창: 받은 장비 줄(아이콘 · 이름 · 능력치) 또는 한 판 기록 줄, 맨 아래 키 안내 (F + 동작)
 */
UCLASS()
class TAEGEUK_API UTGVictoryWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** 연출 시작 */
	UFUNCTION(BlueprintCallable, Category = "UI|Victory")
	void ShowVictory(const FText& Title, const TArray<FTGVictoryLine>& Lines, const FText& PromptText);

	/** 바로 닫음 */
	UFUNCTION(BlueprintCallable, Category = "UI|Victory")
	void HideVictory();

	/** 줄이나 획득 창이 떠 있는지 여부 */
	UFUNCTION(BlueprintPure, Category = "UI|Victory")
	bool IsOpen() const;

	/** 획득 창이 떠서 키를 받을 수 있는지 여부 */
	UFUNCTION(BlueprintPure, Category = "UI|Victory")
	bool IsPopupShown() const;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	/** 큰 글자가 떠오르는 시간 · 머무는 시간 · 사라지는 시간 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Victory")
	float BannerInSeconds = 0.9f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Victory")
	float BannerHoldSeconds = 3.2f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Victory")
	float BannerOutSeconds = 1.4f;

	/** 연출 시작 뒤 획득 창이 뜨는 때 (초) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Victory")
	float PopupDelay = 2.6f;

	/** 획득 창 판이 아래에서 떠오르는 시간 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Victory")
	float PopupInSeconds = 0.8f;

	/** 판 안의 줄(장비 · 세트 효과 · 키 안내)이 위에서부터 하나씩 번져 나오는 간격과 한 줄이 나오는 시간 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Victory")
	float RowStaggerSeconds = 0.22f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Victory")
	float RowInSeconds = 0.55f;

private:
	void BuildTree();

	bool bOpen = false;
	bool bHasPopup = false;
	float Elapsed = 0.f;

	UPROPERTY()
	TObjectPtr<UWidget> BannerRoot;

	UPROPERTY()
	TObjectPtr<UTextBlock> TitleText;

	UPROPERTY()
	TObjectPtr<UWidget> PopupRoot;

	UPROPERTY()
	TObjectPtr<UVerticalBox> RowBox;

	UPROPERTY()
	TObjectPtr<UTextBlock> PromptLabel;

	/** 키 안내 줄 (F 키 덮개 + 문구) */
	UPROPERTY()
	TObjectPtr<UWidget> PromptRow;

	/** 판 안의 줄을 차례로 번지게 함 (Local = 판이 뜨기 시작한 뒤 초) */
	void RevealRows(float Local);
};
