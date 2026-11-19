#include "Enemy/MidBoss/MidBossCharacter.h"

#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "NavigationSystem.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "TimerManager.h"

AMidBossCharacter::AMidBossCharacter()
{
	// 타격 시각이 몽타주와 어긋나지 않게 랜덤 지연을 뺀다.
	AttackWindupJitter = 0.f;

	// 플레이어 타격마다 패턴이 끊기지 않게 한다.
	bSuperArmorWhileAttacking = true;

	SetEnemyTypeTag(TEXT("MiniBoss"));

	// 회오리는 나타난 자리에 남아야 해서 몸을 따라가지 않게 한다.
	const auto MakeVortex = [this](const TCHAR* Name)
	{
		UStaticMeshComponent* Vortex = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Vortex->SetupAttachment(RootComponent);
		Vortex->SetUsingAbsoluteLocation(true);
		Vortex->SetUsingAbsoluteRotation(true);
		Vortex->SetUsingAbsoluteScale(true);
		Vortex->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Vortex->SetCanEverAffectNavigation(false);
		Vortex->SetCastShadow(false);
		Vortex->SetVisibility(false);
		return Vortex;
	};
	EntranceVortexInner = MakeVortex(TEXT("EntranceVortexInner"));
	EntranceVortexOuter = MakeVortex(TEXT("EntranceVortexOuter"));
}

void AMidBossCharacter::BeginPlay()
{
	Super::BeginPlay();

	PatternReadyTimes.Init(0.0, Patterns.Num());
	OnAttackFinished.AddDynamic(this, &AMidBossCharacter::HandlePatternFinished);

	if (EntranceVortexInner->GetStaticMesh())
	{
		StartEntrance();
	}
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
	if (IsDead() || IsAttacking() || IsDashing() || !Target || GetWorld()->GetTimeSeconds() < NextPatternTime || (bEntering && !bEntranceRevealed))
	{
		return false;
	}

	// bSummoning은 StartSummon이 부모의 공격 흐름에 들어가는 동안의 확인을 통과시킨다.
	if (bSummoning || CanSummon(Target))
	{
		return true;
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

	// 쓸 수 있으면 소환이 다른 패턴보다 먼저다.
	if (CanSummon(Target))
	{
		return StartSummon(Target);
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

bool AMidBossCharacter::CanSummon(const AActor* Target) const
{
	if (SummonClasses.IsEmpty() || !Target || GetWorld()->GetTimeSeconds() < SummonReadyTime || CountLivingSummons() > 0)
	{
		return false;
	}

	return FVector::Dist2D(GetActorLocation(), Target->GetActorLocation()) >= SummonMinTargetDistance;
}

int32 AMidBossCharacter::CountLivingSummons() const
{
	int32 Count = 0;
	for (const TWeakObjectPtr<AEnemyCharacter>& Summon : Summons)
	{
		if (Summon.IsValid() && !Summon->IsDead())
		{
			++Count;
		}
	}

	return Count;
}

bool AMidBossCharacter::StartSummon(AActor* Target)
{
	// 부모의 공격 흐름이 이 값들로 돈다. 범위 표시는 패턴이 없어서 뜨지 않는다.
	AttackMontage = SummonMontage;
	AttackHitDelay = SummonCastTime;
	AttackRecoveryTime = SummonRecoveryTime;
	AttackFocusLockTime = 0.f;

	CurrentPattern = INDEX_NONE;
	CurrentHit = 0;
	CurrentTarget = Target;

	bSummoning = true;
	if (!AEnemyCharacter::TryAttack(Target))
	{
		bSummoning = false;
		return false;
	}

	// 부모가 타깃 쪽으로 돌려 놓은 뒤에 자리를 고른다.
	ChooseSummonSpots();
	if (SummonSpotEffect && !PendingSummons.IsEmpty())
	{
		TArray<FVector_NetQuantize> Locations;
		for (const FPendingSummon& Pending : PendingSummons)
		{
			Locations.Add(Pending.Location);
		}

		Multicast_PlaySummonEffect(Locations, false);
	}

	return true;
}

void AMidBossCharacter::ChooseSummonSpots()
{
	PendingSummons.Reset();

	// 설 수 있는 자리 후보를 방향마다 바깥 원과 안쪽 원에서 모은다. 벽 너머나 낭떠러지 밖은 뺀다.
	constexpr int32 DirectionCount = 12;
	constexpr float InnerRadiusRatio = 0.55f;
	// 고른 자리끼리 이보다 가까우면 겹친 것으로 본다.
	constexpr float MinSpotGap = 180.f;

	struct FSummonSpot
	{
		FVector Location;
		float Yaw;
		bool bInner;
		bool bUsed;
	};

	// 원을 종류 수로 나누고 반 칸 돌려서, 타깃을 보는 정면 줄에는 되도록 아무도 서지 않게 한다.
	const float StepYaw = 360.f / SummonClasses.Num();
	const float StartYaw = GetActorRotation().Yaw + StepYaw * 0.5f;

	TArray<FSummonSpot> Spots;
	if (UNavigationSystemV1* Nav = UNavigationSystemV1::GetCurrent(GetWorld()))
	{
		FNavLocation NavStart;
		const bool bHasNavStart = Nav->ProjectPointToNavigation(GetNavAgentLocation(), NavStart, INVALID_NAVEXTENT, &GetNavAgentPropertiesRef());

		for (const bool bInner : { false, true })
		{
			for (int32 Index = 0; Index < DirectionCount; ++Index)
			{
				const float Yaw = StartYaw + 360.f * Index / DirectionCount;
				const FVector Point = GetNavAgentLocation() + FRotator(0.f, Yaw, 0.f).Vector() * SummonRadius * (bInner ? InnerRadiusRatio : 1.f);

				FVector NavHitLocation;
				FNavLocation Ground;
				if ((bHasNavStart && UNavigationSystemV1::NavigationRaycast(this, NavStart.Location, Point, NavHitLocation, {}, GetController()))
					|| !Nav->ProjectPointToNavigation(Point, Ground, FVector(100.f, 100.f, 300.f)))
				{
					continue;
				}

				Spots.Add({ Ground.Location, Yaw, bInner, false });
			}
		}
	}

	for (int32 Index = 0; Index < SummonClasses.Num(); ++Index)
	{
		const TSubclassOf<AEnemyCharacter> SummonClass = SummonClasses[Index];
		if (!SummonClass)
		{
			continue;
		}

		// 제 몫의 방향에 가장 가까운 빈자리를 고른다. 바깥 원이 먼저고, 벽 쪽이 막혔으면 열린 쪽으로 몰린다.
		const float IdealYaw = StartYaw + StepYaw * Index;
		FSummonSpot* Best = nullptr;
		float BestScore = 0.f;
		for (FSummonSpot& Spot : Spots)
		{
			const bool bCrowded = Spots.ContainsByPredicate([&Spot, MinSpotGap](const FSummonSpot& Other)
			{
				return Other.bUsed && FVector::Dist2D(Other.Location, Spot.Location) < MinSpotGap;
			});
			if (Spot.bUsed || bCrowded)
			{
				continue;
			}

			const float Score = FMath::Abs(FMath::FindDeltaAngleDegrees(IdealYaw, Spot.Yaw)) + (Spot.bInner ? 360.f : 0.f);
			if (!Best || Score < BestScore)
			{
				Best = &Spot;
				BestScore = Score;
			}
		}

		if (Best)
		{
			Best->bUsed = true;
			PendingSummons.Add({ SummonClass, Best->Location });
		}
	}
}

void AMidBossCharacter::DoSummon()
{
	Multicast_SetTelegraph(false, 0.f);

	Summons.Reset();

	const FRotator Facing(0.f, GetActorRotation().Yaw, 0.f);
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;

	TArray<FVector_NetQuantize> SpawnedLocations;
	for (const FPendingSummon& Pending : PendingSummons)
	{
		const float HalfHeight = Pending.Class.GetDefaultObject()->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
		if (AEnemyCharacter* Summon = GetWorld()->SpawnActor<AEnemyCharacter>(Pending.Class, Pending.Location + FVector::UpVector * HalfHeight, Facing, Params))
		{
			Summon->OnDied.AddDynamic(this, &AMidBossCharacter::HandleSummonDied);
			Summons.Add(Summon);
			SpawnedLocations.Add(Pending.Location);
		}
	}

	PendingSummons.Reset();

	if (SummonSpawnEffect && !SpawnedLocations.IsEmpty())
	{
		Multicast_PlaySummonEffect(SpawnedLocations, true);
	}

	// 한 마리도 못 세웠으면 죽음 알림이 오지 않으므로 여기서 쿨타임을 건다. 안 걸면 쉬지 않고 소환만 시도한다.
	if (Summons.IsEmpty())
	{
		SummonReadyTime = GetWorld()->GetTimeSeconds() + SummonCooldown;
	}

	GetWorldTimerManager().SetTimer(AttackEndTimer, FTimerDelegate::CreateUObject(this, &AMidBossCharacter::FinishAttack, false), FMath::Max(SummonRecoveryTime, KINDA_SMALL_NUMBER), false);
}

void AMidBossCharacter::Multicast_PlaySummonEffect_Implementation(const TArray<FVector_NetQuantize>& Locations, bool bSpawned)
{
	UNiagaraSystem* Effect = bSpawned ? SummonSpawnEffect : SummonSpotEffect;
	const float Scale = bSpawned ? SummonSpawnEffectScale : SummonSpotEffectScale;
	if (!Effect || IsDead())
	{
		return;
	}

	for (const FVector_NetQuantize& Location : Locations)
	{
		// 바닥과 겹쳐 깜빡이지 않게 살짝 띄운다.
		UNiagaraComponent* Component = UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, Effect, FVector(Location) + FVector(0.f, 0.f, 3.f), FRotator::ZeroRotator, FVector(Scale));
		if (Component && !bSpawned)
		{
			SummonSpotComponents.Add(Component);
		}
	}
}

void AMidBossCharacter::HandleSummonDied(AEnemyCharacter* Enemy)
{
	// 마지막 한 마리가 죽은 순간부터 쿨타임을 센다.
	if (CountLivingSummons() == 0)
	{
		SummonReadyTime = GetWorld()->GetTimeSeconds() + SummonCooldown;
	}
}

void AMidBossCharacter::DoAttackHit()
{
	if (bSummoning)
	{
		DoSummon();
		return;
	}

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

	// 예비동작이 끝나는 자리(소환이 나타날 때, 끊겼을 때, 죽었을 때)라서 소환 예고도 여기서 멈춘다.
	// 방출만 멈추면 남은 입자가 사그라든 뒤 컴포넌트가 스스로 사라진다.
	for (UNiagaraComponent* Component : SummonSpotComponents)
	{
		if (IsValid(Component))
		{
			Component->Deactivate();
		}
	}
	SummonSpotComponents.Reset();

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
	bSummoning = false;
	PendingSummons.Reset();
	NextPatternTime = GetWorld()->GetTimeSeconds() + FMath::FRandRange(PatternIntervalMin, PatternIntervalMax);
}

void AMidBossCharacter::StartEntrance()
{
	bEntering = true;
	bEntranceRevealed = false;
	bEntranceFading = false;
	EntranceStartTime = GetWorld()->GetTimeSeconds();

	// 자식 컴포넌트를 끄고 켜는 데 쓰는 Visibility는 건드리지 않게 HiddenInGame으로 몸과 칼을 숨긴다.
	GetMesh()->SetHiddenInGame(true, true);

	const FVector Feet = GetActorLocation() - FVector::UpVector * GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	for (UStaticMeshComponent* Vortex : { EntranceVortexInner.Get(), EntranceVortexOuter.Get() })
	{
		Vortex->SetWorldLocation(Feet);
		// 끈 시각이 켠 시각보다 앞이면 머티리얼은 아직 꺼지지 않은 것으로 본다.
		Vortex->SetCustomPrimitiveDataFloat(0, EntranceStartTime);
		Vortex->SetCustomPrimitiveDataFloat(1, 0.f);
		Vortex->SetVisibility(true);
	}

	if (HasAuthority())
	{
		GetCharacterMovement()->DisableMovement();
	}

	// 액터 틱은 돌진할 때만 켜지므로 연출은 타이머로 매 프레임 돌린다.
	GetWorldTimerManager().SetTimer(EntranceTimer, this, &AMidBossCharacter::UpdateEntrance, 1.f / 120.f, true);
	UpdateEntrance();
}

void AMidBossCharacter::UpdateEntrance()
{
	// 머티리얼이 흩어지는 모습을 그리는 시간. M_MidBossVortex의 사그라짐 길이와 맞춘다.
	constexpr float FadeTime = 0.7f;

	const double Now = GetWorld()->GetTimeSeconds();
	const float Elapsed = Now - EntranceStartTime;
	const float Rise = FMath::InterpEaseOut(0.02f, 1.f, FMath::Clamp(Elapsed / FMath::Max(EntranceRiseTime, KINDA_SMALL_NUMBER), 0.f, 1.f), 2.f);
	const float Height = EntranceVortexHeight / 100.f * Rise;
	EntranceVortexInner->SetWorldScale3D(FVector(EntranceVortexWidth, EntranceVortexWidth, Height));
	EntranceVortexInner->SetWorldRotation(FRotator(0.f, Elapsed * EntranceSpinSpeed, 0.f));
	EntranceVortexOuter->SetWorldScale3D(FVector(EntranceVortexWidth * 1.4f, EntranceVortexWidth * 1.4f, Height * 0.8f));
	EntranceVortexOuter->SetWorldRotation(FRotator(0.f, Elapsed * EntranceSpinSpeed * 0.6f + 90.f, 0.f));

	if (!bEntranceRevealed && Elapsed >= EntranceRevealTime)
	{
		bEntranceRevealed = true;
		GetMesh()->SetHiddenInGame(false, true);
		if (EntranceRevealEffect)
		{
			UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, EntranceRevealEffect, EntranceVortexInner->GetComponentLocation(), FRotator::ZeroRotator, FVector(EntranceRevealEffectScale));
		}

		if (HasAuthority())
		{
			GetCharacterMovement()->SetMovementMode(MOVE_Walking);
			NextPatternTime = Now + PatternIntervalMin;
		}
	}

	if (!bEntranceFading && Elapsed >= EntranceDuration)
	{
		bEntranceFading = true;
		EntranceVortexInner->SetCustomPrimitiveDataFloat(1, Now);
		EntranceVortexOuter->SetCustomPrimitiveDataFloat(1, Now);
	}

	if (Elapsed >= EntranceDuration + FadeTime)
	{
		bEntering = false;
		GetWorldTimerManager().ClearTimer(EntranceTimer);
		EntranceVortexInner->SetVisibility(false);
		EntranceVortexOuter->SetVisibility(false);
	}
}
