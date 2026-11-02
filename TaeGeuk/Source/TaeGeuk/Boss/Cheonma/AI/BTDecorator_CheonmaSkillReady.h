#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTDecorator.h"
#include "BehaviorTree/BehaviorTreeTypes.h"
#include "Boss/Cheonma/CheonmaTypes.h"
#include "BTDecorator_CheonmaSkillReady.generated.h"

// 스킬을 지금 쓸 수 있는지(쿨다운, 사거리, 다른 스킬 실행 중 여부) 확인한다.
// 페이즈 조건은 BB의 Phase 키를 Blackboard 데코레이터로 따로 건다.
UCLASS(meta = (DisplayName = "Cheonma Skill Ready"))
class TAEGEUK_API UBTDecorator_CheonmaSkillReady : public UBTDecorator
{
	GENERATED_BODY()

public:
	UBTDecorator_CheonmaSkillReady();

	virtual void InitializeFromAsset(UBehaviorTree& Asset) override;
	virtual FString GetStaticDescription() const override;

protected:
	virtual bool CalculateRawConditionValue(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) const override;

	UPROPERTY(EditAnywhere, Category = "Cheonma")
	ECheonmaSkill Skill = ECheonmaSkill::None;

	UPROPERTY(EditAnywhere, Category = "Cheonma")
	FBlackboardKeySelector TargetKey;
};
