#include "Enemy/AI/BTTask_EnemyRetreat.h"

#include "AIController.h"
#include "BehaviorTree/BehaviorTreeComponent.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "BehaviorTree/BlackboardData.h"
#include "Enemy/EnemyCharacter.h"
#include "Navigation/PathFollowingComponent.h"
#include "NavigationSystem.h"

UBTTask_EnemyRetreat::UBTTask_EnemyRetreat()
{
	NodeName = TEXT("Enemy Retreat");
	INIT_TASK_NODE_NOTIFY_FLAGS();

	TargetKey.AddObjectFilter(this, GET_MEMBER_NAME_CHECKED(UBTTask_EnemyRetreat, TargetKey), UObject::StaticClass());
	TargetKey.SelectedKeyName = TEXT("TargetActor");
}

EBTNodeResult::Type UBTTask_EnemyRetreat::ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	// 정면으로 못 빠지면 좌우로 비스듬히 빠질 곳을 차례로 찾는다.
	static const float CandidateAngles[] = { 0.f, 35.f, -35.f, 70.f, -70.f, 105.f, -105.f };
	// 지금보다 이만큼은 멀어지는 곳이어야 물러나는 의미가 있다.
	constexpr float MinDistanceGain = 150.f;
	// 플레이어가 따라오면 끝없이 달리게 되므로 이 시간(초)이 지나면 멈춰서 싸운다.
	constexpr float MaxRetreatTime = 2.5f;
	constexpr float RetreatAcceptanceRadius = 40.f;

	AAIController* AIController = OwnerComp.GetAIOwner();
	AEnemyCharacter* Enemy = AIController ? Cast<AEnemyCharacter>(AIController->GetPawn()) : nullptr;
	const UBlackboardComponent* Blackboard = OwnerComp.GetBlackboardComponent();
	const AActor* Target = Blackboard ? Cast<AActor>(Blackboard->GetValueAsObject(TargetKey.SelectedKeyName)) : nullptr;
	UNavigationSystemV1* NavSys = FNavigationSystem::GetCurrent<UNavigationSystemV1>(OwnerComp.GetWorld());
	if (!Enemy || !Target || !NavSys)
	{
		return EBTNodeResult::Failed;
	}

	// 실패해도 쿨타임이 돌아야 구석에 몰렸을 때 매 탐색마다 다시 시도하지 않고 공격으로 넘어간다.
	Enemy->StartRetreatCooldown();

	const FNavAgentProperties& AgentProperties = AIController->GetNavAgentPropertiesRef();
	const FVector TargetLocation = Target->GetActorLocation();
	FVector SelfLocation = Enemy->GetNavAgentLocation();
	FNavLocation NavLocation;
	if (NavSys->ProjectPointToNavigation(SelfLocation, NavLocation, INVALID_NAVEXTENT, &AgentProperties))
	{
		SelfLocation = NavLocation.Location;
	}

	const FEnemySpacingSettings& Spacing = Enemy->GetSpacing();
	const float Radius = FMath::FRandRange(Spacing.PreferredDistanceMin, Spacing.PreferredDistanceMax);
	const float CurrentDistance = FVector::Dist2D(SelfLocation, TargetLocation);
	const FVector Away = (SelfLocation - TargetLocation).GetSafeNormal2D();
	// 매번 같은 쪽으로만 빠지지 않게 좌우를 뒤집는다.
	const float Side = FMath::RandBool() ? 1.f : -1.f;

	bool bFound = false;
	FVector Goal = FVector::ZeroVector;
	for (const float Angle : CandidateAngles)
	{
		FVector Candidate = TargetLocation + Away.RotateAngleAxis(Angle * Side, FVector::UpVector) * Radius;
		Candidate.Z = SelfLocation.Z;
		if (!NavSys->ProjectPointToNavigation(Candidate, NavLocation, INVALID_NAVEXTENT, &AgentProperties))
		{
			continue;
		}

		// 벽을 돌아가야 하는 곳은 타깃 쪽으로 되돌아 나올 수 있어서 곧장 갈 수 있는 곳만 고른다.
		FVector NavHitLocation;
		if (UNavigationSystemV1::NavigationRaycast(Enemy, SelfLocation, NavLocation.Location, NavHitLocation, {}, AIController))
		{
			continue;
		}

		if (FVector::Dist2D(NavLocation.Location, TargetLocation) < CurrentDistance + MinDistanceGain)
		{
			continue;
		}

		Goal = NavLocation.Location;
		bFound = true;
		break;
	}

	if (!bFound)
	{
		return EBTNodeResult::Failed;
	}

	// 등을 보이고 달려야 걸어서 맴도는 것과 구분된다.
	Enemy->SetMovePace(EEnemyMovePace::Run);
	AIController->ClearFocus(EAIFocusPriority::Gameplay);

	FAIMoveRequest MoveRequest(Goal);
	MoveRequest.SetAcceptanceRadius(RetreatAcceptanceRadius)
		.SetReachTestIncludesAgentRadius(false)
		.SetAllowPartialPath(true);
	if (AIController->MoveTo(MoveRequest).Code == EPathFollowingRequestResult::Failed)
	{
		return EBTNodeResult::Failed;
	}

	CastInstanceNodeMemory<FBTEnemyRetreatMemory>(NodeMemory)->TimeLeft = MaxRetreatTime;
	return EBTNodeResult::InProgress;
}

void UBTTask_EnemyRetreat::TickTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds)
{
	FBTEnemyRetreatMemory* Memory = CastInstanceNodeMemory<FBTEnemyRetreatMemory>(NodeMemory);
	Memory->TimeLeft -= DeltaSeconds;

	const AAIController* AIController = OwnerComp.GetAIOwner();
	if (!AIController || Memory->TimeLeft <= 0.f || AIController->GetMoveStatus() == EPathFollowingStatus::Idle)
	{
		FinishLatentTask(OwnerComp, EBTNodeResult::Succeeded);
	}
}

void UBTTask_EnemyRetreat::OnTaskFinished(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, EBTNodeResult::Type TaskResult)
{
	if (AAIController* AIController = OwnerComp.GetAIOwner())
	{
		AIController->StopMovement();
	}

	Super::OnTaskFinished(OwnerComp, NodeMemory, TaskResult);
}

uint16 UBTTask_EnemyRetreat::GetInstanceMemorySize() const
{
	return sizeof(FBTEnemyRetreatMemory);
}

void UBTTask_EnemyRetreat::InitializeMemory(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, EBTMemoryInit::Type InitType) const
{
	InitializeNodeMemory<FBTEnemyRetreatMemory>(NodeMemory, InitType);
}

void UBTTask_EnemyRetreat::CleanupMemory(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, EBTMemoryClear::Type CleanupType) const
{
	CleanupNodeMemory<FBTEnemyRetreatMemory>(NodeMemory, CleanupType);
}

void UBTTask_EnemyRetreat::InitializeFromAsset(UBehaviorTree& Asset)
{
	Super::InitializeFromAsset(Asset);

	if (const UBlackboardData* BlackboardAsset = GetBlackboardAsset())
	{
		TargetKey.ResolveSelectedKey(*BlackboardAsset);
	}
}

FString UBTTask_EnemyRetreat::GetStaticDescription() const
{
	return FString::Printf(TEXT("Target: %s"), *TargetKey.SelectedKeyName.ToString());
}
