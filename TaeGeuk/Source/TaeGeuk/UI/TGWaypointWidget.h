#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "TGWaypointWidget.generated.h"

class UImage;
class UTextBlock;

/**
 * 퀘스트 웨이포인트 (마름모 + 거리)
 * HUD가 목표 사물을 넘기고 매 프레임 UpdatePlacement를 부르면 화면 자리를 구해 옮김
 * 화면 밖이나 뒤에 있으면 화면 가장자리에 붙어 방향을 알려 줌
 * 숨긴 위젯은 스스로 틱을 받지 못하므로 위치 계산은 HUD 틱에서 부름
 */
UCLASS()
class TAEGEUK_API UTGWaypointWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** 따라갈 목표 (비우면 숨김), 이 거리(m) 안에 오면 숨김 */
	UFUNCTION(BlueprintCallable, Category = "UI|Waypoint")
	void SetTarget(AActor* Target, float InHideWithinMeters = 4.f);

	UFUNCTION(BlueprintPure, Category = "UI|Waypoint")
	AActor* GetTarget() const;

	/** HUD가 숨을 때 같이 숨김 */
	void SetSuppressed(bool bInSuppressed);

	/** 목표 화면 자리 · 거리 갱신 (HUD 틱에서 매 프레임) */
	void UpdatePlacement();

	/** 지금 보이는 거리(m), 숨어 있으면 -1 (퀘스트 칸에 같이 띄움) */
	int32 GetShownMeters() const { return ShownMeters; }

	/** 목표 위로 띄우는 높이 (cm) */
	UPROPERTY(EditAnywhere, Category = "UI|Waypoint")
	float HeightOffset = 180.f;

	/** 화면 가장자리 여백 (1080 기준 픽셀) */
	UPROPERTY(EditAnywhere, Category = "UI|Waypoint")
	float EdgeMargin = 90.f;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

private:
	void BuildTree();

	void Collapse();

	TWeakObjectPtr<AActor> TargetActor;
	float HideWithinMeters = 4.f;
	int32 ShownMeters = -1;
	bool bSuppressed = false;
	bool bAligned = false;

	UPROPERTY()
	TObjectPtr<UImage> Marker;

	/** 마름모 뒤 종이빛 테두리 (어두운 땅에서도 마름모가 떠 보이게) */
	UPROPERTY()
	TObjectPtr<UImage> MarkerBack;

	UPROPERTY()
	TObjectPtr<class UOverlay> MarkerBox;

	UPROPERTY()
	TObjectPtr<UTextBlock> DistanceText;
};
