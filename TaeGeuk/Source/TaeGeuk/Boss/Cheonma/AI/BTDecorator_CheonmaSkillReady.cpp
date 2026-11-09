#include "Boss/Cheonma/AI/BTDecorator_CheonmaSkillReady.h"

#include "AIController.h"
#include "BehaviorTree/BehaviorTreeComponent.h"
#include "Boss/Cheonma/CheonmaSkillComponent.h"

UBTDecorator_CheonmaSkillReady::UBTDecorator_CheonmaSkillReady()
{
	NodeName = TEXT("Cheonma Skill Ready");

	// 값이 바뀌어도 다시 검사하지 않으므로 다른 노드를 끊는 용도로는 쓰지 않는다.
	bAllowAbortLowerPri = false;
	bAllowAbortChildNodes = false;
}

FString UBTDecorator_CheonmaSkillReady::GetStaticDescription() const
{
	return FString::Printf(TEXT("%s ready"), *UEnum::GetDisplayValueAsText(Skill).ToString());
}

bool UBTDecorator_CheonmaSkillReady::CalculateRawConditionValue(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) const
{
	const AAIController* AIController = OwnerComp.GetAIOwner();
	const APawn* Pawn = AIController ? AIController->GetPawn() : nullptr;
	const UCheonmaSkillComponent* SkillComponent = Pawn ? Pawn->FindComponentByClass<UCheonmaSkillComponent>() : nullptr;
	return SkillComponent && SkillComponent->CanUseSkill(Skill);
}
