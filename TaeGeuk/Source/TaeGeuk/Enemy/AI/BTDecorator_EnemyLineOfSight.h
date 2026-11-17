#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTDecorator.h"
#include "BehaviorTree/BehaviorTreeTypes.h"
#include "BTDecorator_EnemyLineOfSight.generated.h"

// 타깃까지 지형에 막히지 않고 던질 수 있는지(AEnemyCharacter::HasLineOfSightTo) 본다.
// 투사체를 던지는 적의 공격 가지에 달아서 벽 너머로 던지지 않게 한다. 탐색 때만 검사한다.
UCLASS(meta = (DisplayName = "Enemy Line Of Sight"))
class TAEGEUK_API UBTDecorator_EnemyLineOfSight : public UBTDecorator
{
	GENERATED_BODY()

public:
	UBTDecorator_EnemyLineOfSight();

	virtual void InitializeFromAsset(UBehaviorTree& Asset) override;
	virtual FString GetStaticDescription() const override;

protected:
	virtual bool CalculateRawConditionValue(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) const override;

	UPROPERTY(EditAnywhere, Category = "Enemy")
	FBlackboardKeySelector TargetKey;
};
