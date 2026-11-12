#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "TGDialogueWidget.generated.h"

class UBorder;
class UImage;
class UTextBlock;
class UTexture2D;

/** 대화 한 장 (큰 글 두 줄까지 + 아래 작은 글) */
USTRUCT(BlueprintType)
struct TAEGEUK_API FTGDialoguePage
{
	GENERATED_BODY()

	/** 큰 글 (줄바꿈으로 두 줄까지, 넘치면 둘째 줄에 이어 붙임) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Dialogue", meta = (MultiLine = true))
	FText Text;

	/** 아래 작은 글  */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Dialogue")
	FText SubText;
};

/**
 * F는 쓰는 중이면 바로 다 보이고, 다 보였으면 다음 장 / ESC는 대화를 건너뜀 
 */
UCLASS()
class TAEGEUK_API UTGDialogueWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** 대화 시작  */
	UFUNCTION(BlueprintCallable, Category = "UI|Dialogue")
	void StartDialogue(const FText& Speaker, UTexture2D* Portrait, const TArray<FTGDialoguePage>& Pages);

	/** 한 걸음 넘김: 쓰는 중이면 다 보이게, 다 보였으면 다음 장. 마지막 장을 넘기면 true  */
	UFUNCTION(BlueprintCallable, Category = "UI|Dialogue")
	bool Advance();

	/** 창을 닫음 */
	UFUNCTION(BlueprintCallable, Category = "UI|Dialogue")
	void Finish();

	UFUNCTION(BlueprintPure, Category = "UI|Dialogue")
	bool IsOpen() const;

	/** 지금 장 번호 (0부터) */
	UFUNCTION(BlueprintPure, Category = "UI|Dialogue")
	int32 GetPageIndex() const;

	/** 지금 장을 다 썼는지 */
	UFUNCTION(BlueprintPure, Category = "UI|Dialogue")
	bool IsPageWritten() const;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	/** 한 줄을 쓰는 시간 (초) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Dialogue")
	float LineSeconds = 0.45f;

	/** 위아래 먹 띠 두께 (화면 픽셀) */
	UPROPERTY(EditDefaultsOnly, Category = "UI|Dialogue")
	float BandHeight = 90.f;

private:
	void BuildTree();
	void ShowPage(int32 Index);

	/** 이 장의 줄 수 (큰 글 + 작은 글) */
	int32 GetLineCount() const;

	bool bOpen = false;
	TArray<FTGDialoguePage> Pages;
	int32 PageIndex = 0;
	float PageTime = 0.f;
	float OpenTime = 0.f;

	UPROPERTY()
	TObjectPtr<UBorder> BandTop;

	UPROPERTY()
	TObjectPtr<UBorder> BandBottom;

	UPROPERTY()
	TObjectPtr<UWidget> Box;

	UPROPERTY()
	TObjectPtr<UImage> PortraitImage;

	UPROPERTY()
	TObjectPtr<UTextBlock> NameText;

	/** 큰 글 두 줄 + 작은 글 한 줄 */
	UPROPERTY()
	TArray<TObjectPtr<UTextBlock>> LineTexts;

	UPROPERTY()
	TObjectPtr<UImage> NextMark;
};
