#pragma once

#include "CoreMinimal.h"
#include "Enemy/EnemyCharacter.h"
#include "EnemyCasterCharacter.generated.h"

class AEnemyGroundBlast;

// 멀리서 타깃 발밑에 장판을 까는 적. 일반 적의 공격 흐름(예비동작, 신호, 경직)을 그대로 쓰고
// 판정 시점에 부채꼴 판정 대신 타깃이 서 있는 자리에 장판을 만든다. 장판은 잠시 뒤에 혼자 터진다.
// 벽에 막히지 않으므로 숨은 플레이어도 움직이게 만든다.
// BT_EnemyCaster가 멀리서 거리를 유지하다가 시전하고, 타깃이 파고들면(Enemy|Retreat) 달아나게 한다.
UCLASS()
class TAEGEUK_API AEnemyCasterCharacter : public AEnemyCharacter
{
	GENERATED_BODY()

public:
	AEnemyCasterCharacter();

	virtual bool TryAttack(AActor* Target) override;

protected:
	virtual void DoAttackHit() override;

	// 범위는 장판이 자기 자리에 그리므로 발밑에는 표시하지 않는다.
	virtual bool GetAttackIndicatorShape(float& OutRadius, float& OutHalfAngle, float& OutHalfWidth) const override { return false; }

	// 피해량은 AttackDamage를 쓴다. 반경과 터지기까지의 시간은 장판 BP에서 바꾼다.
	UPROPERTY(EditAnywhere, Category = "Enemy|Caster")
	TSubclassOf<AEnemyGroundBlast> BlastClass;

	// 타깃이 서 있는 자리 대신 달리는 방향 앞에 깔 확률. 0이면 항상 발밑에 깐다.
	UPROPERTY(EditAnywhere, Category = "Enemy|Caster")
	float LeadChance = 0.4f;

	// 앞에 깔 때 타깃의 속도로 이 시간(초)만큼 간 자리를 고른다.
	UPROPERTY(EditAnywhere, Category = "Enemy|Caster")
	float LeadTime = 0.8f;

private:
	TWeakObjectPtr<AActor> CastTarget;
};
