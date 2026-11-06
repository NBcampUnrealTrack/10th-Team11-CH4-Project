
#include "BTT_DeathBeam.h"

#include "AIController.h"
#include "BehaviorTree/BehaviorTreeComponent.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Character.h"
#include "GameFramework/DamageType.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "DrawDebugHelpers.h"
#include "NiagaraSystem.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"

UBTT_DeathBeam::UBTT_DeathBeam()
{
	NodeName = TEXT("DeathBeam");
	bCreateNodeInstance = true;
	bNotifyTick = true;
}

// 공격 시작
EBTNodeResult::Type UBTT_DeathBeam::ExecuteTask(
	UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	Cleanup();

	AAIController* AI = OwnerComp.GetAIOwner();
	UBlackboardComponent* BB = OwnerComp.GetBlackboardComponent();
	if (!IsValid(AI) || !IsValid(BB))
		return EBTNodeResult::Failed;

	ACharacter* Boss = Cast<ACharacter>(AI->GetPawn());
	AActor* Target = Cast<AActor>(
		BB->GetValueAsObject(TEXT("TargetActor")));

	if (!IsValid(Boss) || !IsValid(Target) || !IsValid(AttackMontage.Get()))
		return EBTNodeResult::Failed;

	USkeletalMeshComponent* Mesh = Boss->GetMesh();
	UAnimInstance* Anim = IsValid(Mesh) ? Mesh->GetAnimInstance() : nullptr;
	if (!IsValid(Anim))
		return EBTNodeResult::Failed;

	BossRef = Boss;
	TargetRef = Target;
	AnimRef = Anim;

	AimElapsedTime = 0.0f;
	LaserElapsedTime = 0.0f;
	bActive = true;
	bFiring = false;
	bPoseHeld = false;

	LockedStart = FVector::ZeroVector;
	LockedTargetPoint = FVector::ZeroVector;
	LockedDirection = FVector::ZeroVector;

	AI->StopMovement();

	if (!StartChargeMontage() || !SpawnIndicator())
	{
		Cleanup();
		return EBTNodeResult::Failed;
	}

	SpawnStartEffect();
	UE_LOG(LogTemp, Warning, TEXT("[DeathBeam] Aiming Started"));
	return EBTNodeResult::InProgress;
}

// 차징 → 발사 → 종료
void UBTT_DeathBeam::TickTask(
	UBehaviorTreeComponent& OwnerComp,
	uint8* NodeMemory, float DeltaSeconds)
{
	if (!bActive)
		return;

	if (!BossRef.IsValid() ||
		(!bFiring && (!TargetRef.IsValid() || !UpdateChargeMontage())))
	{
		Cleanup();
		FinishLatentTask(OwnerComp, EBTNodeResult::Failed);
		return;
	}

	if (!bFiring)
	{
		UpdateAimRotation(DeltaSeconds);
		AimElapsedTime += DeltaSeconds;

		if (AimElapsedTime >= AimDuration && !BeginFiring())
		{
			Cleanup();
			FinishLatentTask(OwnerComp, EBTNodeResult::Failed);
		}
		return;
	}

	LaserElapsedTime += DeltaSeconds;
	if (LaserElapsedTime >= LaserDuration)
	{
		Cleanup();
		FinishLatentTask(OwnerComp, EBTNodeResult::Succeeded);
	}
}

// 차징 애니메이션
bool UBTT_DeathBeam::StartChargeMontage()
{
	UAnimInstance* Anim = AnimRef.Get();
	UAnimMontage* Montage = AttackMontage.Get();
	if (!IsValid(Anim) || !IsValid(Montage))
		return false;

	const float Length = Montage->GetPlayLength();
	if (Length <= KINDA_SMALL_NUMBER)
		return false;

	MontageHoldPosition = Length * FMath::Clamp(PoseHoldRatio, 0.1f, 0.9f);
	const float RaiseTime = FMath::Max(
		0.05f, FMath::Min(PoseRaiseDuration, AimDuration));

	return Anim->Montage_Play(
		Montage, MontageHoldPosition / RaiseTime) > 0.0f;
}

bool UBTT_DeathBeam::UpdateChargeMontage()
{
	if (bPoseHeld)
		return true;

	UAnimInstance* Anim = AnimRef.Get();
	UAnimMontage* Montage = AttackMontage.Get();

	if (!IsValid(Anim) || !IsValid(Montage) ||
		!Anim->Montage_IsActive(Montage))
		return false;

	return Anim->Montage_GetPosition(Montage) < MontageHoldPosition
		? true : HoldChargePose();
}

bool UBTT_DeathBeam::HoldChargePose()
{
	if (bPoseHeld)
		return true;

	UAnimInstance* Anim = AnimRef.Get();
	UAnimMontage* Montage = AttackMontage.Get();

	if (!IsValid(Anim) || !IsValid(Montage) ||
		!Anim->Montage_IsActive(Montage))
		return false;

	Anim->Montage_SetPosition(Montage, MontageHoldPosition);
	Anim->Montage_Pause(Montage);
	bPoseHeld = true;
	return true;
}

// 차징 중 플레이어 추적
void UBTT_DeathBeam::UpdateAimRotation(float DeltaSeconds)
{
	ACharacter* Boss = BossRef.Get();
	AActor* Target = TargetRef.Get();
	if (!IsValid(Boss) || !IsValid(Target))
		return;

	FVector Direction = Target->GetActorLocation() - Boss->GetActorLocation();
	Direction.Z = 0.0f;

	if (Direction.IsNearlyZero())
		return;

	const FRotator Rotation = FMath::RInterpConstantTo(
		Boss->GetActorRotation(),
		Direction.Rotation(),
		DeltaSeconds,
		RotationSpeed);

	Boss->SetActorRotation(Rotation);

	if (AAIController* AI = Cast<AAIController>(Boss->GetController()))
		AI->SetControlRotation(Rotation);
}

// 플레이어 몸통 중심
FVector UBTT_DeathBeam::GetTargetAimLocation() const
{
	AActor* Target = TargetRef.Get();
	if (!IsValid(Target))
		return FVector::ZeroVector;

	FVector Location = Target->GetActorLocation();

	if (ACharacter* Character = Cast<ACharacter>(Target))
	{
		if (UCapsuleComponent* Capsule = Character->GetCapsuleComponent())
			Location = Capsule->GetComponentLocation();
	}
	else
	{
		FVector Extent;
		Target->GetActorBounds(true, Location, Extent);
	}

	Location.Z += TargetAimHeightOffset;
	return Location;
}

// 손끝 소켓 위치
FVector UBTT_DeathBeam::GetLaserStartLocation() const
{
	ACharacter* Boss = BossRef.Get();
	if (!IsValid(Boss))
		return FVector::ZeroVector;

	USkeletalMeshComponent* Mesh = Boss->GetMesh();
	if (IsValid(Mesh) && Mesh->DoesSocketExist(MuzzleSocketName))
		return Mesh->GetSocketLocation(MuzzleSocketName);

	return Boss->GetActorLocation() +
		FVector(0.0f, 0.0f, FallbackMuzzleHeight);
}

// 발사 순간 방향과 시선 고정
bool UBTT_DeathBeam::BeginFiring()
{
	ACharacter* Boss = BossRef.Get();
	AActor* Target = TargetRef.Get();
	if (!IsValid(Boss) || !IsValid(Target))
		return false;

	if (!bPoseHeld && !HoldChargePose())
		return false;

	FVector Direction = Target->GetActorLocation() - Boss->GetActorLocation();
	Direction.Z = 0.0f;

	AAIController* AI = Cast<AAIController>(Boss->GetController());

	if (!Direction.IsNearlyZero())
	{
		const FRotator Facing = Direction.Rotation();
		Boss->SetActorRotation(Facing);

		if (IsValid(AI))
			AI->SetControlRotation(Facing);
	}

	LockedStart = GetLaserStartLocation();
	LockedTargetPoint = GetTargetAimLocation();
	LockedDirection = (LockedTargetPoint - LockedStart).GetSafeNormal();

	if (LockedDirection.IsNearlyZero())
		return false;

	if (IsValid(AI))
	{
		if (UBlackboardComponent* BB = AI->GetBlackboardComponent())
			BB->SetValueAsBool(TEXT("IsDeathBeamFiring"), true);

		const FVector FixedPoint = Boss->GetActorLocation() +
			Boss->GetActorForwardVector() * 10000.0f;

		AI->SetFocalPoint(FixedPoint, EAIFocusPriority::Gameplay);
	}

	bFiring = true;
	LaserElapsedTime = 0.0f;

	DestroyIndicator();
	StopStartEffect();
	FireLaser();

	UE_LOG(LogTemp, Warning, TEXT("[DeathBeam] Laser Fired"));
	return true;
}

// 조준선
bool UBTT_DeathBeam::SpawnIndicator()
{
	ACharacter* Boss = BossRef.Get();
	if (!IsValid(Boss) || !IndicatorClass)
		return false;

	UWorld* World = Boss->GetWorld();
	if (!World)
		return false;

	FActorSpawnParameters Params;
	Params.Owner = Boss;
	Params.SpawnCollisionHandlingOverride =
		ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	IndicatorRef = World->SpawnActor<AActor>(
		IndicatorClass.Get(),
		Boss->GetActorLocation(),
		Boss->GetActorRotation(),
		Params);

	return IndicatorRef.IsValid();
}

void UBTT_DeathBeam::DestroyIndicator()
{
	if (AActor* Indicator = IndicatorRef.Get())
		Indicator->Destroy();

	IndicatorRef.Reset();
}

// 차징 Niagara
void UBTT_DeathBeam::SpawnStartEffect()
{
	ACharacter* Boss = BossRef.Get();
	if (!IsValid(Boss) || !StartEffect)
		return;

	USkeletalMeshComponent* Mesh = Boss->GetMesh();

	if (IsValid(Mesh) && Mesh->DoesSocketExist(MuzzleSocketName))
	{
		StartEffectRef = UNiagaraFunctionLibrary::SpawnSystemAttached(
			StartEffect.Get(), Mesh, MuzzleSocketName,
			FVector::ZeroVector, FRotator::ZeroRotator,
			EAttachLocation::SnapToTarget,
			false, true, ENCPoolMethod::None, false);
	}
	else
	{
		StartEffectRef = UNiagaraFunctionLibrary::SpawnSystemAtLocation(
			Boss->GetWorld(), StartEffect.Get(),
			GetLaserStartLocation(), Boss->GetActorRotation(),
			FVector(1.0f),
			false, true, ENCPoolMethod::None, false);
	}
}

void UBTT_DeathBeam::StopStartEffect()
{
	if (UNiagaraComponent* Effect = StartEffectRef.Get())
	{
		Effect->Deactivate();
		Effect->DestroyComponent();
	}
	StartEffectRef.Reset();
}

// 레이저 충돌 판정 및 이펙트
void UBTT_DeathBeam::FireLaser()
{
	ACharacter* Boss = BossRef.Get();
	if (!IsValid(Boss) || LockedDirection.IsNearlyZero())
		return;

	UWorld* World = Boss->GetWorld();
	if (!World)
		return;

	const FVector Start = LockedStart;
	const FVector Direction = LockedDirection;
	const FVector MaxEnd = Start + Direction * LaserRange;
	FVector FinalEnd = MaxEnd;

	bool bHitObstacle = false;

	FCollisionQueryParams Params(
		SCENE_QUERY_STAT(DeathBeamTrace), false);
	Params.AddIgnoredActor(Boss);

	if (AActor* Indicator = IndicatorRef.Get())
		Params.AddIgnoredActor(Indicator);

	// 플레이어는 피해를 받고 관통, 장애물에서는 정지
	for (int32 Index = 0; Index < 64; ++Index)
	{
		FHitResult Hit;

		if (!World->LineTraceSingleByChannel(
			Hit, Start, MaxEnd, ECC_Visibility, Params))
			break;

		AActor* HitActor = Hit.GetActor();
		if (!IsValid(HitActor))
		{
			FinalEnd = Hit.ImpactPoint;
			bHitObstacle = true;
			break;
		}

		APawn* HitPawn = Cast<APawn>(HitActor);
		if (IsValid(HitPawn) && HitPawn->IsPlayerControlled())
		{
			UGameplayStatics::ApplyDamage(
				HitPawn, LaserDamage,
				Boss->GetController(), Boss,
				UDamageType::StaticClass());

			Params.AddIgnoredActor(HitPawn);
			continue;
		}

		FinalEnd = Hit.ImpactPoint;
		bHitObstacle = true;
		break;
	}

	// Niagara에 발사 시작점과 끝점 전달
	if (LaserEffect)
	{
		UNiagaraComponent* Laser =
			UNiagaraFunctionLibrary::SpawnSystemAtLocation(
				World, LaserEffect.Get(), Start,
				Direction.Rotation(), FVector(1.0f),
				false, false, ENCPoolMethod::None, false);

		if (IsValid(Laser))
		{
			Laser->SetVariablePosition(TEXT("User.BeamStart"), Start);
			Laser->SetVariablePosition(TEXT("User.BeamEnd"), FinalEnd);
			Laser->Activate(true);
			LaserEffectRef = Laser;
		}
	}

	// 장애물 충돌 이펙트
	if (bHitObstacle && ImpactEffect)
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(
			World, ImpactEffect.Get(), FinalEnd,
			(-Direction).Rotation(), FVector(1.0f),
			true, true, ENCPoolMethod::None, false);
	}

	if (bShowDebugLaser)
	{
		DrawDebugLine(
			World, Start, FinalEnd, FColor::Red,
			false, LaserDuration, 0, 8.0f);

		DrawDebugSphere(
			World, Start, 12.0f, 12, FColor::Blue,
			false, LaserDuration);

		DrawDebugSphere(
			World, LockedTargetPoint, 14.0f, 12, FColor::Green,
			false, LaserDuration);
	}
}

void UBTT_DeathBeam::StopLaserEffect()
{
	if (UNiagaraComponent* Effect = LaserEffectRef.Get())
	{
		Effect->Deactivate();
		Effect->DestroyComponent();
	}
	LaserEffectRef.Reset();
}

// 강제 중단
EBTNodeResult::Type UBTT_DeathBeam::AbortTask(
	UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	Cleanup();
	return EBTNodeResult::Aborted;
}

// 모든 공격 상태 정리 및 시선 추적 복구
void UBTT_DeathBeam::Cleanup()
{
	if (ACharacter* Boss = BossRef.Get())
	{
		if (AAIController* AI =
			Cast<AAIController>(Boss->GetController()))
		{
			if (UBlackboardComponent* BB = AI->GetBlackboardComponent())
				BB->SetValueAsBool(TEXT("IsDeathBeamFiring"), false);

			AI->ClearFocus(EAIFocusPriority::Gameplay);
		}
	}

	StopStartEffect();
	StopLaserEffect();
	DestroyIndicator();

	UAnimInstance* Anim = AnimRef.Get();
	UAnimMontage* Montage = AttackMontage.Get();

	if (IsValid(Anim) && IsValid(Montage) &&
		Anim->Montage_IsActive(Montage))
		Anim->Montage_Stop(0.2f, Montage);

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
