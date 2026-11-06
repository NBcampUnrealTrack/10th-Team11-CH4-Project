
#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTService.h"
#include "BTS_CheonmaUpdateDistance.generated.h"

class UBlackboardComponent;

/**
 * 천마와 목표 플레이어 사이의 거리를
 * BB_Cheonma에 주기적으로 업데이트하는 서비스
 *
 * MainSelector에 부착한다.
 *
 * TargetActor      : 현재 목표
 * TargetLocation   : 목표 월드 위치
 * DistanceToTarget : 목표까지의 수평 거리(cm)
 * SelfActor        : 천마 AI의 Pawn
 */
UCLASS()
class TAEGEUK_API UBTS_CheonmaUpdateDistance
	: public UBTService
{
	GENERATED_BODY()

public:
	UBTS_CheonmaUpdateDistance();

protected:
	// 서비스가 시작되는 검색 시점에 한 번 갱신
	virtual void OnSearchStart(
		FBehaviorTreeSearchData& SearchData
	) override;

	// 활성 상태에서 주기적으로 갱신
	virtual void TickNode(
		UBehaviorTreeComponent& OwnerComp,
		uint8* NodeMemory,
		float DeltaSeconds
	) override;

private:
	// 거리를 계산하고 Blackboard에 저장
	void UpdateDistance(
		UBehaviorTreeComponent& OwnerComp
	) const;
};
