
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
 * 천마 강기 - 2페이즈 전환 BT Task
 *
 * BT의 ShouldPhaseTransition 조건으로 실행을 제어한다.
 *
 * 동작:
 * 1. 천마 이동 중지
 * 2. 강기 몽타주 재생
 * 3. 5초 차징
 * 4. 충격파 및 플레이어 넉백
 * 5. HP 컴포넌트에 페이즈 전환 완료 요청
 * 6. 성공 시 2페이즈 무기 표시 및 유지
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

	// 강기 차징 시간
	UPROPERTY(EditAnywhere, Category = "Ganggi|Timing",
		meta = (ClampMin = "0.1"))
	float ChargeDuration = 5.0f;

	// 충격파 범위
	UPROPERTY(EditAnywhere, Category = "Ganggi|Shockwave",
		meta = (ClampMin = "0.0"))
	float ShockwaveRadius = 750.0f;

	// 수평 넉백
	UPROPERTY(EditAnywhere, Category = "Ganggi|Shockwave",
		meta = (ClampMin = "0.0"))
	float KnockbackStrength = 1100.0f;

	// 수직 넉백
	UPROPERTY(EditAnywhere, Category = "Ganggi|Shockwave",
		meta = (ClampMin = "0.0"))
	float KnockbackUpward = 250.0f;

	// 충격파 Niagara
	UPROPERTY(EditAnywhere, Category = "Ganggi|Effects")
	TObjectPtr<UNiagaraSystem> ShockwaveEffect = nullptr;

	// BP_Cheonma에 추가한 무기 컴포넌트 태그
	UPROPERTY(EditAnywhere, Category = "Ganggi|Weapon")
	FName Phase2WeaponTag = TEXT("Phase2Weapon");

	// 디버그 범위 표시
	UPROPERTY(EditAnywhere, Category = "Ganggi|Debug")
	bool bShowDebugRadius = true;

private:
	float ElapsedTime = 0.0f;

	TWeakObjectPtr<ACharacter> BossRef;
	TWeakObjectPtr<UAnimInstance> AnimRef;
	TWeakObjectPtr<UCheonmaHealthComponent> HealthRef;

	void ExecuteShockwave();
	void ShowPhase2Weapon();
	void Cleanup();
};
