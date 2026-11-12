
#include "BTT_DeathBeam.h"

// AI / BT
#include "AIController.h"
#include "BehaviorTree/BehaviorTreeComponent.h"
#include "BehaviorTree/BlackboardComponent.h"

// 캐릭터 및 충돌
#include "GameFramework/Actor.h"
#include "GameFramework/Character.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/DamageType.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/EngineTypes.h"

// 애니메이션
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"

// 월드 / 데미지 / 디버그
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "DrawDebugHelpers.h"

// Niagara
#include "NiagaraSystem.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"

// =====================================================
// 생성자
// =====================================================

UBTT_DeathBeam::UBTT_DeathBeam()
{
	NodeName = TEXT("DeathBeam");

	// 각 보스별 실행 상태 독립 관리
	bCreateNodeInstance = true;
	bNotifyTick = true;
}

// =====================================================
// 데스빔 시작
// =====================================================

EBTNodeResult::Type UBTT_DeathBeam::ExecuteTask(
	UBehaviorTreeComponent& OwnerComp,
	uint8* NodeMemory)
{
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

	ACharacter* Boss = Cast<ACharacter>(AI->GetPawn());

	AActor* Target = Cast<AActor>(
		BB->GetValueAsObject(TEXT("TargetActor"))
	);

	if (!IsValid(Boss) || !IsValid(Target))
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

	// 실행 참조 저장
	BossRef = Boss;
	TargetRef = Target;
	AnimRef = Anim;

	AimElapsedTime = 0.0f;
	LaserElapsedTime = 0.0f;
	MontageHoldPosition = 0.0f;

	bActive = true;
	bFiring = false;
	bPoseHeld = false;

	LockedStart = FVector::ZeroVector;
	LockedTargetPoint = FVector::ZeroVector;
	LockedDirection = FVector::ZeroVector;

	// 보스 이동 중지
	AI->StopMovement();

	// =========================================
	// 추가 기능:
	// 차징 시작 시 PC 방향으로 1회 즉시 회전
	// =========================================

	FaceTargetImmediately();

	// 차징 몽타주 / 조준선 시작
	if (!StartChargeMontage() || !SpawnIndicator())
	{
		Cleanup();
		return EBTNodeResult::Failed;
	}

	SpawnStartEffect();

	UE_LOG(
		LogTemp,
		Warning,
		TEXT("[DeathBeam] Aiming Started | Speed=%.1f"),
		RotationSpeed
	);

	return EBTNodeResult::InProgress;
}

// =====================================================
// 태스크 Tick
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

	if (!BossRef.IsValid() ||
		(!bFiring &&
			(!TargetRef.IsValid() || !UpdateChargeMontage())))
	{
		Cleanup();

		FinishLatentTask(
			OwnerComp,
			EBTNodeResult::Failed
		);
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
	// 발사 후 레이저 유지 단계
	// =========================================

	LaserElapsedTime += DeltaSeconds;

	if (LaserElapsedTime >= LaserDuration)
	{
		Cleanup();

		FinishLatentTask(
			OwnerComp,
			EBTNodeResult::Succeeded
		);
	}
}

// =====================================================
// 차징 몽타주 시작
// =====================================================

bool UBTT_DeathBeam::StartChargeMontage()
{
	UAnimInstance* Anim = AnimRef.Get();
	UAnimMontage* Montage = AttackMontage.Get();

	if (!IsValid(Anim) || !IsValid(Montage))
	{
		return false;
	}

	const float Length = Montage->GetPlayLength();

	if (Length <= KINDA_SMALL_NUMBER)
	{
		return false;
	}

	MontageHoldPosition =
		Length * FMath::Clamp(
			PoseHoldRatio,
			0.1f,
			0.9f
		);

	const float RaiseTime = FMath::Max(
		0.05f,
		FMath::Min(PoseRaiseDuration, AimDuration)
	);

	return Anim->Montage_Play(
		Montage,
		MontageHoldPosition / RaiseTime
	) > 0.0f;
}

// =====================================================
// 차징 몽타주 진행 확인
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
// 차징 자세 고정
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
// 최초 조준: PC를 한 번 즉시 바라보기
// =====================================================

void UBTT_DeathBeam::FaceTargetImmediately()
{
	ACharacter* Boss = BossRef.Get();
	AActor* Target = TargetRef.Get();

	if (!IsValid(Boss) || !IsValid(Target))
	{
		return;
	}

	FVector Direction =
		Target->GetActorLocation() -
		Boss->GetActorLocation();

	// 천마의 몸체는 수평 회전만 한다.
	Direction.Z = 0.0f;

	if (Direction.IsNearlyZero())
	{
		return;
	}

	const FRotator InitialRotation =
		Direction.Rotation();

	// 조준 시작 순간에는 회전 속도 제한 없이
	// 플레이어를 정확하게 바라본다.
	Boss->SetActorRotation(InitialRotation);

	if (AAIController* AI =
		Cast<AAIController>(Boss->GetController()))
	{
		AI->SetControlRotation(InitialRotation);
	}

	UE_LOG(
		LogTemp,
		Log,
		TEXT("[DeathBeam] Initial Facing Applied")
	);
}

// =====================================================
// 차징 중 느린 플레이어 추적
// =====================================================

void UBTT_DeathBeam::UpdateAimRotation(
	float DeltaSeconds)
{
	ACharacter* Boss = BossRef.Get();
	AActor* Target = TargetRef.Get();

	if (!IsValid(Boss) || !IsValid(Target))
	{
		return;
	}

	FVector Direction =
		Target->GetActorLocation() -
		Boss->GetActorLocation();

	Direction.Z = 0.0f;

	if (Direction.IsNearlyZero())
	{
		return;
	}

	// 최초 조준 이후에는 초당 회전 속도 제한
	const float EffectiveSpeed =
		FMath::Clamp(RotationSpeed, 0.0f, 90.0f);

	const FRotator NewRotation =
		FMath::RInterpConstantTo(
			Boss->GetActorRotation(),
			Direction.Rotation(),
			DeltaSeconds,
			EffectiveSpeed
		);

	Boss->SetActorRotation(NewRotation);

	if (AAIController* AI =
		Cast<AAIController>(Boss->GetController()))
	{
		AI->SetControlRotation(NewRotation);
	}
}

// =====================================================
// 플레이어 몸통 조준 위치
// =====================================================

FVector UBTT_DeathBeam::GetTargetAimLocation() const
{
	AActor* Target = TargetRef.Get();

	if (!IsValid(Target))
	{
		return FVector::ZeroVector;
	}

	FVector Location = Target->GetActorLocation();

	if (ACharacter* Character = Cast<ACharacter>(Target))
	{
		if (UCapsuleComponent* Capsule =
			Character->GetCapsuleComponent())
		{
			Location = Capsule->GetComponentLocation();
		}
	}
	else
	{
		FVector Extent;

		Target->GetActorBounds(
			true,
			Location,
			Extent
		);
	}

	Location.Z += TargetAimHeightOffset;

	return Location;
}

// =====================================================
// 레이저 손끝 소켓 위치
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
		return Mesh->GetSocketLocation(
			MuzzleSocketName
		);
	}

	return Boss->GetActorLocation() +
		FVector(
			0.0f,
			0.0f,
			FallbackMuzzleHeight
		);
}

// =====================================================
// 레이저 발사 시작
// =====================================================

bool UBTT_DeathBeam::BeginFiring()
{
	ACharacter* Boss = BossRef.Get();
	AActor* Target = TargetRef.Get();

	if (!IsValid(Boss) || !IsValid(Target))
	{
		return false;
	}

	if (!bPoseHeld && !HoldChargePose())
	{
		return false;
	}

	// 중요:
	// 발사 순간에는 플레이어 방향으로
	// 다시 즉시 회전하지 않는다.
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

	// 수평 방향: 천마가 마지막으로 바라보는 방향
	// 수직 방향: 플레이어 몸통 높이 기준
	const float HorizontalDistance = FMath::Max(
		FVector::Dist2D(
			LockedStart,
			LockedTargetPoint
		),
		1.0f
	);

	LockedDirection = (
		Forward * HorizontalDistance +
		FVector(0.0f, 0.0f, ToTarget.Z)
		).GetSafeNormal();

	if (LockedDirection.IsNearlyZero())
	{
		return false;
	}

	AAIController* AI =
		Cast<AAIController>(Boss->GetController());

	if (IsValid(AI))
	{
		// 데스빔 발사 중 자동 시선 추적 방지
		if (UBlackboardComponent* BB =
			AI->GetBlackboardComponent())
		{
			BB->SetValueAsBool(
				TEXT("IsDeathBeamFiring"),
				true
			);
		}

		AI->SetFocalPoint(
			Boss->GetActorLocation() +
			Forward * 10000.0f,
			EAIFocusPriority::Gameplay
		);
	}

	bFiring = true;
	LaserElapsedTime = 0.0f;

	DestroyIndicator();
	StopStartEffect();

	// 발사 순간 1회 충돌 및 피해 판정
	FireLaser();

	UE_LOG(
		LogTemp,
		Warning,
		TEXT("[DeathBeam] Laser Fired | Damage=%.1f"),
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
// 차징 Niagara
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
	}
	else
	{
		StartEffectRef =
			UNiagaraFunctionLibrary::SpawnSystemAtLocation(
				Boss->GetWorld(),
				StartEffect.Get(),
				GetLaserStartLocation(),
				Boss->GetActorRotation(),
				FVector(1.0f),
				false,
				true,
				ENCPoolMethod::None,
				false
			);
	}
}

// =====================================================
// 차징 Niagara 종료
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
// 레이저 충돌 / 피해 / Niagara
// =====================================================

void UBTT_DeathBeam::FireLaser()
{
	ACharacter* Boss = BossRef.Get();

	if (!IsValid(Boss) ||
		LockedDirection.IsNearlyZero())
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
	// 1. 장애물 판정
	// =========================================

	FCollisionQueryParams ObstacleParams(
		SCENE_QUERY_STAT(DeathBeamObstacle),
		false
	);

	ObstacleParams.AddIgnoredActor(Boss);

	// 플레이어 타깃은 장애물 취급하지 않음
	if (AActor* Target = TargetRef.Get())
	{
		ObstacleParams.AddIgnoredActor(Target);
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
	// 2. 플레이어 피해 판정
	// =========================================

	FCollisionObjectQueryParams ObjectParams;
	ObjectParams.AddObjectTypesToQuery(ECC_Pawn);

	FCollisionQueryParams PawnParams(
		SCENE_QUERY_STAT(DeathBeamPawn),
		false
	);

	PawnParams.AddIgnoredActor(Boss);

	TArray<FHitResult> Hits;

	const float Radius =
		FMath::Max(1.0f, LaserHitRadius);

	const bool bHasHit =
		World->SweepMultiByObjectType(
			Hits,
			Start,
			FinalEnd,
			FQuat::Identity,
			ObjectParams,
			FCollisionShape::MakeSphere(Radius),
			PawnParams
		);

	bool bPlayerHit = false;

	if (bHasHit)
	{
		TSet<AActor*> DamagedActors;

		for (const FHitResult& Hit : Hits)
		{
			AActor* HitActor = Hit.GetActor();

			if (!IsValid(HitActor) ||
				DamagedActors.Contains(HitActor))
			{
				continue;
			}

			APawn* Pawn = Cast<APawn>(HitActor);

			if (!IsValid(Pawn) ||
				!Pawn->IsPlayerControlled())
			{
				continue;
			}

			DamagedActors.Add(HitActor);
			bPlayerHit = true;

			// 발사 순간 1회 피해 적용
			const float AppliedDamage =
				UGameplayStatics::ApplyDamage(
					Pawn,
					LaserDamage,
					Boss->GetController(),
					Boss,
					UDamageType::StaticClass()
				);

			UE_LOG(
				LogTemp,
				Warning,
				TEXT(
					"[DeathBeam] Player=%s | "
					"Requested=%.1f | Applied=%.1f"
				),
				*GetNameSafe(Pawn),
				LaserDamage,
				AppliedDamage
			);

			if (bShowDebugLaser)
			{
				DrawDebugSphere(
					World,
					Hit.ImpactPoint,
					Radius,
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
			Warning,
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
				FVector(1.0f),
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
	// 4. 장애물 충돌 Niagara
	// =========================================

	if (bHitObstacle && ImpactEffect)
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(
			World,
			ImpactEffect.Get(),
			FinalEnd,
			(-LockedDirection).Rotation(),
			FVector(1.0f),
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
			8.0f
		);

		DrawDebugSphere(
			World,
			Start,
			12.0f,
			12,
			FColor::Blue,
			false,
			LaserDuration
		);

		DrawDebugSphere(
			World,
			LockedTargetPoint,
			14.0f,
			12,
			FColor::Green,
			false,
			LaserDuration
		);
	}
}

// =====================================================
// 레이저 Niagara 종료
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
// BT 강제 중단
// =====================================================

EBTNodeResult::Type UBTT_DeathBeam::AbortTask(
	UBehaviorTreeComponent& OwnerComp,
	uint8* NodeMemory)
{
	Cleanup();
	return EBTNodeResult::Aborted;
}

// =====================================================
// 실행 상태 정리
// =====================================================

void UBTT_DeathBeam::Cleanup()
{
	if (ACharacter* Boss = BossRef.Get())
	{
		if (AAIController* AI =
			Cast<AAIController>(Boss->GetController()))
		{
			// 데스빔 발사 상태 해제
			if (UBlackboardComponent* BB =
				AI->GetBlackboardComponent())
			{
				BB->SetValueAsBool(
					TEXT("IsDeathBeamFiring"),
					false
				);
			}

			// 일반 AI 시선 추적 복구
			AI->ClearFocus(
				EAIFocusPriority::Gameplay
			);
		}
	}

	StopStartEffect();
	StopLaserEffect();
	DestroyIndicator();

	UAnimInstance* Anim = AnimRef.Get();
	UAnimMontage* Montage = AttackMontage.Get();

	if (IsValid(Anim) &&
		IsValid(Montage) &&
		Anim->Montage_IsActive(Montage))
	{
		Anim->Montage_Stop(
			0.2f,
			Montage
		);
	}

	bActive = false;
	bFiring = false;
	bPoseHeld = false;

	AimElapsedTime = 0.0f;
	LaserElapsedTime = 0.0f;
	MontageHoldPosition = 0.0f;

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
