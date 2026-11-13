
#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTTaskNode.h"
#include "BTT_CheonmaGanggi.generated.h"

class ACharacter;
class UNiagaraSystem;
class UAnimMontage;

UCLASS()
class TAEGEUK_API UBTT_CheonmaGanggi : public UBTTaskNode
{
	GENERATED_BODY()

public:
	UBTT_CheonmaGanggi();

protected:
	virtual EBTNodeResult::Type ExecuteTask(
		UBehaviorTreeComponent& OwnerComp,
		uint8* NodeMemory) override;

	virtual void TickTask(
		UBehaviorTreeComponent& OwnerComp,
		uint8* NodeMemory,
		float DeltaSeconds) override;

	virtual EBTNodeResult::Type AbortTask(
		UBehaviorTreeComponent& OwnerComp,
		uint8* NodeMemory) override;

	virtual void OnTaskFinished(
		UBehaviorTreeComponent& OwnerComp,
		uint8* NodeMemory,
		EBTNodeResult::Type TaskResult) override;

	// 강기 전체 몽타주
	UPROPERTY(EditAnywhere, Category = "Ganggi|Animation")
	TObjectPtr<UAnimMontage> GanggiMontage;

	// 몽타주 원본 속도 유지
	UPROPERTY(EditAnywhere, Category = "Ganggi|Animation")
	float MontagePlayRate = 1.0f;

	// 전체 실행 시간
	UPROPERTY(EditAnywhere, Category = "Ganggi|Timing")
	float TotalDuration = 10.33f;

	// 기 충전 이펙트 시작
	UPROPERTY(EditAnywhere, Category = "Ganggi|Timing")
	float ChargeStartTime = 7.30f;

	// 충격파가 터지는 시간
	UPROPERTY(EditAnywhere, Category = "Ganggi|Timing")
	float ExplosionTime = 8.90f;

	// 기 충전 이펙트
	UPROPERTY(EditAnywhere, Category = "Ganggi|Effects")
	TObjectPtr<UNiagaraSystem> ChargeEffect;

	// 폭발 이펙트
	UPROPERTY(EditAnywhere, Category = "Ganggi|Effects")
	TObjectPtr<UNiagaraSystem> ExplosionEffect;

	// 충격파 공격 반경 (cm)
	UPROPERTY(EditAnywhere, Category = "Ganggi|Shockwave")
	float KnockbackRadius = 750.0f;

	// 수평 넉백
	UPROPERTY(EditAnywhere, Category = "Ganggi|Shockwave")
	float KnockbackStrength = 1100.0f;

	// 위쪽 넉백
	UPROPERTY(EditAnywhere, Category = "Ganggi|Shockwave")
	float UpwardStrength = 250.0f;

private:
	void StartCharging();
	void ExecuteShockwave();
	void StopGanggiMontage();

	TWeakObjectPtr<ACharacter> BossCharacter;

	float StartWorldTime = 0.0f;

	bool bChargeStarted = false;
	bool bExplosionTriggered = false;
};
