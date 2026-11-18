#include "Enemy/MidBoss/MidBossCharacter.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "TimerManager.h"

AMidBossCharacter::AMidBossCharacter()
{
	// 타격 시각이 몽타주와 어긋나지 않게 랜덤 지연을 뺀다.
	AttackWindupJitter = 0.f;

	// 플레이어 타격마다 패턴이 끊기지 않게 한다.
	bSuperArmorWhileAttacking = true;

	SetEnemyTypeTag(TEXT("MiniBoss"));
}

void AMidBossCharacter::BeginPlay()
{
	Super::BeginPlay();

	PatternReadyTimes.Init(0.0, Patterns.Num());
	OnAttackFinished.AddDynamic(this, &AMidBossCharacter::HandlePatternFinished);
}

bool AMidBossCharacter::IsPatternReady(int32 PatternIndex, const AActor* Target) const
{
	if (!Patterns.IsValidIndex(PatternIndex) || !Target)
	{
		return false;
	}

	const FMidBossPattern& Pattern = Patterns[PatternIndex];
	if (Pattern.Hits.IsEmpty())
	{
		return false;
	}

	if (PatternReadyTimes.IsValidIndex(PatternIndex) && GetWorld()->GetTimeSeconds() < PatternReadyTimes[PatternIndex])
	{
		return false;
	}

	const float Distance = FVector::Dist2D(GetActorLocation(), Target->GetActorLocation());
	return Distance >= Pattern.MinRange && Distance <= Pattern.MaxRange;
}

FName AMidBossCharacter::GetCurrentPatternName() const
{
	return Patterns.IsValidIndex(CurrentPattern) ? Patterns[CurrentPattern].Name : NAME_None;
}

bool AMidBossCharacter::CanAttack(const AActor* Target) const
{
	if (IsDead() || IsAttacking() || IsDashing() || !Target || GetWorld()->GetTimeSeconds() < NextPatternTime)
	{
		return false;
	}

	for (int32 Index = 0; Index < Patterns.Num(); ++Index)
	{
		if (IsPatternReady(Index, Target))
		{
			return true;
		}
	}

	return false;
}

int32 AMidBossCharacter::ChoosePattern(const AActor* Target) const
{
	float TotalWeight = 0.f;
	for (int32 Index = 0; Index < Patterns.Num(); ++Index)
	{
		if (IsPatternReady(Index, Target))
		{
			TotalWeight += FMath::Max(Patterns[Index].Weight, 0.f);
		}
	}

	float Roll = FMath::FRand() * TotalWeight;
	int32 LastReady = INDEX_NONE;
	for (int32 Index = 0; Index < Patterns.Num(); ++Index)
	{
		if (!IsPatternReady(Index, Target))
		{
			continue;
		}

		LastReady = Index;
		Roll -= FMath::Max(Patterns[Index].Weight, 0.f);
		if (Roll <= 0.f)
		{
			return Index;
		}
	}

	// 비중이 전부 0이어도 쓸 수 있는 패턴은 쓴다.
	return LastReady;
}

bool AMidBossCharacter::TryAttack(AActor* Target)
{
	if (!HasAuthority() || !CanAttack(Target))
	{
		return false;
	}

	const int32 PatternIndex = ChoosePattern(Target);
	if (!Patterns.IsValidIndex(PatternIndex))
	{
		return false;
	}

	const FMidBossPattern& Pattern = Patterns[PatternIndex];
	const bool bHasDash = Pattern.DashDistance > 0.f;

	// 부모의 공격 흐름이 이 값들로 돈다. 판정 모양은 DoAttackHit에서 타격마다 따로 쓴다.
	AttackMontage = Pattern.Montage;
	AttackHitDelay = Pattern.Hits[0].Time;
	AttackRecoveryTime = Pattern.RecoveryTime;
	// 돌진은 방향을 고정한 뒤에 출발해야 옆으로 피할 수 있다.
	AttackFocusLockTime = Pattern.FocusLockTime + (bHasDash ? FMath::Max(Pattern.Hits[0].Time - Pattern.DashStartTime, 0.f) : 0.f);

	CurrentPattern = PatternIndex;
	CurrentHit = 0;
	CurrentTarget = Target;

	if (!Super::TryAttack(Target))
	{
		return false;
	}

	PatternReadyTimes[PatternIndex] = GetWorld()->GetTimeSeconds() + Pattern.Cooldown;

	if (bHasDash)
	{
		// 부모가 다른 적과 타격이 겹치지 않게 예비동작을 늘렸으면 돌진도 그만큼 늦춘다.
		const float Extension = FMath::Max(GetWorldTimerManager().GetTimerRemaining(AttackHitTimer) - Pattern.Hits[0].Time, 0.f);
		const float DashDelay = FMath::Max(Pattern.DashStartTime + Extension, KINDA_SMALL_NUMBER);
		GetWorldTimerManager().SetTimer(LungeTimer, this, &AMidBossCharacter::StartLunge, DashDelay, false);
		Multicast_TrackDashIndicator(Target, static_cast<uint8>(PatternIndex), DashDelay);
	}

	return true;
}

void AMidBossCharacter::StartLunge()
{
	if (!Patterns.IsValidIndex(CurrentPattern) || !IsAttacking())
	{
		return;
	}

	const FMidBossPattern& Pattern = Patterns[CurrentPattern];

	AnchorDashIndicator();
	StartDash(GetActorForwardVector(), GetLungeDistance(Pattern, CurrentTarget.Get()), Pattern.DashDuration, EEnemyDashKind::Lunge, 0.f);
}

float AMidBossCharacter::GetLungeDistance(const FMidBossPattern& Pattern, const AActor* Target) const
{
	if (!Target)
	{
		return Pattern.DashDistance;
	}

	// 타깃을 지나치지 않게 앞에서 멈춘다.
	return FMath::Min(Pattern.DashDistance, FVector::Dist2D(GetActorLocation(), Target->GetActorLocation()) - Pattern.DashStopDistance);
}

void AMidBossCharacter::DoAttackHit()
{
	if (!Patterns.IsValidIndex(CurrentPattern) || !Patterns[CurrentPattern].Hits.IsValidIndex(CurrentHit))
	{
		Super::DoAttackHit();
		return;
	}

	const FMidBossPattern& Pattern = Patterns[CurrentPattern];
	const FMidBossHit& Hit = Pattern.Hits[CurrentHit];

	if (CurrentHit == 0)
	{
		Multicast_SetTelegraph(false, 0.f);
	}

	ApplyAttackHit(Hit.Radius, Hit.HalfAngle, Hit.Damage);

	++CurrentHit;
	if (Pattern.Hits.IsValidIndex(CurrentHit))
	{
		const float NextDelay = FMath::Max(Pattern.Hits[CurrentHit].Time - Hit.Time, KINDA_SMALL_NUMBER);
		GetWorldTimerManager().SetTimer(AttackHitTimer, this, &AMidBossCharacter::DoAttackHit, NextDelay, false);
		return;
	}

	GetWorldTimerManager().SetTimer(AttackEndTimer, FTimerDelegate::CreateUObject(this, &AMidBossCharacter::FinishAttack, false), FMath::Max(Pattern.RecoveryTime, KINDA_SMALL_NUMBER), false);
}

bool AMidBossCharacter::GetAttackIndicatorShape(float& OutRadius, float& OutHalfAngle, float& OutHalfWidth) const
{
	if (!Patterns.IsValidIndex(CurrentPattern))
	{
		return false;
	}

	OutHalfAngle = 0.f;
	if (GetDashIndicatorShape(CurrentPattern, CurrentTarget.Get(), OutRadius, OutHalfWidth))
	{
		return true;
	}

	OutRadius = 0.f;
	OutHalfWidth = 0.f;
	for (const FMidBossHit& Hit : Patterns[CurrentPattern].Hits)
	{
		OutRadius = FMath::Max(OutRadius, Hit.Radius);
		OutHalfAngle = FMath::Max(OutHalfAngle, Hit.HalfAngle);
	}

	return OutRadius > 0.f;
}

bool AMidBossCharacter::GetDashIndicatorShape(int32 PatternIndex, const AActor* Target, float& OutLength, float& OutHalfWidth) const
{
	if (!Patterns.IsValidIndex(PatternIndex) || Patterns[PatternIndex].DashDistance <= 0.f)
	{
		return false;
	}

	// 판정은 멈춘 자리의 부채꼴이다. 그 부채꼴이 닿는 가장 먼 곳과 가장 넓은 폭으로 직사각형을 잡는다.
	float Reach = 0.f;
	OutHalfWidth = 0.f;
	for (const FMidBossHit& Hit : Patterns[PatternIndex].Hits)
	{
		Reach = FMath::Max(Reach, Hit.Radius);
		OutHalfWidth = FMath::Max(OutHalfWidth, Hit.Radius * FMath::Sin(FMath::DegreesToRadians(FMath::Min(Hit.HalfAngle, 90.f))));
	}

	OutLength = FMath::Max(GetLungeDistance(Patterns[PatternIndex], Target), 0.f) + Reach;
	return Reach > 0.f && OutHalfWidth > 0.f;
}

void AMidBossCharacter::Multicast_TrackDashIndicator_Implementation(AActor* Target, uint8 PatternIndex, float DashDelay)
{
	if (IsDead())
	{
		return;
	}

	DashIndicatorTarget = Target;
	DashIndicatorPattern = PatternIndex;
	DashIndicatorAnchorTime = GetWorld()->GetTimeSeconds() + DashDelay;
}

void AMidBossCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (DashIndicatorPattern == INDEX_NONE)
	{
		return;
	}

	// 서버는 StartLunge에서 먼저 세운다. 클라이언트는 출발 신호가 따로 없어서 시간으로 맞춘다.
	if (GetWorld()->GetTimeSeconds() >= DashIndicatorAnchorTime)
	{
		AnchorDashIndicator();
		return;
	}

	float Length = 0.f;
	float HalfWidth = 0.f;
	if (GetDashIndicatorShape(DashIndicatorPattern, DashIndicatorTarget.Get(), Length, HalfWidth))
	{
		SetAttackIndicatorShape(Length, 0.f, HalfWidth);
	}
}

void AMidBossCharacter::AnchorDashIndicator()
{
	if (DashIndicatorPattern == INDEX_NONE)
	{
		return;
	}

	DashIndicatorPattern = INDEX_NONE;
	bDashIndicatorAnchored = true;

	const FTransform WorldTransform = AttackIndicatorMesh->GetComponentTransform();
	AttackIndicatorMesh->SetUsingAbsoluteLocation(true);
	AttackIndicatorMesh->SetUsingAbsoluteRotation(true);
	AttackIndicatorMesh->SetWorldLocationAndRotation(WorldTransform.GetLocation(), WorldTransform.GetRotation());
}

void AMidBossCharacter::HideAttackIndicator()
{
	DashIndicatorPattern = INDEX_NONE;

	// 다음 표시는 다시 몸에 붙어서 같이 돌아야 한다.
	if (bDashIndicatorAnchored)
	{
		bDashIndicatorAnchored = false;
		AttackIndicatorMesh->SetUsingAbsoluteLocation(false);
		AttackIndicatorMesh->SetUsingAbsoluteRotation(false);
		AttackIndicatorMesh->SetRelativeRotation(FRotator::ZeroRotator);
	}

	Super::HideAttackIndicator();
}

void AMidBossCharacter::HandlePatternFinished(bool bInterrupted)
{
	GetWorldTimerManager().ClearTimer(LungeTimer);
	NextPatternTime = GetWorld()->GetTimeSeconds() + FMath::FRandRange(PatternIntervalMin, PatternIntervalMax);
}
