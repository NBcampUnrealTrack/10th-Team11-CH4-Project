
#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTTaskNode.h"
#include "BTT_CheonmaGanggi.generated.h"

class ACharacter;
class UAnimInstance;
class UAnimMontage;
class UNiagaraSystem;
class UCheonmaHealthComponent;

/**
 * 천마강기 페이즈 전환 BT Task
 *
 * 실행 조건:
 * HealthComponent의 Phase == 1
 * 그리고 IsTransitionPending() == true
 *
 * 동작:
 * - 천마 이동 중지
 * - 5초 동안 준비 애니메이션
 * - 주변 플레이어에게 파동과 넉백
 * - 체력 컴포넌트에 페이즈 전환 완료 요청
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

	// 강기 준비 애니메이션
	UPROPERTY(EditAnywhere, Category = "Ganggi|Animation")
	TObjectPtr<UAnimMontage> GanggiMontage = nullptr;

	// 5초 준비
	UPROPERTY(EditAnywhere, Category = "Ganggi|Timing",
		meta = (ClampMin = "0.1"))
	float ChargeDuration = 5.0f;

	// 파동 반경(cm)
	UPROPERTY(EditAnywhere, Category = "Ganggi|Shockwave",
		meta = (ClampMin = "0.0"))
	float ShockwaveRadius = 750.0f;

	// 수평 밀치기 세기
	UPROPERTY(EditAnywhere, Category = "Ganggi|Shockwave",
		meta = (ClampMin = "0.0"))
	float KnockbackStrength = 1100.0f;

	// 수직 밀치기 세기
	UPROPERTY(EditAnywhere, Category = "Ganggi|Shockwave",
		meta = (ClampMin = "0.0"))
	float KnockbackUpward = 250.0f;

	// 강기 파동 Niagara
	UPROPERTY(EditAnywhere, Category = "Ganggi|Effects")
	TObjectPtr<UNiagaraSystem> ShockwaveEffect = nullptr;

	// 테스트용 충돌 범위 표시
	UPROPERTY(EditAnywhere, Category = "Ganggi|Debug")
	bool bShowDebugRadius = true;

private:
	// 진행 시간
	float ElapsedTime = 0.0f;

	// 실행 중 참조
	TWeakObjectPtr<ACharacter> BossRef;
	TWeakObjectPtr<UAnimInstance> AnimRef;
	TWeakObjectPtr<UCheonmaHealthComponent> HealthRef;

	void ExecuteShockwave();

	void Cleanup();
};
