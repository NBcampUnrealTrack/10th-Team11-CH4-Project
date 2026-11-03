#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "EnemyCharacter.generated.h"

class UAnimMontage;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnEnemyAttackFinished, bool, bInterrupted);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnEnemyDied, AEnemyCharacter*, Enemy);

// 일반 적 기본 클래스. 플레이어를 쫓아가 근접 공격한다.
// 적 종류는 이 클래스를 부모로 BP를 만들고 수치와 몽타주만 바꾼다.
// AI는 서버에서만 돌고, 피해와 사망 판정도 서버에서만 한다.
UCLASS()
class TAEGEUK_API AEnemyCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	AEnemyCharacter();

	// 공격을 시작한다. 시작했으면 true. 끝나는 시점은 OnAttackFinished로 알린다. 서버 전용.
	UFUNCTION(BlueprintCallable, Category = "Enemy")
	bool TryAttack(AActor* Target);

	// 사거리, 공격 중 여부, 사망 여부를 확인한다.
	UFUNCTION(BlueprintPure, Category = "Enemy")
	bool CanAttack(const AActor* Target) const;

	UFUNCTION(BlueprintCallable, Category = "Enemy")
	void CancelAttack();

	UFUNCTION(BlueprintPure, Category = "Enemy")
	bool IsAttacking() const { return bAttacking; }

	UFUNCTION(BlueprintPure, Category = "Enemy")
	bool IsDead() const { return bDead; }

	UFUNCTION(BlueprintPure, Category = "Enemy")
	float GetAttackRange() const { return AttackRange; }

	virtual float TakeDamage(float DamageAmount, const FDamageEvent& DamageEvent, AController* EventInstigator, AActor* DamageCauser) override;

	UPROPERTY(BlueprintAssignable, Category = "Enemy")
	FOnEnemyAttackFinished OnAttackFinished;

	// 서버에서만 불린다. 웨이브 클리어 집계 같은 데 쓴다.
	UPROPERTY(BlueprintAssignable, Category = "Enemy")
	FOnEnemyDied OnDied;

protected:
	virtual void BeginPlay() override;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy|Health")
	float MaxHealth = 100.f;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Enemy|Health")
	float Health = 0.f;

	// 이 거리 안에 타깃이 있어야 공격을 시작한다.
	UPROPERTY(EditAnywhere, Category = "Enemy|Attack")
	float AttackRange = 200.f;

	// 공격 시작부터 판정까지(초). 몽타주에서 휘두르는 순간에 맞춘다.
	UPROPERTY(EditAnywhere, Category = "Enemy|Attack")
	float AttackHitDelay = 0.5f;

	// 판정 뒤 다음 행동까지(초). 다음 공격까지의 틈이 된다.
	UPROPERTY(EditAnywhere, Category = "Enemy|Attack")
	float AttackRecoveryTime = 1.f;

	UPROPERTY(EditAnywhere, Category = "Enemy|Attack")
	float AttackHitRadius = 250.f;

	// 정면 기준 반각(도). 180이면 전방위.
	UPROPERTY(EditAnywhere, Category = "Enemy|Attack")
	float AttackHitHalfAngle = 60.f;

	UPROPERTY(EditAnywhere, Category = "Enemy|Attack")
	float AttackDamage = 10.f;

	UPROPERTY(EditAnywhere, Category = "Enemy|Attack")
	TSubclassOf<UDamageType> AttackDamageTypeClass;

	UPROPERTY(EditAnywhere, Category = "Enemy|Attack")
	TObjectPtr<UAnimMontage> AttackMontage;

	// 비워두면 래그돌로 쓰러진다.
	// 몽타주의 Enable Auto Blend Out을 꺼야 끝난 뒤 쓰러진 자세로 남는다.
	UPROPERTY(EditAnywhere, Category = "Enemy|Death")
	TObjectPtr<UAnimMontage> DeathMontage;

	// 죽은 뒤 사라질 때까지(초).
	UPROPERTY(EditAnywhere, Category = "Enemy|Death")
	float CorpseLifeSpan = 5.f;

	UPROPERTY(EditAnywhere, Category = "Enemy|Debug")
	bool bDrawDebug = false;

private:
	void DoAttackHit();
	void FinishAttack(bool bInterrupted);
	void Die();

	UFUNCTION(NetMulticast, Unreliable)
	void Multicast_PlayAttackMontage();

	UFUNCTION(NetMulticast, Unreliable)
	void Multicast_StopAttackMontage();

	UFUNCTION(NetMulticast, Reliable)
	void Multicast_Die();

	FTimerHandle AttackHitTimer;
	FTimerHandle AttackEndTimer;

	bool bAttacking = false;
	bool bDead = false;
};
