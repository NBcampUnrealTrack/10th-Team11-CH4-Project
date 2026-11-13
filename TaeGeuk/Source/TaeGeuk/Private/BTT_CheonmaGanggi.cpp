
#include "BTT_CheonmaGanggi.h"

#include "AIController.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "BehaviorTree/BehaviorTreeComponent.h"
#include "CheonmaHealthComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"

UBTT_CheonmaGanggi::UBTT_CheonmaGanggi()
{
	NodeName = TEXT("Cheonma Ganggi");

	// 각 AI가 독립적으로 실행 상태를 관리한다.
	bCreateNodeInstance = true;
	bNotifyTick = true;
	bNotifyTaskFinished = true;
}

EBTNodeResult::Type UBTT_CheonmaGanggi::ExecuteTask(
	UBehaviorTreeComponent& OwnerComp,
	uint8* NodeMemory)
{
	AAIController* AI = OwnerComp.GetAIOwner();
	ACharacter* Boss = AI
		? Cast<ACharacter>(AI->GetPawn())
		: nullptr;

	if (!IsValid(Boss) || !Boss->HasAuthority())
	{
		return EBTNodeResult::Failed;
	}

	UCheonmaHealthComponent* Health =
		Boss->FindComponentByClass<UCheonmaHealthComponent>();

	if (!Health || Health->IsDead() ||
		Health->GetCurrentPhase() != 1)
	{
		return EBTNodeResult::Failed;
	}

	if (!GanggiMontage || MontagePlayRate <= 0.0f ||
		TotalDuration <= 0.0f ||
		ChargeStartTime < 0.0f ||
		ExplosionTime <= ChargeStartTime ||
		ExplosionTime >= TotalDuration)
	{
		UE_LOG(LogTemp, Warning,
			TEXT("[Ganggi] Invalid montage or timing settings"));
		return EBTNodeResult::Failed;
	}

	BossCharacter = Boss;
	StartWorldTime = Boss->GetWorld()->GetTimeSeconds();

	bChargeStarted = false;
	bExplosionTriggered = false;

	// 원본 애니메이션 속도로 재생
	const float PlayedDuration =
		Boss->PlayAnimMontage(
			GanggiMontage.Get(),
			MontagePlayRate
		);

	if (PlayedDuration <= 0.0f)
	{
		BossCharacter.Reset();
		return EBTNodeResult::Failed;
	}

	UE_LOG(LogTemp, Warning,
		TEXT("[Ganggi] Started. Explosion=%.2f, End=%.2f"),
		ExplosionTime, TotalDuration);

	return EBTNodeResult::InProgress;
}

void UBTT_CheonmaGanggi::TickTask(
	UBehaviorTreeComponent& OwnerComp,
	uint8* NodeMemory,
	float DeltaSeconds)
{
	ACharacter* Boss = BossCharacter.Get();

	if (!IsValid(Boss) || !Boss->GetWorld())
	{
		FinishLatentTask(OwnerComp, EBTNodeResult::Failed);
		return;
	}

	UWorld* World = Boss->GetWorld();

	const float ElapsedTime =
		World->GetTimeSeconds() - StartWorldTime;

	// 7.30초: 충전 이펙트
	if (!bChargeStarted &&
		ElapsedTime >= ChargeStartTime)
	{
		bChargeStarted = true;
		StartCharging();
	}

	// 8.90초: 충격파 발동 (한 번만)
	if (!bExplosionTriggered &&
		ElapsedTime >= ExplosionTime)
	{
		bExplosionTriggered = true;
		ExecuteShockwave();
	}

	// 10.33초: 페이즈 전환 완료
	if (ElapsedTime >= TotalDuration)
	{
		UCheonmaHealthComponent* Health =
			Boss->FindComponentByClass<
			UCheonmaHealthComponent>();

		if (!Health || Health->IsDead())
		{
			FinishLatentTask(
				OwnerComp, EBTNodeResult::Failed);
			return;
		}

		Health->CompletePhaseTransition();

		UE_LOG(LogTemp, Warning,
			TEXT("[Ganggi] Finished. CurrentPhase=%d"),
			Health->GetCurrentPhase());

		const bool bSuccess =
			Health->GetCurrentPhase() >= 2;

		FinishLatentTask(
			OwnerComp,
			bSuccess
			? EBTNodeResult::Succeeded
			: EBTNodeResult::Failed
		);
	}
}

void UBTT_CheonmaGanggi::StartCharging()
{
	ACharacter* Boss = BossCharacter.Get();

	if (!IsValid(Boss))
	{
		return;
	}

	if (ChargeEffect)
	{
		UNiagaraFunctionLibrary::SpawnSystemAttached(
			ChargeEffect.Get(),
			Boss->GetMesh(),
			NAME_None,
			FVector::ZeroVector,
			FRotator::ZeroRotator,
			EAttachLocation::KeepRelativeOffset,
			true
		);
	}

	UE_LOG(LogTemp, Log,
		TEXT("[Ganggi] Charging started at %.2fs"),
		ChargeStartTime);
}

void UBTT_CheonmaGanggi::ExecuteShockwave()
{
	ACharacter* Boss = BossCharacter.Get();

	if (!IsValid(Boss) || !Boss->HasAuthority())
	{
		return;
	}

	UWorld* World = Boss->GetWorld();
	if (!World)
	{
		return;
	}

	const FVector Origin = Boss->GetActorLocation();

	// 폭발 파티클
	if (ExplosionEffect)
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(
			World,
			ExplosionEffect.Get(),
			Origin
		);
	}

	// Pawn 타입을 반경 내에서 탐색
	TArray<FOverlapResult> Overlaps;

	FCollisionObjectQueryParams ObjectParams;
	ObjectParams.AddObjectTypesToQuery(ECC_Pawn);

	FCollisionQueryParams QueryParams;
	QueryParams.AddIgnoredActor(Boss);

	const FCollisionShape Sphere =
		FCollisionShape::MakeSphere(KnockbackRadius);

	World->OverlapMultiByObjectType(
		Overlaps,
		Origin,
		FQuat::Identity,
		ObjectParams,
		Sphere,
		QueryParams
	);

	TSet<AActor*> ProcessedActors;

	for (const FOverlapResult& Overlap : Overlaps)
	{
		AActor* Victim = Overlap.GetActor();

		if (!IsValid(Victim) ||
			Victim == Boss ||
			ProcessedActors.Contains(Victim))
		{
			continue;
		}

		ProcessedActors.Add(Victim);

		ACharacter* TargetCharacter =
			Cast<ACharacter>(Victim);

		if (!TargetCharacter)
		{
			continue;
		}

		// 보스에게서 멀어지는 방향
		FVector Direction =
			TargetCharacter->GetActorLocation() - Origin;

		Direction.Z = 0.0f;
		Direction = Direction.GetSafeNormal();

		if (Direction.IsNearlyZero())
		{
			Direction = Boss->GetActorForwardVector();
			Direction.Z = 0.0f;
			Direction.Normalize();
		}

		const FVector LaunchVelocity =
			Direction * KnockbackStrength +
			FVector::UpVector * UpwardStrength;

		TargetCharacter->LaunchCharacter(
			LaunchVelocity,
			true,
			true
		);
	}

	UE_LOG(LogTemp, Warning,
		TEXT("[Ganggi] Shockwave at %.2fs"),
		ExplosionTime);
}

EBTNodeResult::Type UBTT_CheonmaGanggi::AbortTask(
	UBehaviorTreeComponent& OwnerComp,
	uint8* NodeMemory)
{
	StopGanggiMontage();
	BossCharacter.Reset();

	return EBTNodeResult::Aborted;
}

void UBTT_CheonmaGanggi::OnTaskFinished(
	UBehaviorTreeComponent& OwnerComp,
	uint8* NodeMemory,
	EBTNodeResult::Type TaskResult)
{
	if (TaskResult != EBTNodeResult::Succeeded)
	{
		StopGanggiMontage();
	}

	BossCharacter.Reset();

	Super::OnTaskFinished(
		OwnerComp, NodeMemory, TaskResult);
}

void UBTT_CheonmaGanggi::StopGanggiMontage()
{
	ACharacter* Boss = BossCharacter.Get();

	if (!IsValid(Boss) || !GanggiMontage)
	{
		return;
	}

	Boss->StopAnimMontage(GanggiMontage.Get());
}
