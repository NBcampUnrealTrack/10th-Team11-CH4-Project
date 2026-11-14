
#pragma once

#include "CoreMinimal.h"
#include "Boss/Cheonma/CheonmaSkill.h"
#include "TimerManager.h"
#include "CheonmaSkill_Singong.generated.h"

// 천마신공: 3연타 근접 공격
// 1타 0.8초 / 2타 2.4초 / 3타 3.2초
// 각 타격 직전 플레이어 방향으로 회전 보정
// 마지막 타격은 강한 넉백과 넘어짐 적용
// 1페이즈 권법 / 2페이즈 검 몽타주 사용
UCLASS()
class TAEGEUK_API UCheonmaSkill_Singong : public UCheonmaSkill
{
	GENERATED_BODY()

public:
	UCheonmaSkill_Singong();

	// 현재 무기 상태에 맞는 몽타주 반환
	virtual UAnimMontage* GetMontage() const override;

	// 스킬 초기화
	virtual void InitializeSkill() override;

protected:
	// 스킬 발동
	virtual void OnActivated() override;

	// ===== 애니메이션 =====

	// 2페이즈 검 몽타주
	UPROPERTY(EditAnywhere, Category = "Cheonma|Singong")
	TObjectPtr<UAnimMontage> SwordMontage;

	// ===== 공격 설정 =====

	// 각 타격까지의 상대 시간
	// 실제 타격: 0.8 / 2.4 / 3.2초
	UPROPERTY(EditAnywhere, Category = "Cheonma|Singong")
	TArray<float> HitIntervals;

	// 공격 반경
	UPROPERTY(EditAnywhere, Category = "Cheonma|Singong")
	float HitRadius = 250.f;

	// 전방 공격 판정 반각
	UPROPERTY(EditAnywhere, Category = "Cheonma|Singong")
	float HitHalfAngle = 60.f;

	// 타격당 데미지
	UPROPERTY(EditAnywhere, Category = "Cheonma|Singong")
	float DamagePerHit = 15.f;

	// 일반 타격 넉백
	UPROPERTY(EditAnywhere, Category = "Cheonma|Singong")
	float KnockbackStrength = 150.f;

	// 마지막 타격 넉백
	UPROPERTY(EditAnywhere, Category = "Cheonma|Singong")
	float FinalKnockbackStrength = 800.f;

	// 마지막 타격의 피해 타입
	UPROPERTY(EditAnywhere, Category = "Cheonma|Singong")
	TSubclassOf<UDamageType> FinalHitDamageType;

	// ===== 플레이어 방향 보정 =====

	// 타격 직전에 플레이어를 추적하는 시간
	UPROPERTY(
		EditAnywhere,
		Category = "Cheonma|Singong|Tracking",
		meta = (ClampMin = "0.0")
	)
	float AimDuration = 0.3f;

	// 초당 최대 회전 각도
	UPROPERTY(
		EditAnywhere,
		Category = "Cheonma|Singong|Tracking",
		meta = (ClampMin = "0.0")
	)
	float RotationSpeed = 240.f;

	// 회전 갱신 주기
	UPROPERTY(
		EditAnywhere,
		Category = "Cheonma|Singong|Tracking",
		meta = (ClampMin = "0.01")
	)
	float AimUpdateInterval = 0.02f;

	// Blackboard 타겟 키
	UPROPERTY(EditAnywhere, Category = "Cheonma|Singong|Tracking")
	FName TargetActorKey = TEXT("TargetActor");

private:
	// 다음 타격 예약
	void ScheduleNextHit(int32 HitIndex);

	// 방향 보정 시작
	void StartAim();

	// 플레이어 방향으로 회전
	void UpdateAim();

	// 방향 보정 종료
	void StopAim();

	// Blackboard에서 타겟 가져오기
	AActor* GetAimTarget() const;

	// 실제 타격
	void DoHit(int32 HitIndex);

	// 스킬 종료 이벤트
	UFUNCTION()
	void HandleSkillFinished(
		ECheonmaSkill FinishedSkill,
		bool bInterrupted
	);

	// 방향 보정용 반복 타이머
	FTimerHandle AimTimerHandle;
};
