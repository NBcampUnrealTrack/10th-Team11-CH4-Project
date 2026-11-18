#include "Enemy/AI/BTTask_EnemyKeepDistance.h"

#include "AIController.h"
#include "BehaviorTree/BehaviorTreeComponent.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "BehaviorTree/BlackboardData.h"
#include "DrawDebugHelpers.h"
#include "Enemy/EnemyAIController.h"
#include "Enemy/EnemyCharacter.h"
#include "Enemy/EnemyCombatSubsystem.h"
#include "Engine/World.h"
#include "Navigation/PathFollowingComponent.h"
#include "NavigationSystem.h"

UBTTask_EnemyKeepDistance::UBTTask_EnemyKeepDistance()
{
	NodeName = TEXT("Enemy Keep Distance");
	INIT_TASK_NODE_NOTIFY_FLAGS();

	// 수십 마리가 매 프레임 경로를 찾지 않게 간격을 두고 돈다.
	bTickIntervals = true;

	TargetKey.AddObjectFilter(this, GET_MEMBER_NAME_CHECKED(UBTTask_EnemyKeepDistance, TargetKey), UObject::StaticClass());
	TargetKey.SelectedKeyName = TEXT("TargetActor");
}

EBTNodeResult::Type UBTTask_EnemyKeepDistance::ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	AAIController* AIController = OwnerComp.GetAIOwner();
	AEnemyCharacter* Enemy = AIController ? Cast<AEnemyCharacter>(AIController->GetPawn()) : nullptr;
	const UBlackboardComponent* Blackboard = OwnerComp.GetBlackboardComponent();
	AActor* Target = Blackboard ? Cast<AActor>(Blackboard->GetValueAsObject(TargetKey.SelectedKeyName)) : nullptr;
	if (!Enemy || !Target)
	{
		return EBTNodeResult::Failed;
	}

	// Strike 밖에서 활성 공격권을 쥐고 있으면 탐색 롤백으로 샌 것이라 돌려놓는다.
	if (UEnemyCombatSubsystem* CombatSubsystem = UWorld::GetSubsystem<UEnemyCombatSubsystem>(OwnerComp.GetWorld()))
	{
		CombatSubsystem->ReleaseAttackSlot(Enemy, 0.f);
		CombatSubsystem->NoteRingMember(Target, Enemy);
	}

	const FEnemySpacingSettings& Spacing = Enemy->GetSpacing();
	FBTEnemyKeepDistanceMemory* Memory = CastInstanceNodeMemory<FBTEnemyKeepDistanceMemory>(NodeMemory);
	Memory->Radius = FMath::FRandRange(Spacing.PreferredDistanceMin, Spacing.PreferredDistanceMax);
	Memory->TimeLeft = FMath::FRandRange(Spacing.CircleTimeMin, Spacing.CircleTimeMax);
	Memory->Elapsed = 0.f;
	Memory->OrbitSign = FMath::FRand() < Spacing.HoldStillChance ? 0 : (FMath::RandBool() ? 1 : -1);
	Memory->bStrafing = false;
	Memory->bIssuedMove = false;
	Memory->bSpreading = false;
	Memory->SpreadPause = 0.f;
	Memory->LastLocation = Enemy->GetNavAgentLocation();
	Memory->LastGoal = FAISystem::InvalidLocation;

	UpdateMove(*AIController, *Enemy, *Target, *Memory, 0.f, false, true);

	// 첫 틱을 흩어 두어 여러 마리가 같은 프레임에 몰려 경로를 찾지 않게 한다.
	SetNextTickTime(NodeMemory, FMath::FRandRange(0.2f, Spacing.RepathInterval));
	return EBTNodeResult::InProgress;
}

void UBTTask_EnemyKeepDistance::TickTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds)
{
	AAIController* AIController = OwnerComp.GetAIOwner();
	AEnemyCharacter* Enemy = AIController ? Cast<AEnemyCharacter>(AIController->GetPawn()) : nullptr;
	const UBlackboardComponent* Blackboard = OwnerComp.GetBlackboardComponent();
	AActor* Target = Blackboard ? Cast<AActor>(Blackboard->GetValueAsObject(TargetKey.SelectedKeyName)) : nullptr;
	if (!Enemy || !Target)
	{
		FinishLatentTask(OwnerComp, EBTNodeResult::Failed);
		return;
	}

	FBTEnemyKeepDistanceMemory* Memory = CastInstanceNodeMemory<FBTEnemyKeepDistanceMemory>(NodeMemory);

	UEnemyCombatSubsystem* CombatSubsystem = UWorld::GetSubsystem<UEnemyCombatSubsystem>(OwnerComp.GetWorld());
	if (CombatSubsystem)
	{
		CombatSubsystem->NoteRingMember(Target, Enemy);
	}

	// 첫 틱은 정지 상태에서 막 출발한 참이라 막힘 판정에서 뺀다.
	const bool bCheckBlocked = Memory->Elapsed > 0.f;
	Memory->TimeLeft -= DeltaSeconds;
	Memory->Elapsed += DeltaSeconds;

	// 대시 중에 경로를 다시 내면 루트 모션과 싸우고, 이동량으로 막힘을 오판한다.
	if (Enemy->IsDashing())
	{
		Memory->LastLocation = Enemy->GetNavAgentLocation();
		Memory->bIssuedMove = false;
		SetNextTickTime(NodeMemory, 0.1f);
		return;
	}

	// 가려져 있으면 응시하고 서 있어 봐야 던질 수 없으므로 돌기 시작한다.
	const bool bSightBlocked = bRequireLineOfSight && !Enemy->HasLineOfSightTo(Target);
	if (bSightBlocked && Memory->OrbitSign == 0)
	{
		Memory->OrbitSign = FMath::RandBool() ? 1 : -1;
	}

	// 가려진 동안 끝내면 다음 실행이 도는 방향을 다시 뽑아서 벽 뒤에서 왔다 갔다 하므로, 보일 때까지 같은 방향으로 돈다.
	if (Memory->TimeLeft <= 0.f && !bSightBlocked)
	{
		FinishLatentTask(OwnerComp, EBTNodeResult::Succeeded);
		return;
	}

	// 원을 조금이라도 돈 뒤에는 공격권이 비는 즉시 덤빈다. 타깃이 틈을 보이면 그 시간도 기다리지 않는다.
	const FEnemySpacingSettings& Spacing = Enemy->GetSpacing();
	const AEnemyAIController* EnemyController = Cast<AEnemyAIController>(AIController);
	const bool bOpening = CombatSubsystem && CombatSubsystem->IsTargetOpenTo(Target, Enemy);
	const float MinCircleTime = bOpening ? 0.f : Spacing.MinCircleTimeBeforeEngage;
	if (!bSightBlocked && Memory->Elapsed >= MinCircleTime && EnemyController && EnemyController->CanStartStrike(Target))
	{
		FinishLatentTask(OwnerComp, EBTNodeResult::Succeeded);
		return;
	}

	UpdateMove(*AIController, *Enemy, *Target, *Memory, DeltaSeconds, bCheckBlocked, !bSightBlocked);
	SetNextTickTime(NodeMemory, Spacing.RepathInterval + FMath::FRandRange(-0.05f, 0.05f));
}

void UBTTask_EnemyKeepDistance::OnTaskFinished(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, EBTNodeResult::Type TaskResult)
{
	// 성공이면 Strike나 다음 원 돌기가 바로 이어지므로 이동, 포커스, 속도를 그대로 두고 다음 태스크가 정한다.
	// 여기서 풀면 다음 태스크가 시작되기 전 몇 프레임 동안 진행 방향으로 돌고 가속해 움찔한다.
	AAIController* AIController = OwnerComp.GetAIOwner();
	if (AIController && TaskResult != EBTNodeResult::Succeeded)
	{
		AIController->ClearFocus(EAIFocusPriority::Gameplay);
		AIController->StopMovement();

		if (AEnemyCharacter* Enemy = Cast<AEnemyCharacter>(AIController->GetPawn()))
		{
			Enemy->SetMovePace(EEnemyMovePace::Run);
		}
	}

	Super::OnTaskFinished(OwnerComp, NodeMemory, TaskResult);
}

void UBTTask_EnemyKeepDistance::UpdateMove(AAIController& AIController, AEnemyCharacter& Enemy, AActor& Target, FBTEnemyKeepDistanceMemory& Memory, float DeltaSeconds, bool bCheckBlocked, bool bAllowSpread) const
{
	// 목표점을 진행 방향으로 이만큼 앞서 두어 도착 정지 없이 계속 움직이게 한다.
	constexpr float LeadFactor = 1.6f;
	constexpr float MinStepDegrees = 8.f;
	constexpr float MaxStepDegrees = 30.f;
	// 실제 이동량이 기대치의 이 비율에 못 미치면 막힌 것으로 본다.
	constexpr float BlockedMoveRatio = 0.25f;
	// 달리기와 옆걸음질 경계에서 모드가 떨지 않게 두는 폭.
	constexpr float ModeHysteresis = 100.f;
	constexpr float RepathSkipDistance = 50.f;
	constexpr float AcceptanceRadius = 40.f;
	// 벽이 이보다 가까우면 목표를 자르지 않고 반대로 돈다.
	constexpr float WallFlipDistance = 60.f;
	// 옆 적과의 각도가 바라는 간격의 이 비율보다 좁으면 벌리기 시작하고, 이 비율까지 벌어지면 멈춘다.
	constexpr float SpreadStartRatio = 0.75f;
	constexpr float SpreadStopRatio = 0.95f;
	constexpr float SpreadPauseAfterFlip = 1.5f;

	const FEnemySpacingSettings& Spacing = Enemy.GetSpacing();
	const FVector SelfLocation = Enemy.GetNavAgentLocation();
	const FVector TargetLocation = Target.GetActorLocation();
	const float Distance = FVector::Dist2D(SelfLocation, TargetLocation);

	// 멀면 진행 방향을 보며 달려서 링으로 돌아오고, 가까우면 타깃을 보며 천천히 움직인다.
	if (Distance > Memory.Radius + Spacing.FarRunMargin)
	{
		Memory.bStrafing = false;
	}
	else if (Distance < Memory.Radius + Spacing.FarRunMargin - ModeHysteresis)
	{
		Memory.bStrafing = true;
	}

	if (Memory.bStrafing)
	{
		AIController.SetFocus(&Target, EAIFocusPriority::Gameplay);
		Enemy.SetMovePace(EEnemyMovePace::Strafe);
	}
	else
	{
		AIController.ClearFocus(EAIFocusPriority::Gameplay);
		Enemy.SetMovePace(EEnemyMovePace::Run);
	}

	// 링 위에서 서로 밀리거나 벽에 걸려 제자리걸음이면 반대로 돈다.
	if (bCheckBlocked && Memory.bIssuedMove && Memory.OrbitSign != 0)
	{
		const float MovedDistance = FVector::Dist2D(SelfLocation, Memory.LastLocation);
		if (MovedDistance < BlockedMoveRatio * Spacing.StrafeSpeed * DeltaSeconds)
		{
			Memory.OrbitSign = -Memory.OrbitSign;
			Memory.SpreadPause = SpreadPauseAfterFlip;
		}
	}

	// 포위: 같은 링의 옆 적과 간격이 좁으면 그 반대쪽으로 돌고, 충분히 벌어지면 그 자리에서 타깃을 본다.
	Memory.SpreadPause = FMath::Max(Memory.SpreadPause - DeltaSeconds, 0.f);
	const AEnemyAIController* EnemyController = Cast<AEnemyAIController>(&AIController);
	const UEnemyCombatSubsystem* CombatSubsystem = UWorld::GetSubsystem<UEnemyCombatSubsystem>(Enemy.GetWorld());
	const float SurroundMaxGap = EnemyController ? EnemyController->GetEngageRules().SurroundMaxGap : 0.f;
	float NeighborDelta = 0.f;
	int32 RingCount = 1;
	if (bAllowSpread && SurroundMaxGap > 0.f && Memory.SpreadPause <= 0.f && CombatSubsystem
		&& CombatSubsystem->FindNearestRingNeighbor(&Target, &Enemy, NeighborDelta, RingCount))
	{
		const float DesiredGap = FMath::Min(360.f / RingCount, SurroundMaxGap);
		const float Gap = FMath::Abs(NeighborDelta);
		if (Gap < DesiredGap * SpreadStartRatio)
		{
			Memory.bSpreading = true;
		}
		else if (Gap >= DesiredGap * SpreadStopRatio)
		{
			Memory.bSpreading = false;
		}

		// 이웃에서 멀어지는 쪽으로 돈다. 각도는 반시계가 +라 OrbitSign과 부호가 같다.
		Memory.OrbitSign = Memory.bSpreading ? (NeighborDelta >= 0.f ? 1 : -1) : 0;
	}

	Memory.LastLocation = SelfLocation;
	Memory.bIssuedMove = false;

	// 응시 중에는 링에서 크게 벗어나지 않으면 서 있는다.
	if (Memory.OrbitSign == 0 && FMath::Abs(Distance - Memory.Radius) < Spacing.HoldTolerance)
	{
		// 앞 태스크가 남긴 이동이 있으면 그대로 미끄러져 가므로 멈춘다.
		if (AIController.GetMoveStatus() != EPathFollowingStatus::Idle)
		{
			AIController.StopMovement();
		}

		return;
	}

	// 반경을 고정해 두면 링 안쪽에 있을 때 목표가 바깥에 생겨 타깃을 보며 뒷걸음질하게 되고, 안쪽으로 말려 들지도 않는다.
	const FVector Away = (SelfLocation - TargetLocation).GetSafeNormal2D();
	const float StepDegrees = FMath::Clamp(FMath::RadiansToDegrees(Spacing.StrafeSpeed * Spacing.RepathInterval * LeadFactor / Memory.Radius), MinStepDegrees, MaxStepDegrees);
	auto MakeGoal = [&]()
	{
		const float Angle = Memory.bStrafing ? Memory.OrbitSign * StepDegrees : 0.f;
		FVector NewGoal = TargetLocation + Away.RotateAngleAxis(Angle, FVector::UpVector) * Memory.Radius;
		NewGoal.Z = SelfLocation.Z;
		return NewGoal;
	};

	FVector Goal = MakeGoal();
	const bool bOrbiting = Memory.bStrafing && Memory.OrbitSign != 0;

	// 직선 레이캐스트로 목표를 자르면 기둥 앞에서 멈추므로, 원을 돌 때 벽을 보는 데만 쓰고 우회는 경로 탐색에 맡긴다.
	UNavigationSystemV1* NavSys = FNavigationSystem::GetCurrent<UNavigationSystemV1>(Enemy.GetWorld());
	if (bOrbiting && NavSys)
	{
		// 벽에 붙으면 발 위치가 내비 폴리곤 밖이라 레이캐스트가 제자리에서 막힌 것으로 나온다.
		const FNavAgentProperties& AgentProperties = AIController.GetNavAgentPropertiesRef();
		FVector RayStart = SelfLocation;
		FNavLocation NavLocation;
		if (NavSys->ProjectPointToNavigation(SelfLocation, NavLocation, INVALID_NAVEXTENT, &AgentProperties))
		{
			RayStart = NavLocation.Location;
		}

		FVector NavHitLocation;
		bool bBlocked = UNavigationSystemV1::NavigationRaycast(&Enemy, RayStart, Goal, NavHitLocation, {}, &AIController);
		if (bBlocked && FVector::Dist2D(RayStart, NavHitLocation) < WallFlipDistance)
		{
			Memory.OrbitSign = -Memory.OrbitSign;
			Memory.SpreadPause = SpreadPauseAfterFlip;
			Goal = MakeGoal();
			bBlocked = UNavigationSystemV1::NavigationRaycast(&Enemy, RayStart, Goal, NavHitLocation, {}, &AIController);
		}

		// 링이 내비 밖으로 나갈 때만 경계까지 간다.
		if (bBlocked && !NavSys->ProjectPointToNavigation(Goal, NavLocation, INVALID_NAVEXTENT, &AgentProperties))
		{
			Goal = NavHitLocation;
		}
	}

	if (Enemy.ShouldDrawDebug())
	{
		const UWorld* World = Enemy.GetWorld();
		DrawDebugSphere(World, Goal, 20.f, 8, FColor::Green, false, Spacing.RepathInterval);
		DrawDebugCircle(World, TargetLocation, Memory.Radius, 32, FColor::Cyan, false, Spacing.RepathInterval, 0, 0.f, FVector(1.f, 0.f, 0.f), FVector(0.f, 1.f, 0.f), false);
	}

	// 목표가 거의 그대로면 경로를 다시 찾지 않는다.
	if (FVector::Dist2D(Goal, Memory.LastGoal) < RepathSkipDistance && AIController.GetMoveStatus() == EPathFollowingStatus::Moving)
	{
		Memory.bIssuedMove = true;
		return;
	}

	// 목표 투영은 기본값(bProjectGoalOnNavigation)대로 엔진이 한다.
	FAIMoveRequest MoveRequest(Goal);
	MoveRequest.SetAcceptanceRadius(AcceptanceRadius)
		.SetReachTestIncludesAgentRadius(false)
		.SetAllowPartialPath(true);

	FPathFollowingRequestResult Result = AIController.MoveTo(MoveRequest);
	if (Result.Code == EPathFollowingRequestResult::Failed)
	{
		if (bOrbiting)
		{
			Memory.OrbitSign = -Memory.OrbitSign;
			Memory.SpreadPause = SpreadPauseAfterFlip;
			return;
		}

		// 링 지점이 장애물 속이면 방향을 바꿔도 목표가 그대로라, 타깃 쪽으로 경로를 찾아 반경까지만 다가간다.
		FAIMoveRequest TargetMoveRequest(&Target);
		TargetMoveRequest.SetAcceptanceRadius(Memory.Radius)
			.SetReachTestIncludesAgentRadius(false)
			.SetReachTestIncludesGoalRadius(false)
			.SetAllowPartialPath(true);

		Result = AIController.MoveTo(TargetMoveRequest);
		if (Result.Code == EPathFollowingRequestResult::Failed)
		{
			return;
		}
	}

	// 대체 이동도 링 지점을 기록해 두어, 목표가 그대로인 동안 다음 틱에 다시 요청하지 않게 한다.
	Memory.LastGoal = Goal;
	Memory.bIssuedMove = Result.Code == EPathFollowingRequestResult::RequestSuccessful;
}

uint16 UBTTask_EnemyKeepDistance::GetInstanceMemorySize() const
{
	return sizeof(FBTEnemyKeepDistanceMemory);
}

void UBTTask_EnemyKeepDistance::InitializeMemory(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, EBTMemoryInit::Type InitType) const
{
	InitializeNodeMemory<FBTEnemyKeepDistanceMemory>(NodeMemory, InitType);
}

void UBTTask_EnemyKeepDistance::CleanupMemory(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, EBTMemoryClear::Type CleanupType) const
{
	CleanupNodeMemory<FBTEnemyKeepDistanceMemory>(NodeMemory, CleanupType);
}

void UBTTask_EnemyKeepDistance::InitializeFromAsset(UBehaviorTree& Asset)
{
	Super::InitializeFromAsset(Asset);

	if (const UBlackboardData* BlackboardAsset = GetBlackboardAsset())
	{
		TargetKey.ResolveSelectedKey(*BlackboardAsset);
	}
}

FString UBTTask_EnemyKeepDistance::GetStaticDescription() const
{
	return FString::Printf(TEXT("Target: %s"), *TargetKey.SelectedKeyName.ToString());
}
