
#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTTaskNode.h"
#include "BTT_CheonmaAbsorb.generated.h"

class ACharacter;
class UAnimInstance;
class UAnimMontage;
class UNiagaraSystem;
class UNiagaraComponent;

/**
 * 천마흡기공
 *
 * [동작]
 * 1. 원거리 플레이어 확인
 * 2. 1.5초간 플레이어 추적 및 타게팅
 * 3. 피해 15 적용, 플레이어 이동 제한
 * 4. 3초 동안 천마 쪽으로 끌어당김
 * 5. 그랩 종료 후 이동 복구
 *
 * 이 Task는 하나의 플레이어를 대상으로 한다.
 */
UCLASS()
class TAEGEUK_API UBTT_CheonmaAbsorb : public UBTTaskNode
{
	GENERATED_BODY()

public:
	UBTT_CheonmaAbsorb();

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

	// 타게팅 중 천마가 사용할 애니메이션
	UPROPERTY(EditAnywhere, Category = "Absorb|Animation")
	TObjectPtr<UAnimMontage> AbsorbMontage = nullptr;

	// 타게팅 시간
	UPROPERTY(
		EditAnywhere,
		Category = "Absorb|Timing",
		meta = (ClampMin = "0.1")
	)
	float TargetingDuration = 1.5f;

	// 플레이어를 붙잡고 유지하는 시간
	UPROPERTY(
		EditAnywhere,
		Category = "Absorb|Timing",
		meta = (ClampMin = "0.1")
	)
	float GrabDuration = 3.0f;

	// 한 번 적용할 피해
	UPROPERTY(
		EditAnywhere,
		Category = "Absorb|Combat",
		meta = (ClampMin = "0.0")
	)
	float GrabDamage = 15.0f;

	// 원거리 공격이므로 이 거리 이상일 때만 시작
	UPROPERTY(
		EditAnywhere,
		Category = "Absorb|Range",
		meta = (ClampMin = "0.0")
	)
	float MinimumRange = 600.0f;

	// 최대 공격 거리. 0이면 최대 거리 제한 없음
	UPROPERTY(
		EditAnywhere,
		Category = "Absorb|Range",
		meta = (ClampMin = "0.0")
	)
	float MaximumRange = 2500.0f;

	// 천마 앞으로 끌려올 때 유지할 최소 간격
	UPROPERTY(
		EditAnywhere,
		Category = "Absorb|Movement",
		meta = (ClampMin = "0.0")
	)
	float StopDistance = 160.0f;

	// 끌어당기는 보간 속도
	UPROPERTY(
		EditAnywhere,
		Category = "Absorb|Movement",
		meta = (ClampMin = "0.1")
	)
	float PullSpeed = 4.0f;

	// 조준 중 천마의 초당 회전 각도
	UPROPERTY(
		EditAnywhere,
		Category = "Absorb|Movement",
		meta = (ClampMin = "0.0")
	)
	float RotationSpeed = 360.0f;

	// 타게팅 중 나타날 Niagara
	UPROPERTY(EditAnywhere, Category = "Absorb|Effects")
	TObjectPtr<UNiagaraSystem> TargetingEffect = nullptr;

	// 플레이어를 붙잡는 동안 나타날 Niagara
	UPROPERTY(EditAnywhere, Category = "Absorb|Effects")
	TObjectPtr<UNiagaraSystem> GrabEffect = nullptr;

private:
	enum class EAbsorbState : uint8
	{
		Targeting,
		Grabbing
	};

	EAbsorbState State = EAbsorbState::Targeting;

	float ElapsedTime = 0.0f;
	bool bMovementLocked = false;

	// 원래 플레이어 이동 모드 보관
	uint8 SavedMovementMode = 0;
	uint8 SavedCustomMovementMode = 0;

	TWeakObjectPtr<ACharacter> BossRef;
	TWeakObjectPtr<ACharacter> TargetRef;
	TWeakObjectPtr<UAnimInstance> AnimRef;

	TWeakObjectPtr<UNiagaraComponent> TargetingEffectRef;
	TWeakObjectPtr<UNiagaraComponent> GrabEffectRef;

	// 유효한 공격 거리인지 확인
	bool IsTargetInRange() const;

	// 타게팅 중 플레이어를 향해 회전
	void RotateTowardTarget(float DeltaSeconds);

	// 타게팅 종료 → 그랩 시작
	bool BeginGrab();

	// 플레이어를 천마 쪽으로 끌어당김
	void UpdateGrab(float DeltaSeconds);

	// 이동 모드를 기존 상태로 복구
	void ReleaseGrab();

	// 생성한 Niagara / 애니메이션 정리
	void Cleanup();
};
