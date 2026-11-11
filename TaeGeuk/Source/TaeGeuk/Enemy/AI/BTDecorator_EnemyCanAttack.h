#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTDecorator.h"
#include "BehaviorTree/BehaviorTreeTypes.h"
#include "BTDecorator_EnemyCanAttack.generated.h"

// 적이 지금 타깃을 공격할 수 있는지(AEnemyCharacter::CanAttack) 본다.
// Observer Aborts를 Lower Priority로 두면 접근 이동 중에도 매 틱 다시 확인해서,
// 사거리에 들어오거나 쿨타임이 끝나는 순간 이동을 끊고 공격으로 넘어간다.
UCLASS(meta = (DisplayName = "Enemy Can Attack"))
class TAEGEUK_API UBTDecorator_EnemyCanAttack : public UBTDecorator
{
	GENERATED_BODY()

public:
	UBTDecorator_EnemyCanAttack();

	virtual void InitializeFromAsset(UBehaviorTree& Asset) override;
	virtual FString GetStaticDescription() const override;

protected:
	virtual bool CalculateRawConditionValue(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) const override;
	virtual void TickNode(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds) override;

	UPROPERTY(EditAnywhere, Category = "Enemy")
	FBlackboardKeySelector TargetKey;
};
