
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "TimerManager.h"
#include "CheonmaHealthComponent.generated.h"

class AActor;
class AController;
class UDamageType;
class UBlackboardComponent;

// 천마 사망 시 블루프린트에서 받을 수 있는 이벤트
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnCheonmaDied);

/**
 * 천마의 체력과 페이즈를 전담하는 컴포넌트
 *
 * BP에서 별도의 HP 변수나 AnyDamage 이벤트가
 * 존재하지 않아도 동작하도록 설계한다.
 *
 * 1페이즈:
 *  - HP 최소 1 보장
 *  - HP 1 도달 시 천마강기 요청
 *  - 전환 중 추가 피해 무시
 *
 * 2페이즈:
 *  - 강기 완료 시 HP 회복
 *  - HP 0 도달 시 사망
 */
UCLASS(ClassGroup = (Custom), meta = (BlueprintSpawnableComponent))
class TAEGEUK_API UCheonmaHealthComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UCheonmaHealthComponent();

	UFUNCTION(BlueprintPure, Category = "Cheonma|Health")
	float GetCurrentHP() const { return CurrentHP; }

	UFUNCTION(BlueprintPure, Category = "Cheonma|Health")
	float GetMaxHP() const { return MaxHP; }

	UFUNCTION(BlueprintPure, Category = "Cheonma|Phase")
	int32 GetCurrentPhase() const { return CurrentPhase; }

	UFUNCTION(BlueprintPure, Category = "Cheonma|Phase")
	bool IsTransitionPending() const
	{
		return bPhaseTransitionPending;
	}

	UFUNCTION(BlueprintPure, Category = "Cheonma|Health")
	bool IsDead() const { return bIsDead; }

	// 천마강기 Task가 끝났을 때 호출한다.
	// 체력 회복과 페이즈 전환을 한 번에 처리한다.
	UFUNCTION(BlueprintCallable, Category = "Cheonma|Phase")
	bool CompletePhaseTransition();

	// 사망 연출 등을 연결할 수 있는 이벤트
	UPROPERTY(BlueprintAssignable, Category = "Cheonma|Events")
	FOnCheonmaDied OnCheonmaDied;

protected:
	virtual void BeginPlay() override;

	virtual void EndPlay(
		const EEndPlayReason::Type EndPlayReason
	) override;

	// 1페이즈 HP
	UPROPERTY(EditAnywhere, BlueprintReadOnly,
		Category = "Cheonma|Health",
		meta = (ClampMin = "1.0"))
	float MaxHP = 1500.0f;

	// 2페이즈 시작 HP
	UPROPERTY(EditAnywhere, BlueprintReadOnly,
		Category = "Cheonma|Health",
		meta = (ClampMin = "1.0"))
	float Phase2HP = 1500.0f;

private:
	UPROPERTY(VisibleInstanceOnly, Category = "Cheonma|State")
	float CurrentHP = 0.0f;

	UPROPERTY(VisibleInstanceOnly, Category = "Cheonma|State")
	int32 CurrentPhase = 1;

	UPROPERTY(VisibleInstanceOnly, Category = "Cheonma|State")
	bool bPhaseTransitionPending = false;

	UPROPERTY(VisibleInstanceOnly, Category = "Cheonma|State")
	bool bIsDead = false;

	// AI Blackboard 준비를 확인하는 타이머
	FTimerHandle BlackboardInitTimerHandle;

	// Unreal ApplyDamage 이벤트 수신
	UFUNCTION()
	void HandleOwnerDamaged(
		AActor* DamagedActor,
		float Damage,
		const UDamageType* DamageType,
		AController* InstigatedBy,
		AActor* DamageCauser
	);

	void RequestPhaseTransition();

	void HandleDeath();

	// Blackboard는 수정 가능한 포인터로 받는다.
	UBlackboardComponent* GetBossBlackboard() const;

	// AI Blackboard 준비 및 초기 상태 동기화
	void InitializeBlackboard();
};
