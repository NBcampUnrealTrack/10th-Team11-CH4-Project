
#include "Boss/Cheonma/Skills/CheonmaSkill_Singong.h"

#include "AIController.h"
#include "BehaviorTree/BlackboardComponent.h"

#include "Boss/Cheonma/CheonmaSkillComponent.h"

#include "Engine/World.h"

#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Pawn.h"

#include "TGPlayerCharacter.h"
#include "TimerManager.h"

// =====================================================
// 생성자
// =====================================================

UCheonmaSkill_Singong::UCheonmaSkill_Singong()
{
	SkillType = ECheonmaSkill::Singong;

	bParryable = true;

	// 1타: 0.8초
	// 2타: 2.4초
	// 3타: 3.2초
	HitIntervals = { 0.8f, 1.6f, 0.8f };

	FinalHitDamageType =
		UCheonmaDamageType_Knockdown::StaticClass();
}

// =====================================================
// 몽타주 선택
// =====================================================

UAnimMontage* UCheonmaSkill_Singong::GetMontage() const
{
	const UCheonmaSkillComponent* SkillComponent =
		GetOwnerComponent();

	const bool bSwordEquipped =
		IsValid(SkillComponent) &&
		SkillComponent->IsSwordDrawn();

	if (bSwordEquipped && IsValid(SwordMontage.Get()))
	{
		return SwordMontage.Get();
	}

	return Montage.Get();
}

// =====================================================
// 초기화
// =====================================================

void UCheonmaSkill_Singong::InitializeSkill()
{
	UCheonmaSkillComponent* SkillComponent =
		GetOwnerComponent();

	if (IsValid(SkillComponent))
	{
		SkillComponent->OnSkillFinished.AddUniqueDynamic(
			this,
			&UCheonmaSkill_Singong::HandleSkillFinished
		);
	}
}

// =====================================================
// 천마신공 발동
// =====================================================

void UCheonmaSkill_Singong::OnActivated()
{
	StopAim();

	// 이전 실행에서 이동 설정이 남았다면 복구한다.
	if (MovementOwner.IsValid())
	{
		RestoreMovementSettings();
	}

	AActor* Boss = GetOwnerActor();

	if (!IsValid(Boss) ||
		!Boss->HasAuthority() ||
		!IsValid(GetAimTarget()))
	{
		ScheduleTimer(
			0.01f,
			[this]()
			{
				Finish(true);
			}
		);

		return;
	}

	// Root Motion을 이용한 전진 준비
	BeginControlledRootMotion();

	if (HitIntervals.IsEmpty())
	{
		ScheduleTimer(
			0.01f,
			[this]()
			{
				Finish(false);
			}
		);

		return;
	}

	// 첫 번째 공격 예약
	ScheduleNextHit(0);
}

// =====================================================
// Root Motion 전진 준비
// =====================================================

void UCheonmaSkill_Singong::BeginControlledRootMotion()
{
	ACharacter* Boss =
		Cast<ACharacter>(GetOwnerActor());

	if (!IsValid(Boss) || !Boss->HasAuthority())
	{
		return;
	}

	MovementOwner = Boss;

	// 시작 위치는 이동 확인용으로만 저장
	StartLocation = Boss->GetActorLocation();

	// 현재 Root Motion 배율 저장
	SavedRootMotionScale =
		Boss->GetAnimRootMotionTranslationScale();

	bMovementSettingsSaved = false;

	// ==========================================
	// 1. 기존 AI 이동 중단
	// ==========================================

	if (AAIController* AI =
		Cast<AAIController>(Boss->GetController()))
	{
		AI->StopMovement();
	}

	// ==========================================
	// 2. CharacterMovement 설정
	// ==========================================

	UCharacterMovementComponent* Movement =
		Boss->GetCharacterMovement();

	if (IsValid(Movement))
	{
		// 회전 설정 저장
		bSavedOrientRotationToMovement =
			Movement->bOrientRotationToMovement;

		bSavedUseControllerDesiredRotation =
			Movement->bUseControllerDesiredRotation;

		bSavedUseControllerRotationYaw =
			Boss->bUseControllerRotationYaw;

		bMovementSettingsSaved = true;

		// 이동 요청 중단 이후 남은 속도 정리
		Movement->StopMovementImmediately();

		// 천마신공은 직접 회전하므로 자동 회전 차단
		Movement->bOrientRotationToMovement = false;

		Movement->bUseControllerDesiredRotation = false;

		Boss->bUseControllerRotationYaw = false;

		// 중요:
		// DisableMovement()를 호출하지 않는다.
		//
		// CharacterMovement가 Root Motion을 받아
		// Capsule을 이동시킬 수 있어야 한다.

		if (Movement->MovementMode == MOVE_None)
		{
			UE_LOG(
				LogTemp,
				Error,
				TEXT(
					"[Singong] MovementMode is MOVE_None. "
					"Root Motion movement may be blocked."
				)
			);
		}
	}

	// ==========================================
	// 3. Root Motion 배율 설정
	// ==========================================

	const float NewRootMotionScale =
		FMath::Clamp(
			RootMotionTranslationScale,
			0.05f,
			1.f
		);

	Boss->SetAnimRootMotionTranslationScale(
		NewRootMotionScale
	);

	// ==========================================
	// 4. 시작 로그
	// ==========================================

	UE_LOG(
		LogTemp,
		Warning,
		TEXT(
			"[Singong] RootMotion START | "
			"Start=%s | Scale=%.2f | "
			"MovementMode=%d"
		),
		*StartLocation.ToString(),
		NewRootMotionScale,
		IsValid(Movement)
		? static_cast<int32>(Movement->MovementMode)
		: -1
	);

	// 이 함수에서는 Capsule을 직접 이동시키지 않는다.
	// 전진량은 몽타주의 Root Motion이 담당한다.
}

// =====================================================
// 스킬 종료 후 이동 설정 복원
// =====================================================

void UCheonmaSkill_Singong::RestoreMovementSettings()
{
	ACharacter* Boss = MovementOwner.Get();

	if (IsValid(Boss))
	{
		// ==========================================
		// 1. Root Motion 배율 복원
		// ==========================================

		Boss->SetAnimRootMotionTranslationScale(
			SavedRootMotionScale
		);

		// ==========================================
		// 2. 자동 회전 설정 복원
		// ==========================================

		if (bMovementSettingsSaved)
		{
			UCharacterMovementComponent* Movement =
				Boss->GetCharacterMovement();

			if (IsValid(Movement))
			{
				Movement->bOrientRotationToMovement =
					bSavedOrientRotationToMovement;

				Movement->bUseControllerDesiredRotation =
					bSavedUseControllerDesiredRotation;
			}

			Boss->bUseControllerRotationYaw =
				bSavedUseControllerRotationYaw;
		}

		// ==========================================
		// 3. 실제 전진 거리 확인
		// ==========================================

		const FVector EndLocation =
			Boss->GetActorLocation();

		const float MovedDistance =
			FVector::Dist2D(
				StartLocation,
				EndLocation
			);

		UE_LOG(
			LogTemp,
			Warning,
			TEXT(
				"[Singong] RootMotion FINISHED | "
				"Start=%s | End=%s | "
				"Distance=%.1f | ScaleRestored=%.2f"
			),
			*StartLocation.ToString(),
			*EndLocation.ToString(),
			MovedDistance,
			SavedRootMotionScale
		);

		// 중요:
		// SetActorLocation(StartLocation)를 사용하지 않는다.
		// 현재 Capsule 위치를 그대로 유지한다.
	}

	// ==========================================
	// 4. 내부 상태 초기화
	// ==========================================

	bMovementSettingsSaved = false;

	MovementOwner.Reset();

	StartLocation = FVector::ZeroVector;
}

// =====================================================
// 스킬 종료 이벤트
// =====================================================

void UCheonmaSkill_Singong::HandleSkillFinished(
	ECheonmaSkill FinishedSkill,
	bool bInterrupted)
{
	if (FinishedSkill != ECheonmaSkill::Singong)
	{
		return;
	}

	StopAim();

	RestoreMovementSettings();
}

// =====================================================
// 다음 타격 예약
// =====================================================

void UCheonmaSkill_Singong::ScheduleNextHit(
	int32 HitIndex)
{
	if (!HitIntervals.IsValidIndex(HitIndex))
	{
		Finish(false);
		return;
	}

	const float Interval =
		FMath::Max(0.01f, HitIntervals[HitIndex]);

	const float ActualAimDuration =
		FMath::Clamp(
			AimDuration,
			0.f,
			Interval
		);

	const float WaitBeforeAim =
		Interval - ActualAimDuration;

	// ==========================================
	// 방향 보정이 필요 없는 경우
	// ==========================================

	if (ActualAimDuration <= KINDA_SMALL_NUMBER)
	{
		ScheduleTimer(
			Interval,
			[this, HitIndex]()
			{
				DoHit(HitIndex);
			}
		);

		return;
	}

	// ==========================================
	// 공격 직전 방향 보정
	// ==========================================

	const auto BeginAimAndScheduleHit =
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

// =====================================================
// 현재 공격 타겟 조회
// =====================================================

AActor* UCheonmaSkill_Singong::GetAimTarget() const
{
	const APawn* BossPawn =
		Cast<APawn>(GetOwnerActor());

	if (!IsValid(BossPawn))
	{
		return nullptr;
	}

	const AAIController* AI =
		Cast<AAIController>(BossPawn->GetController());

	if (!IsValid(AI))
	{
		return nullptr;
	}

	const UBlackboardComponent* Blackboard =
		AI->GetBlackboardComponent();

	if (!IsValid(Blackboard))
	{
		return nullptr;
	}

	// Blackboard의 TargetActor 사용
	ATGPlayerCharacter* PlayerTarget =
		Cast<ATGPlayerCharacter>(
			Blackboard->GetValueAsObject(
				TargetActorKey
			)
		);

	if (!IsValid(PlayerTarget) ||
		PlayerTarget->bIsDead)
	{
		return nullptr;
	}

	return PlayerTarget;
}

// =====================================================
// 방향 보정 시작
// =====================================================

void UCheonmaSkill_Singong::StartAim()
{
	StopAim();

	AActor* Boss = GetOwnerActor();

	if (!IsValid(Boss) ||
		!Boss->HasAuthority() ||
		!IsValid(GetAimTarget()))
	{
		return;
	}

	UWorld* World = Boss->GetWorld();

	if (!IsValid(World))
	{
		return;
	}

	LastAimUpdateTime =
		World->GetTimeSeconds() -
		FMath::Max(0.01f, AimUpdateInterval);

	UpdateAim();

	World->GetTimerManager().SetTimer(
		AimTimerHandle,
		this,
		&UCheonmaSkill_Singong::UpdateAim,
		FMath::Max(0.01f, AimUpdateInterval),
		true
	);
}

// =====================================================
// 공격 직전 타겟 방향 회전
// =====================================================

void UCheonmaSkill_Singong::UpdateAim()
{
	AActor* Boss = GetOwnerActor();

	AActor* AimTarget = GetAimTarget();

	if (!IsValid(Boss) ||
		!IsValid(AimTarget) ||
		!Boss->HasAuthority() ||
		RotationSpeed <= 0.f)
	{
		return;
	}

	UWorld* World = Boss->GetWorld();

	if (!IsValid(World))
	{
		return;
	}

	// ==========================================
	// 1. 수평 방향 계산
	// ==========================================

	FVector Direction =
		AimTarget->GetActorLocation() -
		Boss->GetActorLocation();

	Direction.Z = 0.f;

	if (Direction.IsNearlyZero())
	{
		return;
	}

	// ==========================================
	// 2. 경과 시간 계산
	// ==========================================

	const float Now =
		World->GetTimeSeconds();

	const float DeltaSeconds =
		FMath::Clamp(
			Now - LastAimUpdateTime,
			0.f,
			0.1f
		);

	LastAimUpdateTime = Now;

	// ==========================================
	// 3. 회전 처리
	// ==========================================

	const FRotator CurrentRotation =
		Boss->GetActorRotation();

	const float TargetYaw =
		Direction.Rotation().Yaw;

	const float NewYaw =
		FMath::FixedTurn(
			CurrentRotation.Yaw,
			TargetYaw,
			RotationSpeed * DeltaSeconds
		);

	Boss->SetActorRotation(
		FRotator(
			CurrentRotation.Pitch,
			NewYaw,
			CurrentRotation.Roll
		)
	);
}

// =====================================================
// 방향 보정 중지
// =====================================================

void UCheonmaSkill_Singong::StopAim()
{
	AActor* Boss = GetOwnerActor();

	if (IsValid(Boss) && IsValid(Boss->GetWorld()))
	{
		Boss->GetWorld()->GetTimerManager().ClearTimer(
			AimTimerHandle
		);
	}
}

// =====================================================
// 실제 타격 처리
// =====================================================

void UCheonmaSkill_Singong::DoHit(
	int32 HitIndex)
{
	StopAim();

	if (!HitIntervals.IsValidIndex(HitIndex))
	{
		return;
	}

	// ==========================================
	// 패링된 경우 추가 타격 중지
	// ==========================================

	if (IsDeflected())
	{
		return;
	}

	// ==========================================
	// 타겟 확인
	// ==========================================

	if (!IsValid(GetAimTarget()))
	{
		Finish(true);
		return;
	}

	// ==========================================
	// 마지막 타격 여부
	// ==========================================

	const bool bIsFinalHit =
		HitIndex == HitIntervals.Num() - 1;

	// ==========================================
	// 부채꼴 공격 판정
	// ==========================================

	const TArray<AActor*> HitActors =
		ApplyHitInCone(
			HitRadius,
			HitHalfAngle,
			DamagePerHit,
			bIsFinalHit
			? FinalHitDamageType
			: nullptr
		);

	// 타격 처리 도중 패링됐을 가능성 확인
	if (IsDeflected())
	{
		return;
	}

	// ==========================================
	// 넉백 처리
	// ==========================================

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

	// ==========================================
	// 마지막 공격
	// ==========================================

	if (bIsFinalHit)
	{
		ScheduleTimer(
			FMath::Max(0.01f, RecoveryTime),
			[this]()
			{
				Finish(false);
			}
		);

		return;
	}

	// 다음 타격
	ScheduleNextHit(HitIndex + 1);
}
