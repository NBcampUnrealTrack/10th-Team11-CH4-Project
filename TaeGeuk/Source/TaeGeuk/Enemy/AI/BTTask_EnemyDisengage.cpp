#include "Enemy/AI/BTTask_EnemyDisengage.h"

#include "AIController.h"
#include "BehaviorTree/BehaviorTreeComponent.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "BehaviorTree/BlackboardData.h"
#include "Enemy/EnemyCharacter.h"

UBTTask_EnemyDisengage::UBTTask_EnemyDisengage()
{
	NodeName = TEXT("Enemy Disengage");
	INIT_TASK_NODE_NOTIFY_FLAGS();

	TargetKey.AddObjectFilter(this, GET_MEMBER_NAME_CHECKED(UBTTask_EnemyDisengage, TargetKey), UObject::StaticClass());
	TargetKey.SelectedKeyName = TEXT("TargetActor");
}

EBTNodeResult::Type UBTTask_EnemyDisengage::ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	AAIController* AIController = OwnerComp.GetAIOwner();
	AEnemyCharacter* Enemy = AIController ? Cast<AEnemyCharacter>(AIController->GetPawn()) : nullptr;
	const UBlackboardComponent* Blackboard = OwnerComp.GetBlackboardComponent();
	AActor* Target = Blackboard ? Cast<AActor>(Blackboard->GetValueAsObject(TargetKey.SelectedKeyName)) : nullptr;
	if (!Enemy || !Target || !Enemy->TryDisengage(Target))
	{
		return EBTNodeResult::Succeeded;
	}

	// 뒤로 빠지는 동안 등을 보이며 도망치는 것처럼 보이지 않게 타깃을 본다.
	AIController->SetFocus(Target, EAIFocusPriority::Gameplay);
	return EBTNodeResult::InProgress;
}

void UBTTask_EnemyDisengage::TickTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds)
{
	const AAIController* AIController = OwnerComp.GetAIOwner();
	const AEnemyCharacter* Enemy = AIController ? Cast<AEnemyCharacter>(AIController->GetPawn()) : nullptr;
	if (!Enemy || !Enemy->IsDashing())
	{
		FinishLatentTask(OwnerComp, EBTNodeResult::Succeeded);
	}
}

void UBTTask_EnemyDisengage::OnTaskFinished(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, EBTNodeResult::Type TaskResult)
{
	AAIController* AIController = OwnerComp.GetAIOwner();
	if (AIController)
	{
		AIController->ClearFocus(EAIFocusPriority::Gameplay);
	}

	// 경직 넉백이 백스텝을 대체했을 수 있으므로 백스텝일 때만 멈춘다.
	AEnemyCharacter* Enemy = AIController ? Cast<AEnemyCharacter>(AIController->GetPawn()) : nullptr;
	if (Enemy && TaskResult == EBTNodeResult::Aborted)
	{
		Enemy->StopDash(EEnemyDashKind::Backstep);
	}

	Super::OnTaskFinished(OwnerComp, NodeMemory, TaskResult);
}

void UBTTask_EnemyDisengage::InitializeFromAsset(UBehaviorTree& Asset)
{
	Super::InitializeFromAsset(Asset);

	if (const UBlackboardData* BlackboardAsset = GetBlackboardAsset())
	{
		TargetKey.ResolveSelectedKey(*BlackboardAsset);
	}
}

FString UBTTask_EnemyDisengage::GetStaticDescription() const
{
	return FString::Printf(TEXT("Target: %s"), *TargetKey.SelectedKeyName.ToString());
}
