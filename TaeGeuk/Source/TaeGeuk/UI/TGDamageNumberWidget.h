#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "TGDamageNumberWidget.generated.h"

class UCanvasPanel;
class UTextBlock;

/**
 * 피해 숫자
 * 맞은 자리 위에 숫자를 띄워 조금 떠오르다 흐려짐. 큰 피해(발도 · 파이널 어택 등)는 크게 띄움
 * 숫자는 월드 위치를 매 프레임 화면으로 옮겨 따라가며, 개수가 넘치면 가장 오래된 것을 다시 씀
 */
UCLASS()
class TAEGEUK_API UTGDamageNumberWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** 월드 위치 위에 피해 숫자 하나를 띄움 */
	UFUNCTION(BlueprintCallable, Category = "UI|DamageNumber")
	void AddNumber(FVector WorldLocation, float Damage, bool bBig);

	/** 떠 있는 숫자를 모두 지움 */
	UFUNCTION(BlueprintCallable, Category = "UI|DamageNumber")
	void ClearNumbers();

	/** 지금 떠 있는 숫자 개수 */
	UFUNCTION(BlueprintPure, Category = "UI|DamageNumber")
	int32 GetActiveCount() const;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	/** 숫자가 떠 있는 시간 (초) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|DamageNumber")
	float LifeSeconds = 0.8f;

	/** 사라질 때까지 떠오르는 높이 (화면 픽셀) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|DamageNumber")
	float RisePixels = 36.f;

	/** 글자 크기 (보통 / 큰 피해) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|DamageNumber")
	int32 FontSize = 30;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI|DamageNumber")
	int32 BigFontSize = 44;

	/** 한 번에 띄우는 최대 개수 */
	UPROPERTY(EditDefaultsOnly, Category = "UI|DamageNumber")
	int32 MaxNumbers = 24;

private:
	struct FNumber
	{
		FVector WorldLocation = FVector::ZeroVector;
		float Age = -1.f;
		float JitterX = 0.f;
		bool bBig = false;
	};

	void BuildTree();

	UPROPERTY()
	TObjectPtr<UCanvasPanel> Canvas;

	UPROPERTY()
	TArray<TObjectPtr<UTextBlock>> Texts;

	TArray<FNumber> Numbers;
	int32 NextIndex = 0;
};
