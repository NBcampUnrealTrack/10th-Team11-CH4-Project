
#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTTaskNode.h"
#include "BTT_CheonmaGanggi.generated.h"

class ACharacter;
class UAnimInstance;
class UAnimMontage;
class UNiagaraSystem;

/**
 * 천마강기 - 1페이즈에서 2페이즈로 전환
 *
 * 실행 조건:
 * - Blackboard Phase == 1
 * - Blackboard ShouldPhaseTransition == true
 *
 * 동작:
 * 1. 기존 이동 중단
 * 2. 5초 동안 일어나는 애니메이션
 * 3. 천마 중심 파동 발생
 * 4. 근처 플레이어 밀치기
 * 5. Blackboard Phase = 2
 * 6. ShouldPhaseTransition = false
 *
 * 실제 HP <= 1 판정은 기존 체력 시스템에서 한다.
 */
UCLASS()
class TAEGEUK_API UBTT_CheonmaGanggi : public UBTTaskNode
{
	GENERATED_BODY()

public:
	UBTT_CheonmaGanggi();

protected:
	virtual EBTNodeResult::Type ExecuteTask(
		UBehaviorTreeComponent& OwnerComp,
		uint8* NodeMemory
	) override;

	virtual void TickTask(
		UBehaviorTreeComponent& OwnerComp,
		uint8* NodeMemory,
		float DeltaSeconds
	) override;

	virtual EBTNodeResult::Type AbortTask(
		UBehaviorTreeComponent& OwnerComp,
		uint8* NodeMemory
	) override;

	// ========== 페이즈 ==========

	// 현재 페이즈를 저장하는 Int 블랙보드 키
	UPROPERTY(EditAnywhere, Category = "Ganggi|Blackboard")
	FName PhaseKeyName = TEXT("Phase");

	// 페이즈 전환 요청을 저장하는 Bool 키
	UPROPERTY(EditAnywhere, Category = "Ganggi|Blackboard")
	FName TransitionKeyName =
		TEXT("ShouldPhaseTransition");

	// 전환 후 페이즈 번호
	UPROPERTY(
		EditAnywhere,
		Category = "Ganggi|Blackboard",
		meta = (ClampMin = "2")
	)
	int32 NextPhase = 2;

	// ========== 애니메이션 ==========

	// 일어나며 강기를 모으는 몽타주
	UPROPERTY(EditAnywhere, Category = "Ganggi|Animation")
	TObjectPtr<UAnimMontage> GanggiMontage = nullptr;

	// ========== 시간 ==========

	UPROPERTY(
		EditAnywhere,
		Category = "Ganggi|Timing",
		meta = (ClampMin = "0.1")
	)
	float ChargeDuration = 5.0f;

	// ========== 파동 ==========

	// 파동이 영향을 주는 반경(cm)
	UPROPERTY(
		EditAnywhere,
		Category = "Ganggi|Shockwave",
		meta = (ClampMin = "0.0")
	)
	float ShockwaveRadius = 750.0f;

	// 수평으로 밀어내는 속도
	UPROPERTY(
		EditAnywhere,
		Category = "Ganggi|Shockwave",
		meta = (ClampMin = "0.0")
	)
	float KnockbackStrength = 1100.0f;

	// 살짝 공중으로 뜨게 하는 속도
	UPROPERTY(
		EditAnywhere,
		Category = "Ganggi|Shockwave",
		meta = (ClampMin = "0.0")
	)
	float KnockbackUpward = 250.0f;

	// 강기 파동 Niagara
	UPROPERTY(EditAnywhere, Category = "Ganggi|Effects")
	TObjectPtr<UNiagaraSystem> ShockwaveEffect = nullptr;

	// 범위를 확인할 디버그 구체
	UPROPERTY(EditAnywhere, Category = "Ganggi|Debug")
	bool bShowDebugRadius = true;

private:
	// 현재 강기 진행 시간
	float ElapsedTime = 0.0f;

	TWeakObjectPtr<ACharacter> BossRef;
	TWeakObjectPtr<UAnimInstance> AnimRef;

	// 5초가 끝나면 한 번만 파동을 생성
	void ExecuteShockwave();

	// 정상 종료/중단 시 몽타주 정리
	void Cleanup();
};
