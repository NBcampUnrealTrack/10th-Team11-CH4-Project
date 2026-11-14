
#include "BTT_DeathBeam.h"

// AI / Behavior Tree
#include "AIController.h"
#include "BehaviorTree/BehaviorTreeComponent.h"
#include "BehaviorTree/BlackboardComponent.h"

// Character / Collision
#include "GameFramework/Actor.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/DamageType.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/EngineTypes.h"

// Animation
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"

// World / Damage / Debug
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "DrawDebugHelpers.h"

// Niagara
#include "NiagaraSystem.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"

// =====================================================
// Constructor
// =====================================================

UBTT_DeathBeam::UBTT_DeathBeam()
{
	NodeName = TEXT("DeathBeam");

	// 보스마다 독립적인 BT Task 상태 사용
	bCreateNodeInstance = true;
	bNotifyTick = true;
}

// =====================================================
// ExecuteTask
// =====================================================

EBTNodeResult::Type UBTT_DeathBeam::ExecuteTask(
	UBehaviorTreeComponent& OwnerComp,
	uint8* NodeMemory)
{
	// 이전 실행 상태 초기화
	Cleanup();

	AAIController* AI = OwnerComp.GetAIOwner();
	UBlackboardComponent* BB =
		OwnerComp.GetBlackboardComponent();

	if (!IsValid(AI) ||
		!IsValid(BB) ||
		!IsValid(AttackMontage.Get()))
	{
		return EBTNodeResult::Failed;
	}

	ACharacter* Boss =
		Cast<ACharacter>(AI->GetPawn());

	AActor* PlayerTarget =
		Cast<AActor>(
			BB->GetValueAsObject(TEXT("TargetActor"))
		);

	if (!IsValid(Boss) || !IsValid(PlayerTarget))
	{
		return EBTNodeResult::Failed;
	}

	USkeletalMeshComponent* Mesh = Boss->GetMesh();

	UAnimInstance* Anim =
		IsValid(Mesh) ? Mesh->GetAnimInstance() : nullptr;

	if (!IsValid(Anim))
	{
		return EBTNodeResult::Failed;
	}

	// 실행에 필요한 참조 저장
	BossRef = Boss;
	TargetRef = PlayerTarget;
	AnimRef = Anim;

	AimElapsedTime = 0.f;
	LaserElapsedTime = 0.f;
	MontageHoldPosition = 0.f;

	bActive = true;
	bFiring = false;
	bPoseHeld = false;

	LockedStart = FVector::ZeroVector;
	LockedTargetPoint = FVector::ZeroVector;
	LockedDirection = FVector::ZeroVector;

	// =========================================
	// 데스빔 동안 자동 회전 비활성화
	// =========================================

	if (UCharacterMovementComponent* Movement =
		Boss->GetCharacterMovement())
	{
		bOriginalUseControllerDesiredRotation =
			Movement->bUseControllerDesiredRotation;

		bRotationSettingSaved = true;

		Movement->bUseControllerDesiredRotation = false;
	}

	// 기존 AI 이동 중단
	AI->StopMovement();

	// 시전 시작 순간 PC 방향 정렬
	FaceTargetImmediately();

	// 애니메이션 및 조준선 시작
	if (!StartChargeMontage() || !SpawnIndicator())
	{
		Cleanup();
		return EBTNodeResult::Failed;
	}

	SpawnStartEffect();

	UE_LOG(
		LogTemp,
		Log,
		TEXT("[DeathBeam] Start | Aim=%.2f | Speed=%.2f"),
		AimDuration,
		RotationSpeed
	);

	return EBTNodeResult::InProgress;
}

// =====================================================
// TickTask
// =====================================================

void UBTT_DeathBeam::TickTask(
	UBehaviorTreeComponent& OwnerComp,
	uint8* NodeMemory,
	float DeltaSeconds)
{
	if (!bActive)
	{
		return;
	}

	// 보스가 사라졌거나 조준 단계가 비정상 종료된 경우
	if (!BossRef.IsValid() ||
		(!bFiring &&
			(!TargetRef.IsValid() || !UpdateChargeMontage())))
	{
		Cleanup();
		FinishLatentTask(OwnerComp, EBTNodeResult::Failed);
		return;
	}

	// =========================================
	// 조준 단계
	// =========================================

	if (!bFiring)
	{
		UpdateAimRotation(DeltaSeconds);

		AimElapsedTime += DeltaSeconds;

		if (AimElapsedTime >= AimDuration)
		{
			if (!BeginFiring())
			{
				Cleanup();
				FinishLatentTask(
					OwnerComp,
					EBTNodeResult::Failed
				);
			}
		}

		return;
	}

	// =========================================
	// 레이저 유지 단계
	// =========================================

	LaserElapsedTime += DeltaSeconds;

	if (LaserElapsedTime < LaserDuration)
	{
		return;
	}

	Cleanup();

	FinishLatentTask(
		OwnerComp,
		EBTNodeResult::Succeeded
	);
}

// =====================================================
// 차징 몽타주 재생
// =====================================================

bool UBTT_DeathBeam::StartChargeMontage()
{
	UAnimInstance* Anim = AnimRef.Get();
	UAnimMontage* Montage = AttackMontage.Get();

	if (!IsValid(Anim) || !IsValid(Montage))
	{
		return false;
	}

	const float MontageLength = Montage->GetPlayLength();

	if (MontageLength <= KINDA_SMALL_NUMBER)
	{
		return false;
	}

	MontageHoldPosition =
		MontageLength *
		FMath::Clamp(PoseHoldRatio, 0.1f, 0.9f);

	const float RaiseDuration =
		FMath::Max(
			0.05f,
			FMath::Min(PoseRaiseDuration, AimDuration)
		);

	const float PlayRate =
		MontageHoldPosition / RaiseDuration;

	return Anim->Montage_Play(Montage, PlayRate) > 0.f;
}

// =====================================================
// 차징 몽타주 상태 검사
// =====================================================

bool UBTT_DeathBeam::UpdateChargeMontage()
{
	if (bPoseHeld)
	{
		return true;
	}

	UAnimInstance* Anim = AnimRef.Get();
	UAnimMontage* Montage = AttackMontage.Get();

	if (!IsValid(Anim) ||
		!IsValid(Montage) ||
		!Anim->Montage_IsActive(Montage))
	{
		return false;
	}

	if (Anim->Montage_GetPosition(Montage) <
		MontageHoldPosition)
	{
		return true;
	}

	return HoldChargePose();
}

// =====================================================
// 차징 자세 유지
// =====================================================

bool UBTT_DeathBeam::HoldChargePose()
{
	if (bPoseHeld)
	{
		return true;
	}

	UAnimInstance* Anim = AnimRef.Get();
	UAnimMontage* Montage = AttackMontage.Get();

	if (!IsValid(Anim) ||
		!IsValid(Montage) ||
		!Anim->Montage_IsActive(Montage))
	{
		return false;
	}

	Anim->Montage_SetPosition(
		Montage,
		MontageHoldPosition
	);

	Anim->Montage_Pause(Montage);

	bPoseHeld = true;
	return true;
}

// =====================================================
// 시전 시작 시 PC 방향으로 1회 정렬
// =====================================================

void UBTT_DeathBeam::FaceTargetImmediately()
{
	ACharacter* Boss = BossRef.Get();
	AActor* PlayerTarget = TargetRef.Get();

	if (!IsValid(Boss) || !IsValid(PlayerTarget))
	{
		return;
	}

	FVector Direction =
		PlayerTarget->GetActorLocation() -
		Boss->GetActorLocation();

	// 수평 회전만 사용
	Direction.Z = 0.f;

	if (Direction.IsNearlyZero())
	{
		return;
	}

	const FRotator NewRotation = Direction.Rotation();

	Boss->SetActorRotation(NewRotation);

	if (AAIController* AI =
		Cast<AAIController>(Boss->GetController()))
	{
		AI->SetControlRotation(NewRotation);
	}
}

// =====================================================
// 차징 중 PC 방향으로 느리게 회전
// =====================================================

void UBTT_DeathBeam::UpdateAimRotation(
	float DeltaSeconds)
{
	ACharacter* Boss = BossRef.Get();
	AActor* PlayerTarget = TargetRef.Get();

	if (!IsValid(Boss) || !IsValid(PlayerTarget))
	{
		return;
	}

	if (RotationSpeed <= 0.f)
	{
		return;
	}

	FVector Direction =
		PlayerTarget->GetActorLocation() -
		Boss->GetActorLocation();

	Direction.Z = 0.f;

	if (Direction.IsNearlyZero())
	{
		return;
	}

	const FRotator CurrentRotation =
		Boss->GetActorRotation();

	const FRotator TargetRotation =
		Direction.Rotation();

	// 초당 회전 각도 제한
	const FRotator NewRotation =
		FMath::RInterpConstantTo(
			CurrentRotation,
			TargetRotation,
			DeltaSeconds,
			FMath::Clamp(RotationSpeed, 0.f, 90.f)
		);

	Boss->SetActorRotation(NewRotation);

	// 컨트롤러 회전값도 동일하게 유지
	if (AAIController* AI =
		Cast<AAIController>(Boss->GetController()))
	{
		AI->SetControlRotation(NewRotation);
	}
}

// =====================================================
// 플레이어 조준 위치
// =====================================================

FVector UBTT_DeathBeam::GetTargetAimLocation() const
{
	AActor* PlayerTarget = TargetRef.Get();

	if (!IsValid(PlayerTarget))
	{
		return FVector::ZeroVector;
	}

	FVector Location = PlayerTarget->GetActorLocation();

	if (const ACharacter* Character =
		Cast<ACharacter>(PlayerTarget))
	{
		if (const UCapsuleComponent* Capsule =
			Character->GetCapsuleComponent())
		{
			Location = Capsule->GetComponentLocation();
		}
	}
	else
	{
		FVector Extent = FVector::ZeroVector;

		PlayerTarget->GetActorBounds(
			true,
			Location,
			Extent
		);
	}

	Location.Z += TargetAimHeightOffset;

	return Location;
}

// =====================================================
// 레이저 시작 위치
// =====================================================

FVector UBTT_DeathBeam::GetLaserStartLocation() const
{
	ACharacter* Boss = BossRef.Get();

	if (!IsValid(Boss))
	{
		return FVector::ZeroVector;
	}

	USkeletalMeshComponent* Mesh = Boss->GetMesh();

	if (IsValid(Mesh) &&
		Mesh->DoesSocketExist(MuzzleSocketName))
	{
		return Mesh->GetSocketLocation(MuzzleSocketName);
	}

	return Boss->GetActorLocation() +
		FVector(0.f, 0.f, FallbackMuzzleHeight);
}

// =====================================================
// 레이저 발사 준비
// =====================================================

bool UBTT_DeathBeam::BeginFiring()
{
	ACharacter* Boss = BossRef.Get();

	if (!IsValid(Boss) || !TargetRef.IsValid())
	{
		return false;
	}

	// 발사 자세 고정
	if (!bPoseHeld && !HoldChargePose())
	{
		return false;
	}

	// 마지막 조준 방향 고정
	const FVector Forward =
		Boss->GetActorForwardVector().GetSafeNormal2D();

	if (Forward.IsNearlyZero())
	{
		return false;
	}

	LockedStart = GetLaserStartLocation();
	LockedTargetPoint = GetTargetAimLocation();

	const FVector ToTarget =
		LockedTargetPoint - LockedStart;

	const float HorizontalDistance =
		FMath::Max(
			FVector::Dist2D(
				LockedStart,
				LockedTargetPoint
			),
			1.f
		);

	// 수평은 정면, 높이는 타겟 몸통 기준
	LockedDirection = (
		Forward * HorizontalDistance +
		FVector(0.f, 0.f, ToTarget.Z)
		).GetSafeNormal();

	if (LockedDirection.IsNearlyZero())
	{
		return false;
	}

	// 발사 상태 기록
	if (AAIController* AI =
		Cast<AAIController>(Boss->GetController()))
	{
		if (UBlackboardComponent* BB =
			AI->GetBlackboardComponent())
		{
			BB->SetValueAsBool(
				TEXT("IsDeathBeamFiring"),
				true
			);
		}
	}

	bFiring = true;
	LaserElapsedTime = 0.f;

	DestroyIndicator();
	StopStartEffect();

	// 발사 순간 한 번만 피해 판정
	FireLaser();

	UE_LOG(
		LogTemp,
		Log,
		TEXT("[DeathBeam] Fired | Damage=%.1f"),
		LaserDamage
	);

	return true;
}

// =====================================================
// 조준선 생성
// =====================================================

bool UBTT_DeathBeam::SpawnIndicator()
{
	ACharacter* Boss = BossRef.Get();

	if (!IsValid(Boss) || !IndicatorClass)
	{
		return false;
	}

	UWorld* World = Boss->GetWorld();

	if (!World)
	{
		return false;
	}

	FActorSpawnParameters Params;
	Params.Owner = Boss;
	Params.SpawnCollisionHandlingOverride =
		ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	IndicatorRef = World->SpawnActor<AActor>(
		IndicatorClass.Get(),
		Boss->GetActorLocation(),
		Boss->GetActorRotation(),
		Params
	);

	return IndicatorRef.IsValid();
}

// =====================================================
// 조준선 제거
// =====================================================

void UBTT_DeathBeam::DestroyIndicator()
{
	if (AActor* Indicator = IndicatorRef.Get())
	{
		Indicator->Destroy();
	}

	IndicatorRef.Reset();
}

// =====================================================
// 차징 이펙트 생성
// =====================================================

void UBTT_DeathBeam::SpawnStartEffect()
{
	ACharacter* Boss = BossRef.Get();

	if (!IsValid(Boss) || !StartEffect)
	{
		return;
	}

	USkeletalMeshComponent* Mesh = Boss->GetMesh();

	if (IsValid(Mesh) &&
		Mesh->DoesSocketExist(MuzzleSocketName))
	{
		StartEffectRef =
			UNiagaraFunctionLibrary::SpawnSystemAttached(
				StartEffect.Get(),
				Mesh,
				MuzzleSocketName,
				FVector::ZeroVector,
				FRotator::ZeroRotator,
				EAttachLocation::SnapToTarget,
				false,
				true,
				ENCPoolMethod::None,
				false
			);

		return;
	}

	// 소켓이 없으면 보스 앞쪽에 생성
	StartEffectRef =
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(
			Boss->GetWorld(),
			StartEffect.Get(),
			GetLaserStartLocation(),
			Boss->GetActorRotation(),
			FVector(1.f),
			false,
			true,
			ENCPoolMethod::None,
			false
		);
}

// =====================================================
// 차징 이펙트 제거
// =====================================================

void UBTT_DeathBeam::StopStartEffect()
{
	if (UNiagaraComponent* Effect = StartEffectRef.Get())
	{
		Effect->Deactivate();
		Effect->DestroyComponent();
	}

	StartEffectRef.Reset();
}

// =====================================================
// 레이저 충돌 및 피해
// =====================================================

void UBTT_DeathBeam::FireLaser()
{
	ACharacter* Boss = BossRef.Get();

	if (!IsValid(Boss) || LockedDirection.IsNearlyZero())
	{
		return;
	}

	UWorld* World = Boss->GetWorld();

	if (!World)
	{
		return;
	}

	const FVector Start = LockedStart;

	const FVector MaxEnd =
		Start + LockedDirection * LaserRange;

	FVector FinalEnd = MaxEnd;
	bool bHitObstacle = false;

	// =========================================
	// 1. 장애물 검사
	// =========================================

	FCollisionQueryParams ObstacleParams(
		SCENE_QUERY_STAT(DeathBeamObstacle),
		false
	);

	ObstacleParams.AddIgnoredActor(Boss);

	if (AActor* PlayerTarget = TargetRef.Get())
	{
		ObstacleParams.AddIgnoredActor(PlayerTarget);
	}

	FHitResult ObstacleHit;

	if (World->LineTraceSingleByChannel(
		ObstacleHit,
		Start,
		MaxEnd,
		ECC_Visibility,
		ObstacleParams))
	{
		FinalEnd = ObstacleHit.ImpactPoint;
		bHitObstacle = true;

		UE_LOG(
			LogTemp,
			Verbose,
			TEXT("[DeathBeam] Obstacle: %s"),
			*GetNameSafe(ObstacleHit.GetActor())
		);
	}

	// =========================================
	// 2. 플레이어 충돌 검사
	// =========================================

	FCollisionObjectQueryParams ObjectParams;
	ObjectParams.AddObjectTypesToQuery(ECC_Pawn);

	FCollisionQueryParams PawnParams(
		SCENE_QUERY_STAT(DeathBeamPawn),
		false
	);

	PawnParams.AddIgnoredActor(Boss);

	TArray<FHitResult> Hits;

	const float HitRadius =
		FMath::Max(1.f, LaserHitRadius);

	const bool bHasHit =
		World->SweepMultiByObjectType(
			Hits,
			Start,
			FinalEnd,
			FQuat::Identity,
			ObjectParams,
			FCollisionShape::MakeSphere(HitRadius),
			PawnParams
		);

	bool bPlayerHit = false;

	if (bHasHit)
	{
		TSet<AActor*> DamagedActors;

		for (const FHitResult& Hit : Hits)
		{
			APawn* HitPawn =
				Cast<APawn>(Hit.GetActor());

			if (!IsValid(HitPawn) ||
				!HitPawn->IsPlayerControlled() ||
				DamagedActors.Contains(HitPawn))
			{
				continue;
			}

			DamagedActors.Add(HitPawn);
			bPlayerHit = true;

			// 실제 피해 적용
			const float AppliedDamage =
				UGameplayStatics::ApplyDamage(
					HitPawn,
					LaserDamage,
					Boss->GetController(),
					Boss,
					UDamageType::StaticClass()
				);

			UE_LOG(
				LogTemp,
				Log,
				TEXT(
					"[DeathBeam] Hit=%s | "
					"Requested=%.1f | Applied=%.1f"
				),
				*GetNameSafe(HitPawn),
				LaserDamage,
				AppliedDamage
			);

			if (bShowDebugLaser)
			{
				DrawDebugSphere(
					World,
					Hit.ImpactPoint,
					HitRadius,
					12,
					FColor::Yellow,
					false,
					LaserDuration
				);
			}
		}
	}

	if (!bPlayerHit)
	{
		UE_LOG(
			LogTemp,
			Log,
			TEXT("[DeathBeam] No Player Hit")
		);
	}

	// =========================================
	// 3. 레이저 Niagara
	// =========================================

	if (LaserEffect)
	{
		UNiagaraComponent* Laser =
			UNiagaraFunctionLibrary::SpawnSystemAtLocation(
				World,
				LaserEffect.Get(),
				Start,
				LockedDirection.Rotation(),
				FVector(1.f),
				false,
				false,
				ENCPoolMethod::None,
				false
			);

		if (IsValid(Laser))
		{
			Laser->SetVariablePosition(
				TEXT("User.BeamStart"),
				Start
			);

			Laser->SetVariablePosition(
				TEXT("User.BeamEnd"),
				FinalEnd
			);

			Laser->Activate(true);
			LaserEffectRef = Laser;
		}
	}

	// =========================================
	// 4. 장애물 충돌 이펙트
	// =========================================

	if (bHitObstacle && ImpactEffect)
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(
			World,
			ImpactEffect.Get(),
			FinalEnd,
			(-LockedDirection).Rotation(),
			FVector(1.f),
			true,
			true,
			ENCPoolMethod::None,
			false
		);
	}

	// =========================================
	// 5. 디버그 시각화
	// =========================================

	if (bShowDebugLaser)
	{
		DrawDebugLine(
			World,
			Start,
			FinalEnd,
			FColor::Red,
			false,
			LaserDuration,
			0,
			8.f
		);

		DrawDebugSphere(
			World,
			Start,
			12.f,
			12,
			FColor::Blue,
			false,
			LaserDuration
		);

		DrawDebugSphere(
			World,
			LockedTargetPoint,
			14.f,
			12,
			FColor::Green,
			false,
			LaserDuration
		);
	}
}

// =====================================================
// 레이저 이펙트 종료
// =====================================================

void UBTT_DeathBeam::StopLaserEffect()
{
	if (UNiagaraComponent* Effect = LaserEffectRef.Get())
	{
		Effect->Deactivate();
		Effect->DestroyComponent();
	}

	LaserEffectRef.Reset();
}

// =====================================================
// BT 중단 처리
// =====================================================

EBTNodeResult::Type UBTT_DeathBeam::AbortTask(
	UBehaviorTreeComponent& OwnerComp,
	uint8* NodeMemory)
{
	Cleanup();
	return EBTNodeResult::Aborted;
}

// =====================================================
// 모든 실행 상태 정리
// =====================================================

void UBTT_DeathBeam::Cleanup()
{
	ACharacter* Boss = BossRef.Get();

	// =========================================
	// 1. 일반 전투 회전 설정 복구
	// =========================================

	if (IsValid(Boss))
	{
		// 데스빔 이전 회전 설정으로 복구
		if (bRotationSettingSaved)
		{
			if (UCharacterMovementComponent* Movement =
				Boss->GetCharacterMovement())
			{
				Movement->bUseControllerDesiredRotation =
					bOriginalUseControllerDesiredRotation;
			}
		}

		if (AAIController* AI =
			Cast<AAIController>(Boss->GetController()))
		{
			UBlackboardComponent* BB =
				AI->GetBlackboardComponent();

			if (IsValid(BB))
			{
				// 데스빔 발사 상태 종료
				BB->SetValueAsBool(
					TEXT("IsDeathBeamFiring"),
					false
				);

				// 현재 BT 타겟으로 일반 전투 Focus 복구
				AActor* CurrentTarget =
					Cast<AActor>(
						BB->GetValueAsObject(
							TEXT("TargetActor")
						)
					);

				if (IsValid(CurrentTarget))
				{
					AI->SetFocus(
						CurrentTarget,
						EAIFocusPriority::Gameplay
					);
				}
			}
		}
	}

	bRotationSettingSaved = false;
	bOriginalUseControllerDesiredRotation = false;

	// =========================================
	// 2. 이펙트 및 조준선 제거
	// =========================================

	StopStartEffect();
	StopLaserEffect();
	DestroyIndicator();

	// =========================================
	// 3. 몽타주 종료
	// =========================================

	UAnimInstance* Anim = AnimRef.Get();
	UAnimMontage* Montage = AttackMontage.Get();

	if (IsValid(Anim) &&
		IsValid(Montage) &&
		Anim->Montage_IsActive(Montage))
	{
		Anim->Montage_Stop(0.2f, Montage);
	}

	// =========================================
	// 4. 실행 변수 초기화
	// =========================================

	bActive = false;
	bFiring = false;
	bPoseHeld = false;

	AimElapsedTime = 0.f;
	LaserElapsedTime = 0.f;
	MontageHoldPosition = 0.f;

	BossRef.Reset();
	TargetRef.Reset();
	AnimRef.Reset();
	IndicatorRef.Reset();
	StartEffectRef.Reset();
	LaserEffectRef.Reset();

	LockedStart = FVector::ZeroVector;
	LockedTargetPoint = FVector::ZeroVector;
	LockedDirection = FVector::ZeroVector;
}
