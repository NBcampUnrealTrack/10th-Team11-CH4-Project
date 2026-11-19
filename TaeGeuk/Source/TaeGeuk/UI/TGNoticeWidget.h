#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "TGNoticeWidget.generated.h"

class UImage;
class UTextBlock;

/**
 * 알림 띠 위젯 (화면 위 가운데에 굵은 먹 띠를 그었다가 걷음)
 * 한 번에 하나씩 띄우고 겹치면 들어온 순서대로 기다림, 조작은 막지 않음
 * 각성 중에는 흰 띠에 먹 글씨
 * 화면 구성은 이 클래스가 직접 만듦
 */
UCLASS()
class TAEGEUK_API UTGNoticeWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** 알림 띄우기 */
	UFUNCTION(BlueprintCallable, Category = "UI|Notice")
	void PushNotice(const FText& Title, const FText& Detail, float Duration = 2.5f, bool bStamp = false);

	/** 각성 중 글씨 반전 (줄은 머티리얼이 함께 바뀜) */
	UFUNCTION(BlueprintCallable, Category = "UI|Notice")
	void SetAwakening(bool bActive);

	/** 띄우는 중인 알림과 기다리는 알림 수 */
	UFUNCTION(BlueprintPure, Category = "UI|Notice")
	int32 GetPendingCount() const;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	/** 띠 크기 */
	UPROPERTY(EditDefaultsOnly, Category = "UI|Notice")
	FVector2D BandSize = FVector2D(780.f, 104.f);

	/** 화면 위에서 띠까지 거리 */
	UPROPERTY(EditDefaultsOnly, Category = "UI|Notice")
	float TopOffset = 60.f;

	/** 줄 긋는 시간 (초) */
	UPROPERTY(EditDefaultsOnly, Category = "UI|Notice")
	float DrawSeconds = 0.25f;

	/** 줄 걷는 시간 (초) */
	UPROPERTY(EditDefaultsOnly, Category = "UI|Notice")
	float WipeSeconds = 0.35f;

	/** 낙관 글자 */
	UPROPERTY(EditDefaultsOnly, Category = "UI|Notice")
	FText StampLabel;

	/** 띠와 글씨, 낙관을 묶은 판 */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UWidget> NoticeRoot;

	/** 먹 띠 */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UImage> Band;

	/** 큰 글씨 */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> TitleText;

	/** 작은 글씨 */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> DetailText;

	/** 붉은 낙관 */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UWidget> Stamp;

private:
	struct FNotice
	{
		FText Title;
		FText Detail;
		float Duration = 2.5f;
		bool bStamp = false;
	};

	/** 화면 구성 만들기 */
	void BuildTree();

	/** 기다리던 다음 알림 시작 */
	void StartNext();

	/** 평소 · 각성에 맞춰 글씨 색 적용 */
	void ApplyColors();

	TArray<FNotice> Queue;
	float Elapsed = -1.f;
	float CurDuration = 0.f;
	bool bCurStamp = false;
	bool bAwake = false;
};
