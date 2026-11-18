
#include "BTS_CheonmaValidateTarget.h"

// AI
#include "AIController.h"
#include "BehaviorTree/BehaviorTreeComponent.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "BehaviorTree/BlackboardData.h"

// 게임
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"

// 천마
#include "Boss/Cheonma/CheonmaSkillComponent.h"

// 플레이어
#include "TGPlayerCharacter.h"

// =====================================================
// 생성자
// =====================================================

UBTS_CheonmaValidateTarget::UBTS_CheonmaValidateTarget()
{
	NodeName = TEXT("Cheonma Validate Target");

	bNotifyTick = true;

	// 0.1초 간격으로 타겟 상태 검사
	Interval = 0.1f;
	RandomDeviation = 0.0f;
}

// =====================================================
// Service Tick
// =====================================================

void UBTS_CheonmaValidateTarget::TickNode(
	UBehaviorTreeComponent& OwnerComp,
	uint8* NodeMemory,
	float DeltaSeconds)
{
	Super::TickNode(
		OwnerComp,
		NodeMemory,
		DeltaSeconds
	);

	AAIController* AI =
		OwnerComp.GetAIOwner();

	UBlackboardComponent* Blackboard =
		OwnerComp.GetBlackboardComponent();

	if (!IsValid(AI) ||
		!IsValid(Blackboard) ||
		!AI->HasAuthority())
	{
		return;
	}

	// ==========================================
	// 1. 현재 타겟 가져오기
	// ==========================================

	AActor* CurrentTarget =
		Cast<AActor>(
			Blackboard->GetValueAsObject(
				TargetActorKeyName
			)
		);

	// ==========================================
	// 2. 현재 타겟이 없는 경우
	// ==========================================

	if (!IsValid(CurrentTarget))
	{
		// 부활한 플레이어를 다시 찾는다.
		TryAcquireTarget(AI, Blackboard);
		return;
	}

	// ==========================================
	// 3. 현재 타겟이 플레이어인지 확인
	// ==========================================

	ATGPlayerCharacter* PlayerTarget =
		Cast<ATGPlayerCharacter>(
			CurrentTarget
		);

	if (!IsValid(PlayerTarget))
	{
		return;
	}

	// ==========================================
	// 4. 살아 있는 플레이어라면 유지
	// ==========================================

	if (!PlayerTarget->bIsDead)
	{
		return;
	}

	// ==========================================
	// 5. 죽은 플레이어 감지
	// ==========================================

	UE_LOG(
		LogTemp,
		Warning,
		TEXT(
			"[CheonmaAI] Dead Target Detected: %s"
		),
		*GetNameSafe(PlayerTarget)
	);

	// ==========================================
	// 6. Blackboard 타겟 제거
	// ==========================================

	Blackboard->ClearValue(
		TargetActorKeyName
	);

	if (!TargetLocationKeyName.IsNone() &&
		Blackboard->GetKeyID(
			TargetLocationKeyName
		) != FBlackboard::InvalidKey)
	{
		Blackboard->ClearValue(
			TargetLocationKeyName
		);
	}

	// ==========================================
	// 7. 사용 중인 스킬 중단
	// ==========================================

	APawn* BossPawn = AI->GetPawn();

	if (IsValid(BossPawn))
	{
		UCheonmaSkillComponent* SkillComponent =
			BossPawn->FindComponentByClass<
			UCheonmaSkillComponent
			>();

		if (IsValid(SkillComponent) &&
			SkillComponent->IsBusy())
		{
			SkillComponent->CancelCurrentSkill();

			UE_LOG(
				LogTemp,
				Warning,
				TEXT(
					"[CheonmaAI] Current Skill Cancelled"
				)
			);
		}
	}

	// ==========================================
	// 8. 이동 및 시선 중단
	// ==========================================

	AI->StopMovement();

	AI->ClearFocus(
		EAIFocusPriority::Gameplay
	);

	UE_LOG(
		LogTemp,
		Warning,
		TEXT(
			"[CheonmaAI] Dead Target Cleared | "
			"TargetActor=None"
		)
	);

	// 다음 Service 실행부터 살아 있는 타겟을 재탐색
}

// =====================================================
// 살아 있는 플레이어 재탐색
// =====================================================

void UBTS_CheonmaValidateTarget::TryAcquireTarget(
	AAIController* AI,
	UBlackboardComponent* Blackboard)
{
	if (!IsValid(AI) || !IsValid(Blackboard))
	{
		return;
	}

	APawn* Boss = AI->GetPawn();

	if (!IsValid(Boss))
	{
		return;
	}

	UWorld* World = Boss->GetWorld();

	if (!IsValid(World))
	{
		return;
	}

	// ==========================================
	// 1. 탐지 거리 설정
	// ==========================================

	const float MaxDistanceSq =
		FMath::Square(
			FMath::Max(100.0f, DetectionRadius)
		);

	float ClosestDistanceSq = MaxDistanceSq;

	ATGPlayerCharacter* BestTarget = nullptr;

	// ==========================================
	// 2. 월드의 플레이어 캐릭터 탐색
	// ==========================================

	for (TActorIterator<ATGPlayerCharacter> It(World);
		It;
		++It)
	{
		ATGPlayerCharacter* Candidate = *It;

		// 유효하지 않은 플레이어 제외
		if (!IsValid(Candidate))
		{
			continue;
		}

		// 죽은 플레이어 제외
		if (Candidate->bIsDead)
		{
			continue;
		}

		// 플레이어가 조종 중인 캐릭터만 선택
		if (!Candidate->IsPlayerControlled())
		{
			continue;
		}

		// ======================================
		// 3. 거리 검사
		// ======================================

		const float DistanceSq =
			FVector::DistSquared(
				Boss->GetActorLocation(),
				Candidate->GetActorLocation()
			);

		if (DistanceSq > ClosestDistanceSq)
		{
			continue;
		}

		// ======================================
		// 4. 시야 검사
		// ======================================

		if (bRequireLineOfSight &&
			!AI->LineOfSightTo(Candidate))
		{
			continue;
		}

		// ======================================
		// 5. 가장 가까운 플레이어 저장
		// ======================================

		ClosestDistanceSq = DistanceSq;

		BestTarget = Candidate;
	}

	// ==========================================
	// 6. 발견한 플레이어가 없다면 종료
	// ==========================================

	if (!IsValid(BestTarget))
	{
		return;
	}

	// ==========================================
	// 7. Blackboard 타겟 재등록
	// ==========================================

	Blackboard->SetValueAsObject(
		TargetActorKeyName,
		BestTarget
	);

	UE_LOG(
		LogTemp,
		Warning,
		TEXT(
			"[CheonmaAI] Target Reacquired: %s"
		),
		*GetNameSafe(BestTarget)
	);
}
