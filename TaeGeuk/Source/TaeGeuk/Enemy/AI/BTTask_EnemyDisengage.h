#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTTaskNode.h"
#include "BehaviorTree/BehaviorTreeTypes.h"
#include "BTTask_EnemyDisengage.generated.h"

// 치고 빠지기의 '빠지기'. 확률로 타깃을 바라본 채 대각선 뒤로 백스텝하고 끝날 때까지 기다린다.
// 백스텝을 안 하기로 했으면 남아서 압박하는 것이므로 실패가 아니라 바로 Succeeded.
UCLASS(meta = (DisplayName = "Enemy Disengage"))
class TAEGEUK_API UBTTask_EnemyDisengage : public UBTTaskNode
{
	GENERATED_BODY()

public:
	UBTTask_EnemyDisengage();

	virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;
	virtual void InitializeFromAsset(UBehaviorTree& Asset) override;
	virtual FString GetStaticDescription() const override;

protected:
	virtual void TickTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds) override;
	virtual void OnTaskFinished(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, EBTNodeResult::Type TaskResult) override;

	UPROPERTY(EditAnywhere, Category = "Enemy")
	FBlackboardKeySelector TargetKey;
};
