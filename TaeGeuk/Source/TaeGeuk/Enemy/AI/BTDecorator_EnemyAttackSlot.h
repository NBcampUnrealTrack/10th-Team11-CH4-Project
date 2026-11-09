#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTDecorator.h"
#include "BehaviorTree/BehaviorTreeTypes.h"
#include "BTDecorator_EnemyAttackSlot.generated.h"

// 이 플레이어에게 지금 덤벼도 되는지 확인하고, 통과하면 아래 시퀀스가 끝날 때까지 공격권을 쥔다.
// 수치는 노드가 아니라 BP_EnemyAIController(플레이어별 규칙)와 적 BP(종류별 값)에 있다.
UCLASS(meta = (DisplayName = "Enemy Attack Slot"))
class TAEGEUK_API UBTDecorator_EnemyAttackSlot : public UBTDecorator
{
	GENERATED_BODY()

public:
	UBTDecorator_EnemyAttackSlot();

	virtual void InitializeFromAsset(UBehaviorTree& Asset) override;
	virtual FString GetStaticDescription() const override;

protected:
	virtual bool CalculateRawConditionValue(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) const override;
	virtual void OnNodeActivation(FBehaviorTreeSearchData& SearchData) override;
	virtual void OnNodeDeactivation(FBehaviorTreeSearchData& SearchData, EBTNodeResult::Type NodeResult) override;

	UPROPERTY(EditAnywhere, Category = "Enemy")
	FBlackboardKeySelector TargetKey;
};
