#include "Enemy/EnemyCombatSubsystem.h"

#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "TGPlayerCharacter.h"

bool UEnemyCombatSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

bool UEnemyCombatSubsystem::CanAcquireAttackSlot(const AActor* Target, const AActor* Enemy, int32 Cost, const FEnemyEngageRules& Rules, bool bCloseRange) const
{
	if (!Target || !Enemy)
	{
		return false;
	}

	const int32 MaxCost = Rules.MaxAttackCostPerTarget + (bCloseRange ? Rules.CloseRangeOverflowCost : 0);
	const FEnemyTargetCombatState* State = FindState(Target);
	if (!State)
	{
		return Cost <= MaxCost;
	}

	const double Now = GetWorld()->GetTimeSeconds();
	if (GetUsedCost(*State, Enemy, Now) + Cost > MaxCost)
	{
		return false;
	}

	// 파고든 플레이어에게는 바로 반응해야 해서 시작 간격을 보지 않는다.
	return bCloseRange || Now - State->LastAcquireTime >= Rules.EngageStaggerTime;
}

bool UEnemyCombatSubsystem::TryAcquireAttackSlot(AActor* Target, const AActor* Enemy, int32 Cost, const FEnemyEngageRules& Rules, bool bCloseRange)
{
	const double Now = GetWorld()->GetTimeSeconds();
	PruneStates(Now);

	if (!CanAcquireAttackSlot(Target, Enemy, Cost, Rules, bCloseRange))
	{
		return false;
	}

	RemoveEnemy(Enemy);

	FEnemyTargetCombatState& State = FindOrAddState(Target);
	FEnemyAttackSlot& Slot = State.Slots.AddDefaulted_GetRef();
	Slot.Enemy = Enemy;
	Slot.Cost = Cost;
	Slot.AcquiredTime = Now;
	State.LastAcquireTime = Now;
	return true;
}

bool UEnemyCombatSubsystem::HasAttackSlot(const AActor* Target, const AActor* Enemy) const
{
	const FEnemyTargetCombatState* State = FindState(Target);
	if (!State || !Enemy)
	{
		return false;
	}

	const double Now = GetWorld()->GetTimeSeconds();
	return State->Slots.ContainsByPredicate([Enemy, Now](const FEnemyAttackSlot& Slot)
	{
		return Slot.Enemy.Get() == Enemy && IsSlotActive(Slot, Now);
	});
}

void UEnemyCombatSubsystem::ReleaseAttackSlot(const AActor* Enemy, float HoldTime)
{
	const double Now = GetWorld()->GetTimeSeconds();
	PruneStates(Now);

	for (FEnemyTargetCombatState& State : TargetStates)
	{
		for (int32 Index = State.Slots.Num() - 1; Index >= 0; --Index)
		{
			FEnemyAttackSlot& Slot = State.Slots[Index];
			if (Slot.Enemy.Get() != Enemy || !IsSlotActive(Slot, Now))
			{
				continue;
			}

			if (HoldTime > 0.f)
			{
				Slot.ReleaseTime = Now + HoldTime;
			}
			else
			{
				State.Slots.RemoveAtSwap(Index);
			}
		}
	}
}

void UEnemyCombatSubsystem::RemoveEnemy(const AActor* Enemy)
{
	for (FEnemyTargetCombatState& State : TargetStates)
	{
		State.Slots.RemoveAllSwap([Enemy](const FEnemyAttackSlot& Slot)
		{
			return Slot.Enemy.Get() == Enemy;
		});
	}
}

float UEnemyCombatSubsystem::ReserveHitDelay(AActor* Target, float DesiredDelay, float MinSpacing, float MaxExtension)
{
	if (!Target)
	{
		return DesiredDelay;
	}

	const double Now = GetWorld()->GetTimeSeconds();
	PruneStates(Now);

	FEnemyTargetCombatState& State = FindOrAddState(Target);
	double HitTime = Now + DesiredDelay;
	const double EarliestHitTime = State.LastReservedHitTime + MinSpacing;
	if (HitTime < EarliestHitTime)
	{
		HitTime = FMath::Min(EarliestHitTime, Now + DesiredDelay + MaxExtension);
	}

	State.LastReservedHitTime = FMath::Max(State.LastReservedHitTime, HitTime);
	return static_cast<float>(HitTime - Now);
}

void UEnemyCombatSubsystem::RegisterTarget(AActor* Target)
{
	if (Target)
	{
		RegisteredTargets.AddUnique(Target);
	}
}

void UEnemyCombatSubsystem::UnregisterTarget(const AActor* Target)
{
	RegisteredTargets.RemoveAllSwap([Target](const TWeakObjectPtr<AActor>& Registered)
	{
		return !Registered.IsValid() || Registered.Get() == Target;
	});
}

bool UEnemyCombatSubsystem::IsEnemyTarget(const AActor* Actor) const
{
	const APawn* Pawn = Cast<APawn>(Actor);
	if (Pawn && Pawn->IsPlayerControlled())
	{
		// 쓰러진 플레이어는 부활할 때까지 노리지도 때리지도 않는다.
		const ATGPlayerCharacter* Player = Cast<ATGPlayerCharacter>(Pawn);
		return !Player || !Player->bIsDead;
	}

	return Actor && RegisteredTargets.ContainsByPredicate([Actor](const TWeakObjectPtr<AActor>& Registered)
	{
		return Registered.Get() == Actor;
	});
}

int32 UEnemyCombatSubsystem::GetUsedAttackCost(const AActor* Target) const
{
	const FEnemyTargetCombatState* State = FindState(Target);
	return State ? GetUsedCost(*State, nullptr, GetWorld()->GetTimeSeconds()) : 0;
}

const UEnemyCombatSubsystem::FEnemyTargetCombatState* UEnemyCombatSubsystem::FindState(const AActor* Target) const
{
	if (!Target)
	{
		return nullptr;
	}

	return TargetStates.FindByPredicate([Target](const FEnemyTargetCombatState& State)
	{
		return State.Target.Get() == Target;
	});
}

UEnemyCombatSubsystem::FEnemyTargetCombatState& UEnemyCombatSubsystem::FindOrAddState(AActor* Target)
{
	FEnemyTargetCombatState* State = TargetStates.FindByPredicate([Target](const FEnemyTargetCombatState& Existing)
	{
		return Existing.Target.Get() == Target;
	});

	if (State)
	{
		return *State;
	}

	FEnemyTargetCombatState& NewState = TargetStates.AddDefaulted_GetRef();
	NewState.Target = Target;
	return NewState;
}

void UEnemyCombatSubsystem::PruneStates(double Now)
{
	// 리스폰으로 바뀐 옛 폰과 죽은 적의 항목이 여기서 사라진다.
	TargetStates.RemoveAllSwap([](const FEnemyTargetCombatState& State)
	{
		return !State.Target.IsValid();
	});

	for (FEnemyTargetCombatState& State : TargetStates)
	{
		State.Slots.RemoveAllSwap([Now](const FEnemyAttackSlot& Slot)
		{
			return !Slot.Enemy.IsValid() || !IsSlotCounted(Slot, Now);
		});
	}
}

bool UEnemyCombatSubsystem::IsSlotActive(const FEnemyAttackSlot& Slot, double Now)
{
	return Slot.ReleaseTime == 0.0 && Now - Slot.AcquiredTime < ActiveSlotExpireTime;
}

bool UEnemyCombatSubsystem::IsSlotCounted(const FEnemyAttackSlot& Slot, double Now)
{
	return IsSlotActive(Slot, Now) || Now < Slot.ReleaseTime;
}

int32 UEnemyCombatSubsystem::GetUsedCost(const FEnemyTargetCombatState& State, const AActor* ExcludedEnemy, double Now)
{
	int32 UsedCost = 0;
	for (const FEnemyAttackSlot& Slot : State.Slots)
	{
		const AActor* SlotEnemy = Slot.Enemy.Get();
		if (SlotEnemy && SlotEnemy != ExcludedEnemy && IsSlotCounted(Slot, Now))
		{
			UsedCost += Slot.Cost;
		}
	}

	return UsedCost;
}
