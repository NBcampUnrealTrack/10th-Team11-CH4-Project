#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "EnemyCombatSubsystem.generated.h"

class AEnemyCharacter;

// 플레이어 한 명에게 적용하는 공격 규칙. 적 종류와 상관없이 같아야 해서 BP_EnemyAIController 한 곳에 둔다.
USTRUCT(BlueprintType)
struct FEnemyEngageRules
{
	GENERATED_BODY()

	// 플레이어 한 명에게 동시에 덤비는 적의 비용 합 상한.
	UPROPERTY(EditAnywhere, Category = "Enemy|Engage")
	int32 MaxAttackCostPerTarget = 2;

	// 같은 플레이어에 대한 공격 시작 최소 간격(초). 둘이 동시에 뛰어들지 않게 한다.
	UPROPERTY(EditAnywhere, Category = "Enemy|Engage")
	float EngageStaggerTime = 0.5f;

	// 공격권을 반납한 뒤 아무도 못 가져가는 시간(초). 공격 사이에 숨 쉴 틈을 만든다.
	UPROPERTY(EditAnywhere, Category = "Enemy|Engage")
	float SlotRefillDelay = 0.3f;

	// 플레이어가 대기 중인 적에게 이만큼 파고들면 상한을 넘겨서라도 반응하게 한다.
	UPROPERTY(EditAnywhere, Category = "Enemy|Engage")
	float CloseRangeDistance = 160.f;

	UPROPERTY(EditAnywhere, Category = "Enemy|Engage")
	int32 CloseRangeOverflowCost = 1;

	// 같은 플레이어에 대한 타격 프레임 최소 간격(초). 여러 타격이 한 번에 겹쳐 들어가지 않게 한다.
	UPROPERTY(EditAnywhere, Category = "Enemy|Engage")
	float MinHitSpacing = 0.35f;

	// 타격 간격을 맞추려고 예비동작을 늘릴 수 있는 최대치(초).
	UPROPERTY(EditAnywhere, Category = "Enemy|Engage")
	float MaxHitDelayExtension = 0.4f;

	// 같은 플레이어를 둘러싸고 기다리는 적끼리 벌리려는 각도(도)의 상한. 수가 많으면 360/수로 줄어든다. 0 이하면 벌리지 않는다.
	UPROPERTY(EditAnywhere, Category = "Enemy|Surround")
	float SurroundMaxGap = 120.f;

	// 등 뒤를 잡은 적이 덤빌 준비가 됐으면 앞쪽 적이 공격권을 양보하는 최대 시간(초).
	UPROPERTY(EditAnywhere, Category = "Enemy|Surround")
	float FlankYieldTime = 1.f;
};

// 플레이어마다 지금 덤비는 적의 비용과 타격 시각을 세서 동시에 몰려 때리지 않게 한다. 서버 전용.
// 플레이어 쪽 코드에 컴포넌트를 붙이지 않으려고 서브시스템으로 둔다. Tick 없이 호출할 때마다 정리한다.
UCLASS()
class TAEGEUK_API UEnemyCombatSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	// bOpening이면 틈을 본 것이라 시작 간격을 기다리지 않는다. 비용 상한은 그대로다.
	bool CanAcquireAttackSlot(const AActor* Target, const AActor* Enemy, int32 Cost, const FEnemyEngageRules& Rules, bool bCloseRange, bool bOpening) const;

	// 같은 적이 쥔 기존 항목은 지우고 새로 잡는다.
	bool TryAcquireAttackSlot(AActor* Target, const AActor* Enemy, int32 Cost, const FEnemyEngageRules& Rules, bool bCloseRange, bool bOpening);

	// 반납 보류 중인 항목은 빼고 활성 슬롯만 본다.
	bool HasAttackSlot(const AActor* Target, const AActor* Enemy) const;

	// 활성 슬롯을 HoldTime 동안 비용만 차지하는 보류 상태로 바꾼다. 없으면 무시한다.
	void ReleaseAttackSlot(const AActor* Enemy, float HoldTime);

	void RemoveEnemy(const AActor* Enemy);

	// 같은 플레이어의 직전 타격과 MinSpacing 이상 벌어지게 늘린 예비동작 길이를 돌려준다.
	float ReserveHitDelay(AActor* Target, float DesiredDelay, float MinSpacing, float MaxExtension);

	// 플레이어가 아니어도 적이 노리고 때리게 할 액터(테스트 더미 등)를 등록한다.
	void RegisterTarget(AActor* Target);
	void UnregisterTarget(const AActor* Target);

	// 적이 노리고 때릴 수 있는 대상인지. 살아 있는 플레이어 폰이거나 등록된 액터다.
	bool IsEnemyTarget(const AActor* Actor) const;

	const TArray<TWeakObjectPtr<AActor>>& GetRegisteredTargets() const { return RegisteredTargets; }

	// 지금 이 대상에게 덤비고 있는 적의 비용 합. 테스트 더미가 화면에 띄운다.
	int32 GetUsedAttackCost(const AActor* Target) const;

	// 타깃이 이 적을 상대할 수 없는 틈인지. 등을 보이고 있거나, 맞아서 굳었거나, 다른 쪽을 보고 휘두르는 중이다.
	bool IsTargetOpenTo(const AActor* Target, const AActor* Enemy) const;
	static bool IsBehindTarget(const AActor* Target, const AActor* Enemy);

	// 타깃 주변 링에서 기다리는 적이 틱마다 알린다. 한동안 알리지 않으면 링에서 빠진 것으로 본다.
	void NoteRingMember(AActor* Target, const AEnemyCharacter* Enemy);

	// 같은 링에서 각도로 가장 가까운 이웃을 찾는다. OutDeltaDegrees는 이웃에서 이 적까지의 부호 있는 각도(+면 반시계 쪽)다.
	// OutRingCount는 이 적을 포함한 링 인원이다. 이웃이 없으면 false.
	bool FindNearestRingNeighbor(const AActor* Target, const AEnemyCharacter* Enemy, float& OutDeltaDegrees, int32& OutRingCount) const;

	// 링에서 타깃의 등 뒤를 잡고 지금 덤빌 수 있는 다른 적이 있는지.
	bool HasReadyFlanker(const AActor* Target, const AEnemyCharacter* Enemy) const;

protected:
	// 에디터 월드에는 전투가 없다.
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	struct FEnemyAttackSlot
	{
		TWeakObjectPtr<const AActor> Enemy;
		int32 Cost = 1;
		double AcquiredTime = 0.0;
		// 0이면 활성. 아니면 이 시각까지 비용만 차지한다.
		double ReleaseTime = 0.0;
	};

	struct FEnemyRingMember
	{
		TWeakObjectPtr<const AEnemyCharacter> Enemy;
		double LastSeenTime = 0.0;
	};

	struct FEnemyTargetCombatState
	{
		TWeakObjectPtr<AActor> Target;
		TArray<FEnemyAttackSlot> Slots;
		TArray<FEnemyRingMember> RingMembers;
		double LastAcquireTime = -1.0e9;
		double LastReservedHitTime = -1.0e9;
	};

	// 탐색 롤백이나 예외 경로로 반납이 빠져도 영원히 막히지 않게 한다.
	static constexpr double ActiveSlotExpireTime = 10.0;

	// Keep Distance의 재경로 간격(0.35초 안팎)보다 넉넉히 길어야 틱 사이에 빠진 것으로 보지 않는다.
	static constexpr double RingMemberExpireTime = 1.0;

	const FEnemyTargetCombatState* FindState(const AActor* Target) const;
	FEnemyTargetCombatState& FindOrAddState(AActor* Target);
	void PruneStates(double Now);

	static bool IsSlotActive(const FEnemyAttackSlot& Slot, double Now);
	static bool IsSlotCounted(const FEnemyAttackSlot& Slot, double Now);
	static int32 GetUsedCost(const FEnemyTargetCombatState& State, const AActor* ExcludedEnemy, double Now);

	// 플레이어는 많아야 4명이라 선형 탐색으로 충분하다.
	TArray<FEnemyTargetCombatState> TargetStates;

	TArray<TWeakObjectPtr<AActor>> RegisteredTargets;
};
