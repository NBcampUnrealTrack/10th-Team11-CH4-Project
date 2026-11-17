#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTTaskNode.h"
#include "BehaviorTree/BehaviorTreeTypes.h"
#include "BTTask_EnemyRetreat.generated.h"

struct FBTEnemyRetreatMemory
{
	float TimeLeft = 0.f;
};

// 파고든 타깃에게서 달려서 거리를 벌리는 태스크. 타깃 반대쪽으로 적 BP의 Spacing 반경만큼 떨어진 곳을 고른다.
// 벽에 막혀 지금보다 멀어질 곳이 없으면 Failed로 끝나서 트리가 다음 가지(공격)로 넘어간다.
// 성공하든 실패하든 재후퇴 쿨타임(RetreatCooldown)을 건다.
UCLASS(meta = (DisplayName = "Enemy Retreat"))
class TAEGEUK_API UBTTask_EnemyRetreat : public UBTTaskNode
{
	GENERATED_BODY()

public:
	UBTTask_EnemyRetreat();

	virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;
	virtual uint16 GetInstanceMemorySize() const override;
	virtual void InitializeMemory(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, EBTMemoryInit::Type InitType) const override;
	virtual void CleanupMemory(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, EBTMemoryClear::Type CleanupType) const override;
	virtual void InitializeFromAsset(UBehaviorTree& Asset) override;
	virtual FString GetStaticDescription() const override;

protected:
	virtual void TickTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds) override;
	virtual void OnTaskFinished(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, EBTNodeResult::Type TaskResult) override;

	UPROPERTY(EditAnywhere, Category = "Enemy")
	FBlackboardKeySelector TargetKey;
};
