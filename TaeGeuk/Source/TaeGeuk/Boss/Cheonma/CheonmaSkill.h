#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "Boss/Cheonma/CheonmaTypes.h"
#include "CheonmaSkill.generated.h"

class UAnimMontage;
class UDamageType;
class UCheonmaSkillComponent;

// 천마 스킬 하나의 공통 부분: 쿨다운, 사거리, 몽타주, 피해 판정.
// 스킬마다 상속해서 OnActivated에서 패턴을 진행하고, 끝나면 Finish를 부른다.
// 로직은 서버에서만 돈다.
UCLASS(Abstract, EditInlineNew, DefaultToInstanced, BlueprintType)
class TAEGEUK_API UCheonmaSkill : public UObject
{
	GENERATED_BODY()

public:
	ECheonmaSkill GetSkillType() const { return SkillType; }
	virtual UAnimMontage* GetMontage() const { return Montage; }

	// 컴포넌트 BeginPlay에서 한 번 불린다. 다른 스킬 이벤트를 구독할 때 쓴다.
	virtual void InitializeSkill() {}

	bool IsReady() const;
	bool IsInRange(const AActor* InTarget) const;

	void Activate(AActor* InTarget);
	void Cancel();
	void ResetCooldown();

	// 지금 피해를 주는 중이고, 패링 가능한 공격일 때만 true.
	bool CanBeParried() const { return bParryable && bResolvingHit && !bDeflected; }

	// 패링당했다. 남은 타격을 모두 취소하고 StunTime 뒤에 중단 상태로 끝난다.
	void Deflect(float StunTime);

	virtual UWorld* GetWorld() const override;

protected:
	// 스킬별 진행. 타이머로 판정을 예약하고 마지막에 Finish(false)를 부른다.
	virtual void OnActivated() PURE_VIRTUAL(UCheonmaSkill::OnActivated, );

	void Finish(bool bInterrupted);
	void ScheduleTimer(float Delay, TFunction<void()> Callback);

	// 보스 주변 Radius 안, 정면 기준 HalfAngleDeg 안의 플레이어에게 피해를 준다.
	// HalfAngleDeg가 180 이상이면 전방위. 맞은 액터들을 돌려준다.
	TArray<AActor*> ApplyHitInCone(float Radius, float HalfAngleDeg, float Damage, TSubclassOf<UDamageType> DamageTypeClass);

	// 판정 도중 패링당했으면 true. 판정 뒤 다음 타격을 예약하기 전에 확인한다.
	bool IsDeflected() const { return bDeflected; }

	// 보스에게서 멀어지는 방향으로 밀친다.
	void Knockback(AActor* Victim, float Strength) const;

	AActor* GetOwnerActor() const;
	UCheonmaSkillComponent* GetOwnerComponent() const;

	UPROPERTY(VisibleAnywhere, Category = "Cheonma")
	ECheonmaSkill SkillType = ECheonmaSkill::None;

	// 재사용 대기시간(초). 0이면 없음.
	UPROPERTY(EditAnywhere, Category = "Cheonma")
	float Cooldown = 0.f;

	// 타깃과의 거리가 이 범위 안일 때만 쓴다. MaxRange가 0이면 상한 없음.
	UPROPERTY(EditAnywhere, Category = "Cheonma")
	float MinRange = 0.f;

	UPROPERTY(EditAnywhere, Category = "Cheonma")
	float MaxRange = 0.f;

	// 마지막 판정 뒤 다음 행동까지 기다리는 시간(초).
	UPROPERTY(EditAnywhere, Category = "Cheonma")
	float RecoveryTime = 0.5f;

	UPROPERTY(EditAnywhere, Category = "Cheonma")
	TObjectPtr<UAnimMontage> Montage;

	// 플레이어가 패링할 수 있는 공격인지. 기본공격(신공)만 켠다.
	UPROPERTY(EditAnywhere, Category = "Cheonma")
	bool bParryable = false;

	// 판정 범위를 화면에 그린다. 이펙트가 붙기 전 테스트용.
	UPROPERTY(EditAnywhere, Category = "Cheonma|Debug")
	bool bDrawDebug = false;

	TWeakObjectPtr<AActor> Target;

private:
	void ClearTimers();

	double CooldownEndTime = 0.0;
	bool bActive = false;
	bool bDeflected = false;
	bool bResolvingHit = false;
	TArray<FTimerHandle> TimerHandles;
};
