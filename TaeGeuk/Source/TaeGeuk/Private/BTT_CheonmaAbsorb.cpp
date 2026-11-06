
#include "BTT_CheonmaAbsorb.h"

// AI / BT
#include "AIController.h"
#include "BehaviorTree/BehaviorTreeComponent.h"
#include "BehaviorTree/BlackboardComponent.h"

// 캐릭터와 이동 컴포넌트
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SceneComponent.h"

// 애니메이션
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"

// 피해
#include "Kismet/GameplayStatics.h"
#include "GameFramework/DamageType.h"

// Niagara
#include "NiagaraSystem.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"

// =====================================================
// 생성자
// =====================================================

UBTT_CheonmaAbsorb::UBTT_CheonmaAbsorb()
{
	NodeName = TEXT("Cheonma Absorb");

	// 여러 보스가 실행하더라도 상태를 공유하지 않음
	bCreateNodeInstance = true;

	// 타게팅/끌어당김을 매 프레임 갱신
	bNotifyTick = true;
}

// =====================================================
// Task 시작
// =====================================================

EBTNodeResult::Type UBTT_CheonmaAbsorb::ExecuteTask(
	UBehaviorTreeComponent& OwnerComp,
	uint8* NodeMemory)
{
	Cleanup();

	AAIController* AI = OwnerComp.GetAIOwner();
	UBlackboardComponent* BB =
		OwnerComp.GetBlackboardComponent();

	if (!AI || !BB)
	{
		return EBTNodeResult::Failed;
	}

	ACharacter* Boss = Cast<ACharacter>(AI->GetPawn());

	// 기존 BB_Cheonma의 TargetActor 사용
	ACharacter* Target = Cast<ACharacter>(
		BB->GetValueAsObject(TEXT("TargetActor"))
	);

	if (!IsValid(Boss) || !IsValid(Target))
	{
		UE_LOG(
			LogTemp,
			Warning,
			TEXT("[Absorb] Boss or Target is invalid")
		);

		return EBTNodeResult::Failed;
	}

	// 실제 플레이어 캐릭터인지 확인
	if (!Target->IsPlayerControlled())
	{
		return EBTNodeResult::Failed;
	}

	BossRef = Boss;
	TargetRef = Target;

	// 멀리 있을 때 사용하는 공격
	if (!IsTargetInRange())
	{
		BossRef.Reset();
		TargetRef.Reset();
		return EBTNodeResult::Failed;
	}

	// 플레이어와의 거리 추적 전에 이동 중지
	AI->StopMovement();

	State = EAbsorbState::Targeting;
	ElapsedTime = 0.0f;

	// ========================================
	// 타게팅 애니메이션 시작
	// ========================================

	if (AbsorbMontage)
	{
		if (USkeletalMeshComponent* Mesh = Boss->GetMesh())
		{
			UAnimInstance* Anim = Mesh->GetAnimInstance();

			if (Anim)
			{
				AnimRef = Anim;

				const float Result =
					Anim->Montage_Play(AbsorbMontage.Get());

				if (Result <= 0.0f)
				{
					UE_LOG(
						LogTemp,
						Warning,
						TEXT("[Absorb] Montage could not play")
					);
				}
			}
		}
	}

	// ========================================
	// 타게팅 Niagara 생성
	// ========================================

	if (TargetingEffect)
	{
		TargetingEffectRef =
			UNiagaraFunctionLibrary::SpawnSystemAttached(
				TargetingEffect.Get(),
				Target->GetRootComponent(),
				NAME_None,
				FVector::ZeroVector,
				FRotator::ZeroRotator,
				EAttachLocation::SnapToTarget,
				false, // AutoDestroy OFF
				true,  // AutoActivate ON
				ENCPoolMethod::None,
				false
			);
	}

	UE_LOG(
		LogTemp,
		Warning,
		TEXT("[Absorb] Targeting Started (1.5 sec)")
	);

	return EBTNodeResult::InProgress;
}

// =====================================================
// 매 프레임 공격 처리
// =====================================================

void UBTT_CheonmaAbsorb::TickTask(
	UBehaviorTreeComponent& OwnerComp,
	uint8* NodeMemory,
	float DeltaSeconds)
{
	// 천마/플레이어가 사라졌으면 공격 취소
	if (!BossRef.IsValid() || !TargetRef.IsValid())
	{
		Cleanup();

		FinishLatentTask(
			OwnerComp,
			EBTNodeResult::Failed
		);
		return;
	}

	ElapsedTime += DeltaSeconds;

	// ========================================
	// 1단계: 1.5초 타게팅
	// ========================================

	if (State == EAbsorbState::Targeting)
	{
		RotateTowardTarget(DeltaSeconds);

		if (ElapsedTime < TargetingDuration)
		{
			return;
		}

		// 타게팅 종료 후 그랩 시작
		if (!BeginGrab())
		{
			Cleanup();

			FinishLatentTask(
				OwnerComp,
				EBTNodeResult::Failed
			);
		}

		return;
	}

	// ========================================
	// 2단계: 3초 그랩
	// ========================================

	UpdateGrab(DeltaSeconds);

	if (ElapsedTime < GrabDuration)
	{
		return;
	}

	UE_LOG(
		LogTemp,
		Warning,
		TEXT("[Absorb] Grab Finished")
	);

	Cleanup();

	FinishLatentTask(
		OwnerComp,
		EBTNodeResult::Succeeded
	);
}

// =====================================================
// 원거리 공격 조건
// =====================================================

bool UBTT_CheonmaAbsorb::IsTargetInRange() const
{
	const ACharacter* Boss = BossRef.Get();
	const ACharacter* Target = TargetRef.Get();

	if (!Boss || !Target)
	{
		return false;
	}

	// XY 평면 기준 거리
	const float Distance =
		FVector::Dist2D(
			Boss->GetActorLocation(),
			Target->GetActorLocation()
		);

	if (Distance < MinimumRange)
	{
		return false;
	}

	// MaximumRange == 0이면 거리 상한 없음
	if (MaximumRange > 0.0f &&
		Distance > MaximumRange)
	{
		return false;
	}

	return true;
}

// =====================================================
// 타게팅 중 플레이어 방향으로 회전
// =====================================================

void UBTT_CheonmaAbsorb::RotateTowardTarget(
	float DeltaSeconds)
{
	ACharacter* Boss = BossRef.Get();
	ACharacter* Target = TargetRef.Get();

	if (!Boss || !Target)
	{
		return;
	}

	FVector Direction =
		Target->GetActorLocation()
		- Boss->GetActorLocation();

	// 몸의 Yaw 회전만 사용
	Direction.Z = 0.0f;

	if (Direction.IsNearlyZero())
	{
		return;
	}

	const FRotator DesiredRotation =
		Direction.Rotation();

	const FRotator NewRotation =
		FMath::RInterpConstantTo(
			Boss->GetActorRotation(),
			DesiredRotation,
			DeltaSeconds,
			RotationSpeed
		);

	Boss->SetActorRotation(NewRotation);

	if (AAIController* AI =
		Cast<AAIController>(Boss->GetController()))
	{
		AI->SetControlRotation(NewRotation);
	}
}

// =====================================================
// 그랩 시작
// =====================================================

bool UBTT_CheonmaAbsorb::BeginGrab()
{
	ACharacter* Boss = BossRef.Get();
	ACharacter* Target = TargetRef.Get();

	if (!Boss || !Target)
	{
		return false;
	}

	UCharacterMovementComponent* Movement =
		Target->GetCharacterMovement();

	if (!Movement)
	{
		return false;
	}

	// 타게팅 효과 종료
	if (UNiagaraComponent* Effect =
		TargetingEffectRef.Get())
	{
		Effect->Deactivate();
		Effect->DestroyComponent();
	}

	TargetingEffectRef.Reset();

	// ========================================
	// 플레이어 이동 상태 저장 및 제한
	// ========================================

	SavedMovementMode =
		static_cast<uint8>(Movement->MovementMode);

	SavedCustomMovementMode =
		Movement->CustomMovementMode;

	Movement->StopMovementImmediately();
	Movement->DisableMovement();

	bMovementLocked = true;

	// ========================================
	// 피해 15 적용 (한 번만)
	// ========================================

	const float ActualDamage =
		UGameplayStatics::ApplyDamage(
			Target,
			GrabDamage,
			Boss->GetController(),
			Boss,
			UDamageType::StaticClass()
		);

	UE_LOG(
		LogTemp,
		Warning,
		TEXT(
			"[Absorb] Grab Started - "
			"RequestedDamage=%.1f, ActualDamage=%.1f"
		),
		GrabDamage,
		ActualDamage
	);

	// ========================================
	// 그랩 이펙트 생성
	// ========================================

	if (GrabEffect)
	{
		GrabEffectRef =
			UNiagaraFunctionLibrary::SpawnSystemAttached(
				GrabEffect.Get(),
				Target->GetRootComponent(),
				NAME_None,
				FVector::ZeroVector,
				FRotator::ZeroRotator,
				EAttachLocation::SnapToTarget,
				false,
				true,
				ENCPoolMethod::None,
				false
			);
	}

	// 그랩 단계 전환
	State = EAbsorbState::Grabbing;
	ElapsedTime = 0.0f;

	return true;
}

// =====================================================
// 플레이어 끌어당기기
// =====================================================

void UBTT_CheonmaAbsorb::UpdateGrab(
	float DeltaSeconds)
{
	ACharacter* Boss = BossRef.Get();
	ACharacter* Target = TargetRef.Get();

	if (!Boss || !Target)
	{
		return;
	}

	const FVector BossLocation =
		Boss->GetActorLocation();

	const FVector TargetLocation =
		Target->GetActorLocation();

	// XY 평면에서 천마 쪽으로 이동할 방향
	FVector ToBoss = BossLocation - TargetLocation;
	ToBoss.Z = 0.0f;

	const float Distance = ToBoss.Size();

	// 이미 충분히 가까우면 더 끌어당기지 않음
	if (Distance <= StopDistance)
	{
		return;
	}

	const FVector Direction = ToBoss / Distance;

	// 천마와 StopDistance만큼 떨어진 위치가 목표
	FVector DesiredLocation =
		BossLocation - Direction * StopDistance;

	// 대상의 높이는 유지
	DesiredLocation.Z = TargetLocation.Z;

	// 부드럽게 목표 위치로 접근
	const FVector NextLocation =
		FMath::VInterpTo(
			TargetLocation,
			DesiredLocation,
			DeltaSeconds,
			PullSpeed
		);

	// Sweep 활성화:
	// 벽을 무시하고 통과하지 않도록 충돌 검사
	Target->SetActorLocation(
		NextLocation,
		true
	);
}

// =====================================================
// 플레이어 이동 복구
// =====================================================

void UBTT_CheonmaAbsorb::ReleaseGrab()
{
	if (!bMovementLocked)
	{
		return;
	}

	ACharacter* Target = TargetRef.Get();

	if (Target)
	{
		if (UCharacterMovementComponent* Movement =
			Target->GetCharacterMovement())
		{
			// 그랩 전 이동 모드로 복원
			Movement->SetMovementMode(
				static_cast<EMovementMode>(
					SavedMovementMode
					),
				SavedCustomMovementMode
			);
		}
	}

	bMovementLocked = false;

	UE_LOG(
		LogTemp,
		Warning,
		TEXT("[Absorb] Movement Restored")
	);
}

// =====================================================
// BT가 공격을 중단했을 때
// =====================================================

EBTNodeResult::Type UBTT_CheonmaAbsorb::AbortTask(
	UBehaviorTreeComponent& OwnerComp,
	uint8* NodeMemory)
{
	UE_LOG(
		LogTemp,
		Warning,
		TEXT("[Absorb] Task Aborted")
	);

	Cleanup();

	return EBTNodeResult::Aborted;
}

// =====================================================
// 종료 처리
// =====================================================

void UBTT_CheonmaAbsorb::Cleanup()
{
	// 그랩 중 중단되더라도 반드시 이동 복구
	ReleaseGrab();

	// 타게팅 Niagara 제거
	if (UNiagaraComponent* Effect =
		TargetingEffectRef.Get())
	{
		Effect->Deactivate();
		Effect->DestroyComponent();
	}

	// 그랩 Niagara 제거
	if (UNiagaraComponent* Effect =
		GrabEffectRef.Get())
	{
		Effect->Deactivate();
		Effect->DestroyComponent();
	}

	// 애니메이션 정리
	if (UAnimInstance* Anim = AnimRef.Get())
	{
		UAnimMontage* Montage = AbsorbMontage.Get();

		if (Montage && Anim->Montage_IsActive(Montage))
		{
			Anim->Montage_Stop(0.2f, Montage);
		}
	}

	// 상태 초기화
	State = EAbsorbState::Targeting;
	ElapsedTime = 0.0f;

	SavedMovementMode = 0;
	SavedCustomMovementMode = 0;

	BossRef.Reset();
	TargetRef.Reset();
	AnimRef.Reset();

	TargetingEffectRef.Reset();
	GrabEffectRef.Reset();
}
