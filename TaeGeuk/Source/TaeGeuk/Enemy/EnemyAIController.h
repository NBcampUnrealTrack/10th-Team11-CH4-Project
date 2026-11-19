#pragma once

#include "CoreMinimal.h"
#include "AIController.h"
#include "Enemy/EnemyCombatSubsystem.h"
#include "EnemyAIController.generated.h"

class UBehaviorTree;

// 일반 적 AI 컨트롤러. 빙의하면 적 BP가 고른 트리(AEnemyCharacter의 BehaviorTreeOverride)를, 없으면 BehaviorTree를 실행한다.
// 플레이어별 공격 규칙은 적 종류가 섞여도 일관돼야 해서, 모든 적 종류가 이 컨트롤러 BP 하나를 공유한다.
// 종류별 행동은 컨트롤러 자식 BP가 아니라 적 BP의 트리로 나눈다.
UCLASS()
class TAEGEUK_API AEnemyAIController : public AAIController
{
	GENERATED_BODY()

public:
	virtual void Tick(float DeltaSeconds) override;

	// 공격권 데코레이터와 Keep Distance가 같은 판정을 쓰게 여기 하나로 모은다. 서버 전용.
	bool CanStartStrike(const AActor* Target) const;
	bool AcquireStrikeSlot(AActor* Target);

	// 끊긴 공격자는 공격권을 더 오래 쥐고 있어서 다음 적이 바로 덮치지 않는다.
	void ReleaseStrikeSlot(bool bInterrupted);

	const FEnemyEngageRules& GetEngageRules() const { return EngageRules; }

	// 캐릭터가 BB 키 이름을 몰라도 되게 경직 키는 컨트롤러가 관리한다.
	void NotifyHitStun(float Duration);
	void ClearHitStun();

	// 맞으면 때린 쪽으로 타깃을 바꾼다. 플레이어(와 등록된 테스트 더미)가 아니면 무시한다. 서버 전용.
	void NotifyDamagedBy(AActor* Attacker);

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

	// BB의 타깃 Object 키 이름. Find Nearest Player 서비스가 쓰는 키와 같아야 한다.
	UPROPERTY(EditDefaultsOnly, Category = "Enemy|Aggro")
	FName TargetKeyName = TEXT("TargetActor");

	// 맞아서 타깃을 바꾼 뒤 이 시간(초) 동안은 다른 플레이어에게 맞아도 바꾸지 않는다.
	// 둘이 번갈아 때릴 때 갈팡질팡하지 않게 한다. 타깃이 없을 때는 바로 반응한다.
	UPROPERTY(EditDefaultsOnly, Category = "Enemy|Aggro")
	float AggroSwitchCooldown = 3.f;

private:
	double NextAggroSwitchTime = 0.0;

	// 타깃이 휘두르기 시작한 순간을 잡으려고 지난 틱의 상태를 기억한다.
	bool bTargetWasAttacking = false;
	int32 LastTargetComboIndex = INDEX_NONE;

	// 등 뒤를 잡은 적에게 양보하기 시작한 시각. 음수면 아직 양보한 적이 없다. 판정 함수가 const라 mutable로 둔다.
	mutable double FlankYieldStartTime = -1.0;

	FTimerHandle HitStunTimer;
	bool bWarnedMissingStunKey = false;
};
