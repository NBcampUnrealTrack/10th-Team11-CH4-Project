#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTTaskNode.h"
#include "BehaviorTree/BehaviorTreeTypes.h"
#include "BTTask_EnemyApproach.generated.h"

class AAIController;
class AEnemyCharacter;
struct FPathFollowingRequestResult;

struct FBTEnemyApproachMemory
{
	float TimeLeft = 0.f;
	float RetryTimer = 0.f;
};

// 공격권을 쥔 적이 종류별 사거리까지 달려가는 태스크. 기본 MoveTo 대신 써서 사거리를 적 BP 값으로 정한다.
// 사거리 안이면 Succeeded, 공격권이 없거나 ApproachTimeout 안에 못 붙으면 Failed.
UCLASS(meta = (DisplayName = "Enemy Approach"))
class TAEGEUK_API UBTTask_EnemyApproach : public UBTTaskNode
{
	GENERATED_BODY()

public:
	UBTTask_EnemyApproach();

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

private:
	FPathFollowingRequestResult RequestMove(AAIController& AIController, const AEnemyCharacter& Enemy, const AActor& Target) const;
};
