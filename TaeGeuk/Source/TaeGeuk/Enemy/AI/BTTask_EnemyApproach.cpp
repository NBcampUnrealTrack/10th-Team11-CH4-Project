#include "Enemy/AI/BTTask_EnemyApproach.h"

#include "AIController.h"
#include "BehaviorTree/BehaviorTreeComponent.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "BehaviorTree/BlackboardData.h"
#include "Enemy/EnemyCharacter.h"
#include "Enemy/EnemyCombatSubsystem.h"
#include "Engine/World.h"
#include "Navigation/PathFollowingComponent.h"

UBTTask_EnemyApproach::UBTTask_EnemyApproach()
{
	NodeName = TEXT("Enemy Approach");
	INIT_TASK_NODE_NOTIFY_FLAGS();

	TargetKey.AddObjectFilter(this, GET_MEMBER_NAME_CHECKED(UBTTask_EnemyApproach, TargetKey), UObject::StaticClass());
	TargetKey.SelectedKeyName = TEXT("TargetActor");
}

EBTNodeResult::Type UBTTask_EnemyApproach::ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	AAIController* AIController = OwnerComp.GetAIOwner();
	AEnemyCharacter* Enemy = AIController ? Cast<AEnemyCharacter>(AIController->GetPawn()) : nullptr;
	const UBlackboardComponent* Blackboard = OwnerComp.GetBlackboardComponent();
	const UEnemyCombatSubsystem* CombatSubsystem = UWorld::GetSubsystem<UEnemyCombatSubsystem>(OwnerComp.GetWorld());
	if (!Enemy || !Blackboard || !CombatSubsystem)
	{
		return EBTNodeResult::Failed;
	}

	// Keep Distance가 성공으로 끝나면 포커스와 속도를 남겨 두므로 어느 결과로 끝나든 여기서 먼저 정리한다.
	// Gameplay 포커스를 풀어야 Move 포커스가 진행 방향을 보게 된다.
	Enemy->SetMovePace(EEnemyMovePace::Run);
	AIController->ClearFocus(EAIFocusPriority::Gameplay);

	// 탐색 롤백 같은 드문 경로로 공격권 없이 들어온 경우를 걸러낸다.
	const AActor* Target = Cast<AActor>(Blackboard->GetValueAsObject(TargetKey.SelectedKeyName));
	if (!Target || !CombatSubsystem->HasAttackSlot(Target, Enemy))
	{
		return EBTNodeResult::Failed;
	}

	if (Enemy->IsInStrikeRange(Target))
	{
		return EBTNodeResult::Succeeded;
	}

	if (RequestMove(*AIController, *Enemy, *Target).Code == EPathFollowingRequestResult::Failed)
	{
		return EBTNodeResult::Failed;
	}

	FBTEnemyApproachMemory* Memory = CastInstanceNodeMemory<FBTEnemyApproachMemory>(NodeMemory);
	Memory->TimeLeft = Enemy->GetApproachTimeout();
	Memory->RetryTimer = 0.f;
	return EBTNodeResult::InProgress;
}

void UBTTask_EnemyApproach::TickTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds)
{
	// 경로가 끝났는데 아직 사거리 밖일 때 다시 요청하는 간격(초).
	constexpr float RetryInterval = 0.25f;

	AAIController* AIController = OwnerComp.GetAIOwner();
	const AEnemyCharacter* Enemy = AIController ? Cast<AEnemyCharacter>(AIController->GetPawn()) : nullptr;
	const UBlackboardComponent* Blackboard = OwnerComp.GetBlackboardComponent();
	const AActor* Target = Blackboard ? Cast<AActor>(Blackboard->GetValueAsObject(TargetKey.SelectedKeyName)) : nullptr;
	const UEnemyCombatSubsystem* CombatSubsystem = UWorld::GetSubsystem<UEnemyCombatSubsystem>(OwnerComp.GetWorld());
	if (!Enemy || !Target || !CombatSubsystem)
	{
		FinishLatentTask(OwnerComp, EBTNodeResult::Failed);
		return;
	}

	// 서비스가 타깃을 다른 플레이어로 바로 바꾸면 BT가 끊지 않으므로, 새 타깃의 공격권 없이 덤비지 않게 끝낸다.
	if (!CombatSubsystem->HasAttackSlot(Target, Enemy))
	{
		FinishLatentTask(OwnerComp, EBTNodeResult::Failed);
		return;
	}

	if (Enemy->IsInStrikeRange(Target))
	{
		FinishLatentTask(OwnerComp, EBTNodeResult::Succeeded);
		return;
	}

	// 플레이어가 계속 도망치면 공격권을 쥔 채 쫓지 않고 내놓는다.
	FBTEnemyApproachMemory* Memory = CastInstanceNodeMemory<FBTEnemyApproachMemory>(NodeMemory);
	Memory->TimeLeft -= DeltaSeconds;
	if (Memory->TimeLeft <= 0.f)
	{
		FinishLatentTask(OwnerComp, EBTNodeResult::Failed);
		return;
	}

	Memory->RetryTimer -= DeltaSeconds;
	if (Memory->RetryTimer <= 0.f && AIController->GetMoveStatus() == EPathFollowingStatus::Idle)
	{
		RequestMove(*AIController, *Enemy, *Target);
		Memory->RetryTimer = RetryInterval;
	}
}

void UBTTask_EnemyApproach::OnTaskFinished(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, EBTNodeResult::Type TaskResult)
{
	if (AAIController* AIController = OwnerComp.GetAIOwner())
	{
		AIController->StopMovement();
	}

	Super::OnTaskFinished(OwnerComp, NodeMemory, TaskResult);
}

FPathFollowingRequestResult UBTTask_EnemyApproach::RequestMove(AAIController& AIController, const AEnemyCharacter& Enemy, const AActor& Target) const
{
	// 반경 테스트를 꺼서 AcceptanceRadius가 그대로 중심 간 거리가 되게 한다.
	// 사거리 판정보다 조금 안쪽을 목표로 해야 도착 정지보다 IsInStrikeRange가 먼저 걸린다.
	FAIMoveRequest MoveRequest(&Target);
	MoveRequest.SetAcceptanceRadius(Enemy.GetStrikeRange() * 0.9f)
		.SetReachTestIncludesAgentRadius(false)
		.SetReachTestIncludesGoalRadius(false)
		.SetAllowPartialPath(true);

	// 목표가 액터라서 엔진이 위치를 관찰하며 알아서 재경로한다.
	return AIController.MoveTo(MoveRequest);
}

uint16 UBTTask_EnemyApproach::GetInstanceMemorySize() const
{
	return sizeof(FBTEnemyApproachMemory);
}

void UBTTask_EnemyApproach::InitializeMemory(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, EBTMemoryInit::Type InitType) const
{
	InitializeNodeMemory<FBTEnemyApproachMemory>(NodeMemory, InitType);
}

void UBTTask_EnemyApproach::CleanupMemory(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, EBTMemoryClear::Type CleanupType) const
{
	CleanupNodeMemory<FBTEnemyApproachMemory>(NodeMemory, CleanupType);
}

void UBTTask_EnemyApproach::InitializeFromAsset(UBehaviorTree& Asset)
{
	Super::InitializeFromAsset(Asset);

	if (const UBlackboardData* BlackboardAsset = GetBlackboardAsset())
	{
		TargetKey.ResolveSelectedKey(*BlackboardAsset);
	}
}

FString UBTTask_EnemyApproach::GetStaticDescription() const
{
	return FString::Printf(TEXT("Target: %s"), *TargetKey.SelectedKeyName.ToString());
}
