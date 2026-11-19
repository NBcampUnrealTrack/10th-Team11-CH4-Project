#include "Enemy/Charger/EnemyChargerCharacter.h"

#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Enemy/EnemyCombatSubsystem.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "NavigationSystem.h"
#include "TimerManager.h"

namespace
{
	// M_ChargerShock이 흩어지는 데 쓰는 시간보다 조금 길게 둔다.
	const float ChargeShockFadeTime = 0.25f;
}

AEnemyChargerCharacter::AEnemyChargerCharacter()
{
	// 기본 공격은 몸집에 맞춘 넓은 휘두르기다.
	AttackRange = 230.f;
	AttackHitRadius = 250.f;

	// 달라붙어서 쉬지 않고 휘두른다. 휘두르기 사이에 이만큼만 쉰다.
	ReengageDelayMin = 0.4f;
	ReengageDelayMax = 0.9f;

	// 기를 모으거나 달리는 중에 맞아도 끊기지 않는다.
	bSuperArmorWhileAttacking = true;

	// 평소에는 맞아도 버티고, 체력이 절반이 되는 순간에만 한 번 휘청인다.
	StaggerOnceHealthRatio = 0.5f;

	SetEnemyTypeTag(TEXT("Armored"));

	GetCharacterMovement()->MaxWalkSpeed = 250.f;

	ShieldMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ShieldMesh"));
	ShieldMesh->SetupAttachment(GetMesh(), TEXT("lowerarm_l"));
	ShieldMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ShieldMesh->SetCanEverAffectNavigation(false);

	ChargeShockMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ChargeShockMesh"));
	ChargeShockMesh->SetupAttachment(RootComponent);
	ChargeShockMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ChargeShockMesh->SetCanEverAffectNavigation(false);
	ChargeShockMesh->SetCastShadow(false);
	ChargeShockMesh->SetVisibility(false);
}

void AEnemyChargerCharacter::ScaleStats(float HealthScale, float DamageScale)
{
	Super::ScaleStats(HealthScale, DamageScale);
	ChargeDamage *= DamageScale;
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

	// 공격권을 쓰지 않는 트리라서 휘두르기 사이의 틈을 여기서 본다.
	return CanEngage() && Super::CanAttack(Target);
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
	const FVector End = Target->GetActorLocation();

	// 벽이나 낭떠러지가 사이에 있으면 달려 봐야 그 앞에서 멈춘다. 길에 선 다른 적은 달리는 동안 통과하므로 보지 않는다.
	FVector NavHitLocation;
	return !UNavigationSystemV1::NavigationRaycast(GetWorld(), GetNavAgentLocation(), FVector(End.X, End.Y, GetNavAgentLocation().Z), NavHitLocation, {}, GetController());
}

void AEnemyChargerCharacter::SetPassThroughAllies(bool bPassThrough)
{
	UCapsuleComponent* Capsule = GetCapsuleComponent();
	Capsule->ClearMoveIgnoreActors();
	if (!bPassThrough)
	{
		return;
	}

	// 폰끼리는 서로 막아서 무리 속에서는 돌진이 첫 걸음에 걸린다. 플레이어는 그대로 막히고 맞는다.
	for (TActorIterator<AEnemyCharacter> It(GetWorld()); It; ++It)
	{
		if (*It != this)
		{
			Capsule->IgnoreActorWhenMoving(*It, true);
		}
	}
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
	SetPassThroughAllies(true);
	if (!StartDash(GetActorForwardVector(), ChargeDistance, ChargeDuration, EEnemyDashKind::Lunge, 0.f))
	{
		// 벽에 붙어 있어서 달릴 수 없다.
		EndCharge();
		return;
	}

	bCharging = true;
	Multicast_SetChargeShock(true);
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

void AEnemyChargerCharacter::GetWindupEffectSetup(uint8 Variant, UNiagaraSystem*& OutEffect, FName& OutSocket, FTransform& OutTransform) const
{
	if (Variant == 0)
	{
		Super::GetWindupEffectSetup(Variant, OutEffect, OutSocket, OutTransform);
		return;
	}

	OutEffect = ChargeWindupEffect;
	OutSocket = ChargeWindupEffectSocket;
	OutTransform = ChargeWindupEffectTransform;
}

void AEnemyChargerCharacter::Multicast_SetChargeShock_Implementation(bool bActive)
{
	const float Now = GetWorld()->GetTimeSeconds();
	GetWorldTimerManager().ClearTimer(ChargeShockHideTimer);

	if (bActive && !IsDead())
	{
		// 꺼진 시각이 켜진 시각보다 앞이면 머티리얼은 아직 꺼지지 않은 것으로 본다.
		ChargeShockMesh->SetCustomPrimitiveDataFloat(0, Now);
		ChargeShockMesh->SetCustomPrimitiveDataFloat(1, 0.f);
		ChargeShockMesh->SetVisibility(true);
		return;
	}

	if (!ChargeShockMesh->IsVisible())
	{
		return;
	}

	// 머티리얼이 흩어지는 모습을 그릴 시간을 주고 나서 숨긴다.
	ChargeShockMesh->SetCustomPrimitiveDataFloat(1, Now);
	GetWorldTimerManager().SetTimer(ChargeShockHideTimer, FTimerDelegate::CreateWeakLambda(this, [this]()
	{
		ChargeShockMesh->SetVisibility(false);
	}), ChargeShockFadeTime, false);
}

void AEnemyChargerCharacter::EndCharge()
{
	// 돌진을 시작하지도 못하고 온 경우에는 켠 적이 없다.
	if (bCharging)
	{
		Multicast_SetChargeShock(false);
	}

	bCharging = false;
	SetPassThroughAllies(false);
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
		Multicast_SetChargeShock(false);
		SetPassThroughAllies(false);
		SetActorTickEnabled(false);
		StopDash(EEnemyDashKind::Lunge);
	}

	GetWorldTimerManager().ClearTimer(ChargeEndTimer);

	// 다음 휘두르기까지 잠깐 쉰다.
	StartEngageCooldown();

	// 돌진 값이 남아 있으면 다음 CanAttack이 근접 사거리를 보지 않는다.
	ApplyAttackValues(false);
}
