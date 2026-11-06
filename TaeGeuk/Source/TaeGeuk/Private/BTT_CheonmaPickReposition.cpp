
#include "BTT_CheonmaPickReposition.h"

// AI 및 Blackboard
#include "AIController.h"
#include "BehaviorTree/BehaviorTreeComponent.h"
#include "BehaviorTree/BlackboardComponent.h"

// 액터
#include "GameFramework/Pawn.h"
#include "GameFramework/Actor.h"

// UE 5.8 내비게이션 헤더
#include "NavigationSystem.h"
#include "AI/Navigation/NavigationTypes.h"

// 월드 및 디버그
#include "Engine/World.h"
#include "DrawDebugHelpers.h"

// =====================================================
// 생성자
// =====================================================

UBTT_CheonmaPickReposition::UBTT_CheonmaPickReposition()
{
	NodeName = TEXT("Pick Cheonma Reposition");

	// Task 자체에는 지속 상태가 필요하지 않음
	bCreateNodeInstance = false;
	bNotifyTick = false;
}

// =====================================================
// 이동 위치 선정
// =====================================================

EBTNodeResult::Type
UBTT_CheonmaPickReposition::ExecuteTask(
	UBehaviorTreeComponent& OwnerComp,
	uint8* NodeMemory)
{
	AAIController* AI = OwnerComp.GetAIOwner();
	UBlackboardComponent* BB =
		OwnerComp.GetBlackboardComponent();

	if (!IsValid(AI) || !IsValid(BB))
	{
		return EBTNodeResult::Failed;
	}

	APawn* Boss = AI->GetPawn();

	if (!IsValid(Boss))
	{
		return EBTNodeResult::Failed;
	}

	// Blackboard에서 플레이어 가져오기
	AActor* Target = Cast<AActor>(
		BB->GetValueAsObject(TargetKeyName)
	);

	if (!IsValid(Target))
	{
		return EBTNodeResult::Failed;
	}

	const FVector BossLocation = Boss->GetActorLocation();
	const FVector TargetLocation = Target->GetActorLocation();

	// 플레이어와의 수평 거리
	const float DistanceToTarget = FVector::Dist2D(
		BossLocation,
		TargetLocation
	);

	// 설정한 전투 거리에서만 재배치
	if (DistanceToTarget < MinCombatDistance ||
		DistanceToTarget > MaxCombatDistance)
	{
		return EBTNodeResult::Failed;
	}

	UWorld* World = Boss->GetWorld();

	if (!IsValid(World))
	{
		return EBTNodeResult::Failed;
	}

	// NavMesh에서 이동 가능한 지점을 찾을 시스템
	UNavigationSystemV1* NavSystem =
		UNavigationSystemV1::GetCurrent(World);

	if (!IsValid(NavSystem))
	{
		UE_LOG(
			LogTemp,
			Warning,
			TEXT("[CheonmaMove] NavigationSystem Missing")
		);

		return EBTNodeResult::Failed;
	}

	// 현재 보스에서 플레이어를 향하는 수평 방향
	FVector ToTarget = TargetLocation - BossLocation;
	ToTarget.Z = 0.0f;
	ToTarget = ToTarget.GetSafeNormal();

	if (ToTarget.IsNearlyZero())
	{
		return EBTNodeResult::Failed;
	}

	// 최적 후보
	bool bFoundLocation = false;
	FVector BestLocation = BossLocation;
	float BestScore = -BIG_NUMBER;

	const int32 Attempts = FMath::Clamp(
		SampleCount,
		1,
		64
	);

	// =============================================
	// NavMesh에서 후보 위치 탐색
	// =============================================

	for (int32 Index = 0; Index < Attempts; ++Index)
	{
		FNavLocation Candidate;

		// 이동 가능한 지점을 NavMesh에서 검색
		const bool bFound =
			NavSystem->GetRandomReachablePointInRadius(
				BossLocation,
				SearchRadius,
				Candidate
			);

		if (!bFound)
		{
			continue;
		}

		const FVector CandidateLocation = Candidate.Location;

		// 현재 위치에서 후보까지 수평 거리
		const float MoveDistance = FVector::Dist2D(
			BossLocation,
			CandidateLocation
		);

		// 너무 조금 움직이는 후보는 제외
		if (MoveDistance < MinimumMoveDistance)
		{
			continue;
		}

		// 이동 이후 플레이어와의 거리
		const float CandidateTargetDistance =
			FVector::Dist2D(
				CandidateLocation,
				TargetLocation
			);

		// 전투 거리를 벗어나는 후보 제외
		if (CandidateTargetDistance < MinCombatDistance ||
			CandidateTargetDistance > MaxCombatDistance)
		{
			continue;
		}

		// 보스가 이동할 방향
		FVector MoveDirection =
			CandidateLocation - BossLocation;

		MoveDirection.Z = 0.0f;
		MoveDirection = MoveDirection.GetSafeNormal();

		if (MoveDirection.IsNearlyZero())
		{
			continue;
		}

		// 플레이어 방향과 직각에 가까울수록 높은 점수
		const float SideScore = 1.0f - FMath::Abs(
			FVector::DotProduct(
				MoveDirection,
				ToTarget
			)
		);

		// 적당한 이동 거리를 선호
		const float IdealMoveDistance =
			SearchRadius * 0.7f;

		const float DistanceScore = 1.0f - FMath::Clamp(
			FMath::Abs(
				MoveDistance - IdealMoveDistance
			) / FMath::Max(SearchRadius, 1.0f),
			0.0f,
			1.0f
		);

		// 횡이동에 더 높은 가중치 부여
		const float TotalScore =
			SideScore * 2.0f + DistanceScore;

		if (TotalScore > BestScore)
		{
			BestScore = TotalScore;
			BestLocation = CandidateLocation;
			bFoundLocation = true;
		}
	}

	// 유효한 위치가 없으면 기존 BT 공격 분기로 이동
	if (!bFoundLocation)
	{
		UE_LOG(
			LogTemp,
			Verbose,
			TEXT("[CheonmaMove] No Valid Reposition Location")
		);

		return EBTNodeResult::Failed;
	}

	// Blackboard에 이동 목표 저장
	BB->SetValueAsVector(
		DestinationKeyName,
		BestLocation
	);

	// 디버그용 이동 경로 표시
	if (bShowDebug)
	{
		DrawDebugSphere(
			World,
			BestLocation,
			35.0f,
			12,
			FColor::Purple,
			false,
			3.0f,
			0,
			2.5f
		);

		DrawDebugLine(
			World,
			BossLocation,
			BestLocation,
			FColor::Purple,
			false,
			3.0f,
			0,
			2.0f
		);
	}

	UE_LOG(
		LogTemp,
		Log,
		TEXT(
			"[CheonmaMove] Reposition Selected "
			"Distance=%.1f Location=%s"
		),
		DistanceToTarget,
		*BestLocation.ToString()
	);

	// 위치 선정 완료. 다음 Move To가 실제로 이동한다.
	return EBTNodeResult::Succeeded;
}
