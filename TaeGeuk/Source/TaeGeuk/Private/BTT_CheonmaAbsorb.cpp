#include "BTT_CheonmaAbsorb.h"

#include "AIController.h"
#include "BehaviorTree/BehaviorTreeComponent.h"
#include "BehaviorTree/BlackboardComponent.h"

#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/DamageType.h"
#include "Components/SkeletalMeshComponent.h"

#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"

#include "Kismet/GameplayStatics.h"

#include "NiagaraSystem.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"

UBTT_CheonmaAbsorb::UBTT_CheonmaAbsorb()
{
	NodeName = TEXT("Cheonma Absorb");
	bCreateNodeInstance = true;
	bNotifyTick = true;
}

// 흡기공 시작
EBTNodeResult::Type UBTT_CheonmaAbsorb::ExecuteTask(
	UBehaviorTreeComponent& OwnerComp,
	uint8* NodeMemory)
{
	Cleanup();

	AAIController* AI = OwnerComp.GetAIOwner();
	UBlackboardComponent* BB = OwnerComp.GetBlackboardComponent();

	if (!IsValid(AI) || !IsValid(BB))
		return EBTNodeResult::Failed;

	ACharacter* Boss = Cast<ACharacter>(AI->GetPawn());
	ACharacter* Target = Cast<ACharacter>(
		BB->GetValueAsObject(TEXT("TargetActor")));

	if (!IsValid(Boss) || !IsValid(Target))
		return EBTNodeResult::Failed;

	if (!Target->IsPlayerControlled())
		return EBTNodeResult::Failed;

	BossRef = Boss;
	TargetRef = Target;

	// 거리와 쿨타임은 BT 데코레이터가 판단
	AI->StopMovement();

	State = EAbsorbState::Targeting;
	ElapsedTime = 0.0f;

	// 타게팅 애니메이션
	if (AbsorbMontage)
	{
		USkeletalMeshComponent* Mesh = Boss->GetMesh();

		if (IsValid(Mesh))
		{
			UAnimInstance* Anim = Mesh->GetAnimInstance();

			if (IsValid(Anim))
			{
				AnimRef = Anim;

				if (Anim->Montage_Play(AbsorbMontage.Get()) <= 0.0f)
				{
					UE_LOG(LogTemp, Warning,
						TEXT("[Absorb] Montage Play Failed"));
				}
			}
		}
	}

	// 타게팅 이펙트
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
				false,
				true,
				ENCPoolMethod::None,
				false
			);
	}

	UE_LOG(LogTemp, Warning,
		TEXT("[Absorb] Targeting Started"));

	return EBTNodeResult::InProgress;
}

// 타게팅 및 그랩 진행
void UBTT_CheonmaAbsorb::TickTask(
	UBehaviorTreeComponent& OwnerComp,
	uint8* NodeMemory,
	float DeltaSeconds)
{
	if (!BossRef.IsValid() || !TargetRef.IsValid())
	{
		Cleanup();
		FinishLatentTask(OwnerComp, EBTNodeResult::Failed);
		return;
	}

	ElapsedTime += DeltaSeconds;

	if (State == EAbsorbState::Targeting)
	{
		RotateTowardTarget(DeltaSeconds);

		if (ElapsedTime < TargetingDuration)
			return;

		if (!BeginGrab())
		{
			Cleanup();
			FinishLatentTask(OwnerComp, EBTNodeResult::Failed);
		}

		return;
	}

	UpdateGrab(DeltaSeconds);

	if (ElapsedTime < GrabDuration)
		return;

	Cleanup();
	FinishLatentTask(OwnerComp, EBTNodeResult::Succeeded);
}

// 타게팅 중 천마 회전
void UBTT_CheonmaAbsorb::RotateTowardTarget(float DeltaSeconds)
{
	ACharacter* Boss = BossRef.Get();
	ACharacter* Target = TargetRef.Get();

	if (!IsValid(Boss) || !IsValid(Target))
		return;

	FVector Direction =
		Target->GetActorLocation() - Boss->GetActorLocation();

	Direction.Z = 0.0f;

	if (Direction.IsNearlyZero())
		return;

	const FRotator NewRotation = FMath::RInterpConstantTo(
		Boss->GetActorRotation(),
		Direction.Rotation(),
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

// 그랩 시작 및 피해 적용
bool UBTT_CheonmaAbsorb::BeginGrab()
{
	ACharacter* Boss = BossRef.Get();
	ACharacter* Target = TargetRef.Get();

	if (!IsValid(Boss) || !IsValid(Target))
		return false;

	UCharacterMovementComponent* Movement =
		Target->GetCharacterMovement();

	if (!IsValid(Movement))
		return false;

	// 타게팅 이펙트 종료
	if (UNiagaraComponent* Effect = TargetingEffectRef.Get())
	{
		Effect->Deactivate();
		Effect->DestroyComponent();
	}

	TargetingEffectRef.Reset();

	// 플레이어 이동 상태 저장
	SavedMovementMode =
		static_cast<uint8>(Movement->MovementMode);

	SavedCustomMovementMode =
		Movement->CustomMovementMode;

	Movement->StopMovementImmediately();
	Movement->DisableMovement();

	bMovementLocked = true;

	// 피해 적용
	UGameplayStatics::ApplyDamage(
		Target,
		GrabDamage,
		Boss->GetController(),
		Boss,
		UDamageType::StaticClass()
	);

	// 그랩 이펙트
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

	State = EAbsorbState::Grabbing;
	ElapsedTime = 0.0f;

	UE_LOG(LogTemp, Warning,
		TEXT("[Absorb] Grab Started"));

	return true;
}

// 플레이어 끌어당기기
void UBTT_CheonmaAbsorb::UpdateGrab(float DeltaSeconds)
{
	ACharacter* Boss = BossRef.Get();
	ACharacter* Target = TargetRef.Get();

	if (!IsValid(Boss) || !IsValid(Target))
		return;

	const FVector BossLocation = Boss->GetActorLocation();
	const FVector TargetLocation = Target->GetActorLocation();

	FVector ToBoss = BossLocation - TargetLocation;
	ToBoss.Z = 0.0f;

	const float Distance = ToBoss.Size();

	if (Distance <= StopDistance)
		return;

	const FVector Direction = ToBoss / Distance;

	FVector DesiredLocation =
		BossLocation - Direction * StopDistance;

	DesiredLocation.Z = TargetLocation.Z;

	const FVector NextLocation = FMath::VInterpTo(
		TargetLocation,
		DesiredLocation,
		DeltaSeconds,
		PullSpeed
	);

	Target->SetActorLocation(NextLocation, true);
}

// 플레이어 이동 복구
void UBTT_CheonmaAbsorb::ReleaseGrab()
{
	if (!bMovementLocked)
		return;

	ACharacter* Target = TargetRef.Get();

	if (IsValid(Target))
	{
		UCharacterMovementComponent* Movement =
			Target->GetCharacterMovement();

		if (IsValid(Movement))
		{
			Movement->SetMovementMode(
				static_cast<EMovementMode>(SavedMovementMode),
				SavedCustomMovementMode
			);
		}
	}

	bMovementLocked = false;
}

// BT 중단
EBTNodeResult::Type UBTT_CheonmaAbsorb::AbortTask(
	UBehaviorTreeComponent& OwnerComp,
	uint8* NodeMemory)
{
	Cleanup();
	return EBTNodeResult::Aborted;
}

// 실행 상태 정리
void UBTT_CheonmaAbsorb::Cleanup()
{
	ReleaseGrab();

	if (UNiagaraComponent* Effect = TargetingEffectRef.Get())
	{
		Effect->Deactivate();
		Effect->DestroyComponent();
	}

	if (UNiagaraComponent* Effect = GrabEffectRef.Get())
	{
		Effect->Deactivate();
		Effect->DestroyComponent();
	}

	if (UAnimInstance* Anim = AnimRef.Get())
	{
		UAnimMontage* Montage = AbsorbMontage.Get();

		if (IsValid(Montage) && Anim->Montage_IsActive(Montage))
		{
			Anim->Montage_Stop(0.2f, Montage);
		}
	}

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
