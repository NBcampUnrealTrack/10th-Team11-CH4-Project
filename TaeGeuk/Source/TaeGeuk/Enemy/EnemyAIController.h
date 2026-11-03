#pragma once

#include "CoreMinimal.h"
#include "AIController.h"
#include "EnemyAIController.generated.h"

class UBehaviorTree;

// 일반 적 AI 컨트롤러. 빙의하면 BehaviorTree를 실행한다.
// 적 종류마다 다른 BT를 쓰려면 이 클래스를 부모로 BP를 만들고 BehaviorTree만 바꾼다.
UCLASS()
class TAEGEUK_API AEnemyAIController : public AAIController
{
	GENERATED_BODY()

protected:
	virtual void OnPossess(APawn* InPawn) override;

	UPROPERTY(EditDefaultsOnly, Category = "Enemy")
	TObjectPtr<UBehaviorTree> BehaviorTree;
};
