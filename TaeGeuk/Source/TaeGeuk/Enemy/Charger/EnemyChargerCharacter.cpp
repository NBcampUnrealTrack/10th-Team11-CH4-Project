#include "Enemy/Charger/EnemyChargerCharacter.h"

#include "Enemy/EnemyCombatSubsystem.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "NavigationSystem.h"
#include "TimerManager.h"

AEnemyChargerCharacter::AEnemyChargerCharacter()
{
	// 기본 공격은 몸집에 맞춘 넓은 휘두르기다.
	AttackRange = 230.f;
	AttackHitRadius = 250.f;
	EngageMaxDistance = 1100.f;

	// 돌진 거리 안에서 기다린다. 육중한 적이라 맴돌지 않고 서서 노려본다.
	Spacing.PreferredDistanceMin = 500.f;
	Spacing.PreferredDistanceMax = 650.f;
	Spacing.HoldStillChance = 1.f;

	// 혼자 들어와야 돌진하는 길이 다른 적의 공격과 겹치지 않는다.
	AttackSlotCost = 2;

	// 기를 모으거나 달리는 중에 맞아도 끊기지 않는다.
	bSuperArmorWhileAttacking = true;

	// 달려 나간 뒤 다시 뒤로 빠지면 빈틈이 사라진다.
	DisengageChance = 0.f;

	GetCharacterMovement()->MaxWalkSpeed = 250.f;
}

void AEnemyChargerCharacter::BeginPlay()
{
	Super::BeginPlay();

	MeleeMontage = AttackMontage;
	MeleeHitDelay = AttackHitDelay;
	MeleeFocusLockTime = AttackFocusLockTime;

	OnAttackFinished.AddDynamic(this, &AEnemyChargerCharacter::HandleAttackFinished);
}

void AEnemyChargerCharacter::ApplyAttackValues(bool bCharge)
{
	bChargeAttack = bCharge;
	AttackMontage = bCharge ? ChargeMontage : MeleeMontage;
	AttackHitDelay = bCharge ? ChargeWindupTime : MeleeHitDelay;
	AttackFocusLockTime = bCharge ? ChargeFocusLockTime : MeleeFocusLockTime;
}

bool AEnemyChargerCharacter::CanAttack(const AActor* Target) const
{
	// 돌진은 근접 사거리 밖에서 시작하므로 부모의 사거리 검사를 건너뛴다. 거리는 CanSpecialAttack이 이미 봤다.
	if (bChargeAttack)
	{
		return !IsDead() && !IsAttacking() && Target;
	}

	return Super::CanAttack(Target);
}

bool AEnemyChargerCharacter::TryAttack(AActor* Target)
{
	if (IsAttacking())
	{
		return false;
	}

	ApplyAttackValues(false);
	return Super::TryAttack(Target);
}

bool AEnemyChargerCharacter::CanSpecialAttack(const AActor* Target) const
{
	if (IsDead() || IsAttacking() || IsDashing() || !Target || GetWorld()->GetTimeSeconds() < NextChargeTime)
	{
		return false;
	}

	const float Distance = FVector::Dist2D(GetActorLocation(), Target->GetActorLocation());
	return Distance >= ChargeMinDistance && Distance <= ChargeMaxDistance && IsChargeLaneClear(Target);
}

bool AEnemyChargerCharacter::TrySpecialAttack(AActor* Target)
{
	if (!HasAuthority() || !CanSpecialAttack(Target))
	{
		return false;
	}

	ApplyAttackValues(true);
	if (!Super::TryAttack(Target))
	{
		ApplyAttackValues(false);
		return false;
	}

	NextChargeTime = GetWorld()->GetTimeSeconds() + ChargeCooldown;
	return true;
}

bool AEnemyChargerCharacter::IsChargeLaneClear(const AActor* Target) const
{
	const FVector Start = GetActorLocation();
	const FVector End = Target->GetActorLocation();

	// 벽이나 낭떠러지가 사이에 있으면 달려 봐야 그 앞에서 멈춘다.
	FVector NavHitLocation;
	if (UNavigationSystemV1::NavigationRaycast(GetWorld(), GetNavAgentLocation(), FVector(End.X, End.Y, GetNavAgentLocation().Z), NavHitLocation, {}, GetController()))
	{
		return false;
	}

	// 폰끼리는 서로 막으므로 다른 적이 길에 서 있으면 거기서 걸린다.
	TArray<FHitResult> Hits;
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(EnemyChargeLane), false, this);
	GetWorld()->SweepMultiByObjectType(Hits, Start, End, FQuat::Identity, FCollisionObjectQueryParams(ECC_Pawn), FCollisionShape::MakeSphere(ChargeHalfWidth * 0.5f), Params);
	for (const FHitResult& Hit : Hits)
	{
		if (Hit.GetActor() != Target && Cast<AEnemyCharacter>(Hit.GetActor()))
		{
			return false;
		}
	}

	return true;
}

bool AEnemyChargerCharacter::GetAttackIndicatorShape(float& OutRadius, float& OutHalfAngle, float& OutHalfWidth) const
{
	if (!bChargeAttack)
	{
		return Super::GetAttackIndicatorShape(OutRadius, OutHalfAngle, OutHalfWidth);
	}

	// 멈춘 자리에서도 몸 앞쪽은 맞으므로 그만큼 더 길게 그린다.
	OutRadius = ChargeDistance + ChargeHalfWidth;
	OutHalfAngle = 0.f;
	OutHalfWidth = ChargeHalfWidth;
	return true;
}

void AEnemyChargerCharacter::DoAttackHit()
{
	if (!bChargeAttack)
	{
		Super::DoAttackHit();
		return;
	}

	Multicast_SetTelegraph(false, 0.f);

	LastChargeLocation = GetActorLocation();
	if (!StartDash(GetActorForwardVector(), ChargeDistance, ChargeDuration, EEnemyDashKind::Lunge, 0.f))
	{
		// 벽에 붙어 있어서 달릴 수 없다.
		EndCharge();
		return;
	}

	bCharging = true;
	SetActorTickEnabled(true);
	GetWorldTimerManager().SetTimer(ChargeEndTimer, this, &AEnemyChargerCharacter::EndCharge, ChargeDuration, false);
}

void AEnemyChargerCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (bCharging && ApplyChargeHits())
	{
		EndCharge();
	}
}

bool AEnemyChargerCharacter::ApplyChargeHits()
{
	UWorld* World = GetWorld();
	const UEnemyCombatSubsystem* CombatSubsystem = UWorld::GetSubsystem<UEnemyCombatSubsystem>(World);
	if (!World || !CombatSubsystem)
	{
		return false;
	}

	const FVector Start = LastChargeLocation;
	const FVector End = GetActorLocation();
	LastChargeLocation = End;

	// 프레임이 낮아도 지나온 길에 빈 곳이 없게 폭의 절반마다 한 번씩 검사한다.
	const int32 Steps = FMath::Max(FMath::CeilToInt32(FVector::Dist(Start, End) / FMath::Max(ChargeHalfWidth, 1.f)), 1);
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(EnemyCharge), false, this);

	TArray<AActor*> HitActors;
	for (int32 Step = 1; Step <= Steps; ++Step)
	{
		TArray<FOverlapResult> Overlaps;
		const FVector Point = FMath::Lerp(Start, End, static_cast<float>(Step) / Steps);
		World->OverlapMultiByObjectType(Overlaps, Point, FQuat::Identity, FCollisionObjectQueryParams(ECC_Pawn), FCollisionShape::MakeSphere(ChargeHalfWidth), Params);

		for (const FOverlapResult& Overlap : Overlaps)
		{
			AActor* Victim = Overlap.GetActor();
			if (CombatSubsystem->IsEnemyTarget(Victim))
			{
				HitActors.AddUnique(Victim);
			}
		}
	}

	for (AActor* Victim : HitActors)
	{
		UGameplayStatics::ApplyDamage(Victim, ChargeDamage, GetController(), this, AttackDamageTypeClass);

		ACharacter* VictimCharacter = Cast<ACharacter>(Victim);
		if (VictimCharacter && ChargeKnockback > 0.f)
		{
			const FVector Direction = (Victim->GetActorLocation() - End).GetSafeNormal2D();
			VictimCharacter->LaunchCharacter(Direction * ChargeKnockback + FVector(0.f, 0.f, ChargeKnockback * 0.25f), true, true);
		}
	}

	return HitActors.Num() > 0;
}

void AEnemyChargerCharacter::EndCharge()
{
	bCharging = false;
	SetActorTickEnabled(false);
	GetWorldTimerManager().ClearTimer(ChargeEndTimer);
	StopDash(EEnemyDashKind::Lunge);

	GetWorldTimerManager().SetTimer(AttackEndTimer, FTimerDelegate::CreateUObject(this, &AEnemyChargerCharacter::FinishAttack, false), FMath::Max(ChargeRecoveryTime, KINDA_SMALL_NUMBER), false);
}

void AEnemyChargerCharacter::HandleAttackFinished(bool bInterrupted)
{
	// 달리는 중에 죽거나 취소되면 EndCharge를 거치지 않는다.
	if (bCharging)
	{
		bCharging = false;
		SetActorTickEnabled(false);
		StopDash(EEnemyDashKind::Lunge);
	}

	GetWorldTimerManager().ClearTimer(ChargeEndTimer);

	// 돌진 값이 남아 있으면 다음 CanAttack이 근접 사거리를 보지 않는다.
	ApplyAttackValues(false);
}
