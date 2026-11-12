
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
 * 천마 데스빔 BT Task
 *
 * - 시작 순간 플레이어 방향으로 1회 즉시 회전
 * - 차징 중 제한된 회전 속도로 플레이어 추적
 * - 발사 순간 현재 바라보는 방향 고정
 * - 발사 순간 플레이어에게 1회 피해
 * - 레이저 유지 후 공격 종료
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

	UPROPERTY(
		EditAnywhere,
		Category = "DeathBeam|Animation",
		meta = (ClampMin = "0.05")
	)
	float PoseRaiseDuration = 1.0f;

	UPROPERTY(
		EditAnywhere,
		Category = "DeathBeam|Animation",
		meta = (ClampMin = "0.1", ClampMax = "0.9")
	)
	float PoseHoldRatio = 0.65f;

	// =========================================
	// 조준
	// =========================================

	UPROPERTY(
		EditAnywhere,
		Category = "DeathBeam|Aiming",
		meta = (ClampMin = "0.1")
	)
	float AimDuration = 3.0f;

	// 초당 회전 각도
	UPROPERTY(
		EditAnywhere,
		Category = "DeathBeam|Aiming",
		meta = (ClampMin = "0.0", ClampMax = "90.0")
	)
	float RotationSpeed = 10.0f;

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

	UPROPERTY(
		EditAnywhere,
		Category = "DeathBeam|Laser",
		meta = (ClampMin = "1.0")
	)
	float LaserHitRadius = 35.0f;

	UPROPERTY(EditAnywhere, Category = "DeathBeam|Laser")
	FName MuzzleSocketName = TEXT("BeamSocket");

	UPROPERTY(EditAnywhere, Category = "DeathBeam|Laser")
	float FallbackMuzzleHeight = 100.0f;

	// =========================================
	// 디버그
	// =========================================

	UPROPERTY(EditAnywhere, Category = "DeathBeam|Debug")
	bool bShowDebugLaser = true;

private:
	// =========================================
	// 실행 상태
	// =========================================

	float AimElapsedTime = 0.0f;
	float LaserElapsedTime = 0.0f;
	float MontageHoldPosition = 0.0f;

	bool bActive = false;
	bool bFiring = false;
	bool bPoseHeld = false;

	FVector LockedStart = FVector::ZeroVector;
	FVector LockedTargetPoint = FVector::ZeroVector;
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

	void FaceTargetImmediately();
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
