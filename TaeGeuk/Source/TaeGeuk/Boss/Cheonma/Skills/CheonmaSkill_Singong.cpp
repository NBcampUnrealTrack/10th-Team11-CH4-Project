
#include "Boss/Cheonma/Skills/CheonmaSkill_Singong.h"

#include "AIController.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "Boss/Cheonma/CheonmaSkillComponent.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "TimerManager.h"

// ===== 생성자 =====

UCheonmaSkill_Singong::UCheonmaSkill_Singong()
{
	SkillType = ECheonmaSkill::Singong;
	bParryable = true;

	// 실제 타격 시점
	// 1타: 0.8초
	// 2타: 2.4초
	// 3타: 3.2초
	HitIntervals = { 0.8f, 1.6f, 0.8f };

	FinalHitDamageType =
		UCheonmaDamageType_Knockdown::StaticClass();
}

// ===== 페이즈별 몽타주 선택 =====

UAnimMontage* UCheonmaSkill_Singong::GetMontage() const
{
	const UCheonmaSkillComponent* SkillComponent =
		GetOwnerComponent();

	const bool bSwordEquipped =
		IsValid(SkillComponent) &&
		SkillComponent->IsSwordDrawn();

	// 검을 들었다면 검 몽타주
	if (bSwordEquipped && SwordMontage)
	{
		return SwordMontage.Get();
	}

	// 그 외에는 권법 몽타주
	return Montage.Get();
}

// ===== 초기화 =====

void UCheonmaSkill_Singong::InitializeSkill()
{
	if (UCheonmaSkillComponent* SkillComponent =
		GetOwnerComponent())
	{
		SkillComponent->OnSkillFinished.AddUniqueDynamic(
			this,
			&UCheonmaSkill_Singong::HandleSkillFinished
		);
	}
}

// ===== 스킬 종료 이벤트 =====

void UCheonmaSkill_Singong::HandleSkillFinished(
	ECheonmaSkill FinishedSkill,
	bool bInterrupted)
{
	// 천마신공 종료 또는 패링 중단 시
	// 회전 타이머를 정리한다.
	if (FinishedSkill == ECheonmaSkill::Singong)
	{
		StopAim();
	}
}

// ===== 스킬 발동 =====

void UCheonmaSkill_Singong::OnActivated()
{
	// 이전 회전 타이머 제거
	StopAim();

	if (HitIntervals.IsEmpty())
	{
		ScheduleTimer(0.01f, [this]()
			{
				Finish(false);
			});

		return;
	}

	// 첫 번째 공격 예약
	ScheduleNextHit(0);
}

// ===== 다음 공격 예약 =====

void UCheonmaSkill_Singong::ScheduleNextHit(
	int32 HitIndex)
{
	if (!HitIntervals.IsValidIndex(HitIndex))
	{
		return;
	}

	// 이번 공격까지 남은 시간
	const float Interval =
		FMath::Max(0.01f, HitIntervals[HitIndex]);

	// 공격 직전 추적 시간
	const float ActualAimDuration =
		FMath::Clamp(AimDuration, 0.f, Interval);

	// 방향 보정 전 대기 시간
	const float WaitBeforeAim =
		Interval - ActualAimDuration;

	// 방향 보정을 사용하지 않는 경우
	if (ActualAimDuration <= KINDA_SMALL_NUMBER)
	{
		ScheduleTimer(Interval, [this, HitIndex]()
			{
				DoHit(HitIndex);
			});

		return;
	}

	// 방향 보정 시작 후 타격 예약
	auto BeginAimAndScheduleHit =
		[this, HitIndex, ActualAimDuration]()
		{
			StartAim();

			ScheduleTimer(
				ActualAimDuration,
				[this, HitIndex]()
				{
					DoHit(HitIndex);
				}
			);
		};

	if (WaitBeforeAim <= KINDA_SMALL_NUMBER)
	{
		BeginAimAndScheduleHit();
	}
	else
	{
		ScheduleTimer(
			WaitBeforeAim,
			BeginAimAndScheduleHit
		);
	}
}

// ===== 타겟 검색 =====

AActor* UCheonmaSkill_Singong::GetAimTarget() const
{
	AActor* Boss = GetOwnerActor();

	if (!IsValid(Boss))
	{
		return nullptr;
	}

	const APawn* BossPawn = Cast<APawn>(Boss);

	if (!BossPawn)
	{
		return nullptr;
	}

	const AAIController* AIController =
		Cast<AAIController>(BossPawn->GetController());

	if (!AIController)
	{
		return nullptr;
	}

	const UBlackboardComponent* Blackboard =
		AIController->GetBlackboardComponent();

	if (!Blackboard)
	{
		return nullptr;
	}

	// Blackboard의 TargetActor 참조
	return Cast<AActor>(
		Blackboard->GetValueAsObject(TargetActorKey)
	);
}

// ===== 방향 보정 시작 =====

void UCheonmaSkill_Singong::StartAim()
{
	StopAim();

	AActor* Boss = GetOwnerActor();

	if (!IsValid(Boss) ||
		!Boss->HasAuthority())
	{
		return;
	}

	UWorld* World = Boss->GetWorld();

	if (!World)
	{
		return;
	}

	// 최초 방향 보정
	UpdateAim();

	// 조준하는 동안 반복 회전
	World->GetTimerManager().SetTimer(
		AimTimerHandle,
		this,
		&UCheonmaSkill_Singong::UpdateAim,
		FMath::Max(0.01f, AimUpdateInterval),
		true
	);
}

// ===== 방향 보정 실행 =====

void UCheonmaSkill_Singong::UpdateAim()
{
	AActor* Boss = GetOwnerActor();

	// 부모 클래스에도 Target이라는 멤버가 있으므로
	// 지역 변수 이름을 AimTarget으로 구분한다.
	AActor* AimTarget = GetAimTarget();

	if (!IsValid(Boss) ||
		!IsValid(AimTarget) ||
		!Boss->HasAuthority() ||
		RotationSpeed <= 0.f)
	{
		return;
	}

	UWorld* World = Boss->GetWorld();

	if (!World)
	{
		return;
	}

	// 천마에서 플레이어로 향하는 벡터
	FVector Direction =
		AimTarget->GetActorLocation() -
		Boss->GetActorLocation();

	// 수평 회전만 적용
	Direction.Z = 0.f;

	if (Direction.IsNearlyZero())
	{
		return;
	}

	// 현재 방향
	const FRotator CurrentRotation =
		Boss->GetActorRotation();

	// 목표 방향
	const float TargetYaw =
		Direction.Rotation().Yaw;

	// 경과 시간
	const float DeltaSeconds =
		World->GetDeltaSeconds();

	// 이번 프레임에서 회전할 최대 각도
	const float MaxYawStep =
		RotationSpeed * DeltaSeconds;

	// 목표 방향으로 천천히 회전
	const float NewYaw = FMath::FixedTurn(
		CurrentRotation.Yaw,
		TargetYaw,
		MaxYawStep
	);

	Boss->SetActorRotation(
		FRotator(
			CurrentRotation.Pitch,
			NewYaw,
			CurrentRotation.Roll
		)
	);
}

// ===== 방향 보정 종료 =====

void UCheonmaSkill_Singong::StopAim()
{
	AActor* Boss = GetOwnerActor();

	if (!IsValid(Boss))
	{
		return;
	}

	UWorld* World = Boss->GetWorld();

	if (!World)
	{
		return;
	}

	World->GetTimerManager().ClearTimer(
		AimTimerHandle
	);
}

// ===== 실제 타격 =====

void UCheonmaSkill_Singong::DoHit(int32 HitIndex)
{
	// 공격 순간에는 방향 보정을 멈춘다.
	StopAim();

	if (!HitIntervals.IsValidIndex(HitIndex))
	{
		return;
	}

	const bool bIsFinalHit =
		HitIndex == HitIntervals.Num() - 1;

	// 기존 공격 판정 유지
	const TArray<AActor*> HitActors =
		ApplyHitInCone(
			HitRadius,
			HitHalfAngle,
			DamagePerHit,
			bIsFinalHit
			? FinalHitDamageType
			: nullptr
		);

	// 패링당했다면 남은 공격은 실행하지 않는다.
	if (IsDeflected())
	{
		return;
	}

	// 피격 대상 넉백
	for (AActor* HitActor : HitActors)
	{
		if (!IsValid(HitActor))
		{
			continue;
		}

		Knockback(
			HitActor,
			bIsFinalHit
			? FinalKnockbackStrength
			: KnockbackStrength
		);
	}

	// 마지막 공격 후 후딜레이
	if (bIsFinalHit)
	{
		ScheduleTimer(RecoveryTime, [this]()
			{
				Finish(false);
			});

		return;
	}

	// 다음 타격 예약
	const int32 NextIndex = HitIndex + 1;

	ScheduleNextHit(NextIndex);
}
