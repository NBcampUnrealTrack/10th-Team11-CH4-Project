
#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTTaskNode.h"
#include "BTT_MarkIntroPlayed.generated.h"

/**
 * 천마 전투 시작 대사 재생 완료 기록 Task
 *
 * [동작 순서]
 * 1. Blackboard 확인
 * 2. HasPlayedIntro 키 확인
 * 3. HasPlayedIntro = true 설정
 * 4. Task 성공 반환
 *
 * 이후 HasPlayedIntro Is Not Set 조건을
 * 만족하지 않으므로 인트로 대사가 반복되지 않는다.
 */
UCLASS()
class TAEGEUK_API UBTT_MarkIntroPlayed : public UBTTaskNode
{
	GENERATED_BODY()

public:

	UBTT_MarkIntroPlayed();

protected:

	virtual EBTNodeResult::Type ExecuteTask(
		UBehaviorTreeComponent& OwnerComp,
		uint8* NodeMemory
	) override;

	// 인트로 대사 재생 여부를 기록할 Blackboard 키
	UPROPERTY(EditAnywhere, Category = "Cheonma|Voice")
	FName IntroPlayedKeyName = TEXT("HasPlayedIntro");
};
