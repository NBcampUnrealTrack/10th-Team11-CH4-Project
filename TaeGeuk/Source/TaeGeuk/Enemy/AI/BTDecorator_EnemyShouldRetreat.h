#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTDecorator.h"
#include "BehaviorTree/BehaviorTreeTypes.h"
#include "BTDecorator_EnemyShouldRetreat.generated.h"

// 타깃이 적 BP의 RetreatDistance 안으로 파고들었는지(AEnemyCharacter::ShouldRetreatFrom) 본다.
// 거리 유지나 접근 중에도 매 틱 확인해서, 파고드는 순간 하던 이동을 끊고 물러나는 가지로 넘어간다.
// 공격 중에는 조건이 false라서 시전이나 투척이 끊기지 않는다.
UCLASS(meta = (DisplayName = "Enemy Should Retreat"))
class TAEGEUK_API UBTDecorator_EnemyShouldRetreat : public UBTDecorator
{
	GENERATED_BODY()

public:
	UBTDecorator_EnemyShouldRetreat();

	virtual void InitializeFromAsset(UBehaviorTree& Asset) override;
	virtual FString GetStaticDescription() const override;

protected:
	virtual bool CalculateRawConditionValue(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) const override;
	virtual void TickNode(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds) override;

	UPROPERTY(EditAnywhere, Category = "Enemy")
	FBlackboardKeySelector TargetKey;
};
