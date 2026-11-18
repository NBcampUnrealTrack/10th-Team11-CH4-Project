
#pragma once

#include "CoreMinimal.h"
#include "Boss/Cheonma/CheonmaSkill.h"
#include "TimerManager.h"
#include "CheonmaSkill_Singong.generated.h"

class ACharacter;
class AActor;
class UAnimMontage;

/**
 * 천마신공
 *
 * 1타 : 0.8초
 * 2타 : 2.4초
 * 3타 : 3.2초
 *
 * 이동 처리
 * - 몽타주 Root Motion으로 Capsule 전진
 * - C++에서 별도 위치 이동을 실행하지 않음
 * - 스킬 시작 시 AI 이동 요청 중단
 * - 스킬 종료 후 이동 설정 복원
 * - 전진한 최종 위치를 유지
 */
UCLASS()
class TAEGEUK_API UCheonmaSkill_Singong
	: public UCheonmaSkill
{
	GENERATED_BODY()

public:
	UCheonmaSkill_Singong();

	virtual UAnimMontage* GetMontage() const override;
	virtual void InitializeSkill() override;

protected:
	virtual void OnActivated() override;

	// ==========================================
	// 애니메이션
	// ==========================================

	UPROPERTY(EditAnywhere, Category = "Cheonma|Singong|Animation")
	TObjectPtr<UAnimMontage> SwordMontage = nullptr;

	// ==========================================
	// 공격
	// ==========================================

	UPROPERTY(EditAnywhere, Category = "Cheonma|Singong|Combat")
	TArray<float> HitIntervals;

	UPROPERTY(EditAnywhere, Category = "Cheonma|Singong|Combat",
		meta = (ClampMin = "0.0"))
	float HitRadius = 250.f;

	UPROPERTY(EditAnywhere, Category = "Cheonma|Singong|Combat",
		meta = (ClampMin = "0.0", ClampMax = "180.0"))
	float HitHalfAngle = 60.f;

	UPROPERTY(EditAnywhere, Category = "Cheonma|Singong|Combat",
		meta = (ClampMin = "0.0"))
	float DamagePerHit = 15.f;

	UPROPERTY(EditAnywhere, Category = "Cheonma|Singong|Combat",
		meta = (ClampMin = "0.0"))
	float KnockbackStrength = 150.f;

	UPROPERTY(EditAnywhere, Category = "Cheonma|Singong|Combat",
		meta = (ClampMin = "0.0"))
	float FinalKnockbackStrength = 800.f;

	UPROPERTY(EditAnywhere, Category = "Cheonma|Singong|Combat")
	TSubclassOf<UDamageType> FinalHitDamageType;

	// ==========================================
	// Root Motion
	// ==========================================

	// 애니메이션 전진 거리 배율
	//
	// 1.0 = 애니메이션 이동량 100%
	// 0.5 = 애니메이션 이동량 50%
	// 0.35 = 애니메이션 이동량 35%
	//
	// 0으로 만들면 전진이 사라지므로
	// 최소값을 0.05로 제한한다.
	UPROPERTY(EditAnywhere, Category = "Cheonma|Singong|RootMotion",
		meta = (ClampMin = "0.05", ClampMax = "1.0"))
	float RootMotionTranslationScale = 0.35f;

	// ==========================================
	// 방향 보정
	// ==========================================

	UPROPERTY(EditAnywhere, Category = "Cheonma|Singong|Tracking",
		meta = (ClampMin = "0.0"))
	float AimDuration = 0.3f;

	UPROPERTY(EditAnywhere, Category = "Cheonma|Singong|Tracking",
		meta = (ClampMin = "0.0"))
	float RotationSpeed = 240.f;

	UPROPERTY(EditAnywhere, Category = "Cheonma|Singong|Tracking",
		meta = (ClampMin = "0.01"))
	float AimUpdateInterval = 0.02f;

	UPROPERTY(EditAnywhere, Category = "Cheonma|Singong|Tracking")
	FName TargetActorKey = TEXT("TargetActor");

private:
	// ==========================================
	// 공격 처리
	// ==========================================

	void ScheduleNextHit(int32 HitIndex);
	void DoHit(int32 HitIndex);

	// ==========================================
	// 방향 보정
	// ==========================================

	AActor* GetAimTarget() const;

	void StartAim();
	void UpdateAim();
	void StopAim();

	// ==========================================
	// Root Motion 제어
	// ==========================================

	void BeginControlledRootMotion();
	void RestoreMovementSettings();

	// ==========================================
	// 스킬 종료
	// ==========================================

	UFUNCTION()
	void HandleSkillFinished(
		ECheonmaSkill FinishedSkill,
		bool bInterrupted
	);

	// ==========================================
	// 타이머
	// ==========================================

	FTimerHandle AimTimerHandle;
	float LastAimUpdateTime = 0.f;

	// ==========================================
	// 이동 설정 저장
	// ==========================================

	TWeakObjectPtr<ACharacter> MovementOwner;

	float SavedRootMotionScale = 1.f;

	bool bSavedOrientRotationToMovement = false;
	bool bSavedUseControllerDesiredRotation = false;
	bool bSavedUseControllerRotationYaw = false;

	bool bMovementSettingsSaved = false;

	FVector StartLocation = FVector::ZeroVector;
};
