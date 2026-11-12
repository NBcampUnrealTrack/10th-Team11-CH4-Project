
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
 * - HealthComponent Phase == 1
 * - IsTransitionPending() == true
 *
 * 동작:
 * 1. 천마 이동 중지
 * 2. 준비 몽타주 재생
 * 3. 5초 차징
 * 4. 충격파 및 플레이어 넉백
 * 5. Phase 2 전환 확정
 * 6. 오른손 무기 표시
 *
 * 무기는 페이즈 전환에 성공한 후부터
 * 2페이즈 내내 표시 상태를 유지한다.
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

	// =========================================
	// 애니메이션
	// =========================================

	UPROPERTY(EditAnywhere, Category = "Ganggi|Animation")
	TObjectPtr<UAnimMontage> GanggiMontage = nullptr;

	// =========================================
	// 차징 시간
	// =========================================

	UPROPERTY(
		EditAnywhere,
		Category = "Ganggi|Timing",
		meta = (ClampMin = "0.1")
	)
	float ChargeDuration = 5.0f;

	// =========================================
	// 충격파
	// =========================================

	UPROPERTY(
		EditAnywhere,
		Category = "Ganggi|Shockwave",
		meta = (ClampMin = "0.0")
	)
	float ShockwaveRadius = 750.0f;

	UPROPERTY(
		EditAnywhere,
		Category = "Ganggi|Shockwave",
		meta = (ClampMin = "0.0")
	)
	float KnockbackStrength = 1100.0f;

	UPROPERTY(
		EditAnywhere,
		Category = "Ganggi|Shockwave",
		meta = (ClampMin = "0.0")
	)
	float KnockbackUpward = 250.0f;

	// =========================================
	// Niagara
	// =========================================

	UPROPERTY(EditAnywhere, Category = "Ganggi|Effects")
	TObjectPtr<UNiagaraSystem> ShockwaveEffect = nullptr;

	// =========================================
	// 2페이즈 무기
	// =========================================

	// BP_Cheonma의 무기 컴포넌트에 지정한 태그
	UPROPERTY(EditAnywhere, Category = "Ganggi|Weapon")
	FName Phase2WeaponTag = TEXT("Phase2Weapon");

	// =========================================
	// 디버그
	// =========================================

	UPROPERTY(EditAnywhere, Category = "Ganggi|Debug")
	bool bShowDebugRadius = true;

private:
	// =========================================
	// 실행 상태
	// =========================================

	float ElapsedTime = 0.0f;

	TWeakObjectPtr<ACharacter> BossRef;
	TWeakObjectPtr<UAnimInstance> AnimRef;
	TWeakObjectPtr<UCheonmaHealthComponent> HealthRef;

	// 충격파 생성 및 넉백
	void ExecuteShockwave();

	// 2페이즈 무기 표시
	void ShowPhase2Weapon();

	// 태스크 정리
	void Cleanup();
};
