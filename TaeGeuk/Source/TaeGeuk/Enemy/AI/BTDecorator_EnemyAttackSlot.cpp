#include "Enemy/AI/BTDecorator_EnemyAttackSlot.h"

#include "BehaviorTree/BehaviorTreeComponent.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "BehaviorTree/BlackboardData.h"
#include "Enemy/EnemyAIController.h"

UBTDecorator_EnemyAttackSlot::UBTDecorator_EnemyAttackSlot()
{
	NodeName = TEXT("Enemy Attack Slot");

	// 탐색 때만 검사하므로 다른 노드를 끊는 용도로는 쓰지 않는다.
	bAllowAbortLowerPri = false;
	bAllowAbortChildNodes = false;

	// 시퀀스에 들어갈 때 잡고 나올 때 반납한다.
	bNotifyActivation = true;
	bNotifyDeactivation = true;

	// 새로 만든 BB의 Object 키는 Base Class가 Object라서 Actor로 거르면 선택할 수 없다.
	TargetKey.AddObjectFilter(this, GET_MEMBER_NAME_CHECKED(UBTDecorator_EnemyAttackSlot, TargetKey), UObject::StaticClass());
	TargetKey.SelectedKeyName = TEXT("TargetActor");
}

void UBTDecorator_EnemyAttackSlot::InitializeFromAsset(UBehaviorTree& Asset)
{
	Super::InitializeFromAsset(Asset);

	if (const UBlackboardData* BlackboardAsset = GetBlackboardAsset())
	{
		TargetKey.ResolveSelectedKey(*BlackboardAsset);
	}
}

FString UBTDecorator_EnemyAttackSlot::GetStaticDescription() const
{
	return FString::Printf(TEXT("Attack slot (rules on BP_EnemyAIController)\nTarget: %s"), *TargetKey.SelectedKeyName.ToString());
}

bool UBTDecorator_EnemyAttackSlot::CalculateRawConditionValue(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) const
{
	const AEnemyAIController* EnemyController = Cast<AEnemyAIController>(OwnerComp.GetAIOwner());
	const UBlackboardComponent* Blackboard = OwnerComp.GetBlackboardComponent();
	if (!EnemyController || !Blackboard)
	{
		return false;
	}

	const AActor* Target = Cast<AActor>(Blackboard->GetValueAsObject(TargetKey.SelectedKeyName));
	return EnemyController->CanStartStrike(Target);
}

void UBTDecorator_EnemyAttackSlot::OnNodeActivation(FBehaviorTreeSearchData& SearchData)
{
	AEnemyAIController* EnemyController = Cast<AEnemyAIController>(SearchData.OwnerComp.GetAIOwner());
	const UBlackboardComponent* Blackboard = SearchData.OwnerComp.GetBlackboardComponent();
	if (EnemyController && Blackboard)
	{
		EnemyController->AcquireStrikeSlot(Cast<AActor>(Blackboard->GetValueAsObject(TargetKey.SelectedKeyName)));
	}
}

void UBTDecorator_EnemyAttackSlot::OnNodeDeactivation(FBehaviorTreeSearchData& SearchData, EBTNodeResult::Type NodeResult)
{
	// 조건이 실패하면 엔진이 이 함수를 부르지 않으므로 재진입 쿨이 잘못 걸리지 않는다.
	AEnemyAIController* EnemyController = Cast<AEnemyAIController>(SearchData.OwnerComp.GetAIOwner());
	if (!EnemyController)
	{
		return;
	}

	// 타깃을 잃으면 Combat 데코레이터가 Self로 끊어 Failed로 들어오므로, 키가 비었는지로 끊긴 것을 가려낸다.
	const UBlackboardComponent* Blackboard = SearchData.OwnerComp.GetBlackboardComponent();
	const bool bTargetLost = Blackboard && !Blackboard->GetValueAsObject(TargetKey.SelectedKeyName);
	EnemyController->ReleaseStrikeSlot(NodeResult == EBTNodeResult::Aborted || bTargetLost);
}
