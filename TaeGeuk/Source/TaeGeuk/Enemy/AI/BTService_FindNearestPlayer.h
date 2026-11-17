#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTService.h"
#include "BehaviorTree/BehaviorTreeTypes.h"
#include "BTService_FindNearestPlayer.generated.h"

// 가까운 플레이어(와 UEnemyCombatSubsystem에 등록된 테스트 더미)를 찾아 BB 타깃 키에 넣는다. 없으면 키를 비운다.
// 타깃이 정해지면 거리가 멀어져도 놓치지 않는다. 바꾸는 것은 피격 어그로(AEnemyAIController::NotifyDamagedBy)와 타깃의 사망뿐이다.
// 감지 거리는 적 종류마다 다를 수 있어서 AEnemyCharacter의 DetectRadius를 읽는다.
UCLASS(meta = (DisplayName = "Find Nearest Player"))
class TAEGEUK_API UBTService_FindNearestPlayer : public UBTService
{
	GENERATED_BODY()

public:
	UBTService_FindNearestPlayer();

	virtual void InitializeFromAsset(UBehaviorTree& Asset) override;
	virtual FString GetStaticDescription() const override;

protected:
	virtual void OnBecomeRelevant(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;
	virtual void TickNode(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds) override;

	UPROPERTY(EditAnywhere, Category = "Enemy")
	FBlackboardKeySelector TargetKey;

private:
	void UpdateTarget(UBehaviorTreeComponent& OwnerComp) const;
};
