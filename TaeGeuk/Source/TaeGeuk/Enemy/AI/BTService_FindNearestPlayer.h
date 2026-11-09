#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTService.h"
#include "BehaviorTree/BehaviorTreeTypes.h"
#include "BTService_FindNearestPlayer.generated.h"

// 가까운 플레이어(와 UEnemyCombatSubsystem에 등록된 테스트 더미)를 찾아 BB 타깃 키에 넣는다. 없으면 키를 비운다.
// 타깃이 정해지면 LoseRadius를 벗어날 때까지 바꾸지 않는다. 두 플레이어 사이에서 계속 갈팡질팡하지 않게 하려는 것.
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

	// 이 거리 안의 플레이어를 새로 발견한다.
	UPROPERTY(EditAnywhere, Category = "Enemy")
	float DetectRadius = 1500.f;

	// 이미 쫓는 타깃은 이 거리를 벗어나야 놓친다. DetectRadius보다 크게 둔다.
	UPROPERTY(EditAnywhere, Category = "Enemy")
	float LoseRadius = 2500.f;

private:
	void UpdateTarget(UBehaviorTreeComponent& OwnerComp) const;
};
