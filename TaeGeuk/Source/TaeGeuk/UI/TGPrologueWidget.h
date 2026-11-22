#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "TGPrologueWidget.generated.h"

class UBorder;
class UImage;
class UMaterialInstanceDynamic;
class UTextBlock;
class UTexture2D;

/**
 * 프롤로그 한 장면: 그림 · 글 한두 줄 · 카메라 움직임 · 날씨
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

	/** 확대: 시작 → 끝 (1 = 그림 전체) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Prologue")
	FVector2D Zoom = FVector2D(1.04, 1.1);

	/** 그림 이동 비율: 시작 → 끝. 확대한 만큼만 움직일 수 있음 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Prologue")
	FVector2D PanFrom = FVector2D::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Prologue")
	FVector2D PanTo = FVector2D::ZeroVector;

	/** 흐르는 안개 · 눈 · 비 · 꽃잎 · 불티 세기 (0 ~ 1) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Prologue")
	float Mist = 0.25f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Prologue")
	float Snow = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Prologue")
	float Rain = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Prologue")
	float Petals = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|Prologue")
	float Embers = 0.f;
};

/**
 * 게임 시작 뒤 프롤로그
 * 장면마다 그림이 천천히 움직이고 아래에 글이 나타남. 장면 사이는 먹이 번졌다 걷히며 넘어감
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
	void BeginLeave(float Seconds);

	int32 ShotIndex = INDEX_NONE;
	float ShotTime = 0.f;

	/** 먹이 덮기 시작한 시간 (덮는 중이 아니면 -1) */
	float LeaveTime = -1.f;
	float LeaveSeconds = 0.9f;
	bool bFinishing = false;
	bool bLevelOpened = false;

	UPROPERTY()
	TObjectPtr<UImage> ShotImage;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> ShotMaterial;

	UPROPERTY()
	TObjectPtr<UImage> InkImage;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> InkMaterial;

	UPROPERTY()
	TObjectPtr<UTextBlock> ShotText;

	UPROPERTY()
	TObjectPtr<UImage> TextStroke;

	UPROPERTY()
	TObjectPtr<UTextBlock> SkipHint;

	UPROPERTY()
	TObjectPtr<UBorder> Fade;
};
