#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTDecorator.h"
#include "BehaviorTree/BehaviorTreeTypes.h"
#include "BTDecorator_EnemyCanSpecialAttack.generated.h"

// 적이 지금 특수 공격을 쓸 수 있는지(AEnemyCharacter::CanSpecialAttack) 본다. 돌격병은 돌진 조건(거리, 쿨타임, 길)이다.
// 탐색 때만 검사한다. 공격권 데코레이터와 같은 가지에 단다.
UCLASS(meta = (DisplayName = "Enemy Can Special Attack"))
class TAEGEUK_API UBTDecorator_EnemyCanSpecialAttack : public UBTDecorator
{
	GENERATED_BODY()

public:
	UBTDecorator_EnemyCanSpecialAttack();

	virtual void InitializeFromAsset(UBehaviorTree& Asset) override;
	virtual FString GetStaticDescription() const override;

protected:
	virtual bool CalculateRawConditionValue(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) const override;

	UPROPERTY(EditAnywhere, Category = "Enemy")
	FBlackboardKeySelector TargetKey;
};
