
#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTService.h"
#include "BTS_CheonmaUpdateDistance.generated.h"

class UBlackboardComponent;

/**
 * 천마와 목표 플레이어 사이의 거리를 주기적으로 갱신하는 서비스
 *
 * MainSelector에 부착
 *
 * TargetActor       : 현재 목표 플레이어
 * TargetLocation    : 목표의 월드 위치
 * DistanceToTarget  : 목표까지 수평 거리(cm)
 * SelfActor         : 천마 Pawn
 * IsDeathBeamFiring : 데스빔 발사 중 시선 추적 중지
 */
UCLASS()
class TAEGEUK_API UBTS_CheonmaUpdateDistance
	: public UBTService
{
	GENERATED_BODY()

public:
	UBTS_CheonmaUpdateDistance();

protected:
	// BT 검색 시점에 정보 갱신
	virtual void OnSearchStart(
		FBehaviorTreeSearchData& SearchData
	) override;

	// 설정된 간격마다 갱신
	virtual void TickNode(
		UBehaviorTreeComponent& OwnerComp,
		uint8* NodeMemory,
		float DeltaSeconds
	) override;

private:
	// 거리, Blackboard, AI 시선 갱신
	void UpdateDistance(
		UBehaviorTreeComponent& OwnerComp
	) const;
};
