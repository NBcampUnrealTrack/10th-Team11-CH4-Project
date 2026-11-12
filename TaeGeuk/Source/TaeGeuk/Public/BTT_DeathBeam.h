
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
 * 천마 데스빔
 *
 * 차징 → 느린 추적 조준 → 방향 고정
 * → 발사 및 피해 판정 → 레이저 유지 → 종료
 *
 * 플레이어를 향해 순간 회전하지 않으며,
 * 발사 순간의 보스 전방 방향을 유지한다.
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

	// 애니메이션
	UPROPERTY(EditAnywhere, Category = "DeathBeam|Animation")
	TObjectPtr<UAnimMontage> AttackMontage = nullptr;

	UPROPERTY(EditAnywhere, Category = "DeathBeam|Animation",
		meta = (ClampMin = "0.05"))
	float PoseRaiseDuration = 1.0f;

	UPROPERTY(EditAnywhere, Category = "DeathBeam|Animation",
		meta = (ClampMin = "0.1", ClampMax = "0.9"))
	float PoseHoldRatio = 0.65f;

	// 조준
	UPROPERTY(EditAnywhere, Category = "DeathBeam|Aiming",
		meta = (ClampMin = "0.1"))
	float AimDuration = 3.0f;

	// 기본 추적 속도를 90도/초로 변경
	UPROPERTY(EditAnywhere, Category = "DeathBeam|Aiming",
		meta = (ClampMin = "0.0", ClampMax = "90.0"))
	float RotationSpeed = 90.0f;

	UPROPERTY(EditAnywhere, Category = "DeathBeam|Aiming")
	float TargetAimHeightOffset = 0.0f;

	// 조준선
	UPROPERTY(EditAnywhere, Category = "DeathBeam|Indicator")
	TSubclassOf<AActor> IndicatorClass;

	// 이펙트
	UPROPERTY(EditAnywhere, Category = "DeathBeam|Effects")
	TObjectPtr<UNiagaraSystem> StartEffect = nullptr;

	UPROPERTY(EditAnywhere, Category = "DeathBeam|Effects")
	TObjectPtr<UNiagaraSystem> LaserEffect = nullptr;

	UPROPERTY(EditAnywhere, Category = "DeathBeam|Effects")
	TObjectPtr<UNiagaraSystem> ImpactEffect = nullptr;

	// 레이저
	UPROPERTY(EditAnywhere, Category = "DeathBeam|Laser",
		meta = (ClampMin = "0.01"))
	float LaserDuration = 1.5f;

	UPROPERTY(EditAnywhere, Category = "DeathBeam|Laser",
		meta = (ClampMin = "1.0"))
	float LaserRange = 100000.0f;

	UPROPERTY(EditAnywhere, Category = "DeathBeam|Laser",
		meta = (ClampMin = "0.0"))
	float LaserDamage = 50.0f;

	UPROPERTY(EditAnywhere, Category = "DeathBeam|Laser",
		meta = (ClampMin = "1.0"))
	float LaserHitRadius = 35.0f;

	UPROPERTY(EditAnywhere, Category = "DeathBeam|Laser")
	FName MuzzleSocketName = TEXT("BeamSocket");

	UPROPERTY(EditAnywhere, Category = "DeathBeam|Laser")
	float FallbackMuzzleHeight = 100.0f;

	// 디버그
	UPROPERTY(EditAnywhere, Category = "DeathBeam|Debug")
	bool bShowDebugLaser = true;

private:
	// 실행 상태
	float AimElapsedTime = 0.0f;
	float LaserElapsedTime = 0.0f;
	float MontageHoldPosition = 0.0f;

	bool bActive = false;
	bool bFiring = false;
	bool bPoseHeld = false;

	// 발사 시점에 고정되는 위치와 방향
	FVector LockedStart = FVector::ZeroVector;
	FVector LockedTargetPoint = FVector::ZeroVector;
	FVector LockedDirection = FVector::ZeroVector;

	// 객체 참조
	TWeakObjectPtr<ACharacter> BossRef;
	TWeakObjectPtr<AActor> TargetRef;
	TWeakObjectPtr<UAnimInstance> AnimRef;

	TWeakObjectPtr<AActor> IndicatorRef;

	TWeakObjectPtr<UNiagaraComponent> StartEffectRef;
	TWeakObjectPtr<UNiagaraComponent> LaserEffectRef;

	// 내부 함수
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
