#include "Enemy/EnemyAIController.h"

#include "BehaviorTree/BehaviorTree.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "Enemy/EnemyCharacter.h"
#include "Engine/World.h"
#include "TGPlayerCharacter.h"
#include "TimerManager.h"

DEFINE_LOG_CATEGORY_STATIC(LogEnemyAI, Log, All);

void AEnemyAIController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);

	// 적 종류마다 행동이 달라서 적 BP가 고른 트리가 있으면 그것을 돌린다.
	const AEnemyCharacter* Enemy = Cast<AEnemyCharacter>(InPawn);
	UBehaviorTree* Tree = Enemy && Enemy->GetBehaviorTreeOverride() ? Enemy->GetBehaviorTreeOverride() : BehaviorTree.Get();
	if (Tree)
	{
		RunBehaviorTree(Tree);
	}
}

void AEnemyAIController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearTimer(HitStunTimer);

	Super::EndPlay(EndPlayReason);
}

void AEnemyAIController::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// 노리던 플레이어가 막 휘두르기 시작한 순간(콤보의 다음 타 포함)에만 피할지 정한다. 플레이어 쪽 상태는 읽기만 한다.
	const UBlackboardComponent* BlackboardComponent = GetBlackboardComponent();
	const ATGPlayerCharacter* Player = BlackboardComponent ? Cast<ATGPlayerCharacter>(BlackboardComponent->GetValueAsObject(TargetKeyName)) : nullptr;
	const bool bTargetAttacking = Player && Player->bIsAttacking;
	const int32 ComboIndex = Player ? Player->BasicAttackComboIndex : INDEX_NONE;
	if (bTargetAttacking && (!bTargetWasAttacking || ComboIndex != LastTargetComboIndex))
	{
		if (AEnemyCharacter* Enemy = GetPawn<AEnemyCharacter>())
		{
			Enemy->TryEvade(Player);
		}
	}

	bTargetWasAttacking = bTargetAttacking;
	LastTargetComboIndex = ComboIndex;
}

bool AEnemyAIController::CanStartStrike(const AActor* Target) const
{
	const AEnemyCharacter* Enemy = GetPawn<AEnemyCharacter>();
	const UEnemyCombatSubsystem* CombatSubsystem = UWorld::GetSubsystem<UEnemyCombatSubsystem>(GetWorld());
	if (!Enemy || !Target || !CombatSubsystem || !Enemy->CanEngage())
	{
		return false;
	}

	const float Distance = FVector::Dist2D(Enemy->GetActorLocation(), Target->GetActorLocation());
	if (Distance > Enemy->GetEngageMaxDistance())
	{
		return false;
	}

	const bool bCloseRange = Distance <= EngageRules.CloseRangeDistance;
	const bool bOpening = CombatSubsystem->IsTargetOpenTo(Target, Enemy);
	if (!CombatSubsystem->CanAcquireAttackSlot(Target, Enemy, Enemy->GetAttackSlotCost(), EngageRules, bCloseRange, bOpening))
	{
		return false;
	}

	// 등 뒤를 잡은 적이 먼저 덤비게 앞쪽 적은 잠깐 양보한다. 그쪽이 끝내 나서지 않으면 더 기다리지 않는다.
	if (!bOpening && !bCloseRange && EngageRules.FlankYieldTime > 0.f && CombatSubsystem->HasReadyFlanker(Target, Enemy))
	{
		const double Now = GetWorld()->GetTimeSeconds();
		if (FlankYieldStartTime < 0.0)
		{
			FlankYieldStartTime = Now;
		}

		if (Now - FlankYieldStartTime < EngageRules.FlankYieldTime)
		{
			return false;
		}
	}

	return true;
}

bool AEnemyAIController::AcquireStrikeSlot(AActor* Target)
{
	const AEnemyCharacter* Enemy = GetPawn<AEnemyCharacter>();
	UEnemyCombatSubsystem* CombatSubsystem = UWorld::GetSubsystem<UEnemyCombatSubsystem>(GetWorld());
	if (!Enemy || !Target || !CombatSubsystem)
	{
		return false;
	}

	const float Distance = FVector::Dist2D(Enemy->GetActorLocation(), Target->GetActorLocation());
	return CombatSubsystem->TryAcquireAttackSlot(Target, Enemy, Enemy->GetAttackSlotCost(), EngageRules, Distance <= EngageRules.CloseRangeDistance, CombatSubsystem->IsTargetOpenTo(Target, Enemy));
}

void AEnemyAIController::ReleaseStrikeSlot(bool bInterrupted)
{
	AEnemyCharacter* Enemy = GetPawn<AEnemyCharacter>();
	UEnemyCombatSubsystem* CombatSubsystem = UWorld::GetSubsystem<UEnemyCombatSubsystem>(GetWorld());
	if (!Enemy || !CombatSubsystem)
	{
		return;
	}

	const float HoldTime = bInterrupted ? Enemy->GetInterruptedSlotHoldTime() : EngageRules.SlotRefillDelay;
	CombatSubsystem->ReleaseAttackSlot(Enemy, HoldTime);
	Enemy->StartEngageCooldown();

	// 한 번 덤볐으면 다음 차례에는 다시 양보할 수 있다.
	FlankYieldStartTime = -1.0;
}

void AEnemyAIController::NotifyHitStun(float Duration)
{
	if (UBlackboardComponent* BlackboardComponent = GetBlackboardComponent())
	{
		if (BlackboardComponent->GetKeyID(HitStunnedKeyName) != FBlackboard::InvalidKey)
		{
			BlackboardComponent->SetValueAsBool(HitStunnedKeyName, true);
		}
		else if (!bWarnedMissingStunKey)
		{
			// 키가 없으면 경직 브랜치가 안 돌 뿐 게임은 계속되므로 한 번만 알린다.
			bWarnedMissingStunKey = true;
			UE_LOG(LogEnemyAI, Warning, TEXT("%s: Blackboard has no '%s' key. Hit stun branch will not run."), *GetName(), *HitStunnedKeyName.ToString());
		}
	}

	StopMovement();
	ClearFocus(EAIFocusPriority::Gameplay);
	GetWorldTimerManager().SetTimer(HitStunTimer, this, &AEnemyAIController::ClearHitStun, FMath::Max(Duration, KINDA_SMALL_NUMBER), false);
}

void AEnemyAIController::ClearHitStun()
{
	GetWorldTimerManager().ClearTimer(HitStunTimer);

	if (UBlackboardComponent* BlackboardComponent = GetBlackboardComponent())
	{
		BlackboardComponent->SetValueAsBool(HitStunnedKeyName, false);
	}
}

void AEnemyAIController::NotifyDamagedBy(AActor* Attacker)
{
	UBlackboardComponent* BlackboardComponent = GetBlackboardComponent();
	const UEnemyCombatSubsystem* CombatSubsystem = UWorld::GetSubsystem<UEnemyCombatSubsystem>(GetWorld());
	if (!BlackboardComponent || !CombatSubsystem || !CombatSubsystem->IsEnemyTarget(Attacker))
	{
		return;
	}

	if (BlackboardComponent->GetKeyID(TargetKeyName) == FBlackboard::InvalidKey)
	{
		return;
	}

	const UObject* CurrentTarget = BlackboardComponent->GetValueAsObject(TargetKeyName);
	if (CurrentTarget == Attacker)
	{
		return;
	}

	const double Now = GetWorld()->GetTimeSeconds();
	if (CurrentTarget && Now < NextAggroSwitchTime)
	{
		return;
	}

	BlackboardComponent->SetValueAsObject(TargetKeyName, Attacker);
	NextAggroSwitchTime = Now + AggroSwitchCooldown;
}
