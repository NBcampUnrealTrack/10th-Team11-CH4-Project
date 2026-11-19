
#include "BTS_CheonmaValidateTarget.h"

// ==========================================
// AI / Behavior Tree
// ==========================================

#include "AIController.h"
#include "BehaviorTree/BehaviorTreeComponent.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "BehaviorTree/BlackboardData.h"

// ==========================================
// 월드 / 캐릭터
// ==========================================

#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/Actor.h"

// ==========================================
// 천마 스킬
// ==========================================

#include "Boss/Cheonma/CheonmaSkillComponent.h"

// ==========================================
// 플레이어
// ==========================================

#include "TGPlayerCharacter.h"

// ==========================================
// 사운드
// ==========================================

#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"

// =====================================================
// 생성자
// =====================================================

UBTS_CheonmaValidateTarget::UBTS_CheonmaValidateTarget()
{
	NodeName = TEXT("Cheonma Validate Target");

	// Service Tick 활성화
	bNotifyTick = true;

	// 0.1초마다 타겟 확인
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

	// ==========================================
	// 1. AI / Blackboard 가져오기
	// ==========================================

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
	// 2. 현재 타겟 확인
	// ==========================================

	AActor* CurrentTarget =
		Cast<AActor>(
			Blackboard->GetValueAsObject(
				TargetActorKeyName
			)
		);

	// ==========================================
	// 3. 타겟이 없으면 재탐색
	// ==========================================

	if (!IsValid(CurrentTarget))
	{
		TryAcquireTarget(
			AI,
			Blackboard
		);

		return;
	}

	// ==========================================
	// 4. 플레이어 캐릭터인지 확인
	// ==========================================

	ATGPlayerCharacter* PlayerTarget =
		Cast<ATGPlayerCharacter>(
			CurrentTarget
		);

	// 플레이어가 아니라면 처리하지 않음
	if (!IsValid(PlayerTarget))
	{
		return;
	}

	// ==========================================
	// 5. 플레이어 사망 여부 검사
	// ==========================================

	// 플레이어가 살아 있다면 기존 전투 유지
	if (!PlayerTarget->bIsDead)
	{
		return;
	}

	// ==========================================
	// 6. 사망한 플레이어 발견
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
	// 7. 플레이어 사망 음성 재생
	// ==========================================

	// Blackboard 타겟을 제거하기 전에
	// 사망 음성을 한 번 재생한다.
	PlayPlayerDeathVoice(AI);

	// ==========================================
	// 8. 사망한 타겟 제거
	// ==========================================

	Blackboard->ClearValue(
		TargetActorKeyName
	);

	// ==========================================
	// 9. 이전 추적 위치 제거
	// ==========================================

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
	// 10. 현재 스킬 중단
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
	// 11. 이동 중단
	// ==========================================

	AI->StopMovement();

	// ==========================================
	// 12. 기존 시선 타겟 해제
	// ==========================================

	AI->ClearFocus(
		EAIFocusPriority::Gameplay
	);

	// ==========================================
	// 13. 결과 로그
	// ==========================================

	UE_LOG(
		LogTemp,
		Warning,
		TEXT(
			"[CheonmaAI] Dead Target Cleared | "
			"TargetActor=None"
		)
	);

	// 다음 Service Tick부터 살아 있는 플레이어 재탐색
}

// =====================================================
// 플레이어 사망 감지 음성 재생
// =====================================================

void UBTS_CheonmaValidateTarget::PlayPlayerDeathVoice(
	AAIController* AI) const
{
	// ==========================================
	// 1. 사운드 에셋 확인
	// ==========================================

	if (!IsValid(PlayerDeathVoice.Get()))
	{
		return;
	}

	if (!IsValid(AI))
	{
		return;
	}

	// ==========================================
	// 2. 천마 보스 가져오기
	// ==========================================

	APawn* BossPawn = AI->GetPawn();

	if (!IsValid(BossPawn))
	{
		return;
	}

	// ==========================================
	// 3. 보스 위치에서 사운드 재생
	// ==========================================

	UGameplayStatics::PlaySoundAtLocation(
		BossPawn,
		PlayerDeathVoice.Get(),
		BossPawn->GetActorLocation()
	);

	// ==========================================
	// 4. 확인용 로그
	// ==========================================

	UE_LOG(
		LogTemp,
		Warning,
		TEXT(
			"[CheonmaVoice] Player Death Voice Played"
		)
	);
}

// =====================================================
// 살아 있는 플레이어 재탐색
// =====================================================

void UBTS_CheonmaValidateTarget::TryAcquireTarget(
	AAIController* AI,
	UBlackboardComponent* Blackboard)
{
	// ==========================================
	// 1. AI / Blackboard 확인
	// ==========================================

	if (!IsValid(AI) ||
		!IsValid(Blackboard))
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
	// 2. 최대 탐지 거리
	// ==========================================

	const float MaxDistanceSq =
		FMath::Square(
			FMath::Max(
				100.0f,
				DetectionRadius
			)
		);

	float ClosestDistanceSq = MaxDistanceSq;

	ATGPlayerCharacter* BestTarget = nullptr;

	// ==========================================
	// 3. 월드의 플레이어 검색
	// ==========================================

	for (
		TActorIterator<ATGPlayerCharacter> It(World);
		It;
		++It
		)
	{
		ATGPlayerCharacter* Candidate = *It;

		// ======================================
		// 유효성 검사
		// ======================================

		if (!IsValid(Candidate))
		{
			continue;
		}

		// ======================================
		// 사망한 플레이어 제외
		// ======================================

		if (Candidate->bIsDead)
		{
			continue;
		}

		// ======================================
		// 실제 플레이어 캐릭터만 탐색
		// ======================================

		if (!Candidate->IsPlayerControlled())
		{
			continue;
		}

		// ======================================
		// 4. 거리 검사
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
		// 5. 시야 검사
		// ======================================

		if (bRequireLineOfSight &&
			!AI->LineOfSightTo(Candidate))
		{
			continue;
		}

		// ======================================
		// 6. 가장 가까운 플레이어 선택
		// ======================================

		ClosestDistanceSq = DistanceSq;

		BestTarget = Candidate;
	}

	// ==========================================
	// 7. 유효한 타겟이 없다면 종료
	// ==========================================

	if (!IsValid(BestTarget))
	{
		return;
	}

	// ==========================================
	// 8. 타겟 재등록
	// ==========================================

	Blackboard->SetValueAsObject(
		TargetActorKeyName,
		BestTarget
	);

	// ==========================================
	// 9. 결과 로그
	// ==========================================

	UE_LOG(
		LogTemp,
		Warning,
		TEXT(
			"[CheonmaAI] Target Reacquired: %s"
		),
		*GetNameSafe(BestTarget)
	);
}
