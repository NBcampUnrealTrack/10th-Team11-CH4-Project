
// 같은 AI 폴더에 있는 헤더를 참조한다.
#include "BTS_CheonmaValidateTarget.h"

// ==========================================
// AI / Behavior Tree
// ==========================================

#include "AIController.h"
#include "BehaviorTree/BehaviorTreeComponent.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "BehaviorTree/BlackboardData.h"

// ==========================================
// 천마 스킬 컴포넌트
// ==========================================

#include "Boss/Cheonma/CheonmaSkillComponent.h"

// ==========================================
// 캐릭터
// ==========================================

#include "GameFramework/Actor.h"
#include "GameFramework/Pawn.h"
#include "TGPlayerCharacter.h"

// =====================================================
// 생성자
// =====================================================

UBTS_CheonmaValidateTarget::UBTS_CheonmaValidateTarget()
{
	NodeName = TEXT("Cheonma Validate Target");

	// Service Tick 활성화
	bNotifyTick = true;

	// 0.1초마다 타겟 검사
	Interval = 0.1f;
	RandomDeviation = 0.f;
}

// =====================================================
// 타겟 사망 여부 확인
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
	// 1. AI / Blackboard 확인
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
	// 2. 현재 타겟 가져오기
	// ==========================================

	AActor* CurrentTarget =
		Cast<AActor>(
			Blackboard->GetValueAsObject(
				TargetActorKeyName
			)
		);

	// 타겟이 없다면 검사하지 않음
	if (!IsValid(CurrentTarget))
	{
		return;
	}

	// ==========================================
	// 3. 플레이어 여부 확인
	// ==========================================

	ATGPlayerCharacter* PlayerTarget =
		Cast<ATGPlayerCharacter>(
			CurrentTarget
		);

	// 플레이어 캐릭터가 아니라면 검사하지 않음
	if (!IsValid(PlayerTarget))
	{
		return;
	}

	// ==========================================
	// 4. 사망 여부 확인
	// ==========================================

	// 살아 있는 플레이어라면 계속 공격 가능
	if (!PlayerTarget->bIsDead)
	{
		return;
	}

	UE_LOG(
		LogTemp,
		Warning,
		TEXT(
			"[CheonmaAI] Dead Target Detected: %s"
		),
		*GetNameSafe(PlayerTarget)
	);

	// ==========================================
	// 5. 사망한 플레이어 타겟 제거
	// ==========================================

	// 기존 타겟 참조를 제거한다.
	Blackboard->ClearValue(
		TargetActorKeyName
	);

	// ==========================================
	// 6. 이전 추적 위치 제거
	// ==========================================

	// TargetLocation 키가 존재하는 경우에만 제거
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
	// 7. 현재 스킬 중단
	// ==========================================

	APawn* BossPawn = AI->GetPawn();

	if (IsValid(BossPawn))
	{
		UCheonmaSkillComponent* SkillComponent =
			BossPawn->FindComponentByClass<
			UCheonmaSkillComponent
			>();

		// 현재 스킬을 사용 중이라면 중단한다.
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
	// 8. AI 이동 중단
	// ==========================================

	AI->StopMovement();

	// ==========================================
	// 9. 결과 로그
	// ==========================================

	UE_LOG(
		LogTemp,
		Warning,
		TEXT(
			"[CheonmaAI] Dead Target Cleared | "
			"TargetActor=None"
		)
	);
}
