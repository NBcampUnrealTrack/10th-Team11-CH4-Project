#pragma once

#include "CoreMinimal.h"
#include "AIController.h"
#include "Enemy/EnemyCombatSubsystem.h"
#include "EnemyAIController.generated.h"

class UBehaviorTree;

// 일반 적 AI 컨트롤러. 빙의하면 BehaviorTree를 실행한다.
// 플레이어별 공격 규칙은 적 종류가 섞여도 일관돼야 해서, 모든 적 종류가 이 컨트롤러 BP 하나를 공유한다.
// BT를 바꾸려고 자식 BP를 만들더라도 EngageRules는 건드리지 않는다.
UCLASS()
class TAEGEUK_API AEnemyAIController : public AAIController
{
	GENERATED_BODY()

public:
	// 공격권 데코레이터와 Keep Distance가 같은 판정을 쓰게 여기 하나로 모은다. 서버 전용.
	bool CanStartStrike(const AActor* Target) const;
	bool AcquireStrikeSlot(AActor* Target);

	// 끊긴 공격자는 공격권을 더 오래 쥐고 있어서 다음 적이 바로 덮치지 않는다.
	void ReleaseStrikeSlot(bool bInterrupted);

	const FEnemyEngageRules& GetEngageRules() const { return EngageRules; }

	// 캐릭터가 BB 키 이름을 몰라도 되게 경직 키는 컨트롤러가 관리한다.
	void NotifyHitStun(float Duration);
	void ClearHitStun();

protected:
	virtual void OnPossess(APawn* InPawn) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UPROPERTY(EditDefaultsOnly, Category = "Enemy")
	TObjectPtr<UBehaviorTree> BehaviorTree;

	UPROPERTY(EditDefaultsOnly, Category = "Enemy|Engage")
	FEnemyEngageRules EngageRules;

	// BB의 Bool 키 이름과 정확히 같아야 경직 브랜치가 동작한다.
	UPROPERTY(EditDefaultsOnly, Category = "Enemy")
	FName HitStunnedKeyName = TEXT("HitStunned");

private:
	FTimerHandle HitStunTimer;
	bool bWarnedMissingStunKey = false;
};
