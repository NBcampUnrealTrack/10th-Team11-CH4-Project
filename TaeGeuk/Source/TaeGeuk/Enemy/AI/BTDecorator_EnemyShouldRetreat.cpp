#include "Enemy/AI/BTDecorator_EnemyShouldRetreat.h"

#include "AIController.h"
#include "BehaviorTree/BehaviorTreeComponent.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "BehaviorTree/BlackboardData.h"
#include "Enemy/EnemyCharacter.h"

UBTDecorator_EnemyShouldRetreat::UBTDecorator_EnemyShouldRetreat()
{
	NodeName = TEXT("Enemy Should Retreat");

	// 조건이 BB 값이 아니라서 틱마다 직접 확인한다.
	bNotifyTick = true;

	// 물러나기 시작하면 거리가 벌어져 조건이 false가 되므로 Self로 끊으면 한 걸음 만에 멈춘다.
	bAllowAbortChildNodes = false;
	FlowAbortMode = EBTFlowAbortMode::LowerPriority;

	// 새로 만든 BB의 Object 키는 Base Class가 Object라서 Actor로 거르면 선택할 수 없다.
	TargetKey.AddObjectFilter(this, GET_MEMBER_NAME_CHECKED(UBTDecorator_EnemyShouldRetreat, TargetKey), UObject::StaticClass());
	TargetKey.SelectedKeyName = TEXT("TargetActor");
}

void UBTDecorator_EnemyShouldRetreat::InitializeFromAsset(UBehaviorTree& Asset)
{
	Super::InitializeFromAsset(Asset);

	if (const UBlackboardData* BlackboardAsset = GetBlackboardAsset())
	{
		TargetKey.ResolveSelectedKey(*BlackboardAsset);
	}
}

FString UBTDecorator_EnemyShouldRetreat::GetStaticDescription() const
{
	return FString::Printf(TEXT("%s\nTarget: %s"), *Super::GetStaticDescription(), *TargetKey.SelectedKeyName.ToString());
}

bool UBTDecorator_EnemyShouldRetreat::CalculateRawConditionValue(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) const
{
	const AAIController* AIController = OwnerComp.GetAIOwner();
	const AEnemyCharacter* Enemy = AIController ? Cast<AEnemyCharacter>(AIController->GetPawn()) : nullptr;
	const UBlackboardComponent* Blackboard = OwnerComp.GetBlackboardComponent();
	if (!Enemy || !Blackboard)
	{
		return false;
	}

	return Enemy->ShouldRetreatFrom(Cast<AActor>(Blackboard->GetValueAsObject(TargetKey.SelectedKeyName)));
}

void UBTDecorator_EnemyShouldRetreat::TickNode(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds)
{
	// 아래 가지가 이미 돌고 있으면 다시 요청할 필요가 없다.
	if (OwnerComp.IsExecutingBranch(GetMyNode(), GetChildIndex()))
	{
		return;
	}

	if (CalculateRawConditionValue(OwnerComp, NodeMemory))
	{
		OwnerComp.RequestBranchEvaluation(*this);
	}
}
