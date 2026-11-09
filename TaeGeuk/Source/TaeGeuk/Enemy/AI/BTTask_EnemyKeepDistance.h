#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTTaskNode.h"
#include "BehaviorTree/BehaviorTreeTypes.h"
#include "BTTask_EnemyKeepDistance.generated.h"

class AAIController;
class AEnemyCharacter;

struct FBTEnemyKeepDistanceMemory
{
	FVector LastLocation = FVector::ZeroVector;
	FVector LastGoal = FVector::ZeroVector;
	float TimeLeft = 0.f;
	float Elapsed = 0.f;
	float Radius = 0.f;
	// +1/-1이면 그 방향으로 원을 돌고, 0이면 제자리에서 응시한다.
	int32 OrbitSign = 0;
	bool bStrafing = false;
	bool bIssuedMove = false;
};

// 공격권을 기다리는 동안 타깃 주변의 고정 반경 링에서 원 돌기, 뒷걸음질, 응시, 링 복귀를 한다.
// 데코레이터가 스스로 다시 평가하지 않으므로 시간이 다 되거나 공격할 수 있게 되면 스스로 Succeeded로 끝난다.
// 수치는 적 BP의 Spacing에서 읽는다.
UCLASS(meta = (DisplayName = "Enemy Keep Distance"))
class TAEGEUK_API UBTTask_EnemyKeepDistance : public UBTTaskNode
{
	GENERATED_BODY()

public:
	UBTTask_EnemyKeepDistance();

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
	void UpdateMove(AAIController& AIController, AEnemyCharacter& Enemy, AActor& Target, FBTEnemyKeepDistanceMemory& Memory, float DeltaSeconds, bool bCheckBlocked) const;
};
