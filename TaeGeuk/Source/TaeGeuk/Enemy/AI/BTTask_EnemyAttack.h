#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTTaskNode.h"
#include "BehaviorTree/BehaviorTreeTypes.h"
#include "BTTask_EnemyAttack.generated.h"

class AEnemyCharacter;

// 적의 공격 한 번을 실행하고 끝날 때까지 기다리는 태스크.
// 공격 로직은 AEnemyCharacter가 맡고, 이 태스크는 시작 요청과 완료 대기만 한다.
// 공격이 끝나면 Succeeded, 사거리 밖이거나 중간에 끊기면 Failed.
UCLASS(meta = (DisplayName = "Enemy Attack"))
class TAEGEUK_API UBTTask_EnemyAttack : public UBTTaskNode
{
	GENERATED_BODY()

public:
	UBTTask_EnemyAttack();

	virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;
	virtual EBTNodeResult::Type AbortTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;
	virtual void InitializeFromAsset(UBehaviorTree& Asset) override;
	virtual FString GetStaticDescription() const override;

protected:
	UPROPERTY(EditAnywhere, Category = "Enemy")
	FBlackboardKeySelector TargetKey;

private:
	UFUNCTION()
	void HandleAttackFinished(bool bInterrupted);

	void Unbind();

	TWeakObjectPtr<UBehaviorTreeComponent> CachedOwnerComp;
	TWeakObjectPtr<AEnemyCharacter> CachedEnemy;
};
