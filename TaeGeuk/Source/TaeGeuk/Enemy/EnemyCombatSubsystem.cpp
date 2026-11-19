#include "Enemy/EnemyCombatSubsystem.h"

#include "Enemy/EnemyCharacter.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "TGPlayerCharacter.h"

bool UEnemyCombatSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

bool UEnemyCombatSubsystem::CanAcquireAttackSlot(const AActor* Target, const AActor* Enemy, int32 Cost, const FEnemyEngageRules& Rules, bool bCloseRange, bool bOpening) const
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

	// 파고든 플레이어에게는 바로 반응해야 하고, 틈은 기다리면 사라지므로 시작 간격을 보지 않는다.
	return bCloseRange || bOpening || Now - State->LastAcquireTime >= Rules.EngageStaggerTime;
}

bool UEnemyCombatSubsystem::TryAcquireAttackSlot(AActor* Target, const AActor* Enemy, int32 Cost, const FEnemyEngageRules& Rules, bool bCloseRange, bool bOpening)
{
	const double Now = GetWorld()->GetTimeSeconds();
	PruneStates(Now);

	if (!CanAcquireAttackSlot(Target, Enemy, Cost, Rules, bCloseRange, bOpening))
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

bool UEnemyCombatSubsystem::IsBehindTarget(const AActor* Target, const AActor* Enemy)
{
	// 정면에서 좌우 120도를 넘어가면 등 뒤로 본다.
	constexpr float BehindCos = -0.5f;

	if (!Target || !Enemy)
	{
		return false;
	}

	const FVector ToEnemy = (Enemy->GetActorLocation() - Target->GetActorLocation()).GetSafeNormal2D();
	return FVector::DotProduct(Target->GetActorForwardVector().GetSafeNormal2D(), ToEnemy) < BehindCos;
}

bool UEnemyCombatSubsystem::IsTargetOpenTo(const AActor* Target, const AActor* Enemy) const
{
	// 휘두르는 중에는 정면 좌우 70도 밖이면 닿지 않는다.
	constexpr float SwingConeCos = 0.342f;

	if (!Target || !Enemy)
	{
		return false;
	}

	if (IsBehindTarget(Target, Enemy))
	{
		return true;
	}

	// 플레이어 쪽 상태는 읽기만 한다.
	const ATGPlayerCharacter* Player = Cast<ATGPlayerCharacter>(Target);
	if (!Player)
	{
		return false;
	}

	if (Player->HitStunRemainingTime > 0.f)
	{
		return true;
	}

	const FVector ToEnemy = (Enemy->GetActorLocation() - Target->GetActorLocation()).GetSafeNormal2D();
	return Player->bIsAttacking && FVector::DotProduct(Target->GetActorForwardVector().GetSafeNormal2D(), ToEnemy) < SwingConeCos;
}

void UEnemyCombatSubsystem::NoteRingMember(AActor* Target, const AEnemyCharacter* Enemy)
{
	if (!Target || !Enemy)
	{
		return;
	}

	const double Now = GetWorld()->GetTimeSeconds();

	// 타깃을 바꾼 적이 옛 타깃의 링에 남지 않게 다른 타깃 쪽 항목은 지운다. 오래된 항목도 여기서 같이 턴다.
	for (FEnemyTargetCombatState& State : TargetStates)
	{
		const bool bOtherTarget = State.Target.Get() != Target;
		State.RingMembers.RemoveAllSwap([Enemy, Now, bOtherTarget](const FEnemyRingMember& Member)
		{
			return !Member.Enemy.IsValid() || Now - Member.LastSeenTime > RingMemberExpireTime || (bOtherTarget && Member.Enemy.Get() == Enemy);
		});
	}

	FEnemyTargetCombatState& State = FindOrAddState(Target);
	FEnemyRingMember* Member = State.RingMembers.FindByPredicate([Enemy](const FEnemyRingMember& Existing)
	{
		return Existing.Enemy.Get() == Enemy;
	});

	if (!Member)
	{
		Member = &State.RingMembers.AddDefaulted_GetRef();
		Member->Enemy = Enemy;
	}

	Member->LastSeenTime = Now;
}

bool UEnemyCombatSubsystem::FindNearestRingNeighbor(const AActor* Target, const AEnemyCharacter* Enemy, float& OutDeltaDegrees, int32& OutRingCount) const
{
	// 반경이 이보다 다르면 다른 링(근접과 투척)이라 같은 각도에 서도 된다.
	constexpr float SameRingDistance = 150.f;

	OutDeltaDegrees = 0.f;
	OutRingCount = 1;

	const FEnemyTargetCombatState* State = FindState(Target);
	if (!State || !Enemy)
	{
		return false;
	}

	const double Now = GetWorld()->GetTimeSeconds();
	const FVector TargetLocation = Target->GetActorLocation();
	const FVector Offset = Enemy->GetActorLocation() - TargetLocation;
	const float SelfDistance = Offset.Size2D();
	const float SelfAngle = FMath::RadiansToDegrees(FMath::Atan2(Offset.Y, Offset.X));

	bool bFound = false;
	for (const FEnemyRingMember& Member : State->RingMembers)
	{
		const AEnemyCharacter* Other = Member.Enemy.Get();
		if (!Other || Other == Enemy || Other->IsDead() || Now - Member.LastSeenTime > RingMemberExpireTime)
		{
			continue;
		}

		const FVector OtherOffset = Other->GetActorLocation() - TargetLocation;
		if (FMath::Abs(OtherOffset.Size2D() - SelfDistance) > SameRingDistance)
		{
			continue;
		}

		++OutRingCount;

		float Delta = FMath::FindDeltaAngleDegrees(FMath::RadiansToDegrees(FMath::Atan2(OtherOffset.Y, OtherOffset.X)), SelfAngle);
		if (FMath::IsNearlyZero(Delta, 0.5f))
		{
			// 정확히 겹치면 둘이 같은 쪽으로 비키지 않게 순서를 정한다.
			Delta = Enemy->GetUniqueID() < Other->GetUniqueID() ? 0.5f : -0.5f;
		}

		if (!bFound || FMath::Abs(Delta) < FMath::Abs(OutDeltaDegrees))
		{
			OutDeltaDegrees = Delta;
			bFound = true;
		}
	}

	return bFound;
}

bool UEnemyCombatSubsystem::HasReadyFlanker(const AActor* Target, const AEnemyCharacter* Enemy) const
{
	const FEnemyTargetCombatState* State = FindState(Target);
	if (!State)
	{
		return false;
	}

	const double Now = GetWorld()->GetTimeSeconds();
	return State->RingMembers.ContainsByPredicate([Target, Enemy, Now](const FEnemyRingMember& Member)
	{
		const AEnemyCharacter* Other = Member.Enemy.Get();
		return Other && Other != Enemy && Now - Member.LastSeenTime <= RingMemberExpireTime
			&& Other->CanEngage()
			&& FVector::Dist2D(Other->GetActorLocation(), Target->GetActorLocation()) <= Other->GetEngageMaxDistance()
			&& IsBehindTarget(Target, Other);
	});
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
