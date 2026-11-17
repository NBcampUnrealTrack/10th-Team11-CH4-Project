
#include "BTT_CheonmaTeleport.h"

// AI / Blackboard
#include "AIController.h"
#include "BehaviorTree/BehaviorTreeComponent.h"
#include "BehaviorTree/BlackboardComponent.h"

// 캐릭터 / 충돌
#include "GameFramework/Character.h"
#include "Components/CapsuleComponent.h"

// NavMesh
#include "NavigationSystem.h"

// Niagara
#include "NiagaraSystem.h"
#include "NiagaraFunctionLibrary.h"

// World
#include "Engine/World.h"

// =====================================================
// 생성자
// =====================================================

UBTT_CheonmaTeleport::UBTT_CheonmaTeleport()
{
	NodeName = TEXT("Cheonma Teleport");

	// 보스마다 독립적인 쿨타임과 상태 유지
	bCreateNodeInstance = true;

	// 준비 시간 처리를 위해 Tick 활성화
	bNotifyTick = true;
}

// =====================================================
// BT 실행
// =====================================================

EBTNodeResult::Type UBTT_CheonmaTeleport::ExecuteTask(
	UBehaviorTreeComponent& OwnerComp,
	uint8* NodeMemory)
{
	// 이전 실행 상태만 초기화
	// 마지막 순간이동 시간은 유지한다.
	ResetExecutionState();

	AAIController* AI = OwnerComp.GetAIOwner();

	UBlackboardComponent* BB =
		OwnerComp.GetBlackboardComponent();

	if (!IsValid(AI) || !IsValid(BB))
	{
		return EBTNodeResult::Failed;
	}

	ACharacter* Boss =
		Cast<ACharacter>(AI->GetPawn());

	AActor* CurrentTarget =
		Cast<AActor>(
			BB->GetValueAsObject(TargetActorKeyName)
		);

	if (!IsValid(Boss) ||
		!IsValid(CurrentTarget) ||
		CurrentTarget == Boss ||
		!Boss->HasAuthority())
	{
		return EBTNodeResult::Failed;
	}

	UWorld* World = Boss->GetWorld();

	if (!IsValid(World))
	{
		return EBTNodeResult::Failed;
	}

	const double CurrentTime =
		World->GetTimeSeconds();

	// =========================================
	// 1. 쿨타임 확인
	// =========================================

	if (bHasTeleported &&
		CurrentTime - LastTeleportTime < TeleportCooldown)
	{
		return EBTNodeResult::Failed;
	}

	// =========================================
	// 2. 거리 확인
	// =========================================

	const float DistanceSquared =
		FVector::DistSquared2D(
			Boss->GetActorLocation(),
			CurrentTarget->GetActorLocation()
		);

	// 제곱 거리로 비교하여 불필요한 제곱근 계산 방지
	if (DistanceSquared <
		FMath::Square(MinActivationDistance))
	{
		return EBTNodeResult::Failed;
	}

	// =========================================
	// 3. 순간이동 준비
	// =========================================

	BossCharacter = Boss;
	TargetActor = CurrentTarget;

	PrepareStartTime = CurrentTime;
	bPreparing = true;

	// 기존 AI 이동 명령 중지
	AI->StopMovement();

	UE_LOG(
		LogTemp,
		Log,
		TEXT("[CheonmaTeleport] Preparing")
	);

	// 준비 시간이 0이면 같은 Tick에서 즉시 실행
	if (PrepareDuration <= 0.0f)
	{
		const bool bSuccess = PerformTeleport();

		if (bSuccess)
		{
			LastTeleportTime = World->GetTimeSeconds();
			bHasTeleported = true;
		}

		ResetExecutionState();

		return bSuccess
			? EBTNodeResult::Succeeded
			: EBTNodeResult::Failed;
	}

	return EBTNodeResult::InProgress;
}

// =====================================================
// 준비 시간 Tick
// =====================================================

void UBTT_CheonmaTeleport::TickTask(
	UBehaviorTreeComponent& OwnerComp,
	uint8* NodeMemory,
	float DeltaSeconds)
{
	if (!bPreparing)
	{
		return;
	}

	ACharacter* Boss = BossCharacter.Get();
	AActor* CurrentTarget = TargetActor.Get();

	if (!IsValid(Boss) || !IsValid(CurrentTarget))
	{
		ResetExecutionState();

		FinishLatentTask(
			OwnerComp,
			EBTNodeResult::Failed
		);
		return;
	}

	UWorld* World = Boss->GetWorld();

	if (!IsValid(World))
	{
		ResetExecutionState();

		FinishLatentTask(
			OwnerComp,
			EBTNodeResult::Failed
		);
		return;
	}

	const double CurrentTime =
		World->GetTimeSeconds();

	// 준비 시간이 끝날 때까지 대기
	if (CurrentTime - PrepareStartTime <
		PrepareDuration)
	{
		return;
	}

	// 순간이동 실행
	const bool bSuccess = PerformTeleport();

	// 실제 성공했을 때만 쿨타임 기록
	if (bSuccess)
	{
		LastTeleportTime = CurrentTime;
		bHasTeleported = true;
	}

	ResetExecutionState();

	FinishLatentTask(
		OwnerComp,
		bSuccess
		? EBTNodeResult::Succeeded
		: EBTNodeResult::Failed
	);
}

// =====================================================
// 실제 순간이동
// =====================================================

bool UBTT_CheonmaTeleport::PerformTeleport()
{
	ACharacter* Boss = BossCharacter.Get();
	AActor* CurrentTarget = TargetActor.Get();

	if (!IsValid(Boss) ||
		!IsValid(CurrentTarget) ||
		!Boss->HasAuthority())
	{
		return false;
	}

	UWorld* World = Boss->GetWorld();

	if (!IsValid(World))
	{
		return false;
	}

	UNavigationSystemV1* NavSystem =
		UNavigationSystemV1::GetCurrent(World);

	if (!IsValid(NavSystem))
	{
		UE_LOG(
			LogTemp,
			Warning,
			TEXT("[CheonmaTeleport] NavigationSystem missing")
		);

		return false;
	}

	// =========================================
	// 1. 플레이어 위치 / 방향 계산
	// =========================================

	const FVector TargetLocation =
		CurrentTarget->GetActorLocation();

	// 플레이어가 바라보는 방향의 반대쪽
	FVector BackDirection =
		-CurrentTarget->GetActorForwardVector();

	BackDirection.Z = 0.0f;
	BackDirection = BackDirection.GetSafeNormal();

	// 방향을 구할 수 없다면 천마와 플레이어 사이의
	// 수평 방향을 대체 방향으로 사용한다.
	if (BackDirection.IsNearlyZero())
	{
		BackDirection =
			Boss->GetActorLocation() - TargetLocation;

		BackDirection.Z = 0.0f;
		BackDirection = BackDirection.GetSafeNormal();
	}

	if (BackDirection.IsNearlyZero())
	{
		BackDirection = -FVector::ForwardVector;
	}

	// =========================================
	// 2. 순간이동 후보 위치
	// =========================================

	// 플레이어 뒤쪽 우선
	// 뒤가 막혀 있으면 좌우 → 앞쪽 순으로 탐색
	static const float CandidateAngles[] =
	{
		0.0f,
		-45.0f,
		45.0f,
		-90.0f,
		90.0f,
		-135.0f,
		135.0f,
		180.0f
	};

	const UCapsuleComponent* BossCapsule =
		Boss->GetCapsuleComponent();

	const float CapsuleHalfHeight =
		IsValid(BossCapsule)
		? BossCapsule->GetScaledCapsuleHalfHeight()
		: 90.0f;

	const float BossRadius =
		IsValid(BossCapsule)
		? BossCapsule->GetScaledCapsuleRadius()
		: 50.0f;

	// 타겟이 캐릭터라면 타겟 캡슐 반지름도 반영
	const ACharacter* TargetCharacter =
		Cast<ACharacter>(CurrentTarget);

	const UCapsuleComponent* TargetCapsule =
		IsValid(TargetCharacter)
		? TargetCharacter->GetCapsuleComponent()
		: nullptr;

	const float TargetRadius =
		IsValid(TargetCapsule)
		? TargetCapsule->GetScaledCapsuleRadius()
		: 50.0f;

	const float MinSafeDistance =
		BossRadius + TargetRadius + ExtraSafeDistance;

	// =========================================
	// 3. 후보 위치 순차 탐색
	// =========================================

	for (const float Angle : CandidateAngles)
	{
		const FVector Direction =
			BackDirection.RotateAngleAxis(
				Angle,
				FVector::UpVector
			);

		// 플레이어 주변의 후보 위치
		const FVector DesiredLocation =
			TargetLocation +
			Direction * TeleportDistance;

		FNavLocation NavLocation;

		// NavMesh 위의 유효한 위치인지 확인
		const bool bProjected =
			NavSystem->ProjectPointToNavigation(
				DesiredLocation,
				NavLocation,
				NavigationExtent
			);

		if (!bProjected)
		{
			continue;
		}

		// NavMesh 보정으로 수평 위치가
		// 지나치게 멀어졌으면 제외
		if (FVector::DistSquared2D(
			DesiredLocation,
			NavLocation.Location
		) > FMath::Square(MaxProjectionError))
		{
			continue;
		}

		// NavMesh 좌표는 일반적으로 바닥 기준
		// 캐릭터의 Actor Location이 캡슐 중심이므로
		// 캡슐 반높이를 더해 도착 지점 계산
		FVector Destination = NavLocation.Location;

		Destination.Z += CapsuleHalfHeight + 2.0f;

		// 플레이어와 너무 가까운 후보는 제외
		if (FVector::DistSquared2D(
			Destination,
			TargetLocation
		) < FMath::Square(MinSafeDistance))
		{
			continue;
		}

		// =====================================
		// 4. 플레이어를 바라보는 회전 계산
		// =====================================

		FVector LookDirection =
			TargetLocation - Destination;

		LookDirection.Z = 0.0f;

		if (LookDirection.IsNearlyZero())
		{
			continue;
		}

		const FRotator LookRotation =
			LookDirection.Rotation();

		// =====================================
		// 5. 출발 위치 저장
		// =====================================

		// 순간이동 후에도 원래 위치에
		// 출발 이펙트를 생성하기 위해 보관
		const FVector StartLocation =
			Boss->GetActorLocation();

		const FRotator StartRotation =
			Boss->GetActorRotation();

		// =====================================
		// 6. 실제 순간이동
		// =====================================

		// 충돌 검사를 활성화한 상태로 순간이동
		const bool bTeleported = Boss->TeleportTo(
			Destination,
			LookRotation,
			false,  // bIsATest
			false   // bNoCheck
		);

		if (!bTeleported)
		{
			// 해당 위치가 막혀 있다면 다음 후보 시도
			continue;
		}

		// =====================================
		// 7. AI 방향 갱신
		// =====================================

		if (AAIController* AI =
			Cast<AAIController>(Boss->GetController()))
		{
			AI->SetControlRotation(LookRotation);
		}

		// =====================================
		// 8. 이펙트 동시 생성
		// =====================================

		// 순간이동에 성공한 프레임에
		// 출발지와 도착지의 Niagara를 함께 생성한다.
		//
		// ExecuteTask에서는 이펙트를 생성하지 않으므로
		// 준비 시작 시점에 미리 터지지 않는다.
		SpawnTeleportEffects(
			StartLocation,
			StartRotation,
			Boss->GetActorLocation(),
			LookRotation
		);

		UE_LOG(
			LogTemp,
			Log,
			TEXT(
				"[CheonmaTeleport] Success | "
				"From=%s | To=%s"
			),
			*StartLocation.ToString(),
			*Boss->GetActorLocation().ToString()
		);

		return true;
	}

	// =========================================
	// 9. 모든 후보 실패
	// =========================================

	UE_LOG(
		LogTemp,
		Warning,
		TEXT(
			"[CheonmaTeleport] Failed: "
			"No safe destination"
		)
	);

	return false;
}

// =====================================================
// 출발 / 도착 이펙트
// =====================================================

void UBTT_CheonmaTeleport::SpawnTeleportEffects(
	const FVector& StartLocation,
	const FRotator& StartRotation,
	const FVector& EndLocation,
	const FRotator& EndRotation
) const
{
	const ACharacter* Boss = BossCharacter.Get();

	if (!IsValid(Boss))
	{
		return;
	}

	UWorld* World = Boss->GetWorld();

	if (!IsValid(World))
	{
		return;
	}

	// =========================================
	// 출발지 이펙트
	// =========================================

	if (IsValid(StartEffect.Get()))
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(
			World,
			StartEffect.Get(),
			StartLocation,
			StartRotation,
			FVector::OneVector,
			true,               // Auto Destroy
			true,               // Auto Activate
			ENCPoolMethod::None,
			false               // Pre Cull Check
		);
	}

	// =========================================
	// 도착지 이펙트
	// =========================================

	if (IsValid(EndEffect.Get()))
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(
			World,
			EndEffect.Get(),
			EndLocation,
			EndRotation,
			FVector::OneVector,
			true,               // Auto Destroy
			true,               // Auto Activate
			ENCPoolMethod::None,
			false               // Pre Cull Check
		);
	}
}

// =====================================================
// 실행 상태 초기화
// =====================================================

void UBTT_CheonmaTeleport::ResetExecutionState()
{
	BossCharacter.Reset();
	TargetActor.Reset();

	PrepareStartTime = 0.0;
	bPreparing = false;

	// 다음 값은 초기화하지 않는다.
	//
	// LastTeleportTime
	// bHasTeleported
	//
	// 쿨타임이 BT 재실행 사이에도 유지되어야
	// 순간이동이 연속으로 반복되지 않는다.
}

// =====================================================
// BT 중단
// =====================================================

EBTNodeResult::Type UBTT_CheonmaTeleport::AbortTask(
	UBehaviorTreeComponent& OwnerComp,
	uint8* NodeMemory)
{
	ResetExecutionState();

	UE_LOG(
		LogTemp,
		Log,
		TEXT("[CheonmaTeleport] Aborted")
	);

	return EBTNodeResult::Aborted;
}
