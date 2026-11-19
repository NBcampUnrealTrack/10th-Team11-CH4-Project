#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "TGPrologueWidget.generated.h"

class UBorder;
class UImage;
class UTextBlock;
class UTexture2D;

/**
 * 프롤로그 한 장면 (그림 + 글 한두 줄)
 */
USTRUCT(BlueprintType)
struct TAEGEUK_API FTGPrologueShot
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Prologue")
	TSoftObjectPtr<UTexture2D> Image;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Prologue", meta = (MultiLine = true))
	FText Text;

	/** 이 장면을 보여 주는 시간 (초) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Prologue")
	float Seconds = 6.f;
};

/**
 * 게임 시작 뒤 프롤로그
 * 장면마다 그림이 천천히 다가오고 아래에 글이 한 줄씩 나타남. 장면 사이는 어둠으로 넘어감
 * F · Space · Enter · 클릭은 다음 장면, ESC는 건너뜀. 끝나면 시작 레벨로 넘어감
 */
UCLASS()
class TAEGEUK_API UTGPrologueWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UTGPrologueWidget(const FObjectInitializer& ObjectInitializer);

	/** 다음 장면으로 넘김 (마지막이면 끝냄) */
	UFUNCTION(BlueprintCallable, Category = "UI|Prologue")
	void NextShot();

	/** 프롤로그를 건너뛰고 시작 레벨로 넘어감 */
	UFUNCTION(BlueprintCallable, Category = "UI|Prologue")
	void Skip();

	UFUNCTION(BlueprintPure, Category = "UI|Prologue")
	int32 GetShotIndex() const;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;

	/** 장면 목록 (기본 장면은 생성자에서 채움) */
	UPROPERTY(EditDefaultsOnly, Category = "UI|Prologue")
	TArray<FTGPrologueShot> Shots;

	/** 끝나면 갈 레벨 */
	UPROPERTY(EditDefaultsOnly, Category = "UI|Prologue")
	FName StartLevel = FName(TEXT("/Game/Taegeuk/Maps/L_VillageWorld"));

private:
	void BuildTree();
	void ShowShot(int32 Index);
	void Finish();

	int32 ShotIndex = INDEX_NONE;
	float ShotTime = 0.f;

	/** 장면을 넘길 때 어두워지는 중이면 그 시작 시간 */
	float LeaveTime = -1.f;
	float LeaveSeconds = 0.9f;
	bool bFinishing = false;
	bool bLevelOpened = false;

	UPROPERTY()
	TObjectPtr<UImage> ShotImage;

	UPROPERTY()
	TObjectPtr<UTextBlock> ShotText;

	UPROPERTY()
	TObjectPtr<UTextBlock> SkipHint;

	UPROPERTY()
	TObjectPtr<UBorder> Fade;
};
