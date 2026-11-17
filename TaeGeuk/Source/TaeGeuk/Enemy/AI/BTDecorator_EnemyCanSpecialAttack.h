#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTDecorator.h"
#include "BehaviorTree/BehaviorTreeTypes.h"
#include "BTDecorator_EnemyCanSpecialAttack.generated.h"

// 적이 지금 특수 공격을 쓸 수 있는지(AEnemyCharacter::CanSpecialAttack) 본다. 돌격병은 돌진 조건(거리, 쿨타임, 길)이다.
// 쫓아가는 중에도 매 틱 확인해서, 쓸 수 있게 되는 순간 이동을 끊고 특수 공격으로 넘어간다.
// 공격 중에는 조건이 false라서 하던 공격을 끊지 않는다.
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
	virtual void TickNode(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds) override;

	UPROPERTY(EditAnywhere, Category = "Enemy")
	FBlackboardKeySelector TargetKey;
};
