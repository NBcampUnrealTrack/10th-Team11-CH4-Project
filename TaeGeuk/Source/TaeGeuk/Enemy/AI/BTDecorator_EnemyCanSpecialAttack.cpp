#include "Enemy/AI/BTDecorator_EnemyCanSpecialAttack.h"

#include "AIController.h"
#include "BehaviorTree/BehaviorTreeComponent.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "BehaviorTree/BlackboardData.h"
#include "Enemy/EnemyCharacter.h"

UBTDecorator_EnemyCanSpecialAttack::UBTDecorator_EnemyCanSpecialAttack()
{
	NodeName = TEXT("Enemy Can Special Attack");

	// 탐색 때만 검사하므로 다른 노드를 끊는 용도로는 쓰지 않는다.
	bAllowAbortLowerPri = false;
	bAllowAbortChildNodes = false;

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
