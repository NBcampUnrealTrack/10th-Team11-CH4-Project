#include "Enemy/EnemyAIController.h"

#include "BehaviorTree/BehaviorTree.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "Enemy/EnemyCharacter.h"
#include "Engine/World.h"
#include "TimerManager.h"

DEFINE_LOG_CATEGORY_STATIC(LogEnemyAI, Log, All);

void AEnemyAIController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);

	if (BehaviorTree)
	{
		RunBehaviorTree(BehaviorTree);
	}
}

void AEnemyAIController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearTimer(HitStunTimer);

	Super::EndPlay(EndPlayReason);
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

	return CombatSubsystem->CanAcquireAttackSlot(Target, Enemy, Enemy->GetAttackSlotCost(), EngageRules, Distance <= EngageRules.CloseRangeDistance);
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
	return CombatSubsystem->TryAcquireAttackSlot(Target, Enemy, Enemy->GetAttackSlotCost(), EngageRules, Distance <= EngageRules.CloseRangeDistance);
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

	// 너무 먼 공격자는 Find Nearest Player 서비스가 LoseRadius로 다시 걸러낸다.
	BlackboardComponent->SetValueAsObject(TargetKeyName, Attacker);
	NextAggroSwitchTime = Now + AggroSwitchCooldown;
}
