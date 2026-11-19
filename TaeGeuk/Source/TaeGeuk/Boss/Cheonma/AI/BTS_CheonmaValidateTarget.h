
#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTService.h"
#include "BTS_CheonmaValidateTarget.generated.h"

class AAIController;
class UBlackboardComponent;
class USoundBase;

/**
 * 천마 AI 타겟 관리 Service
 *
 * [기능]
 * 1. 현재 타겟의 사망 여부 검사
 * 2. 플레이어 사망 시 음성 재생
 * 3. 사망한 타겟 제거
 * 4. 실행 중인 스킬 및 AI 이동 중단
 * 5. 살아 있는 플레이어 재탐색
 * 6. 부활한 플레이어를 타겟으로 재등록
 *
 * BT_Cheonma의 MainSelector에 배치한다.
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
	// BT Service
	// ==========================================

	virtual void TickNode(
		UBehaviorTreeComponent& OwnerComp,
		uint8* NodeMemory,
		float DeltaSeconds
	) override;

	// ==========================================
	// Blackboard
	// ==========================================

	// 현재 공격 대상
	UPROPERTY(EditAnywhere, Category = "Cheonma|AI")
	FName TargetActorKeyName = TEXT("TargetActor");

	// 현재 추적 위치
	UPROPERTY(EditAnywhere, Category = "Cheonma|AI")
	FName TargetLocationKeyName = TEXT("TargetLocation");

	// ==========================================
	// 타겟 재탐색
	// ==========================================

	// 살아 있는 플레이어를 찾을 최대 거리
	UPROPERTY(
		EditAnywhere,
		Category = "Cheonma|AI|Target Recovery",
		meta = (ClampMin = "100.0")
	)
	float DetectionRadius = 5000.0f;

	// 벽 너머의 플레이어를 타겟으로 지정하지 않음
	UPROPERTY(
		EditAnywhere,
		Category = "Cheonma|AI|Target Recovery"
	)
	bool bRequireLineOfSight = true;

	// ==========================================
	// 천마 음성
	// ==========================================

	/**
	 * 플레이어 사망 감지 시 재생할 음성
	 *
	 * 추천:
	 * VO_Cheonma_TooSlow
	 *
	 * 한 번 사망을 감지하면 TargetActor를 제거하므로
	 * 동일한 사망 상태에 대해 반복 재생하지 않는다.
	 */
	UPROPERTY(
		EditAnywhere,
		Category = "Cheonma|Voice"
	)
	TObjectPtr<USoundBase> PlayerDeathVoice = nullptr;

private:

	// ==========================================
	// 타겟 재탐색
	// ==========================================

	// 현재 타겟이 없다면 주변의 살아 있는 플레이어 검색
	void TryAcquireTarget(
		AAIController* AI,
		UBlackboardComponent* Blackboard
	);

	// ==========================================
	// 음성 재생
	// ==========================================

	// 플레이어 사망 감지 음성
	void PlayPlayerDeathVoice(
		AAIController* AI
	) const;
};
