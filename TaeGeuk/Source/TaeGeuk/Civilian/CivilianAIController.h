#pragma once

#include "CoreMinimal.h"
#include "AIController.h"
#include "CivilianAIController.generated.h"

// 장식용 시민 컨트롤러. 빙의한 자리 주변의 임의 지점으로 달리기를 되풀이한다.
// 행동이 하나뿐이라 BehaviorTree 없이 이동 완료 콜백과 타이머로 돈다.
UCLASS()
class TAEGEUK_API ACivilianAIController : public AAIController
{
	GENERATED_BODY()

public:
	virtual void OnMoveCompleted(FAIRequestID RequestID, const FPathFollowingResult& Result) override;

protected:
	virtual void OnPossess(APawn* InPawn) override;

private:
	void RunToNextPoint();
	void ScheduleNextRun(float Delay);

	FTimerHandle NextRunTimer;
	FVector HomeLocation = FVector::ZeroVector;
};
