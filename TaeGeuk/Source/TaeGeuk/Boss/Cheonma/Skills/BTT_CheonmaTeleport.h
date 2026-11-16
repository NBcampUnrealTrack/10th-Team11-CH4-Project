
#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTTaskNode.h"
#include "BTT_CheonmaTeleport.generated.h"

class AActor;
class ACharacter;
class UNiagaraSystem;

/**
 * 천마 순간이동 BT Task
 *
 * 1페이즈와 2페이즈에서 공통 사용한다.
 *
 * [동작 순서]
 * 1. 타겟 / 거리 / 쿨타임 확인
 * 2. 순간이동 준비
 * 3. NavMesh에서 안전한 목적지 탐색
 * 4. 실제 순간이동
 * 5. 성공한 프레임에 출발지 / 도착지 이펙트 생성
 * 6. 성공한 경우에만 쿨타임 적용
 *
 * 순간이동 자체에는 피해 판정이 없다.
 */
UCLASS()
class TAEGEUK_API UBTT_CheonmaTeleport : public UBTTaskNode
{
	GENERATED_BODY()

public:
	UBTT_CheonmaTeleport();

protected:

	// ========================================
	// BT 실행
	// ========================================

	virtual EBTNodeResult::Type ExecuteTask(
		UBehaviorTreeComponent& OwnerComp,
		uint8* NodeMemory
	) override;

	virtual void TickTask(
		UBehaviorTreeComponent& OwnerComp,
		uint8* NodeMemory,
		float DeltaSeconds
	) override;

	virtual EBTNodeResult::Type AbortTask(
		UBehaviorTreeComponent& OwnerComp,
		uint8* NodeMemory
	) override;

	// ========================================
	// Blackboard
	// ========================================

	// 천마의 현재 공격 대상
	UPROPERTY(
		EditAnywhere,
		Category = "Teleport|Blackboard"
	)
	FName TargetActorKeyName = TEXT("TargetActor");

	// ========================================
	// 거리 설정
	// ========================================

	// 이 거리 이상일 때 순간이동 시도
	UPROPERTY(
		EditAnywhere,
		Category = "Teleport|Distance",
		meta = (ClampMin = "0.0")
	)
	float MinActivationDistance = 600.0f;

	// 도착 지점과 플레이어 사이의 거리
	UPROPERTY(
		EditAnywhere,
		Category = "Teleport|Distance",
		meta = (ClampMin = "50.0")
	)
	float TeleportDistance = 250.0f;

	// ========================================
	// 네비게이션 설정
	// ========================================

	// 목적지를 NavMesh에 투영하는 탐색 범위
	UPROPERTY(
		EditAnywhere,
		Category = "Teleport|Navigation"
	)
	FVector NavigationExtent =
		FVector(150.0f, 150.0f, 300.0f);

	// 투영으로 수평 위치가 너무 멀리 바뀌면 제외
	UPROPERTY(
		EditAnywhere,
		Category = "Teleport|Navigation",
		meta = (ClampMin = "0.0")
	)
	float MaxProjectionError = 150.0f;

	// 플레이어와 겹치지 않도록 확보할 추가 거리
	UPROPERTY(
		EditAnywhere,
		Category = "Teleport|Navigation",
		meta = (ClampMin = "0.0")
	)
	float ExtraSafeDistance = 100.0f;

	// ========================================
	// 시간 설정
	// ========================================

	// 순간이동하기 전 대기 시간
	UPROPERTY(
		EditAnywhere,
		Category = "Teleport|Timing",
		meta = (ClampMin = "0.0")
	)
	float PrepareDuration = 0.3f;

	// 성공한 순간이동에만 적용되는 쿨타임
	UPROPERTY(
		EditAnywhere,
		Category = "Teleport|Timing",
		meta = (ClampMin = "0.0")
	)
	float TeleportCooldown = 10.0f;

	// ========================================
	// Niagara
	// ========================================

	// 순간이동 출발 지점에서 생성할 이펙트
	UPROPERTY(
		EditAnywhere,
		Category = "Teleport|Effects"
	)
	TObjectPtr<UNiagaraSystem> StartEffect = nullptr;

	// 순간이동 도착 지점에서 생성할 이펙트
	UPROPERTY(
		EditAnywhere,
		Category = "Teleport|Effects"
	)
	TObjectPtr<UNiagaraSystem> EndEffect = nullptr;

private:

	// ========================================
	// 실행 상태
	// ========================================

	TWeakObjectPtr<ACharacter> BossCharacter;
	TWeakObjectPtr<AActor> TargetActor;

	// 현재 순간이동 준비 시작 시각
	double PrepareStartTime = 0.0;

	// 마지막 순간이동 성공 시각
	// BT 실행이 끝나도 유지하여 쿨타임 관리
	double LastTeleportTime = 0.0;

	// 처음 실행할 때는 쿨타임 무시
	bool bHasTeleported = false;

	// 준비 중인지 여부
	bool bPreparing = false;

	// ========================================
	// 내부 함수
	// ========================================

	// 실제 순간이동 및 이펙트 동시 생성
	bool PerformTeleport();

	// 출발 / 도착 이펙트 생성
	void SpawnTeleportEffects(
		const FVector& StartLocation,
		const FRotator& StartRotation,
		const FVector& EndLocation,
		const FRotator& EndRotation
	) const;

	// 실행 중인 상태만 초기화
	void ResetExecutionState();
};
