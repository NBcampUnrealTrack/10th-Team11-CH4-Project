
#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTService.h"
#include "BTS_CheonmaValidateTarget.generated.h"

class AAIController;
class UBlackboardComponent;

/**
 * 천마 AI 타겟 관리 Service
 *
 * 1. 현재 타겟의 사망 여부 검사
 * 2. 사망한 타겟 제거
 * 3. 실행 중인 스킬 중단
 * 4. 살아 있는 플레이어 재탐색
 * 5. Blackboard TargetActor 재등록
 *
 * BT_Cheonma의 MainSelector에서 사용한다.
 */
UCLASS()
class TAEGEUK_API UBTS_CheonmaValidateTarget
	: public UBTService
{
	GENERATED_BODY()

public:

	UBTS_CheonmaValidateTarget();

protected:

	virtual void TickNode(
		UBehaviorTreeComponent& OwnerComp,
		uint8* NodeMemory,
		float DeltaSeconds
	) override;

	// ==========================================
	// Blackboard
	// ==========================================

	UPROPERTY(EditAnywhere, Category = "Cheonma|AI")
	FName TargetActorKeyName = TEXT("TargetActor");

	UPROPERTY(EditAnywhere, Category = "Cheonma|AI")
	FName TargetLocationKeyName = TEXT("TargetLocation");

	// ==========================================
	// 타겟 재탐색
	// ==========================================

	// 재탐색할 최대 거리 (cm)
	UPROPERTY(
		EditAnywhere,
		Category = "Cheonma|AI|Target Recovery",
		meta = (ClampMin = "100.0")
	)
	float DetectionRadius = 5000.0f;

	// 벽 너머 플레이어 탐지 방지
	UPROPERTY(
		EditAnywhere,
		Category = "Cheonma|AI|Target Recovery"
	)
	bool bRequireLineOfSight = true;

private:

	// 현재 타겟이 없다면 주변의 살아 있는 플레이어 탐색
	void TryAcquireTarget(
		AAIController* AI,
		UBlackboardComponent* Blackboard
	);
};
