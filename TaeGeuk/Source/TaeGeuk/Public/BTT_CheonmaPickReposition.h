
#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTTaskNode.h"
#include "BTT_CheonmaPickReposition.generated.h"

UCLASS()
class TAEGEUK_API UBTT_CheonmaPickReposition
	: public UBTTaskNode
{
	GENERATED_BODY()

public:
	UBTT_CheonmaPickReposition();

protected:
	virtual EBTNodeResult::Type ExecuteTask(
		UBehaviorTreeComponent& OwnerComp,
		uint8* NodeMemory
	) override;

	// 기존 BB_Cheonma에서 추적 중인 대상
	UPROPERTY(EditAnywhere, Category = "Reposition|Blackboard")
	FName TargetKeyName = TEXT("TargetActor");

	// 신규 BB Vector 키
	UPROPERTY(EditAnywhere, Category = "Reposition|Blackboard")
	FName DestinationKeyName = TEXT("RepositionLocation");

	// 이동할 수 있는 플레이어와의 거리 범위
	UPROPERTY(EditAnywhere, Category = "Reposition|Range",
		meta = (ClampMin = "0.0"))
	float MaxCombatDistance = 700.0f;

	UPROPERTY(EditAnywhere, Category = "Reposition|Range",
		meta = (ClampMin = "0.0"))
	float MinCombatDistance = 250.0f;

	// 이동 후보 검색 반경
	UPROPERTY(EditAnywhere, Category = "Reposition|Movement",
		meta = (ClampMin = "100.0"))
	float SearchRadius = 350.0f;

	// 너무 짧게 움직이는 것을 방지
	UPROPERTY(EditAnywhere, Category = "Reposition|Movement",
		meta = (ClampMin = "0.0"))
	float MinimumMoveDistance = 180.0f;

	// 후보 검색 횟수
	UPROPERTY(EditAnywhere, Category = "Reposition|Movement",
		meta = (ClampMin = "1", ClampMax = "64"))
	int32 SampleCount = 16;

	// 에디터에서 이동 지점 시각화
	UPROPERTY(EditAnywhere, Category = "Reposition|Debug")
	bool bShowDebug = false;
};
