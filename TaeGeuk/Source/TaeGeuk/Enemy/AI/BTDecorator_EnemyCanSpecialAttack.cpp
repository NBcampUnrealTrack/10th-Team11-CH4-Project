#include "Enemy/AI/BTDecorator_EnemyCanSpecialAttack.h"

#include "AIController.h"
#include "BehaviorTree/BehaviorTreeComponent.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "BehaviorTree/BlackboardData.h"
#include "Enemy/EnemyCharacter.h"

UBTDecorator_EnemyCanSpecialAttack::UBTDecorator_EnemyCanSpecialAttack()
{
	NodeName = TEXT("Enemy Can Special Attack");

	// 조건이 BB 값이 아니라서 틱마다 직접 확인한다.
	bNotifyTick = true;

	// 공격 중에는 조건이 false라서 Self로 끊으면 시작하자마자 특수 공격이 취소된다.
	bAllowAbortChildNodes = false;
	FlowAbortMode = EBTFlowAbortMode::LowerPriority;

	// 새로 만든 BB의 Object 키는 Base Class가 Object라서 Actor로 거르면 선택할 수 없다.
	TargetKey.AddObjectFilter(this, GET_MEMBER_NAME_CHECKED(UBTDecorator_EnemyCanSpecialAttack, TargetKey), UObject::StaticClass());
	TargetKey.SelectedKeyName = TEXT("TargetActor");
}

void UBTDecorator_EnemyCanSpecialAttack::InitializeFromAsset(UBehaviorTree& Asset)
{
	Super::InitializeFromAsset(Asset);

	if (const UBlackboardData* BlackboardAsset = GetBlackboardAsset())
	{
		TargetKey.ResolveSelectedKey(*BlackboardAsset);
	}
}

FString UBTDecorator_EnemyCanSpecialAttack::GetStaticDescription() const
{
	return FString::Printf(TEXT("%s\nTarget: %s"), *Super::GetStaticDescription(), *TargetKey.SelectedKeyName.ToString());
}

bool UBTDecorator_EnemyCanSpecialAttack::CalculateRawConditionValue(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) const
{
	const AAIController* AIController = OwnerComp.GetAIOwner();
	const AEnemyCharacter* Enemy = AIController ? Cast<AEnemyCharacter>(AIController->GetPawn()) : nullptr;
	const UBlackboardComponent* Blackboard = OwnerComp.GetBlackboardComponent();
	if (!Enemy || !Blackboard)
	{
		return false;
	}

	return Enemy->CanSpecialAttack(Cast<AActor>(Blackboard->GetValueAsObject(TargetKey.SelectedKeyName)));
}

void UBTDecorator_EnemyCanSpecialAttack::TickNode(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds)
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
