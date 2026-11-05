#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTTaskNode.h"
#include "BehaviorTree/BehaviorTreeTypes.h"
#include "Boss/Cheonma/CheonmaTypes.h"
#include "BTTask_UseCheonmaSkill.generated.h"

class UCheonmaSkillComponent;

// 천마 스킬 하나를 실행하고 끝날 때까지 기다리는 태스크.
// 스킬 로직은 UCheonmaSkillComponent가 맡고, 이 태스크는 시작 요청과 완료 대기만 한다.
// 스킬이 끝나면 Succeeded, 중간에 끊기면 Failed.
UCLASS(meta = (DisplayName = "Use Cheonma Skill"))
class TAEGEUK_API UBTTask_UseCheonmaSkill : public UBTTaskNode
{
	GENERATED_BODY()

public:
	UBTTask_UseCheonmaSkill();

	virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;
	virtual EBTNodeResult::Type AbortTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;
	virtual void InitializeFromAsset(UBehaviorTree& Asset) override;
	virtual FString GetStaticDescription() const override;

protected:
	UPROPERTY(EditAnywhere, Category = "Cheonma")
	ECheonmaSkill Skill = ECheonmaSkill::None;

	UPROPERTY(EditAnywhere, Category = "Cheonma")
	FBlackboardKeySelector TargetKey;

private:
	UFUNCTION()
	void HandleSkillFinished(ECheonmaSkill FinishedSkill, bool bInterrupted);

	void Unbind();

	TWeakObjectPtr<UBehaviorTreeComponent> CachedOwnerComp;
	TWeakObjectPtr<UCheonmaSkillComponent> CachedSkillComponent;
};
