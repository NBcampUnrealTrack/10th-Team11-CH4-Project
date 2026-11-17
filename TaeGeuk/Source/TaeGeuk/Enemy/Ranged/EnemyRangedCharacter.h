#pragma once

#include "CoreMinimal.h"
#include "Enemy/EnemyCharacter.h"
#include "EnemyRangedCharacter.generated.h"

class AEnemyProjectile;

// 멀리서 투사체를 던지는 적. 일반 적의 공격 흐름(예비동작, 신호, 시선 고정, 경직)을 그대로 쓰고
// 판정 시점에 부채꼴 판정 대신 정면으로 투사체를 쏜다.
// AttackRange를 길게 잡고 Spacing 반경을 그 안쪽에 두면 링에서 거리를 유지하다가 공격권을 잡았을 때 그 자리에서 던진다.
// BT_EnemyRanged는 타깃이 지형에 가려지면 보이는 자리로 돌아가고, 타깃이 파고들면(Enemy|Retreat) 물러나게 한다.
UCLASS()
class TAEGEUK_API AEnemyRangedCharacter : public AEnemyCharacter
{
	GENERATED_BODY()

public:
	AEnemyRangedCharacter();

protected:
	virtual void DoAttackHit() override;

	// 부채꼴 판정이 없으므로 바닥 범위 표시를 하지 않는다.
	virtual bool GetAttackIndicatorShape(float& OutRadius, float& OutHalfAngle, float& OutHalfWidth) const override { return false; }

	// 피해량은 AttackDamage를 쓴다.
	UPROPERTY(EditAnywhere, Category = "Enemy|Ranged")
	TSubclassOf<AEnemyProjectile> ProjectileClass;

	// 캐릭터 기준 발사 위치. X가 정면이다.
	UPROPERTY(EditAnywhere, Category = "Enemy|Ranged")
	FVector MuzzleOffset = FVector(60.f, 0.f, 20.f);
};
