#pragma once

#include "CoreMinimal.h"
#include "Enemy/EnemyCharacter.h"
#include "EnemyChargerCharacter.generated.h"

class UAnimMontage;

// 느리게 걸어와 휘두르다가 한 번씩 일직선으로 돌진하는 중갑 적.
// 기본 공격은 일반 적의 근접 공격(Enemy|Attack 묶음)이고, 특수 공격이 돌진(Enemy|Charge 묶음)이다.
// 돌진은 예비동작 뒤 방향을 고정한 채 달려서 경로에 닿은 플레이어를 치고 그 자리에서 멈춘다. 아무도 못 맞히면 끝까지 달린다.
// BT_EnemyCharger가 돌진할 수 있으면(거리, 쿨타임, 길) 돌진을, 아니면 걸어가서 휘두르기를 고른다.
UCLASS()
class TAEGEUK_API AEnemyChargerCharacter : public AEnemyCharacter
{
	GENERATED_BODY()

public:
	AEnemyChargerCharacter();

	virtual bool CanAttack(const AActor* Target) const override;
	virtual bool TryAttack(AActor* Target) override;

	// 돌진할 수 있는지. 거리가 맞고, 쿨타임이 끝났고, 타깃까지 길이 뚫려 있어야 한다.
	virtual bool CanSpecialAttack(const AActor* Target) const override;
	virtual bool TrySpecialAttack(AActor* Target) override;

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void DoAttackHit() override;

	// 돌진할 때는 달리는 길을 직사각형으로 그린다.
	virtual bool GetAttackIndicatorShape(float& OutRadius, float& OutHalfAngle, float& OutHalfWidth) const override;

	// 타깃이 이 거리 범위 안에 있어야 돌진한다. 더 가까우면 걸어가서 휘두른다.
	UPROPERTY(EditAnywhere, Category = "Enemy|Charge")
	float ChargeMinDistance = 400.f;

	UPROPERTY(EditAnywhere, Category = "Enemy|Charge")
	float ChargeMaxDistance = 900.f;

	// 돌진을 한 번 한 뒤 다음 돌진까지(초). 그동안은 걸어가서 휘두른다.
	UPROPERTY(EditAnywhere, Category = "Enemy|Charge")
	float ChargeCooldown = 6.f;

	// 돌진을 시작하기 전 기를 모으는 시간(초).
	UPROPERTY(EditAnywhere, Category = "Enemy|Charge")
	float ChargeWindupTime = 1.f;

	// 돌진 이 시간(초) 전부터 방향을 고정한다. 그 뒤에 옆으로 피하면 지나쳐 간다.
	UPROPERTY(EditAnywhere, Category = "Enemy|Charge")
	float ChargeFocusLockTime = 0.3f;

	UPROPERTY(EditAnywhere, Category = "Enemy|Charge")
	float ChargeDistance = 900.f;

	UPROPERTY(EditAnywhere, Category = "Enemy|Charge")
	float ChargeDuration = 0.6f;

	// 달리는 길의 폭의 절반.
	UPROPERTY(EditAnywhere, Category = "Enemy|Charge")
	float ChargeHalfWidth = 100.f;

	UPROPERTY(EditAnywhere, Category = "Enemy|Charge")
	float ChargeDamage = 20.f;

	// 맞은 플레이어를 밀어내는 세기. 0 이하면 밀지 않는다.
	UPROPERTY(EditAnywhere, Category = "Enemy|Charge")
	float ChargeKnockback = 600.f;

	// 돌진이 끝난 뒤 다음 행동까지(초). 플레이어가 반격할 틈이다.
	UPROPERTY(EditAnywhere, Category = "Enemy|Charge")
	float ChargeRecoveryTime = 1.5f;

	// 기를 모으는 동안 튼다. 달리는 동안은 애님 블루프린트의 이동 애니메이션이 보이게 그 전에 끝나는 길이로 만든다.
	UPROPERTY(EditAnywhere, Category = "Enemy|Charge")
	TObjectPtr<UAnimMontage> ChargeMontage;

private:
	// 타깃까지 벽이나 다른 적에 막히지 않고 달릴 수 있는지.
	bool IsChargeLaneClear(const AActor* Target) const;

	// 부모의 공격 흐름이 근접 값이나 돌진 값으로 돌게 공격 수치를 바꿔 끼운다.
	void ApplyAttackValues(bool bCharge);

	// 지난 Tick부터 지금까지 지나온 길에 닿은 플레이어를 친다. 맞혔으면 true.
	bool ApplyChargeHits();

	// 돌진을 멈추고 빈틈으로 넘어간다.
	void EndCharge();

	UFUNCTION()
	void HandleAttackFinished(bool bInterrupted);

	FTimerHandle ChargeEndTimer;

	// BP에서 정한 근접 값. 공격마다 부모의 수치를 바꿔 끼우므로 따로 들고 있는다.
	UPROPERTY()
	TObjectPtr<UAnimMontage> MeleeMontage;

	float MeleeHitDelay = 0.f;
	float MeleeFocusLockTime = 0.f;

	double NextChargeTime = 0.0;

	FVector LastChargeLocation = FVector::ZeroVector;

	bool bChargeAttack = false;
	bool bCharging = false;
};
