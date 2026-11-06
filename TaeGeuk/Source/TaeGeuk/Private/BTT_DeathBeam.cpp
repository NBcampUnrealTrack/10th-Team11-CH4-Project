
#include "BTT_DeathBeam.h"

// Behavior Tree / AI
#include "AIController.h"
#include "BehaviorTree/BehaviorTreeComponent.h"
#include "BehaviorTree/BlackboardComponent.h"

// Actor / Character
#include "GameFramework/Actor.h"
#include "GameFramework/Character.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/DamageType.h"

// Components
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"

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
// 생성자
// =====================================================

UBTT_DeathBeam::UBTT_DeathBeam()
{
	NodeName = TEXT("DeathBeam");

	// 보스마다 독립적인 Task 상태 사용
	bCreateNodeInstance = true;

	// 차징과 발사 시간을 Tick으로 관리
	bNotifyTick = true;
}

// =====================================================
// 공격 시작
// =====================================================

EBTNodeResult::Type UBTT_DeathBeam::ExecuteTask(
	UBehaviorTreeComponent& OwnerComp,
	uint8* NodeMemory)
{
	UE_LOG(
		LogTemp,
		Warning,
		TEXT("[DeathBeam] ExecuteTask CALLED")
	);

	// 이전 공격의 남은 상태 정리
	Cleanup();

	AAIController* AI = OwnerComp.GetAIOwner();

	UBlackboardComponent* BB =
		OwnerComp.GetBlackboardComponent();

	if (!IsValid(AI) || !IsValid(BB))
	{
		UE_LOG(
			LogTemp,
			Error,
			TEXT("[DeathBeam] AI or Blackboard Missing")
		);

		return EBTNodeResult::Failed;
	}

	ACharacter* Boss =
		Cast<ACharacter>(AI->GetPawn());

	AActor* Target = Cast<AActor>(
		BB->GetValueAsObject(TEXT("TargetActor"))
	);

	if (!IsValid(Boss) ||
		!IsValid(Target) ||
		!IsValid(AttackMontage.Get()))
	{
		UE_LOG(
			LogTemp,
			Error,
			TEXT("[DeathBeam] Boss / Target / Montage Missing")
		);

		return EBTNodeResult::Failed;
	}

	USkeletalMeshComponent* Mesh = Boss->GetMesh();

	if (!IsValid(Mesh))
	{
		UE_LOG(
			LogTemp,
			Error,
			TEXT("[DeathBeam] Boss Mesh Missing")
		);

		return EBTNodeResult::Failed;
	}

	UAnimInstance* Anim = Mesh->GetAnimInstance();

	if (!IsValid(Anim))
	{
		UE_LOG(
			LogTemp,
			Error,
			TEXT("[DeathBeam] AnimInstance Missing")
		);

		return EBTNodeResult::Failed;
	}

	// =========================================
	// 객체 참조 저장
	// =========================================

	BossRef = Boss;
	TargetRef = Target;
	AnimRef = Anim;

	// =========================================
	// 실행 상태 초기화
	// =========================================

	AimElapsedTime = 0.0f;
	LaserElapsedTime = 0.0f;
	MontageHoldPosition = 0.0f;

	bActive = true;
	bFiring = false;
	bPoseHeld = false;

	LockedStart = FVector::ZeroVector;
	LockedTargetPoint = FVector::ZeroVector;
	LockedDirection = FVector::ZeroVector;

	// 차징 중 이동 정지
	AI->StopMovement();

	// 차징 애니메이션 시작
	if (!StartChargeMontage())
	{
		Cleanup();
		return EBTNodeResult::Failed;
	}

	// 빨간 조준선 생성
	if (!SpawnIndicator())
	{
		UE_LOG(
			LogTemp,
			Error,
			TEXT("[DeathBeam] Indicator Spawn Failed")
		);

		Cleanup();
		return EBTNodeResult::Failed;
	}

	// 차징 Niagara
	SpawnStartEffect();

	UE_LOG(
		LogTemp,
		Warning,
		TEXT("[DeathBeam] Aiming Started")
	);

	return EBTNodeResult::InProgress;
}

// =====================================================
// 매 프레임 공격 단계 처리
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

	// 보스가 사라졌을 때
	if (!BossRef.IsValid())
	{
		UE_LOG(
			LogTemp,
			Error,
			TEXT("[DeathBeam] Boss Lost")
		);

		Cleanup();

		FinishLatentTask(
			OwnerComp,
			EBTNodeResult::Failed
		);

		return;
	}

	// =========================================
	// 1단계: 차징 및 플레이어 추적
	// =========================================

	if (!bFiring)
	{
		if (!TargetRef.IsValid())
		{
			UE_LOG(
				LogTemp,
				Error,
				TEXT("[DeathBeam] Target Lost")
			);

			Cleanup();

			FinishLatentTask(
				OwnerComp,
				EBTNodeResult::Failed
			);

			return;
		}

		// 차징 자세 갱신
		if (!UpdateChargeMontage())
		{
			UE_LOG(
				LogTemp,
				Error,
				TEXT("[DeathBeam] Charge Montage Interrupted")
			);

			Cleanup();

			FinishLatentTask(
				OwnerComp,
				EBTNodeResult::Failed
			);

			return;
		}

		// 발사 전까지 플레이어 방향으로 회전
		UpdateAimRotation(DeltaSeconds);

		AimElapsedTime += DeltaSeconds;

		if (AimElapsedTime < AimDuration)
		{
			return;
		}

		// 차징 시간 종료 → 실제 발사
		if (!BeginFiring())
		{
			Cleanup();

			FinishLatentTask(
				OwnerComp,
				EBTNodeResult::Failed
			);
		}

		return;
	}

	// =========================================
	// 2단계: 레이저 유지
	// =========================================

	LaserElapsedTime += DeltaSeconds;

	// 발사 중에는 UpdateAimRotation을 호출하지 않음
	if (LaserElapsedTime < LaserDuration)
	{
		return;
	}

	UE_LOG(
		LogTemp,
		Warning,
		TEXT("[DeathBeam] Attack Finished")
	);

	// 시선 고정 해제 및 이펙트 정리
	Cleanup();

	FinishLatentTask(
		OwnerComp,
		EBTNodeResult::Succeeded
	);
}

// =====================================================
// 차징 몽타주 시작
// =====================================================

bool UBTT_DeathBeam::StartChargeMontage()
{
	UAnimInstance* Anim = AnimRef.Get();
	UAnimMontage* Montage = AttackMontage.Get();

	if (!Anim || !Montage)
	{
		return false;
	}

	const float MontageLength =
		Montage->GetPlayLength();

	if (MontageLength <= KINDA_SMALL_NUMBER)
	{
		return false;
	}

	// 몽타주가 끝나기 전 자세 유지 위치 계산
	MontageHoldPosition =
		MontageLength *
		FMath::Clamp(PoseHoldRatio, 0.1f, 0.9f);

	// 자세를 들어 올리는 시간 계산
	const float RaiseTime = FMath::Max(
		0.05f,
		FMath::Min(PoseRaiseDuration, AimDuration)
	);

	// 지정된 시간에 자세 고정 위치에 도달하도록
	// 몽타주 재생 속도를 조절한다.
	const float PlayRate =
		MontageHoldPosition / RaiseTime;

	const float PlayResult =
		Anim->Montage_Play(Montage, PlayRate);

	if (PlayResult <= 0.0f)
	{
		UE_LOG(
			LogTemp,
			Error,
			TEXT("[DeathBeam] Montage Play Failed")
		);

		return false;
	}

	UE_LOG(
		LogTemp,
		Warning,
		TEXT(
			"[DeathBeam] Charge Montage Started "
			"Hold=%.2f Rate=%.2f"
		),
		MontageHoldPosition,
		PlayRate
	);

	return true;
}

// =====================================================
// 차징 몽타주 진행 상태 확인
// =====================================================

bool UBTT_DeathBeam::UpdateChargeMontage()
{
	if (bPoseHeld)
	{
		return true;
	}

	UAnimInstance* Anim = AnimRef.Get();
	UAnimMontage* Montage = AttackMontage.Get();

	if (!Anim || !Montage)
	{
		return false;
	}

	if (!Anim->Montage_IsActive(Montage))
	{
		UE_LOG(
			LogTemp,
			Error,
			TEXT("[DeathBeam] Montage Became Inactive")
		);

		return false;
	}

	const float CurrentPosition =
		Anim->Montage_GetPosition(Montage);

	if (CurrentPosition < MontageHoldPosition)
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

	if (!Anim || !Montage ||
		!Anim->Montage_IsActive(Montage))
	{
		return false;
	}

	// 자세 고정 위치로 몽타주 이동
	Anim->Montage_SetPosition(
		Montage,
		MontageHoldPosition
	);

	// 손을 든 상태에서 멈춤
	Anim->Montage_Pause(Montage);

	bPoseHeld = true;

	UE_LOG(
		LogTemp,
		Warning,
		TEXT("[DeathBeam] Montage Pose Held")
	);

	return true;
}

// =====================================================
// 차징 중 천마가 플레이어를 향해 회전
// =====================================================

void UBTT_DeathBeam::UpdateAimRotation(
	float DeltaSeconds)
{
	ACharacter* Boss = BossRef.Get();
	AActor* Target = TargetRef.Get();

	if (!Boss || !Target)
	{
		return;
	}

	// 수평 방향만 사용해 캐릭터의 Yaw 회전 계산
	FVector HorizontalDirection =
		Target->GetActorLocation()
		- Boss->GetActorLocation();

	HorizontalDirection.Z = 0.0f;

	if (HorizontalDirection.IsNearlyZero())
	{
		return;
	}

	const FRotator DesiredRotation =
		HorizontalDirection.Rotation();

	const FRotator NewRotation =
		FMath::RInterpConstantTo(
			Boss->GetActorRotation(),
			DesiredRotation,
			DeltaSeconds,
			RotationSpeed
		);

	Boss->SetActorRotation(NewRotation);

	// AI 컨트롤러의 회전도 동기화
	if (AAIController* AI =
		Cast<AAIController>(Boss->GetController()))
	{
		AI->SetControlRotation(NewRotation);
	}
}

// =====================================================
// 플레이어 몸통 중심 계산
// =====================================================

FVector UBTT_DeathBeam::GetTargetAimLocation() const
{
	const AActor* Target = TargetRef.Get();

	if (!Target)
	{
		return FVector::ZeroVector;
	}

	FVector Result = Target->GetActorLocation();

	// Character라면 캡슐 중심 조준
	if (const ACharacter* Character =
		Cast<ACharacter>(Target))
	{
		if (const UCapsuleComponent* Capsule =
			Character->GetCapsuleComponent())
		{
			Result = Capsule->GetComponentLocation();
		}
	}
	else
	{
		// 일반 액터라면 Bounds 중심 조준
		FVector BoundsOrigin;
		FVector BoundsExtent;

		Target->GetActorBounds(
			true,
			BoundsOrigin,
			BoundsExtent
		);

		Result = BoundsOrigin;
	}

	// 조준 높이 보정
	Result.Z += TargetAimHeightOffset;

	return Result;
}

// =====================================================
// 손끝 레이저 시작 위치 계산
// =====================================================

FVector UBTT_DeathBeam::GetLaserStartLocation() const
{
	const ACharacter* Boss = BossRef.Get();

	if (!Boss)
	{
		return FVector::ZeroVector;
	}

	const USkeletalMeshComponent* Mesh = Boss->GetMesh();

	// BeamSocket의 월드 좌표 사용
	if (Mesh && Mesh->DoesSocketExist(MuzzleSocketName))
	{
		return Mesh->GetSocketLocation(MuzzleSocketName);
	}

	// 소켓이 없는 경우 예비 위치 사용
	return Boss->GetActorLocation() +
		FVector(
			0.0f,
			0.0f,
			FallbackMuzzleHeight
		);
}

// =====================================================
// 실제 데스빔 발사 시작
// =====================================================

bool UBTT_DeathBeam::BeginFiring()
{
	ACharacter* Boss = BossRef.Get();
	AActor* Target = TargetRef.Get();

	if (!Boss || !Target)
	{
		return false;
	}

	// 손을 든 자세 확정
	if (!bPoseHeld && !HoldChargePose())
	{
		UE_LOG(
			LogTemp,
			Error,
			TEXT("[DeathBeam] Pose Hold Failed")
		);

		return false;
	}

	// =========================================
	// 발사 직전 몸을 플레이어 방향으로 정렬
	// =========================================

	FVector HorizontalDirection =
		Target->GetActorLocation()
		- Boss->GetActorLocation();

	HorizontalDirection.Z = 0.0f;

	if (!HorizontalDirection.IsNearlyZero())
	{
		const FRotator FacingRotation =
			HorizontalDirection.Rotation();

		Boss->SetActorRotation(FacingRotation);

		if (AAIController* AI =
			Cast<AAIController>(Boss->GetController()))
		{
			AI->SetControlRotation(FacingRotation);
		}
	}

	// =========================================
	// 발사 순간 시작점과 조준 방향 확정
	// =========================================

	LockedStart = GetLaserStartLocation();
	LockedTargetPoint = GetTargetAimLocation();

	// 손끝에서 플레이어 몸통까지의 3D 방향
	LockedDirection =
		(LockedTargetPoint - LockedStart).GetSafeNormal();

	if (LockedDirection.IsNearlyZero())
	{
		UE_LOG(
			LogTemp,
			Error,
			TEXT("[DeathBeam] Aim Direction Invalid")
		);

		return false;
	}

	UE_LOG(
		LogTemp,
		Warning,
		TEXT("[DeathBeam] Locked Start: %s"),
		*LockedStart.ToString()
	);

	UE_LOG(
		LogTemp,
		Warning,
		TEXT("[DeathBeam] Locked Target: %s"),
		*LockedTargetPoint.ToString()
	);

	UE_LOG(
		LogTemp,
		Warning,
		TEXT("[DeathBeam] Locked Direction: %s"),
		*LockedDirection.ToString()
	);

	// =========================================
	// 신규: 데스빔 발사 중 시선 고정
	// =========================================

	if (AAIController* AI =
		Cast<AAIController>(Boss->GetController()))
	{
		if (UBlackboardComponent* BB =
			AI->GetBlackboardComponent())
		{
			// 거리 갱신 서비스가 플레이어를 향해
			// SetFocus를 다시 호출하지 않게 한다.
			BB->SetValueAsBool(
				TEXT("IsDeathBeamFiring"),
				true
			);
		}

		// 플레이어 대신 천마 정면의 고정된 월드 지점을
		// Gameplay Focus로 지정한다.
		//
		// 플레이어가 움직여도 이 지점은 움직이지 않으므로
		// 발사 도중 캐릭터의 Yaw가 바뀌지 않는다.
		const FVector FixedFocusPoint =
			Boss->GetActorLocation() +
			Boss->GetActorForwardVector() * 10000.0f;

		AI->SetFocalPoint(
			FixedFocusPoint,
			EAIFocusPriority::Gameplay
		);
	}

	// =========================================
	// 레이저 발사 상태 전환
	// =========================================

	bFiring = true;
	LaserElapsedTime = 0.0f;

	// 차징 조준선과 시작 이펙트 제거
	DestroyIndicator();
	StopStartEffect();

	// 고정된 방향으로 레이저 생성 및 판정
	FireLaser();

	UE_LOG(
		LogTemp,
		Warning,
		TEXT("[DeathBeam] Laser Fired")
	);

	return true;
}

// =====================================================
// 조준선 생성
// =====================================================

bool UBTT_DeathBeam::SpawnIndicator()
{
	ACharacter* Boss = BossRef.Get();

	if (!Boss || !IndicatorClass)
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

	AActor* Indicator = World->SpawnActor<AActor>(
		IndicatorClass.Get(),
		Boss->GetActorLocation(),
		Boss->GetActorRotation(),
		Params
	);

	IndicatorRef = Indicator;

	return Indicator != nullptr;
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
// 차징 Niagara 생성
// =====================================================

void UBTT_DeathBeam::SpawnStartEffect()
{
	ACharacter* Boss = BossRef.Get();

	if (!Boss || !StartEffect)
	{
		return;
	}

	USkeletalMeshComponent* Mesh = Boss->GetMesh();

	// BeamSocket이 존재하면 손끝에 이펙트 부착
	if (Mesh && Mesh->DoesSocketExist(MuzzleSocketName))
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

	UE_LOG(
		LogTemp,
		Warning,
		TEXT(
			"[DeathBeam] Socket '%s' Not Found "
			"- Using Fallback Location"
		),
		*MuzzleSocketName.ToString()
	);

	// 소켓이 없으면 예비 위치에 생성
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

// =====================================================
// 차징 Niagara 제거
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
// 레이저 실제 충돌 및 Niagara
// =====================================================

void UBTT_DeathBeam::FireLaser()
{
	ACharacter* Boss = BossRef.Get();

	if (!Boss)
	{
		return;
	}

	UWorld* World = Boss->GetWorld();

	if (!World)
	{
		return;
	}

	// =========================================
	// 발사 시점의 고정된 좌표 사용
	// =========================================

	// 발사 중에는 시작점과 방향을 재계산하지 않음
	const FVector Start = LockedStart;
	const FVector Direction = LockedDirection;

	if (Direction.IsNearlyZero())
	{
		UE_LOG(
			LogTemp,
			Error,
			TEXT("[DeathBeam] FireLaser: Invalid Direction")
		);

		return;
	}

	const FVector MaxEnd =
		Start + Direction * LaserRange;

	FVector FinalEnd = MaxEnd;

	bool bHitObstacle = false;
	bool bHitPlayer = false;

	// =========================================
	// 레이저 충돌 검사
	// =========================================

	FCollisionQueryParams QueryParams(
		SCENE_QUERY_STAT(DeathBeamTrace),
		false
	);

	// 천마 자신은 충돌에서 제외
	QueryParams.AddIgnoredActor(Boss);

	// 조준선 액터도 충돌 제외
	if (AActor* Indicator = IndicatorRef.Get())
	{
		QueryParams.AddIgnoredActor(Indicator);
	}

	// 여러 플레이어를 관통할 수 있도록 반복 검사
	constexpr int32 MaxTraceIterations = 64;

	for (int32 Index = 0;
		Index < MaxTraceIterations;
		++Index)
	{
		FHitResult Hit;

		const bool bHit =
			World->LineTraceSingleByChannel(
				Hit,
				Start,
				MaxEnd,
				ECC_Visibility,
				QueryParams
			);

		// 충돌 대상이 없다면 최대 사거리까지 진행
		if (!bHit)
		{
			break;
		}

		AActor* HitActor = Hit.GetActor();

		if (!HitActor)
		{
			FinalEnd = Hit.ImpactPoint;
			bHitObstacle = true;
			break;
		}

		APawn* HitPawn = Cast<APawn>(HitActor);

		// =====================================
		// 플레이어 적중
		// =====================================

		if (HitPawn && HitPawn->IsPlayerControlled())
		{
			bHitPlayer = true;

			const float ActualDamage =
				UGameplayStatics::ApplyDamage(
					HitPawn,
					LaserDamage,
					Boss->GetController(),
					Boss,
					UDamageType::StaticClass()
				);

			UE_LOG(
				LogTemp,
				Warning,
				TEXT(
					"[DeathBeam] Player Hit: %s "
					"RequestedDamage=%.1f "
					"AppliedDamage=%.1f"
				),
				*HitPawn->GetName(),
				LaserDamage,
				ActualDamage
			);

			// 플레이어를 관통하도록 다음 검사에서 제외
			QueryParams.AddIgnoredActor(HitPawn);

			continue;
		}

		// =====================================
		// 지형 또는 일반 장애물 적중
		// =====================================

		FinalEnd = Hit.ImpactPoint;
		bHitObstacle = true;

		UE_LOG(
			LogTemp,
			Warning,
			TEXT("[DeathBeam] Obstacle Hit: %s"),
			*HitActor->GetName()
		);

		break;
	}

	// =========================================
	// 레이저 Niagara 생성
	// =========================================

	if (LaserEffect)
	{
		UNiagaraComponent* Laser =
			UNiagaraFunctionLibrary::SpawnSystemAtLocation(
				World,
				LaserEffect.Get(),
				Start,
				Direction.Rotation(),
				FVector(1.0f),
				false, // 자동 제거 비활성화
				false, // 자동 활성화 비활성화
				ENCPoolMethod::None,
				false
			);

		if (Laser)
		{
			// Niagara의 사용자 Position 파라미터
			// 시작점과 끝점에 월드 좌표 전달
			Laser->SetVariablePosition(
				TEXT("User.BeamStart"),
				Start
			);

			Laser->SetVariablePosition(
				TEXT("User.BeamEnd"),
				FinalEnd
			);

			// 파라미터 설정 후 이펙트 시작
			Laser->Activate(true);

			LaserEffectRef = Laser;
		}
		else
		{
			UE_LOG(
				LogTemp,
				Error,
				TEXT("[DeathBeam] Niagara Spawn Failed")
			);
		}
	}
	else
	{
		UE_LOG(
			LogTemp,
			Warning,
			TEXT("[DeathBeam] LaserEffect is None")
		);
	}

	// =========================================
	// 벽 충돌 이펙트
	// =========================================

	if (bHitObstacle && ImpactEffect)
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(
			World,
			ImpactEffect.Get(),
			FinalEnd,
			(-Direction).Rotation(),
			FVector(1.0f),
			true,
			true,
			ENCPoolMethod::None,
			false
		);
	}

	// =========================================
	// 디버그 표시
	// =========================================

	if (bShowDebugLaser)
	{
		// 레이저 판정 경로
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

		// 레이저 시작점
		DrawDebugSphere(
			World,
			Start,
			12.0f,
			12,
			FColor::Blue,
			false,
			LaserDuration
		);

		// 플레이어 몸통 조준점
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

	UE_LOG(
		LogTemp,
		Warning,
		TEXT("[DeathBeam] Start=%s End=%s"),
		*Start.ToString(),
		*FinalEnd.ToString()
	);

	UE_LOG(
		LogTemp,
		Warning,
		TEXT(
			"[DeathBeam] HitPlayer=%s HitObstacle=%s "
			"LaserDamage=%.1f"
		),
		bHitPlayer ? TEXT("True") : TEXT("False"),
		bHitObstacle ? TEXT("True") : TEXT("False"),
		LaserDamage
	);
}

// =====================================================
// 레이저 Niagara 제거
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
// BT Task 중단
// =====================================================

EBTNodeResult::Type UBTT_DeathBeam::AbortTask(
	UBehaviorTreeComponent& OwnerComp,
	uint8* NodeMemory)
{
	UE_LOG(
		LogTemp,
		Warning,
		TEXT("[DeathBeam] Task Aborted")
	);

	// 발사 중이든 차징 중이든
	// 여기에서 시선 및 공격 리소스를 정리
	Cleanup();

	return EBTNodeResult::Aborted;
}

// =====================================================
// 모든 공격 상태 정리
// =====================================================

void UBTT_DeathBeam::Cleanup()
{
	// =========================================
	// 신규: 데스빔 발사 중 시선 고정 해제
	// =========================================

	// BossRef를 초기화하기 전에 AI와 BB를 갱신
	if (ACharacter* Boss = BossRef.Get())
	{
		if (AAIController* AI =
			Cast<AAIController>(Boss->GetController()))
		{
			if (UBlackboardComponent* BB =
				AI->GetBlackboardComponent())
			{
				// 일반 서비스가 다시 SetFocus할 수 있도록
				// 발사 상태를 false로 되돌린다.
				BB->SetValueAsBool(
					TEXT("IsDeathBeamFiring"),
					false
				);
			}

			// 고정된 월드 지점 Focus 해제
			// 다음 서비스 Tick부터 TargetActor 추적 재개
			AI->ClearFocus(
				EAIFocusPriority::Gameplay
			);
		}
	}

	// =========================================
	// 공격 상태 초기화
	// =========================================

	bActive = false;
	bFiring = false;
	bPoseHeld = false;

	AimElapsedTime = 0.0f;
	LaserElapsedTime = 0.0f;
	MontageHoldPosition = 0.0f;

	// =========================================
	// 이펙트와 조준선 제거
	// =========================================

	DestroyIndicator();
	StopStartEffect();
	StopLaserEffect();

	// =========================================
	// 몽타주 정리
	// =========================================

	UAnimInstance* Anim = AnimRef.Get();
	UAnimMontage* Montage = AttackMontage.Get();

	if (Anim && Montage &&
		Anim->Montage_IsActive(Montage))
	{
		Anim->Montage_Stop(
			0.2f,
			Montage
		);
	}

	// =========================================
	// 객체 참조 제거
	// =========================================

	BossRef.Reset();
	TargetRef.Reset();
	AnimRef.Reset();

	IndicatorRef.Reset();
	StartEffectRef.Reset();
	LaserEffectRef.Reset();

	// =========================================
	// 레이저 좌표 초기화
	// =========================================

	LockedStart = FVector::ZeroVector;
	LockedTargetPoint = FVector::ZeroVector;
	LockedDirection = FVector::ZeroVector;
}
