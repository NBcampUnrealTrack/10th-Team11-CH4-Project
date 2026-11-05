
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

	// 보스마다 독립적인 실행 상태를 갖도록 설정
	bCreateNodeInstance = true;

	// 차징 및 발사 유지 시간을 Tick으로 관리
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

	// 이전 실행에서 남아 있는 컴포넌트 정리
	Cleanup();

	AAIController* AI = OwnerComp.GetAIOwner();
	UBlackboardComponent* BB =
		OwnerComp.GetBlackboardComponent();

	if (!AI || !BB)
	{
		UE_LOG(
			LogTemp,
			Error,
			TEXT("[DeathBeam] AI or Blackboard Missing")
		);

		return EBTNodeResult::Failed;
	}

	ACharacter* Boss = Cast<ACharacter>(AI->GetPawn());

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

	if (!Mesh)
	{
		UE_LOG(
			LogTemp,
			Error,
			TEXT("[DeathBeam] Boss Mesh Missing")
		);

		return EBTNodeResult::Failed;
	}

	UAnimInstance* Anim = Mesh->GetAnimInstance();

	if (!Anim)
	{
		UE_LOG(
			LogTemp,
			Error,
			TEXT("[DeathBeam] AnimInstance Missing")
		);

		return EBTNodeResult::Failed;
	}

	// 실행 중 사용되는 참조 저장
	BossRef = Boss;
	TargetRef = Target;
	AnimRef = Anim;

	// 실행 상태 초기화
	AimElapsedTime = 0.0f;
	LaserElapsedTime = 0.0f;
	MontageHoldPosition = 0.0f;

	bActive = true;
	bFiring = false;
	bPoseHeld = false;

	LockedStart = FVector::ZeroVector;
	LockedTargetPoint = FVector::ZeroVector;
	LockedDirection = FVector::ZeroVector;

	// 공격 중 이동 정지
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

	// 손끝 차징 파티클 생성
	SpawnStartEffect();

	UE_LOG(
		LogTemp,
		Warning,
		TEXT("[DeathBeam] Aiming Started")
	);

	return EBTNodeResult::InProgress;
}

// =====================================================
// 매 프레임 공격 단계 갱신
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

	// 천마가 제거되었다면 공격 실패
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
	// 차징 단계
	// =========================================

	if (!bFiring)
	{
		// 플레이어 참조 확인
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

		// 손을 든 자세 유지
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

		// 발사 전까지 목표를 향해 회전
		UpdateAimRotation(DeltaSeconds);

		AimElapsedTime += DeltaSeconds;

		if (AimElapsedTime < AimDuration)
		{
			return;
		}

		// 차징 완료 후 발사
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
	// 발사 유지 단계
	// =========================================

	LaserElapsedTime += DeltaSeconds;

	if (LaserElapsedTime < LaserDuration)
	{
		return;
	}

	UE_LOG(
		LogTemp,
		Warning,
		TEXT("[DeathBeam] Attack Finished")
	);

	Cleanup();

	FinishLatentTask(
		OwnerComp,
		EBTNodeResult::Succeeded
	);
}

// =====================================================
// 차징 애니메이션 시작
// =====================================================

bool UBTT_DeathBeam::StartChargeMontage()
{
	UAnimInstance* Anim = AnimRef.Get();
	UAnimMontage* Montage = AttackMontage.Get();

	if (!Anim || !Montage)
	{
		return false;
	}

	const float MontageLength = Montage->GetPlayLength();

	if (MontageLength <= KINDA_SMALL_NUMBER)
	{
		return false;
	}

	// 몽타주가 끝나기 전 유지할 자세의 위치 계산
	MontageHoldPosition =
		MontageLength *
		FMath::Clamp(PoseHoldRatio, 0.1f, 0.9f);

	// 애니메이션이 AimDuration보다 오래 걸리지 않게 제한
	const float RaiseTime = FMath::Max(
		0.05f,
		FMath::Min(PoseRaiseDuration, AimDuration)
	);

	// 해당 위치까지 RaiseTime초 동안 진행되게 조절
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
// 차징 애니메이션 위치 확인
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

	// 애니메이션이 외부에서 중단된 상황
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

	if (!Anim || !Montage ||
		!Anim->Montage_IsActive(Montage))
	{
		return false;
	}

	// 손을 든 자세의 정확한 위치로 보정
	Anim->Montage_SetPosition(
		Montage,
		MontageHoldPosition
	);

	// 애니메이션 일시정지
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
// 천마가 플레이어를 향해 회전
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

	// 몸의 회전은 Yaw 중심으로만 수행
	// 레이저의 실제 발사는 3D 방향으로 따로 계산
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

	if (AAIController* AI =
		Cast<AAIController>(Boss->GetController()))
	{
		AI->SetControlRotation(NewRotation);
	}
}

// =====================================================
// PC 몸통 중심 위치 계산
// =====================================================

FVector UBTT_DeathBeam::GetTargetAimLocation() const
{
	const AActor* Target = TargetRef.Get();

	if (!Target)
	{
		return FVector::ZeroVector;
	}

	FVector Result = Target->GetActorLocation();

	// 플레이어가 Character인 경우 캡슐 중심 사용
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
		// Character가 아닌 경우 액터의 Bounds 중심
		FVector BoundsOrigin;
		FVector BoundsExtent;

		Target->GetActorBounds(
			true,
			BoundsOrigin,
			BoundsExtent
		);

		Result = BoundsOrigin;
	}

	// 몸통 높이 미세 조정
	Result.Z += TargetAimHeightOffset;

	return Result;
}

// =====================================================
// 천마 손끝 좌표 계산
// =====================================================

FVector UBTT_DeathBeam::GetLaserStartLocation() const
{
	const ACharacter* Boss = BossRef.Get();

	if (!Boss)
	{
		return FVector::ZeroVector;
	}

	const USkeletalMeshComponent* Mesh = Boss->GetMesh();

	// 실제 BeamSocket 월드 좌표 사용
	if (Mesh && Mesh->DoesSocketExist(MuzzleSocketName))
	{
		return Mesh->GetSocketLocation(MuzzleSocketName);
	}

	// 소켓을 못 찾았을 때만 예비 위치 사용
	return Boss->GetActorLocation() +
		FVector(
			0.0f,
			0.0f,
			FallbackMuzzleHeight
		);
}

// =====================================================
// 발사 단계 진입
// =====================================================

bool UBTT_DeathBeam::BeginFiring()
{
	ACharacter* Boss = BossRef.Get();
	AActor* Target = TargetRef.Get();

	if (!Boss || !Target)
	{
		return false;
	}

	// 손을 든 자세를 확실히 유지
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
	// 천마의 몸을 PC 방향으로 정렬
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
	// 발사 순간 좌표를 한 번만 계산
	// =========================================

	LockedStart = GetLaserStartLocation();

	LockedTargetPoint = GetTargetAimLocation();

	// 손끝 → 플레이어 몸통의 3D 방향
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

	// 발사 상태 전환
	bFiring = true;
	LaserElapsedTime = 0.0f;

	DestroyIndicator();
	StopStartEffect();

	// 동일한 고정 좌표로 이펙트와 판정 실행
	FireLaser();

	UE_LOG(
		LogTemp,
		Warning,
		TEXT("[DeathBeam] Laser Fired")
	);

	return true;
}

// =====================================================
// 빨간 조준선 생성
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
// 손끝 차징 Niagara 생성
// =====================================================

void UBTT_DeathBeam::SpawnStartEffect()
{
	ACharacter* Boss = BossRef.Get();

	if (!Boss || !StartEffect)
	{
		return;
	}

	USkeletalMeshComponent* Mesh = Boss->GetMesh();

	// BeamSocket이 있는 경우 손에 부착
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

	// 소켓이 없으면 임시 위치에 차징 효과 생성
	UE_LOG(
		LogTemp,
		Warning,
		TEXT(
			"[DeathBeam] Socket '%s' Not Found "
			"- Using Fallback Location"
		),
		*MuzzleSocketName.ToString()
	);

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
// 레이저 발사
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

	// ★ 발사 중 시작점과 방향을 다시 계산하지 않음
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
	// Visibility 채널 충돌 검사
	// =========================================

	FCollisionQueryParams QueryParams(
		SCENE_QUERY_STAT(DeathBeamTrace),
		false
	);

	// 천마 자신은 충돌 제외
	QueryParams.AddIgnoredActor(Boss);

	// 조준선 BP도 충돌 제외
	if (AActor* Indicator = IndicatorRef.Get())
	{
		QueryParams.AddIgnoredActor(Indicator);
	}

	// 한 번 적중한 플레이어는 다음 검사에서 제외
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

		// 더 이상 충돌하는 것이 없다면 최대 거리 사용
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

		// 플레이어라면 피해를 입히고 관통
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

		// 플레이어 이외의 Blocking Hit에서는 중단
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
	// Niagara 생성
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
				false, // AutoDestroy OFF
				false, // AutoActivate OFF
				ENCPoolMethod::None,
				false
			);

		if (Laser)
		{
			// 이 값들은 월드 좌표이다.
			// Niagara의 Position 사용자 파라미터와 연결해야 한다.
			Laser->SetVariablePosition(
				TEXT("User.BeamStart"),
				Start
			);

			Laser->SetVariablePosition(
				TEXT("User.BeamEnd"),
				FinalEnd
			);

			// 파라미터를 넣은 뒤 시작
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
	// 디버그
	// =========================================

	if (bShowDebugLaser)
	{
		// 실제 판정 경로: 빨간색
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

		// 발사점: 파란색
		DrawDebugSphere(
			World,
			Start,
			12.0f,
			12,
			FColor::Blue,
			false,
			LaserDuration
		);

		// 몸통 목표점: 초록색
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
// 레이저 제거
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
// Task 강제 중단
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

	Cleanup();

	return EBTNodeResult::Aborted;
}

// =====================================================
// 모든 상태 정리
// =====================================================

void UBTT_DeathBeam::Cleanup()
{
	// 공격 상태 종료
	bActive = false;
	bFiring = false;
	bPoseHeld = false;

	AimElapsedTime = 0.0f;
	LaserElapsedTime = 0.0f;
	MontageHoldPosition = 0.0f;

	// 파티클과 조준선 제거
	DestroyIndicator();
	StopStartEffect();
	StopLaserEffect();

	// 일시정지된 공격 몽타주 중지
	UAnimInstance* Anim = AnimRef.Get();
	UAnimMontage* Montage = AttackMontage.Get();

	if (Anim && Montage &&
		Anim->Montage_IsActive(Montage))
	{
		Anim->Montage_Stop(0.2f, Montage);
	}

	// 객체 참조 해제
	BossRef.Reset();
	TargetRef.Reset();
	AnimRef.Reset();

	IndicatorRef.Reset();
	StartEffectRef.Reset();
	LaserEffectRef.Reset();

	// 발사 순간 좌표 초기화
	LockedStart = FVector::ZeroVector;
	LockedTargetPoint = FVector::ZeroVector;
	LockedDirection = FVector::ZeroVector;
}
