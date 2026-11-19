#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "TGScreenInkWidget.generated.h"

class UImage;
class UMaterialInstanceDynamic;

/**
 * 천마강기 화면 먹
 * 강기 동안 화면 가장자리 먹이 차오르고, 충격파 순간 사방에서 안쪽으로 번졌다가 물러남
 * 교주가 2단계가 되면 걷힘. HUD 아래층이라 체력바 · 보스바는 가리지 않음
 */
UCLASS()
class TAEGEUK_API UTGScreenInkWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** 강기 시작 뒤 Into초 지점부터 재생 (ChargeTime = 기 모으기 시작, BurstTime = 충격파) */
	UFUNCTION(BlueprintCallable, Category = "UI|ScreenInk")
	void Play(float Into, float ChargeTime, float BurstTime);

	/** 걷어 냄 (2단계 진입 · 보스가 사라짐) */
	UFUNCTION(BlueprintCallable, Category = "UI|ScreenInk")
	void Release();

	/** 재생 중인지 여부 (걷히는 중이면 false) */
	UFUNCTION(BlueprintPure, Category = "UI|ScreenInk")
	bool IsPlaying() const;

	/** 강기 시작부터 지난 초 (-1 = 쉬는 중) */
	UFUNCTION(BlueprintPure, Category = "UI|ScreenInk")
	float GetStageTime() const;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	/** 먹 진하기 (0~1) */
	UPROPERTY(EditDefaultsOnly, Category = "UI|ScreenInk")
	float InkOpacity = 0.9f;

	/** 기를 모으기 전까지 가장자리 먹이 차오르는 정도 (0~1) */
	UPROPERTY(EditDefaultsOnly, Category = "UI|ScreenInk")
	float WindupEdge = 0.55f;

	/** 충격파 직전 가장자리 먹 (0~1) */
	UPROPERTY(EditDefaultsOnly, Category = "UI|ScreenInk")
	float ChargeEdge = 1.f;

	/** 충격파 때 가시 먹이 들어오는 깊이 (0~1, 클수록 가운데까지) */
	UPROPERTY(EditDefaultsOnly, Category = "UI|ScreenInk")
	float BurstDepth = 0.42f;

	/** 걷히는 시간 (초) */
	UPROPERTY(EditDefaultsOnly, Category = "UI|ScreenInk")
	float ReleaseSeconds = 1.2f;

private:
	void BuildTree();
	void Apply(float Edge, float Burst, float Red, float Opacity);
	float GetNow() const;

	/** 강기 시작 시각 (월드 시간, 일시정지 동안 멈춤) */
	float StartTime = -1.f;
	float ChargeAt = 7.3f;
	float BurstAt = 8.9f;

	/** 걷히기 시작한 시각 (-1 = 걷히는 중 아님) */
	float ReleaseStart = -1.f;

	UPROPERTY()
	TObjectPtr<UImage> InkImage;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> InkMaterial;
};
