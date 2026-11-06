#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTDecorator.h"
#include "Boss/Cheonma/CheonmaTypes.h"
#include "BTDecorator_CheonmaSkillReady.generated.h"

// 스킬이 이 보스에 있고 다른 스킬을 실행 중이 아닌지만 확인한다.
// 쿨다운, 사거리, 페이즈는 데스빔처럼 BT의 Cooldown 데코레이터와
// BB 키(DistanceToTarget, Phase) Blackboard 데코레이터로 따로 건다.
UCLASS(meta = (DisplayName = "Cheonma Skill Ready"))
class TAEGEUK_API UBTDecorator_CheonmaSkillReady : public UBTDecorator
{
	GENERATED_BODY()

public:
	UBTDecorator_CheonmaSkillReady();

	virtual FString GetStaticDescription() const override;

protected:
	virtual bool CalculateRawConditionValue(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) const override;

	UPROPERTY(EditAnywhere, Category = "Cheonma")
	ECheonmaSkill Skill = ECheonmaSkill::None;
};
