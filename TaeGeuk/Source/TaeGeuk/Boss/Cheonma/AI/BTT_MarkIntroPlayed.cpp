
#include "BTT_MarkIntroPlayed.h"

// Behavior Tree
#include "BehaviorTree/BehaviorTreeComponent.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "BehaviorTree/BlackboardData.h"

// =====================================================
// 생성자
// =====================================================

UBTT_MarkIntroPlayed::UBTT_MarkIntroPlayed()
{
	NodeName = TEXT("Mark Intro Played");
}

// =====================================================
// 인트로 대사 재생 완료 처리
// =====================================================

EBTNodeResult::Type UBTT_MarkIntroPlayed::ExecuteTask(
	UBehaviorTreeComponent& OwnerComp,
	uint8* NodeMemory)
{
	// ==========================================
	// 1. Blackboard 가져오기
	// ==========================================

	UBlackboardComponent* Blackboard =
		OwnerComp.GetBlackboardComponent();

	if (!IsValid(Blackboard))
	{
		UE_LOG(
			LogTemp,
			Warning,
			TEXT("[CheonmaVoice] Blackboard Not Found")
		);

		return EBTNodeResult::Failed;
	}

	// ==========================================
	// 2. Blackboard 키 확인
	// ==========================================

	if (Blackboard->GetKeyID(IntroPlayedKeyName)
		== FBlackboard::InvalidKey)
	{
		UE_LOG(
			LogTemp,
			Warning,
			TEXT("[CheonmaVoice] HasPlayedIntro Key Not Found")
		);

		return EBTNodeResult::Failed;
	}

	// ==========================================
	// 3. 인트로 재생 완료 기록
	// ==========================================

	Blackboard->SetValueAsBool(
		IntroPlayedKeyName,
		true
	);

	UE_LOG(
		LogTemp,
		Warning,
		TEXT("[CheonmaVoice] Intro Voice Played | HasPlayedIntro=True")
	);

	// ==========================================
	// 4. Task 성공 반환
	// ==========================================

	return EBTNodeResult::Succeeded;
}
