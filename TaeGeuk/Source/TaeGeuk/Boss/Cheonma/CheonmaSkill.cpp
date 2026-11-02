#include "Boss/Cheonma/CheonmaSkill.h"

#include "Boss/Cheonma/CheonmaSkillComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"

bool UCheonmaSkill::IsReady() const
{
	const UWorld* World = GetWorld();
	return World && World->GetTimeSeconds() >= CooldownEndTime;
}

bool UCheonmaSkill::IsInRange(const AActor* InTarget) const
{
	const AActor* Owner = GetOwnerActor();
	if (!Owner || !InTarget)
	{
		return false;
	}

	const float Distance = FVector::Dist2D(Owner->GetActorLocation(), InTarget->GetActorLocation());
	return Distance >= MinRange && (MaxRange <= 0.f || Distance <= MaxRange);
}

void UCheonmaSkill::Activate(AActor* InTarget)
{
	const UWorld* World = GetWorld();
	AActor* Owner = GetOwnerActor();
	if (!World || !Owner)
	{
		return;
	}

	bActive = true;
	bDeflected = false;
	Target = InTarget;
	CooldownEndTime = World->GetTimeSeconds() + Cooldown;

	// 판정 방향이 정면 기준이라 시전 시작 때 타깃을 바라본다.
	if (InTarget)
	{
		const FVector ToTarget = InTarget->GetActorLocation() - Owner->GetActorLocation();
		Owner->SetActorRotation(FRotator(0.f, ToTarget.Rotation().Yaw, 0.f));
	}

	OnActivated();
}

void UCheonmaSkill::Cancel()
{
	Finish(true);
}

void UCheonmaSkill::ResetCooldown()
{
	CooldownEndTime = 0.0;
}

void UCheonmaSkill::Deflect(float StunTime)
{
	if (!bActive || bDeflected)
	{
		return;
	}

	// 경직 시간 동안 스킬을 끝내지 않아야 BT가 다음 행동으로 넘어가지 않는다.
	bDeflected = true;
	ClearTimers();
	ScheduleTimer(StunTime, [this]() { Finish(true); });
}

UWorld* UCheonmaSkill::GetWorld() const
{
	// CDO는 월드가 없다. nullptr를 돌려야 블루프린트에서 월드 컨텍스트 함수를 쓸 수 있다.
	if (HasAnyFlags(RF_ClassDefaultObject))
	{
		return nullptr;
	}

	const UObject* Outer = GetOuter();
	return Outer ? Outer->GetWorld() : nullptr;
}

void UCheonmaSkill::Finish(bool bInterrupted)
{
	if (!bActive)
	{
		return;
	}

	bActive = false;
	ClearTimers();
	Target.Reset();

	if (UCheonmaSkillComponent* SkillComponent = GetOwnerComponent())
	{
		SkillComponent->HandleSkillFinished(this, bInterrupted);
	}
}

void UCheonmaSkill::ScheduleTimer(float Delay, TFunction<void()> Callback)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	// 0초 타이머는 등록되지 않으므로 최소 한 틱 뒤로 미룬다.
	FTimerHandle& Handle = TimerHandles.AddDefaulted_GetRef();
	World->GetTimerManager().SetTimer(Handle, FTimerDelegate::CreateWeakLambda(this, MoveTemp(Callback)), FMath::Max(Delay, KINDA_SMALL_NUMBER), false);
}

void UCheonmaSkill::ClearTimers()
{
	if (UWorld* World = GetWorld())
	{
		for (FTimerHandle& Handle : TimerHandles)
		{
			World->GetTimerManager().ClearTimer(Handle);
		}
	}
	TimerHandles.Reset();
}

TArray<AActor*> UCheonmaSkill::ApplyHitInCone(float Radius, float HalfAngleDeg, float Damage, TSubclassOf<UDamageType> DamageTypeClass)
{
	// 플레이어는 피해를 받는 순간(TakeDamage 안)에 패링을 알려온다. 그 동안만 패링을 받는다.
	TGuardValue<bool> ResolvingHitGuard(bResolvingHit, true);

	TArray<AActor*> HitActors;

	UWorld* World = GetWorld();
	AActor* Owner = GetOwnerActor();
	if (!World || !Owner)
	{
		return HitActors;
	}

	const FVector Origin = Owner->GetActorLocation();
	const FVector Forward = Owner->GetActorForwardVector().GetSafeNormal2D();
	const float MinDot = FMath::Cos(FMath::DegreesToRadians(HalfAngleDeg));

	TArray<FOverlapResult> Overlaps;
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(CheonmaSkillHit), false, Owner);
	World->OverlapMultiByObjectType(Overlaps, Origin, FQuat::Identity, FCollisionObjectQueryParams(ECC_Pawn), FCollisionShape::MakeSphere(Radius), Params);

	AController* InstigatorController = Owner->GetInstigatorController();
	for (const FOverlapResult& Overlap : Overlaps)
	{
		// 플레이어만 맞는다. 주변의 다른 적은 휘말리지 않는다.
		APawn* Victim = Cast<APawn>(Overlap.GetActor());
		if (!Victim || !Victim->IsPlayerControlled() || HitActors.Contains(Victim))
		{
			continue;
		}

		if (HalfAngleDeg < 180.f)
		{
			const FVector ToVictim = (Victim->GetActorLocation() - Origin).GetSafeNormal2D();
			if (FVector::DotProduct(Forward, ToVictim) < MinDot)
			{
				continue;
			}
		}

		UGameplayStatics::ApplyDamage(Victim, Damage, InstigatorController, Owner, DamageTypeClass);
		HitActors.Add(Victim);
	}

	if (bDrawDebug)
	{
		const FColor Color = HitActors.Num() > 0 ? FColor::Red : FColor::Yellow;
		if (HalfAngleDeg >= 180.f)
		{
			DrawDebugCircle(World, Origin, Radius, 48, Color, false, 1.f, 0, 3.f, FVector::ForwardVector, FVector::RightVector, false);
		}
		else
		{
			DrawDebugCone(World, Origin, Forward, Radius, FMath::DegreesToRadians(HalfAngleDeg), FMath::DegreesToRadians(5.f), 16, Color, false, 1.f, 0, 2.f);
		}
	}

	return HitActors;
}

void UCheonmaSkill::Knockback(AActor* Victim, float Strength) const
{
	ACharacter* VictimCharacter = Cast<ACharacter>(Victim);
	const AActor* Owner = GetOwnerActor();
	if (!VictimCharacter || !Owner || Strength <= 0.f)
	{
		return;
	}

	const FVector Direction = (Victim->GetActorLocation() - Owner->GetActorLocation()).GetSafeNormal2D();
	VictimCharacter->LaunchCharacter(Direction * Strength + FVector(0.f, 0.f, Strength * 0.25f), true, true);
}

AActor* UCheonmaSkill::GetOwnerActor() const
{
	const UActorComponent* SkillComponent = Cast<UActorComponent>(GetOuter());
	return SkillComponent ? SkillComponent->GetOwner() : nullptr;
}

UCheonmaSkillComponent* UCheonmaSkill::GetOwnerComponent() const
{
	return Cast<UCheonmaSkillComponent>(GetOuter());
}
