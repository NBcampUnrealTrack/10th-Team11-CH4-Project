
#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTService.h"
#include "BTS_CheonmaValidateTarget.generated.h"

/**
 * 천마 AI 사망 타겟 검증 Service
 *
 * 기능
 * 1. Blackboard의 TargetActor 확인
 * 2. 플레이어 사망 여부 확인
 * 3. 사망한 플레이어 타겟 제거
 * 4. 기존 추적 위치 제거
 * 5. 현재 스킬 및 AI 이동 중단
 *
 * BT_Cheonma의 MainSelector에 추가한다.
 */
UCLASS()
class TAEGEUK_API UBTS_CheonmaValidateTarget
	: public UBTService
{
	GENERATED_BODY()

public:
	UBTS_CheonmaValidateTarget();

protected:
	// ==========================================
	// BT Service Tick
	// ==========================================

	virtual void TickNode(
		UBehaviorTreeComponent& OwnerComp,
		uint8* NodeMemory,
		float DeltaSeconds
	) override;

	// ==========================================
	// Blackboard 설정
	// ==========================================

	// 현재 공격 대상
	UPROPERTY(EditAnywhere, Category = "Cheonma|AI")
	FName TargetActorKeyName = TEXT("TargetActor");

	// 현재 추적 목적지
	UPROPERTY(EditAnywhere, Category = "Cheonma|AI")
	FName TargetLocationKeyName = TEXT("TargetLocation");
};
