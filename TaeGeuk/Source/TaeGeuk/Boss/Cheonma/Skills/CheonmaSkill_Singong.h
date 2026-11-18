
#pragma once

#include "CoreMinimal.h"
#include "Boss/Cheonma/CheonmaSkill.h"
#include "TimerManager.h"
#include "CheonmaSkill_Singong.generated.h"

class ACharacter;
class AActor;
class UAnimMontage;
class UCharacterMovementComponent;

/**
 * 천마신공
 *
 * 앞으로 전진하면서 3연타 공격을 수행한다.
 *
 * [공격 시간]
 * 1타 : 0.8초
 * 2타 : 2.4초
 * 3타 : 3.2초
 *
 * [이동 방식]
 * 애니메이션 Root Motion으로 전진한다.
 * RootMotionTranslationScale을 이용하여 전진 거리를 조절한다.
 *
 * [주의]
 * SetActorLocation으로 위치를 강제 변경하지 않는다.
 * 위치 저장 후 복귀하는 로직을 사용하지 않는다.
 */
UCLASS()
class TAEGEUK_API UCheonmaSkill_Singong : public UCheonmaSkill
{
	GENERATED_BODY()

public:

	UCheonmaSkill_Singong();

	virtual UAnimMontage* GetMontage() const override;

	virtual void InitializeSkill() override;

protected:

	virtual void OnActivated() override;

	// ==========================================
	// Animation
	// ==========================================

	// 2페이즈 발검 상태에서 사용할 몽타주
	UPROPERTY(
		EditAnywhere,
		Category = "Cheonma|Singong|Animation"
	)
	TObjectPtr<UAnimMontage> SwordMontage = nullptr;

	// ==========================================
	// Combat
	// ==========================================

	// 각 공격 사이의 시간 간격
	UPROPERTY(
		EditAnywhere,
		Category = "Cheonma|Singong|Combat"
	)
	TArray<float> HitIntervals;

	// 공격 반경
	UPROPERTY(
		EditAnywhere,
		Category = "Cheonma|Singong|Combat",
		meta = (ClampMin = "0.0")
	)
	float HitRadius = 250.0f;

	// 부채꼴 공격의 절반 각도
	UPROPERTY(
		EditAnywhere,
		Category = "Cheonma|Singong|Combat",
		meta = (ClampMin = "0.0", ClampMax = "180.0")
	)
	float HitHalfAngle = 60.0f;

	// 타격당 피해량
	UPROPERTY(
		EditAnywhere,
		Category = "Cheonma|Singong|Combat",
		meta = (ClampMin = "0.0")
	)
	float DamagePerHit = 15.0f;

	// 일반 타격 넉백
	UPROPERTY(
		EditAnywhere,
		Category = "Cheonma|Singong|Combat",
		meta = (ClampMin = "0.0")
	)
	float KnockbackStrength = 150.0f;

	// 마지막 타격 넉백
	UPROPERTY(
		EditAnywhere,
		Category = "Cheonma|Singong|Combat",
		meta = (ClampMin = "0.0")
	)
	float FinalKnockbackStrength = 800.0f;

	// 마지막 타격 데미지 타입
	UPROPERTY(
		EditAnywhere,
		Category = "Cheonma|Singong|Combat"
	)
	TSubclassOf<UDamageType> FinalHitDamageType;

	// ==========================================
	// Root Motion
	// ==========================================

	/**
	 * 천마신공 전진 이동 배율
	 *
	 * 0.5 = 애니메이션 이동량 50%
	 * 1.0 = 애니메이션 이동량 100%
	 * 1.5 = 애니메이션 이동량 150%
	 * 2.0 = 애니메이션 이동량 200%
	 * 3.0 = 애니메이션 이동량 300%
	 *
	 * 기본값 : 1.5
	 * 최대값 : 3.0
	 *
	 * 실제 이동량은 충돌 및 애니메이션에 따라 달라진다.
	 */
	UPROPERTY(
		EditAnywhere,
		Category = "Cheonma|Singong|RootMotion",
		meta = (ClampMin = "0.0", ClampMax = "3.0")
	)
	float RootMotionTranslationScale = 1.5f;

	// ==========================================
	// Tracking
	// ==========================================

	// 타격 직전 플레이어를 추적하는 시간
	UPROPERTY(
		EditAnywhere,
		Category = "Cheonma|Singong|Tracking",
		meta = (ClampMin = "0.0")
	)
	float AimDuration = 0.3f;

	// 플레이어를 향한 회전 속도
	UPROPERTY(
		EditAnywhere,
		Category = "Cheonma|Singong|Tracking",
		meta = (ClampMin = "0.0")
	)
	float RotationSpeed = 240.0f;

	// 타겟 방향 갱신 간격
	UPROPERTY(
		EditAnywhere,
		Category = "Cheonma|Singong|Tracking",
		meta = (ClampMin = "0.01")
	)
	float AimUpdateInterval = 0.02f;

	// Blackboard 타겟 키
	UPROPERTY(
		EditAnywhere,
		Category = "Cheonma|Singong|Tracking"
	)
	FName TargetActorKey = TEXT("TargetActor");

private:

	// ==========================================
	// 공격
	// ==========================================

	void ScheduleNextHit(int32 HitIndex);

	void DoHit(int32 HitIndex);

	// ==========================================
	// 타겟 추적
	// ==========================================

	void StartAim();

	void UpdateAim();

	void StopAim();

	AActor* GetAimTarget() const;

	// ==========================================
	// Root Motion 제어
	// ==========================================

	void BeginControlledRootMotion();

	void RestoreMovementSettings();

	// ==========================================
	// 스킬 종료 이벤트
	// ==========================================

	UFUNCTION()
	void HandleSkillFinished(
		ECheonmaSkill FinishedSkill,
		bool bInterrupted
	);

	// ==========================================
	// 내부 상태
	// ==========================================

	FTimerHandle AimTimerHandle;

	float LastAimUpdateTime = 0.0f;

	// 스킬 이전 설정 백업
	TWeakObjectPtr<ACharacter> MovementOwner;

	float SavedRootMotionScale = 1.0f;

	bool bSavedOrientRotationToMovement = false;

	bool bSavedUseControllerDesiredRotation = false;

	bool bSavedUseControllerRotationYaw = false;

	bool bMovementSettingsSaved = false;

	// 이동 거리 확인용
	FVector StartLocation = FVector::ZeroVector;
};
