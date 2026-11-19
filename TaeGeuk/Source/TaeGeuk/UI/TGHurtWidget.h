#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "TGHurtWidget.generated.h"

class UImage;
class UMaterialInstanceDynamic;

/**
 * 피격 화면 먹
 * 맞으면 화면 가장자리에 핏빛 먹이 번졌다가 걷히고, 체력이 낮으면 가장자리가 느리게 맥박침
 * HUD 아래층이라 체력바 · 보스바는 가리지 않음 (천마강기 화면 먹과 같은 머티리얼)
 */
UCLASS()
class TAEGEUK_API UTGHurtWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** 맞은 순간 먹을 번지게 함 (Strength 0~1, 최대 체력 대비 받은 피해로 정함) */
	UFUNCTION(BlueprintCallable, Category = "UI|Hurt")
	void PlayHit(float Strength);

	/** 남은 체력 비율 갱신 (0~1, 낮으면 가장자리 맥박) */
	UFUNCTION(BlueprintCallable, Category = "UI|Hurt")
	void SetHealthFraction(float Fraction);

	/** 바로 걷음 (사망 · 부활) */
	UFUNCTION(BlueprintCallable, Category = "UI|Hurt")
	void Clear();

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	/** 맞은 순간 먹이 들어오는 깊이 (약한 피해, 강한 피해 · 0~1) */
	UPROPERTY(EditDefaultsOnly, Category = "UI|Hurt")
	FVector2D HitEdge = FVector2D(0.34f, 0.62f);

	/** 맞은 먹이 걷히는 시간 (초) */
	UPROPERTY(EditDefaultsOnly, Category = "UI|Hurt")
	float HitSeconds = 0.7f;

	/** 이 체력 비율 아래면 가장자리 맥박 */
	UPROPERTY(EditDefaultsOnly, Category = "UI|Hurt")
	float LowHealthFraction = 0.3f;

	/** 먹 색 (핏빛 먹) */
	UPROPERTY(EditDefaultsOnly, Category = "UI|Hurt")
	FLinearColor InkColor = FLinearColor(0.16f, 0.006f, 0.004f, 1.f);

private:
	void BuildTree();
	void Apply(float Edge, float Opacity);

	UPROPERTY()
	TObjectPtr<UImage> InkImage;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> InkMaterial;

	/** 이번 맞음 세기 · 맞은 뒤 지난 초 · 남은 체력 비율 · 맥박 시간 */
	float HitStrength = 0.f;
	float HitElapsed = 100.f;
	float HealthFraction = 1.f;
	float PulseTime = 0.f;
};
