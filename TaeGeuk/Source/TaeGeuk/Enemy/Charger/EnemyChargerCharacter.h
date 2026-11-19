#pragma once

#include "CoreMinimal.h"
#include "Enemy/EnemyCharacter.h"
#include "EnemyChargerCharacter.generated.h"

class UAnimMontage;
class UNiagaraSystem;
class UStaticMeshComponent;

// 방패를 들고 타깃에게 달라붙어 계속 휘두르다가 쿨타임이 돌 때마다 일직선으로 돌진하는 중갑 적.
// 기본 공격은 일반 적의 근접 공격(Enemy|Attack 묶음)이고, 특수 공격이 돌진(Enemy|Charge 묶음)이다.
// 돌진은 예비동작 뒤 방향을 고정한 채 달려서 경로에 닿은 플레이어를 치고 그 자리에서 멈춘다. 아무도 못 맞히면 끝까지 달린다.
// BT_EnemyCharger는 공격권을 기다리지 않는다. 돌진할 수 있으면 돌진을, 사거리 안이면 휘두르기를, 아니면 쫓아가기를 고른다.
// 휘두르기 사이의 틈은 Enemy|Engage의 Reengage Delay로 정한다. 숨긴 묶음은 이 트리에 그 노드가 없어서 쓰이지 않는다.
UCLASS(HideCategories = ("Enemy|Spacing", "Enemy|Disengage"))
class TAEGEUK_API AEnemyChargerCharacter : public AEnemyCharacter
{
	GENERATED_BODY()

public:
	AEnemyChargerCharacter();

	virtual bool CanAttack(const AActor* Target) const override;
	virtual bool TryAttack(AActor* Target) override;

	// 돌진할 수 있는지. 거리가 맞고, 쿨타임이 끝났고, 타깃까지 벽 없이 곧게 달릴 수 있어야 한다.
	virtual bool CanSpecialAttack(const AActor* Target) const override;
	virtual bool TrySpecialAttack(AActor* Target) override;
	virtual void ScaleStats(float HealthScale, float DamageScale) override;

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void DoAttackHit() override;

	// 돌진은 기본 공격과 다른 예비동작 이펙트를 쓴다.
	virtual void GetWindupEffectSetup(uint8 Variant, UNiagaraSystem*& OutEffect, FName& OutSocket, FTransform& OutTransform) const override;
	virtual uint8 GetWindupEffectVariant() const override { return bChargeAttack ? 1 : 0; }

	// 돌진할 때는 달리는 길을 직사각형으로 그린다.
	virtual bool GetAttackIndicatorShape(float& OutRadius, float& OutHalfAngle, float& OutHalfWidth) const override;

	// 타깃이 이 거리 범위 안에 있어야 돌진한다. 최소가 0이면 붙어 있어도 쿨타임이 돌 때마다 돌진한다.
	UPROPERTY(EditAnywhere, Category = "Enemy|Charge")
	float ChargeMinDistance = 0.f;

	UPROPERTY(EditAnywhere, Category = "Enemy|Charge")
	float ChargeMaxDistance = 900.f;

	// 돌진을 한 번 한 뒤 다음 돌진까지(초). 그동안은 달라붙어서 휘두른다.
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

	// 기를 모으는 동안 몸에 붙여 트는 이펙트. 휘두르기는 Enemy|Telegraph의 WindupEffect를 쓴다.
	UPROPERTY(EditAnywhere, Category = "Enemy|Charge|Effect")
	TObjectPtr<UNiagaraSystem> ChargeWindupEffect;

	UPROPERTY(EditAnywhere, Category = "Enemy|Charge|Effect")
	FName ChargeWindupEffectSocket;

	UPROPERTY(EditAnywhere, Category = "Enemy|Charge|Effect")
	FTransform ChargeWindupEffectTransform;

	// 달리는 동안 몸 앞에 뜨는 공기 충격파. 달릴 때만 보인다. 메시, 머티리얼, 위치와 크기는 BP에서 맞춘다.
	// 머티리얼은 Custom Primitive Data 0번(켜진 시각)과 1번(꺼진 시각)을 읽어 나타나고 사라지는 모양을 그린다.
	UPROPERTY(VisibleAnywhere, Category = "Enemy|Charge|Effect")
	TObjectPtr<UStaticMeshComponent> ChargeShockMesh;

	// 왼팔에 드는 방패. 외형만 담당하고 판정은 없다. 메시와 팔 기준 위치는 BP에서 맞춘다.
	UPROPERTY(VisibleAnywhere, Category = "Enemy|Shield")
	TObjectPtr<UStaticMeshComponent> ShieldMesh;

private:
	// 꺼지는 신호가 유실되면 충격파가 계속 남으므로 Reliable로 보낸다.
	UFUNCTION(NetMulticast, Reliable)
	void Multicast_SetChargeShock(bool bActive);

	// 타깃까지 벽이나 낭떠러지에 막히지 않고 달릴 수 있는지.
	bool IsChargeLaneClear(const AActor* Target) const;

	// 달리는 동안 다른 적의 몸에 걸려 멈추지 않게 한다.
	void SetPassThroughAllies(bool bPassThrough);

	// 부모의 공격 흐름이 근접 값이나 돌진 값으로 돌게 공격 수치를 바꿔 끼운다.
	void ApplyAttackValues(bool bCharge);

	// 지난 Tick부터 지금까지 지나온 길에 닿은 플레이어를 친다. 맞혔으면 true.
	bool ApplyChargeHits();

	// 돌진을 멈추고 빈틈으로 넘어간다.
	void EndCharge();

	UFUNCTION()
	void HandleAttackFinished(bool bInterrupted);

	FTimerHandle ChargeEndTimer;
	FTimerHandle ChargeShockHideTimer;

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
