#include "Boss/Cheonma/AI/BTDecorator_CheonmaSkillReady.h"

#include "AIController.h"
#include "BehaviorTree/BehaviorTreeComponent.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "BehaviorTree/BlackboardData.h"
#include "Boss/Cheonma/CheonmaSkillComponent.h"

UBTDecorator_CheonmaSkillReady::UBTDecorator_CheonmaSkillReady()
{
	NodeName = TEXT("Cheonma Skill Ready");

	// 값이 바뀌어도 다시 검사하지 않으므로 다른 노드를 끊는 용도로는 쓰지 않는다.
	bAllowAbortLowerPri = false;
	bAllowAbortChildNodes = false;

	// BB_Cheonma의 TargetActor 키는 Base Class가 Object라서 Actor로 거르면 선택할 수 없다.
	TargetKey.AddObjectFilter(this, GET_MEMBER_NAME_CHECKED(UBTDecorator_CheonmaSkillReady, TargetKey), UObject::StaticClass());
	TargetKey.SelectedKeyName = TEXT("TargetActor");
}

void UBTDecorator_CheonmaSkillReady::InitializeFromAsset(UBehaviorTree& Asset)
{
	Super::InitializeFromAsset(Asset);

	if (const UBlackboardData* BlackboardAsset = GetBlackboardAsset())
	{
		TargetKey.ResolveSelectedKey(*BlackboardAsset);
	}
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
	const UBlackboardComponent* Blackboard = OwnerComp.GetBlackboardComponent();
	if (!SkillComponent || !Blackboard)
	{
		return false;
	}

	const AActor* Target = Cast<AActor>(Blackboard->GetValueAsObject(TargetKey.SelectedKeyName));
	return SkillComponent->CanUseSkill(Skill, Target);
}
