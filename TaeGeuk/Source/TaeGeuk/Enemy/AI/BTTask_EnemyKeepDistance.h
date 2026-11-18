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
	// 옆 적과 간격을 벌리는 중인지. 벌어진 뒤 바로 멈췄다 다시 움직이지 않게 기억한다.
	bool bSpreading = false;
	// 벽에 막혀 방향을 뒤집은 뒤 이 시간(초) 동안은 간격을 보지 않는다. 벽과 이웃 사이에서 떨지 않게 한다.
	float SpreadPause = 0.f;
};

// 공격권을 기다리는 동안 타깃 주변의 고정 반경 링에서 원 돌기, 뒷걸음질, 응시, 링 복귀를 한다.
// 같은 타깃의 링에 다른 적이 있으면 서로 각도를 벌려 둘러싼다.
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

	// 투사체를 던지는 적용. 켜면 타깃이 지형에 가려진 동안은 서 있지 않고 돌아서 보이는 자리를 찾고,
	// 보일 때까지는 공격권이 비어도 덤비러 나가지 않는다.
	UPROPERTY(EditAnywhere, Category = "Enemy")
	bool bRequireLineOfSight = false;

private:
	void UpdateMove(AAIController& AIController, AEnemyCharacter& Enemy, AActor& Target, FBTEnemyKeepDistanceMemory& Memory, float DeltaSeconds, bool bCheckBlocked, bool bAllowSpread) const;
};
