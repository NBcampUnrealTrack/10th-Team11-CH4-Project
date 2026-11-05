
#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTTaskNode.h"
#include "BTT_DeathBeam.generated.h"

class AActor;
class ACharacter;
class UAnimInstance;
class UAnimMontage;
class UBehaviorTreeComponent;
class UNiagaraComponent;
class UNiagaraSystem;

/**
 * 천마 데스빔 공격
 *
 * [공격 흐름]
 * 차징 시작 → 손 들기 → 자세 고정
 * → 플레이어 몸통 방향 확정 → 레이저 발사
 * → 레이저 유지 → 공격 종료
 *
 * 레이저는 천마의 BeamSocket에서 시작한다.
 * 플레이어의 몸통 중심을 조준하며,
 * 발사 순간 방향과 시작점을 고정한다.
 */
UCLASS()
class TAEGEUK_API UBTT_DeathBeam : public UBTTaskNode
{
	GENERATED_BODY()

public:
	UBTT_DeathBeam();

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

	UPROPERTY(EditAnywhere, Category = "DeathBeam|Animation")
	TObjectPtr<UAnimMontage> AttackMontage = nullptr;

	// 손을 들어 올리는 데 걸리는 시간
	UPROPERTY(
		EditAnywhere,
		Category = "DeathBeam|Animation",
		meta = (ClampMin = "0.05")
	)
	float PoseRaiseDuration = 1.0f;

	// 몽타주에서 자세를 고정할 위치
	// 0.65 = 전체 재생 구간의 65%
	UPROPERTY(
		EditAnywhere,
		Category = "DeathBeam|Animation",
		meta = (ClampMin = "0.1", ClampMax = "0.9")
	)
	float PoseHoldRatio = 0.65f;

	// =========================================
	// 조준
	// =========================================

	// 전체 기 모으기 시간
	UPROPERTY(
		EditAnywhere,
		Category = "DeathBeam|Aiming",
		meta = (ClampMin = "0.1")
	)
	float AimDuration = 3.0f;

	// 초당 회전 속도
	UPROPERTY(
		EditAnywhere,
		Category = "DeathBeam|Aiming",
		meta = (ClampMin = "0.0")
	)
	float RotationSpeed = 360.0f;

	// 플레이어 충돌 캡슐 중심에서의 높이 보정
	UPROPERTY(EditAnywhere, Category = "DeathBeam|Aiming")
	float TargetAimHeightOffset = 0.0f;

	// =========================================
	// 조준선
	// =========================================

	UPROPERTY(EditAnywhere, Category = "DeathBeam|Indicator")
	TSubclassOf<AActor> IndicatorClass;

	// =========================================
	// Niagara
	// =========================================

	UPROPERTY(EditAnywhere, Category = "DeathBeam|Effects")
	TObjectPtr<UNiagaraSystem> StartEffect = nullptr;

	UPROPERTY(EditAnywhere, Category = "DeathBeam|Effects")
	TObjectPtr<UNiagaraSystem> LaserEffect = nullptr;

	UPROPERTY(EditAnywhere, Category = "DeathBeam|Effects")
	TObjectPtr<UNiagaraSystem> ImpactEffect = nullptr;

	// =========================================
	// 레이저
	// =========================================

	UPROPERTY(
		EditAnywhere,
		Category = "DeathBeam|Laser",
		meta = (ClampMin = "0.01")
	)
	float LaserDuration = 1.5f;

	UPROPERTY(
		EditAnywhere,
		Category = "DeathBeam|Laser",
		meta = (ClampMin = "1.0")
	)
	float LaserRange = 100000.0f;

	UPROPERTY(
		EditAnywhere,
		Category = "DeathBeam|Laser",
		meta = (ClampMin = "0.0")
	)
	float LaserDamage = 50.0f;

	// 천마의 손끝 소켓
	UPROPERTY(EditAnywhere, Category = "DeathBeam|Laser")
	FName MuzzleSocketName = TEXT("BeamSocket");

	// 소켓을 찾지 못할 경우 사용하는 예비 높이
	UPROPERTY(EditAnywhere, Category = "DeathBeam|Laser")
	float FallbackMuzzleHeight = 100.0f;

	// =========================================
	// 디버그
	// =========================================

	UPROPERTY(EditAnywhere, Category = "DeathBeam|Debug")
	bool bShowDebugLaser = true;

private:
	// =========================================
	// 공격 실행 상태
	// =========================================

	float AimElapsedTime = 0.0f;
	float LaserElapsedTime = 0.0f;
	float MontageHoldPosition = 0.0f;

	bool bActive = false;
	bool bFiring = false;
	bool bPoseHeld = false;

	// 발사 순간 고정된 실제 시작점
	FVector LockedStart = FVector::ZeroVector;

	// 발사 순간 고정된 몸통 조준점
	FVector LockedTargetPoint = FVector::ZeroVector;

	// 발사 순간 고정된 3D 방향
	FVector LockedDirection = FVector::ZeroVector;

	// =========================================
	// 실행 중 객체 참조
	// =========================================

	TWeakObjectPtr<ACharacter> BossRef;
	TWeakObjectPtr<AActor> TargetRef;
	TWeakObjectPtr<UAnimInstance> AnimRef;

	TWeakObjectPtr<AActor> IndicatorRef;

	TWeakObjectPtr<UNiagaraComponent> StartEffectRef;
	TWeakObjectPtr<UNiagaraComponent> LaserEffectRef;

	// =========================================
	// 내부 함수
	// =========================================

	bool StartChargeMontage();
	bool UpdateChargeMontage();
	bool HoldChargePose();

	void UpdateAimRotation(float DeltaSeconds);
	bool BeginFiring();

	FVector GetLaserStartLocation() const;
	FVector GetTargetAimLocation() const;

	void FireLaser();

	bool SpawnIndicator();
	void DestroyIndicator();

	void SpawnStartEffect();
	void StopStartEffect();
	void StopLaserEffect();

	void Cleanup();
};
