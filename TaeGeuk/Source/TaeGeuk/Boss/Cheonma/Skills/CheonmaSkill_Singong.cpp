
#include "Boss/Cheonma/Skills/CheonmaSkill_Singong.h"

// AI
#include "AIController.h"
#include "BehaviorTree/BlackboardComponent.h"

// 천마
#include "Boss/Cheonma/CheonmaSkillComponent.h"

// 엔진
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Pawn.h"
#include "TimerManager.h"

// 플레이어
#include "TGPlayerCharacter.h"

// UCheonmaDamageType_Knockdown은 기존 프로젝트에서
// 사용 중인 선언을 그대로 사용한다.

// =====================================================
// 생성자
// =====================================================

UCheonmaSkill_Singong::UCheonmaSkill_Singong()
{
	SkillType = ECheonmaSkill::Singong;

	bParryable = true;

	// 1타 0.8초
	// 2타 2.4초
	// 3타 3.2초
	HitIntervals = {
		0.8f,
		1.6f,
		0.8f
	};

	FinalHitDamageType =
		UCheonmaDamageType_Knockdown::StaticClass();
}

// =====================================================
// 현재 장비 상태에 맞는 몽타주
// =====================================================

UAnimMontage* UCheonmaSkill_Singong::GetMontage() const
{
	const UCheonmaSkillComponent* SkillComponent =
		GetOwnerComponent();

	const bool bSwordEquipped =
		IsValid(SkillComponent) &&
		SkillComponent->IsSwordDrawn();

	if (bSwordEquipped && IsValid(SwordMontage))
	{
		return SwordMontage.Get();
	}

	return Montage.Get();
}

// =====================================================
// 스킬 초기화
// =====================================================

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

// =====================================================
// 스킬 시작
// =====================================================

void UCheonmaSkill_Singong::OnActivated()
{
	// 이전 스킬 사용 중 남아 있을 수 있는
	// 추적 타이머와 이동 설정 정리
	StopAim();

	RestoreMovementSettings();

	AActor* Boss = GetOwnerActor();

	// 서버에서만 실행
	if (!IsValid(Boss) ||
		!Boss->HasAuthority() ||
		!IsValid(GetAimTarget()))
	{
		// 활성화 도중 즉시 Finish 호출하지 않도록
		// 짧은 지연 후 종료 처리
		ScheduleTimer(
			0.01f,
			[this]()
			{
				Finish(true);
			}
		);

		return;
	}

	// Root Motion 전진 설정
	BeginControlledRootMotion();

	// 공격 정보 확인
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

	// 첫 번째 타격 예약
	ScheduleNextHit(0);
}

// =====================================================
// Root Motion 전진 시작
// =====================================================

void UCheonmaSkill_Singong::BeginControlledRootMotion()
{
	ACharacter* Boss =
		Cast<ACharacter>(GetOwnerActor());

	if (!IsValid(Boss) || !Boss->HasAuthority())
	{
		return;
	}

	// 이동 설정을 복원하기 위한 참조 보관
	MovementOwner = Boss;

	// 시작 위치 저장
	// 이동 완료 후 거리 확인에만 사용
	StartLocation = Boss->GetActorLocation();

	// 스킬 이전 Root Motion 배율 저장
	SavedRootMotionScale =
		Boss->GetAnimRootMotionTranslationScale();

	// ==========================================
	// 1. 캐릭터 회전 설정 백업
	// ==========================================

	if (UCharacterMovementComponent* Movement =
		Boss->GetCharacterMovement())
	{
		bSavedOrientRotationToMovement =
			Movement->bOrientRotationToMovement;

		bSavedUseControllerDesiredRotation =
			Movement->bUseControllerDesiredRotation;

		bSavedUseControllerRotationYaw =
			Boss->bUseControllerRotationYaw;

		bMovementSettingsSaved = true;

		// ======================================
		// 2. 자동 회전 일시 중단
		// ======================================

		// 천마신공은 별도의 타겟 추적 로직으로
		// 방향을 제어한다.
		Movement->bOrientRotationToMovement = false;

		Movement->bUseControllerDesiredRotation = false;

		Boss->bUseControllerRotationYaw = false;
	}

	// ==========================================
	// 3. AI 이동 중단
	// ==========================================

	if (AAIController* AI =
		Cast<AAIController>(Boss->GetController()))
	{
		AI->StopMovement();
	}

	// ==========================================
	// 4. Root Motion 전진 배율 적용
	// ==========================================

	// 핵심 변경 사항
	//
	// 기존 최대 1.0배 제한을
	// 최대 3.0배로 확장한다.
	//
	// 1.5 = 기본 이동량의 150%
	// 2.0 = 기본 이동량의 200%
	// 3.0 = 기본 이동량의 300%

	const float AppliedScale = FMath::Clamp(
		RootMotionTranslationScale,
		0.0f,
		3.0f
	);

	Boss->SetAnimRootMotionTranslationScale(
		AppliedScale
	);

	UE_LOG(
		LogTemp,
		Warning,
		TEXT(
			"[Singong] RootMotion START | "
			"Start=%s | "
			"PreviousScale=%.2f | "
			"AppliedScale=%.2f"
		),
		*StartLocation.ToString(),
		SavedRootMotionScale,
		Boss->GetAnimRootMotionTranslationScale()
	);
}

// =====================================================
// 기존 이동 설정 복구
// =====================================================

void UCheonmaSkill_Singong::RestoreMovementSettings()
{
	ACharacter* Boss = MovementOwner.Get();

	if (IsValid(Boss))
	{
		// ==========================================
		// 1. Root Motion 배율 복구
		// ==========================================

		Boss->SetAnimRootMotionTranslationScale(
			SavedRootMotionScale
		);

		// ==========================================
		// 2. 기존 회전 설정 복구
		// ==========================================

		if (bMovementSettingsSaved)
		{
			if (UCharacterMovementComponent* Movement =
				Boss->GetCharacterMovement())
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
		// 3. 실제 이동 거리 로그
		// ==========================================

		const FVector EndLocation =
			Boss->GetActorLocation();

		const float TravelDistance =
			FVector::Dist2D(
				StartLocation,
				EndLocation
			);

		UE_LOG(
			LogTemp,
			Warning,
			TEXT(
				"[Singong] RootMotion FINISHED | "
				"Start=%s | "
				"End=%s | "
				"Distance=%.1f | "
				"ScaleRestored=%.2f"
			),
			*StartLocation.ToString(),
			*EndLocation.ToString(),
			TravelDistance,
			SavedRootMotionScale
		);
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
	// 천마신공이 아닌 스킬 종료는 무시
	if (FinishedSkill != ECheonmaSkill::Singong)
	{
		return;
	}

	// 타겟 추적 타이머 중단
	StopAim();

	// Root Motion 및 이동 설정 복구
	RestoreMovementSettings();
}

// =====================================================
// 다음 타격 예약
// =====================================================

void UCheonmaSkill_Singong::ScheduleNextHit(
	int32 HitIndex)
{
	// 모든 타격 완료
	if (!HitIntervals.IsValidIndex(HitIndex))
	{
		Finish(false);
		return;
	}

	const float Interval =
		FMath::Max(
			0.01f,
			HitIntervals[HitIndex]
		);

	// 타격 직전 플레이어를 추적할 시간
	const float ActualAimDuration =
		FMath::Clamp(
			AimDuration,
			0.0f,
			Interval
		);

	const float WaitBeforeAim =
		Interval - ActualAimDuration;

	// ==========================================
	// 타겟 추적 없이 바로 타격 예약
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
	// 타겟 추적 시작 후 타격 예약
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
// 현재 타겟 가져오기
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

	// ==========================================
	// Blackboard TargetActor 가져오기
	// ==========================================

	ATGPlayerCharacter* Player =
		Cast<ATGPlayerCharacter>(
			Blackboard->GetValueAsObject(
				TargetActorKey
			)
		);

	// 사망한 플레이어는 타겟에서 제외
	if (!IsValid(Player) || Player->bIsDead)
	{
		return nullptr;
	}

	return Player;
}

// =====================================================
// 타겟 추적 시작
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

	// 첫 타이머 호출에서도 실제 경과 시간이
	// 정상적으로 계산되도록 초기값 지정
	LastAimUpdateTime =
		World->GetTimeSeconds() -
		FMath::Max(
			0.01f,
			AimUpdateInterval
		);

	// 즉시 한 번 타겟 방향 갱신
	UpdateAim();

	// 일정 간격으로 타겟 방향 갱신
	World->GetTimerManager().SetTimer(
		AimTimerHandle,
		this,
		&UCheonmaSkill_Singong::UpdateAim,
		FMath::Max(0.01f, AimUpdateInterval),
		true
	);
}

// =====================================================
// 타겟 추적 갱신
// =====================================================

void UCheonmaSkill_Singong::UpdateAim()
{
	AActor* Boss = GetOwnerActor();

	AActor* AimTarget = GetAimTarget();

	if (!IsValid(Boss) ||
		!IsValid(AimTarget) ||
		!Boss->HasAuthority() ||
		RotationSpeed <= 0.0f)
	{
		return;
	}

	UWorld* World = Boss->GetWorld();

	if (!IsValid(World))
	{
		return;
	}

	// ==========================================
	// 1. 플레이어 방향 계산
	// ==========================================

	FVector Direction =
		AimTarget->GetActorLocation() -
		Boss->GetActorLocation();

	// 수평 방향만 사용
	Direction.Z = 0.0f;

	if (Direction.IsNearlyZero())
	{
		return;
	}

	// ==========================================
	// 2. 실제 경과 시간 계산
	// ==========================================

	const float Now =
		World->GetTimeSeconds();

	const float DeltaSeconds =
		FMath::Clamp(
			Now - LastAimUpdateTime,
			0.0f,
			0.1f
		);

	LastAimUpdateTime = Now;

	// ==========================================
	// 3. 타겟 방향으로 회전
	// ==========================================

	const FRotator CurrentRotation =
		Boss->GetActorRotation();

	const float NewYaw =
		FMath::FixedTurn(
			CurrentRotation.Yaw,
			Direction.Rotation().Yaw,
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
// 타겟 추적 종료
// =====================================================

void UCheonmaSkill_Singong::StopAim()
{
	AActor* Boss = GetOwnerActor();

	if (IsValid(Boss) &&
		IsValid(Boss->GetWorld()))
	{
		Boss->GetWorld()
			->GetTimerManager()
			.ClearTimer(AimTimerHandle);
	}
}

// =====================================================
// 실제 타격 처리
// =====================================================

void UCheonmaSkill_Singong::DoHit(
	int32 HitIndex)
{
	// 타격 순간 추적 중단
	StopAim();

	if (!HitIntervals.IsValidIndex(HitIndex))
	{
		return;
	}

	// ==========================================
	// 1. 패링 취소 확인
	// ==========================================

	if (IsDeflected())
	{
		return;
	}

	// ==========================================
	// 2. 현재 타겟 확인
	// ==========================================

	// 사망한 플레이어라면 공격 중단
	if (!IsValid(GetAimTarget()))
	{
		Finish(true);
		return;
	}

	// ==========================================
	// 3. 공격 정보
	// ==========================================

	const bool bIsFinalHit =
		HitIndex == HitIntervals.Num() - 1;

	// ==========================================
	// 4. 부채꼴 공격 판정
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

	// ==========================================
	// 5. 공격 중 패링 발생 확인
	// ==========================================

	if (IsDeflected())
	{
		return;
	}

	// ==========================================
	// 6. 넉백 처리
	// ==========================================

	for (AActor* HitActor : HitActors)
	{
		if (IsValid(HitActor))
		{
			Knockback(
				HitActor,
				bIsFinalHit
				? FinalKnockbackStrength
				: KnockbackStrength
			);
		}
	}

	// ==========================================
	// 7. 마지막 타격 이후 종료
	// ==========================================

	if (bIsFinalHit)
	{
		ScheduleTimer(
			FMath::Max(
				0.01f,
				RecoveryTime
			),
			[this]()
			{
				Finish(false);
			}
		);

		return;
	}

	// 다음 타격으로 진행
	ScheduleNextHit(HitIndex + 1);
}
