#include "Enemy/EnemyCharacter.h"

#include "AIController.h"
#include "BrainComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DrawDebugHelpers.h"
#include "Enemy/EnemyAIController.h"
#include "Enemy/EnemyCombatSubsystem.h"
#include "Engine/OverlapResult.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/RootMotionSource.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "NavigationSystem.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	// Move(1)와 Gameplay(2)보다 높아서 공격 중에는 태스크가 건 포커스를 덮어쓴다.
	const EAIFocusPriority::Type AttackFocusPriority = static_cast<EAIFocusPriority::Type>(EAIFocusPriority::Gameplay + 1);

	// 발밑 원판과 공격 범위 표시로 쓰는 엔진 기본 평면의 한 변 길이.
	const float GroundPlaneSize = 100.f;

	const FName IndicatorCosHalfAngleParameter(TEXT("CosHalfAngle"));
	const FName IndicatorFillParameter(TEXT("Fill"));
	const FName IndicatorRectParameter(TEXT("Rect"));
	const FName IndicatorRectAspectParameter(TEXT("RectAspect"));
}

AEnemyCharacter::AEnemyCharacter()
{
	// 공격 범위 표시가 보이는 동안에만 Tick을 켠다.
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;

	AIControllerClass = AEnemyAIController::StaticClass();
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;

	// 다른 파트가 ActorHasTag로 적을 가려낸다. 첫 번째는 모든 적 공통, 두 번째는 종류 태그다.
	// 자식 생성자에서 SetEnemyTypeTag로 바꾸지 않으면 기본 근접 적(Melee)으로 남는다.
	Tags.Add(TEXT("Enemy"));
	Tags.Add(TEXT("Melee"));

	// 이동 중엔 Move 포커스로 진행 방향을, 전투 이동 중엔 Gameplay 포커스로 타깃을 본다.
	bUseControllerRotationYaw = false;
	GetCharacterMovement()->bOrientRotationToMovement = false;
	GetCharacterMovement()->bUseControllerDesiredRotation = true;
	GetCharacterMovement()->RotationRate = FRotator(0.f, 540.f, 0.f);
	GetCharacterMovement()->MaxWalkSpeed = 400.f;

	// 적이 플레이어 뒤에 붙어도 카메라 암이 막혀서 당겨지지 않게 한다.
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	GetMesh()->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);

	// 크기와 머티리얼은 BeginPlay에서 넣는다.
	static ConstructorHelpers::FObjectFinder<UStaticMesh> PlaneFinder(TEXT("/Engine/BasicShapes/Plane.Plane"));
	FootRingMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("FootRingMesh"));
	FootRingMesh->SetupAttachment(GetCapsuleComponent());
	FootRingMesh->SetStaticMesh(PlaneFinder.Object);
	FootRingMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	FootRingMesh->SetCanEverAffectNavigation(false);
	FootRingMesh->SetCastShadow(false);
	FootRingMesh->bReceivesDecals = false;
	FootRingMesh->SetVisibility(false);

	AttackIndicatorMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("AttackIndicatorMesh"));
	AttackIndicatorMesh->SetupAttachment(GetCapsuleComponent());
	AttackIndicatorMesh->SetStaticMesh(PlaneFinder.Object);
	AttackIndicatorMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	AttackIndicatorMesh->SetCanEverAffectNavigation(false);
	AttackIndicatorMesh->SetCastShadow(false);
	AttackIndicatorMesh->bReceivesDecals = false;
	// 판정 반경은 월드 단위라서 액터 스케일을 타지 않게 한다.
	AttackIndicatorMesh->SetUsingAbsoluteScale(true);
	// 발밑 원이 범위 표시에 덮이지 않게 먼저 그린다.
	AttackIndicatorMesh->SetTranslucentSortPriority(-1);
	AttackIndicatorMesh->SetVisibility(false);
}

void AEnemyCharacter::SetEnemyTypeTag(FName TypeTag)
{
	// 생성자에서 Enemy, 종류 순으로 넣었다.
	Tags[1] = TypeTag;
}

void AEnemyCharacter::ScaleStats(float HealthScale, float DamageScale)
{
	MaxHealth *= HealthScale;
	AttackDamage *= DamageScale;
}

void AEnemyCharacter::BeginPlay()
{
	Super::BeginPlay();

	Health = MaxHealth;
	RunSpeed = GetCharacterMovement()->MaxWalkSpeed;

	const UCapsuleComponent* Capsule = GetCapsuleComponent();
	const FVector FeetLocation(0.f, 0.f, -Capsule->GetUnscaledCapsuleHalfHeight());

	if (FootRingMaterial)
	{
		const float RingScale = Capsule->GetUnscaledCapsuleRadius() * FootRingRadiusScale * 2.f / GroundPlaneSize;
		FootRingMesh->SetRelativeLocation(FeetLocation);
		FootRingMesh->SetRelativeScale3D(FVector(RingScale, RingScale, 1.f));
		FootRingMesh->SetMaterial(0, FootRingMaterial);
		FootRingMesh->SetVisibility(true);
	}

	if (AttackIndicatorMaterial)
	{
		AttackIndicatorMesh->SetRelativeLocation(FeetLocation);
		AttackIndicatorDynamicMaterial = AttackIndicatorMesh->CreateDynamicMaterialInstance(0, AttackIndicatorMaterial);
	}
}

void AEnemyCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (AttackIndicatorDynamicMaterial && IndicatorDuration > 0.f)
	{
		const float Elapsed = static_cast<float>(GetWorld()->GetTimeSeconds() - IndicatorStartTime);
		const float Fill = FMath::Clamp(Elapsed / IndicatorDuration, 0.f, 1.f);
		AttackIndicatorDynamicMaterial->SetScalarParameterValue(IndicatorFillParameter, Fill);
	}
}

bool AEnemyCharacter::GetAttackIndicatorShape(float& OutRadius, float& OutHalfAngle, float& OutHalfWidth) const
{
	OutRadius = AttackHitRadius;
	OutHalfAngle = AttackHitHalfAngle;
	OutHalfWidth = 0.f;
	return true;
}

void AEnemyCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UEnemyCombatSubsystem* CombatSubsystem = UWorld::GetSubsystem<UEnemyCombatSubsystem>(GetWorld()))
	{
		CombatSubsystem->RemoveEnemy(this);
	}

	GetWorldTimerManager().ClearAllTimersForObject(this);

	Super::EndPlay(EndPlayReason);
}

bool AEnemyCharacter::CanAttack(const AActor* Target) const
{
	if (bDead || bAttacking || !Target)
	{
		return false;
	}

	return FVector::Dist2D(GetActorLocation(), Target->GetActorLocation()) <= AttackRange;
}

bool AEnemyCharacter::TryAttack(AActor* Target)
{
	if (!HasAuthority() || !CanAttack(Target))
	{
		return false;
	}

	bAttacking = true;

	// 판정 방향이 정면 기준이라 공격 시작 때 타깃을 바라본다.
	const FVector ToTarget = Target->GetActorLocation() - GetActorLocation();
	const FRotator FaceRotation(0.f, ToTarget.Rotation().Yaw, 0.f);
	SetActorRotation(FaceRotation);

	AAIController* AIController = Cast<AAIController>(GetController());
	if (AIController)
	{
		AIController->StopMovement();
		// 다음 컨트롤러 Tick 전에 CMC가 이전 ControlRotation 쪽으로 되돌리지 않게 맞춰 둔다.
		AIController->SetControlRotation(FaceRotation);
		// 예비동작 동안 타깃을 따라 돌다가 LockAttackFacing에서 방향을 고정한다.
		AIController->SetFocus(Target, AttackFocusPriority);
	}

	float WindupTime = AttackHitDelay + FMath::FRand() * AttackWindupJitter;

	// 같은 플레이어에게 여러 타격이 한꺼번에 들어가지 않게 예비동작을 늘린다.
	const AEnemyAIController* EnemyController = Cast<AEnemyAIController>(AIController);
	UEnemyCombatSubsystem* CombatSubsystem = UWorld::GetSubsystem<UEnemyCombatSubsystem>(GetWorld());
	if (EnemyController && CombatSubsystem)
	{
		const FEnemyEngageRules& Rules = EnemyController->GetEngageRules();
		WindupTime = CombatSubsystem->ReserveHitDelay(Target, WindupTime, Rules.MinHitSpacing, Rules.MaxHitDelayExtension);
	}

	WindupTime = FMath::Max(WindupTime, KINDA_SMALL_NUMBER);

	Multicast_PlayAttackMontage(AttackMontage);
	Multicast_SetTelegraph(true, WindupTime);
	Multicast_PlayWindupEffect(GetWindupEffectVariant());

	float IndicatorRadius = 0.f;
	float IndicatorHalfAngle = 0.f;
	float IndicatorHalfWidth = 0.f;
	if (AttackIndicatorMaterial && GetAttackIndicatorShape(IndicatorRadius, IndicatorHalfAngle, IndicatorHalfWidth))
	{
		Multicast_ShowAttackIndicator(IndicatorRadius, IndicatorHalfAngle, IndicatorHalfWidth, WindupTime);
	}

	GetWorldTimerManager().SetTimer(AttackHitTimer, this, &AEnemyCharacter::DoAttackHit, WindupTime, false);

	const float LockDelay = WindupTime - AttackFocusLockTime;
	if (LockDelay > KINDA_SMALL_NUMBER)
	{
		GetWorldTimerManager().SetTimer(AttackLockTimer, this, &AEnemyCharacter::LockAttackFacing, LockDelay, false);
	}
	else
	{
		LockAttackFacing();
	}

	return true;
}

void AEnemyCharacter::CancelAttack()
{
	if (!bAttacking)
	{
		return;
	}

	if (bTelegraphVisible)
	{
		Multicast_SetTelegraph(false, 0.f);
	}

	Multicast_StopAttackMontage(AttackMontage);
	FinishAttack(true);
}

void AEnemyCharacter::LockAttackFacing()
{
	// 이 뒤로는 타깃을 따라 돌지 않으므로 옆으로 피하면 빗나간다.
	if (AAIController* AIController = Cast<AAIController>(GetController()))
	{
		AIController->SetFocalPoint(GetActorLocation() + GetActorForwardVector() * 10000.f, AttackFocusPriority);
	}
}

void AEnemyCharacter::DoAttackHit()
{
	Multicast_SetTelegraph(false, 0.f);

	ApplyAttackHit(AttackHitRadius, AttackHitHalfAngle, AttackDamage);

	if (AttackHitEffect)
	{
		Multicast_PlayAttackHitEffect();
	}

	GetWorldTimerManager().SetTimer(AttackEndTimer, FTimerDelegate::CreateUObject(this, &AEnemyCharacter::FinishAttack, false), FMath::Max(AttackRecoveryTime, KINDA_SMALL_NUMBER), false);
}

int32 AEnemyCharacter::ApplyAttackHit(float Radius, float HalfAngle, float Damage)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return 0;
	}

	const FVector Origin = GetActorLocation();
	const FVector Forward = GetActorForwardVector().GetSafeNormal2D();
	const float MinDot = FMath::Cos(FMath::DegreesToRadians(HalfAngle));

	TArray<FOverlapResult> Overlaps;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(EnemyAttack), false, this);
	World->OverlapMultiByObjectType(Overlaps, Origin, FQuat::Identity, FCollisionObjectQueryParams(ECC_Pawn), FCollisionShape::MakeSphere(Radius), Params);

	const UEnemyCombatSubsystem* CombatSubsystem = UWorld::GetSubsystem<UEnemyCombatSubsystem>(World);

	TArray<AActor*> HitActors;
	for (const FOverlapResult& Overlap : Overlaps)
	{
		// 플레이어(와 등록된 테스트 더미)만 맞는다. 주변의 다른 적은 휘말리지 않는다.
		APawn* Victim = Cast<APawn>(Overlap.GetActor());
		const bool bIsTarget = Victim && (CombatSubsystem ? CombatSubsystem->IsEnemyTarget(Victim) : Victim->IsPlayerControlled());
		if (!bIsTarget || HitActors.Contains(Victim))
		{
			continue;
		}

		if (HalfAngle < 180.f)
		{
			const FVector ToVictim = (Victim->GetActorLocation() - Origin).GetSafeNormal2D();
			if (FVector::DotProduct(Forward, ToVictim) < MinDot)
			{
				continue;
			}
		}

		UGameplayStatics::ApplyDamage(Victim, Damage, GetController(), this, AttackDamageTypeClass);
		HitActors.Add(Victim);
	}

	if (bDrawDebug)
	{
		const FColor Color = HitActors.Num() > 0 ? FColor::Red : FColor::Yellow;
		DrawDebugCone(World, Origin, Forward, Radius, FMath::DegreesToRadians(HalfAngle), FMath::DegreesToRadians(5.f), 16, Color, false, 1.f, 0, 2.f);
	}

	return HitActors.Num();
}

void AEnemyCharacter::FinishAttack(bool bInterrupted)
{
	if (!bAttacking)
	{
		return;
	}

	bAttacking = false;
	GetWorldTimerManager().ClearTimer(AttackHitTimer);
	GetWorldTimerManager().ClearTimer(AttackEndTimer);
	GetWorldTimerManager().ClearTimer(AttackLockTimer);

	if (AAIController* AIController = Cast<AAIController>(GetController()))
	{
		AIController->ClearFocus(AttackFocusPriority);
	}

	OnAttackFinished.Broadcast(bInterrupted);
}

bool AEnemyCharacter::CanEngage() const
{
	return !bDead && !bAttacking && !IsDashing() && GetWorld()->GetTimeSeconds() >= NextEngageTime;
}

void AEnemyCharacter::StartEngageCooldown()
{
	NextEngageTime = GetWorld()->GetTimeSeconds() + FMath::FRandRange(ReengageDelayMin, ReengageDelayMax);
}

bool AEnemyCharacter::IsInStrikeRange(const AActor* Target) const
{
	return Target && FVector::Dist2D(GetActorLocation(), Target->GetActorLocation()) <= GetStrikeRange();
}

bool AEnemyCharacter::ShouldRetreatFrom(const AActor* Target) const
{
	if (RetreatDistance <= 0.f || bDead || bAttacking || IsDashing() || !Target || GetWorld()->GetTimeSeconds() < NextRetreatTime)
	{
		return false;
	}

	return FVector::Dist2D(GetActorLocation(), Target->GetActorLocation()) <= RetreatDistance;
}

void AEnemyCharacter::StartRetreatCooldown()
{
	NextRetreatTime = GetWorld()->GetTimeSeconds() + RetreatCooldown;
}

bool AEnemyCharacter::HasLineOfSightTo(const AActor* Target) const
{
	if (!Target)
	{
		return false;
	}

	// 투사체가 지나갈 굵기로 지형만 본다. 투사체도 폰은 지나가고 지형에서만 멈춘다.
	constexpr float ProbeRadius = 20.f;
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(EnemyLineOfSight), false, this);
	return !GetWorld()->SweepTestByObjectType(GetActorLocation(), Target->GetActorLocation(), FQuat::Identity, FCollisionObjectQueryParams(ECC_WorldStatic), FCollisionShape::MakeSphere(ProbeRadius), Params);
}

bool AEnemyCharacter::TryDisengage(const AActor* Target)
{
	if (!HasAuthority() || bDead || !Target || FMath::FRand() >= DisengageChance)
	{
		return false;
	}

	// 정확히 뒤로만 빠지면 단조로워서 좌우 한쪽 대각선 뒤로 튼다.
	const FVector Away = (GetActorLocation() - Target->GetActorLocation()).GetSafeNormal2D();
	const float SideAngle = FMath::RandBool() ? DisengageSideAngle : -DisengageSideAngle;
	return StartDash(Away.RotateAngleAxis(SideAngle, FVector::UpVector), DisengageDistance, DisengageDuration, EEnemyDashKind::Backstep, MinDashDistance);
}

bool AEnemyCharacter::TryEvade(const AActor* Threat)
{
	// 휘두르는 쪽 정면 좌우 70도 안에 있어야 맞을 자리로 본다.
	constexpr float ThreatConeCos = 0.342f;

	const double Now = GetWorld()->GetTimeSeconds();
	if (!HasAuthority() || EvadeChance <= 0.f || bDead || bAttacking || IsDashing() || !Threat || Now < NextEvadeTime || Now < StaggerEndTime)
	{
		return false;
	}

	const FVector Away = GetActorLocation() - Threat->GetActorLocation();
	if (Away.Size2D() > EvadeRange || FVector::DotProduct(Threat->GetActorForwardVector().GetSafeNormal2D(), Away.GetSafeNormal2D()) < ThreatConeCos)
	{
		return false;
	}

	if (FMath::FRand() >= EvadeChance)
	{
		return false;
	}

	const float SideAngle = FMath::RandBool() ? DisengageSideAngle : -DisengageSideAngle;
	if (!StartDash(Away.GetSafeNormal2D().RotateAngleAxis(SideAngle, FVector::UpVector), DisengageDistance, DisengageDuration, EEnemyDashKind::Backstep, MinDashDistance))
	{
		return false;
	}

	NextEvadeTime = Now + EvadeCooldown;
	return true;
}

bool AEnemyCharacter::StartDash(const FVector& Direction, float Distance, float Duration, EEnemyDashKind Kind, float MinDistance)
{
	if (!HasAuthority() || bDead || IsDashing() || Distance <= 0.f || Duration <= 0.f)
	{
		return false;
	}

	const FVector DashDirection = Direction.GetSafeNormal2D();
	FVector Start = GetNavAgentLocation();

	// 벽에 붙으면 발 위치가 내비 폴리곤 밖이라 레이캐스트가 제자리에서 막힌 것으로 나온다.
	UNavigationSystemV1* NavSys = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	FNavLocation NavStart;
	if (NavSys && NavSys->ProjectPointToNavigation(Start, NavStart, INVALID_NAVEXTENT, &GetNavAgentPropertiesRef()))
	{
		Start = NavStart.Location;
	}

	// 내비 밖이나 낭떠러지로 튀지 않게 경계에서 자른다.
	float DashDistance = Distance;
	FVector NavHitLocation;
	if (UNavigationSystemV1::NavigationRaycast(this, Start, Start + DashDirection * Distance, NavHitLocation, {}, GetController()))
	{
		// 경계에 딱 붙어 멈추지 않게 조금 덜 간다.
		DashDistance = FVector::Dist2D(Start, NavHitLocation) - 10.f;
	}

	if (DashDistance <= 0.f || DashDistance < MinDistance)
	{
		return false;
	}

	// 경로 추종이 남아 있으면 대시가 끝나자마자 원래 목적지로 끌려간다.
	if (AAIController* AIController = Cast<AAIController>(GetController()))
	{
		AIController->StopMovement();
	}

	TSharedPtr<FRootMotionSource_ConstantForce> DashSource = MakeShared<FRootMotionSource_ConstantForce>();
	DashSource->InstanceName = TEXT("EnemyDash");
	DashSource->AccumulateMode = ERootMotionAccumulateMode::Override;
	DashSource->Priority = 5;
	DashSource->Force = DashDirection * (DashDistance / Duration);
	DashSource->Duration = Duration;
	DashSource->Settings.SetFlag(ERootMotionSourceSettingsFlags::IgnoreZAccumulate);
	DashSource->FinishVelocityParams.Mode = ERootMotionFinishVelocityMode::SetVelocity;
	DashSource->FinishVelocityParams.SetVelocity = FVector::ZeroVector;

	DashSourceId = GetCharacterMovement()->ApplyRootMotionSource(DashSource);
	CurrentDashKind = Kind;
	GetWorldTimerManager().SetTimer(DashEndTimer, this, &AEnemyCharacter::HandleDashEnd, Duration, false);

	Multicast_PlayDash(Kind, DashDirection);
	return true;
}

void AEnemyCharacter::StopDash(EEnemyDashKind OnlyKind)
{
	if (!IsDashing() || (OnlyKind != EEnemyDashKind::None && OnlyKind != CurrentDashKind))
	{
		return;
	}

	GetCharacterMovement()->RemoveRootMotionSourceByID(DashSourceId);
	GetWorldTimerManager().ClearTimer(DashEndTimer);
	DashSourceId = 0;
	CurrentDashKind = EEnemyDashKind::None;
}

void AEnemyCharacter::HandleDashEnd()
{
	// 루트 모션 소스는 Duration이 끝나면 CMC가 스스로 지운다.
	DashSourceId = 0;
	CurrentDashKind = EEnemyDashKind::None;
}

void AEnemyCharacter::SetMovePace(EEnemyMovePace Pace)
{
	GetCharacterMovement()->MaxWalkSpeed = Pace == EEnemyMovePace::Strafe ? Spacing.StrafeSpeed : RunSpeed;
}

// 패링 성공 시 체력 피해 없이 강제 경직
void AEnemyCharacter::ApplyParryStagger(
	AController* EventInstigator,
	AActor* DamageCauser)
{
	if (!HasAuthority() || bDead)
	{
		return;
	}

	// 기존 슈퍼아머와 경직 쿨타임을 이번 패링에 한해 무시
	const bool bPreviousSuperArmor = bSuperArmorWhileAttacking;
	const double PreviousStaggerTime = NextStaggerTime;

	bSuperArmorWhileAttacking = false;
	NextStaggerTime = 0.0;

	// 포이즈를 한 번에 소진해 기존 경직 처리 실행
	ApplyHitReaction(EventInstigator, DamageCauser, MaxPoise);

	// 기존 설정 복구
	bSuperArmorWhileAttacking = bPreviousSuperArmor;
	NextStaggerTime = FMath::Max(NextStaggerTime, PreviousStaggerTime);
}

float AEnemyCharacter::TakeDamage(float DamageAmount, const FDamageEvent& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	if (!HasAuthority() || bDead)
	{
		return 0.f;
	}

	const float ActualDamage = Super::TakeDamage(DamageAmount, DamageEvent, EventInstigator, DamageCauser);
	if (ActualDamage <= 0.f)
	{
		return 0.f;
	}

	if (HitEffect)
	{
		const APawn* InstigatorPawn = EventInstigator ? EventInstigator->GetPawn() : nullptr;
		const AActor* Attacker = InstigatorPawn ? InstigatorPawn : DamageCauser;
		const FVector ToAttacker = Attacker ? (Attacker->GetActorLocation() - GetActorLocation()).GetSafeNormal2D() : FVector::ZeroVector;
		Multicast_PlayHitEffect(ToAttacker.IsNearlyZero() ? GetActorForwardVector() : ToAttacker);
	}

	Health = FMath::Max(Health - ActualDamage, 0.f);
	if (Health <= 0.f)
	{
		Die();
	}
	else
	{
		ApplyHitReaction(EventInstigator, DamageCauser, ActualDamage);
	}

	return ActualDamage;
}

void AEnemyCharacter::ApplyHitReaction(AController* EventInstigator, AActor* DamageCauser, float Damage)
{
	const double Now = GetWorld()->GetTimeSeconds();

	APawn* InstigatorPawn = EventInstigator ? EventInstigator->GetPawn() : nullptr;
	AActor* Attacker = InstigatorPawn ? InstigatorPawn : DamageCauser;
	AEnemyAIController* EnemyController = Cast<AEnemyAIController>(GetController());
	if (EnemyController)
	{
		EnemyController->NotifyDamagedBy(Attacker);
	}

	bool bPoiseBroken = true;
	if (MaxPoise > 0.f)
	{
		// 한동안 안 맞았으면 다시 가득 찬 상태에서 깎는다.
		if (Now - LastPoiseHitTime >= PoiseResetDelay)
		{
			Poise = MaxPoise;
		}

		LastPoiseHitTime = Now;
		Poise -= Damage;
		bPoiseBroken = Poise <= 0.f;
	}

	// 경직 중의 재경직은 연쇄 한도 안에 온전한 경직 한 번이 들어갈 때만 받는다. 한도가 없으면 연타에 영구 경직이 된다.
	const bool bHealthStagger = StaggerOnceHealthRatio > 0.f;
	const bool bChained = !bHealthStagger && Now < StaggerEndTime && Now + StaggerDuration <= StaggerChainStartTime + MaxStaggerChainTime;
	const bool bStaggered = bHealthStagger
		? !bHealthStaggerUsed && Health <= MaxHealth * StaggerOnceHealthRatio
		: bPoiseBroken && !(bSuperArmorWhileAttacking && bAttacking) && (bChained || Now >= NextStaggerTime);
	if (bStaggered)
	{
		bHealthStaggerUsed = bHealthStagger;

		if (!bChained)
		{
			StaggerChainStartTime = Now;
		}

		// 같은 프레임의 BT 요청은 우선순위가 높은 경직 브랜치가 이기므로 순서는 관례로만 지킨다.
		if (EnemyController)
		{
			EnemyController->NotifyHitStun(StaggerDuration);
		}

		CancelAttack();
		// 넉백을 꺼 둔 경우에도 경직 중에 백스텝이 계속 미끄러지지 않게 먼저 멈춘다. 넉백이 새 대시를 걸 수 있는 것도 이 덕분이다.
		StopDash();

		// 연타마다 밀어내면 콤보 도중에 사거리 밖으로 나가므로 연쇄의 첫 타만 넉백한다.
		if (KnockbackDistance > 0.f && Attacker && !bChained)
		{
			StartDash(GetActorLocation() - Attacker->GetActorLocation(), KnockbackDistance, KnockbackDuration, EEnemyDashKind::Knockback, 0.f);
		}

		StaggerEndTime = Now + StaggerDuration;
		NextStaggerTime = StaggerEndTime + StaggerCooldown;
	}

	Multicast_PlayHitReact(bStaggered);
}

void AEnemyCharacter::Die()
{
	// 공격 취소가 BT 태스크를 끝내므로 BT를 멈추기 전에 먼저 정리한다.
	CancelAttack();
	StopDash();
	bDead = true;

	// BT 틱 중에 불리면 StopTree가 뒤로 미뤄져 데코레이터 반납이 늦으므로 먼저 내놓는다.
	if (UEnemyCombatSubsystem* CombatSubsystem = UWorld::GetSubsystem<UEnemyCombatSubsystem>(GetWorld()))
	{
		CombatSubsystem->ReleaseAttackSlot(this, InterruptedSlotHoldTime);
	}

	if (AAIController* AIController = Cast<AAIController>(GetController()))
	{
		AIController->StopMovement();
		if (UBrainComponent* Brain = AIController->GetBrainComponent())
		{
			Brain->StopLogic(TEXT("Dead"));
		}
	}

	OnDied.Broadcast(this);
	Multicast_Die();
	SetLifeSpan(CorpseLifeSpan);
}

void AEnemyCharacter::RestoreOverlay()
{
	GetMesh()->SetOverlayMaterial(bTelegraphVisible ? TelegraphOverlayMaterial.Get() : nullptr);
}

void AEnemyCharacter::GetWindupEffectSetup(uint8 Variant, UNiagaraSystem*& OutEffect, FName& OutSocket, FTransform& OutTransform) const
{
	OutEffect = WindupEffect;
	OutSocket = WindupEffectSocket;
	OutTransform = WindupEffectTransform;
}

void AEnemyCharacter::Multicast_PlayWindupEffect_Implementation(uint8 Variant)
{
	StopWindupEffect();

	// 예비동작이 이미 끝났거나(패킷이 늦게 온 경우) 죽었으면 틀지 않는다.
	if (bDead || !bTelegraphVisible)
	{
		return;
	}

	UNiagaraSystem* Effect = nullptr;
	FName Socket;
	FTransform EffectTransform;
	GetWindupEffectSetup(Variant, Effect, Socket, EffectTransform);
	if (!Effect)
	{
		return;
	}

	WindupEffectComponent = UNiagaraFunctionLibrary::SpawnSystemAttached(Effect, GetMesh(), Socket, EffectTransform.GetLocation(), EffectTransform.Rotator(), EffectTransform.GetScale3D(), EAttachLocation::KeepRelativeOffset, true, ENCPoolMethod::None);
}

void AEnemyCharacter::StopWindupEffect()
{
	// 바로 지우지 않고 방출만 멈춰서 남은 입자가 사그라들게 한다. 컴포넌트는 다 끝나면 스스로 사라진다.
	if (WindupEffectComponent)
	{
		WindupEffectComponent->Deactivate();
		WindupEffectComponent = nullptr;
	}
}

void AEnemyCharacter::HideAttackIndicator()
{
	AttackIndicatorMesh->SetVisibility(false);
	SetActorTickEnabled(false);
}

void AEnemyCharacter::SetAttackIndicatorShape(float Radius, float HalfAngle, float HalfWidth)
{
	if (!AttackIndicatorDynamicMaterial)
	{
		return;
	}

	// 부채꼴은 발밑이 중심인 정사각형 평면에, 직사각형은 발밑에서 정면으로 뻗는 평면에 그린다.
	const bool bRect = HalfWidth > 0.f;
	const float PlaneLength = bRect ? Radius : Radius * 2.f;
	const float PlaneWidth = bRect ? HalfWidth * 2.f : Radius * 2.f;
	AttackIndicatorMesh->SetWorldScale3D(FVector(PlaneLength / GroundPlaneSize, PlaneWidth / GroundPlaneSize, 1.f));

	// 상대 위치는 액터 스케일을 타므로 나눠서 월드 단위로 맞춘다.
	const float ForwardOffset = bRect ? Radius * 0.5f / FMath::Max(GetActorScale3D().X, KINDA_SMALL_NUMBER) : 0.f;
	AttackIndicatorMesh->SetRelativeLocation(FVector(ForwardOffset, 0.f, -GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight()));

	AttackIndicatorDynamicMaterial->SetScalarParameterValue(IndicatorRectParameter, bRect ? 1.f : 0.f);
	AttackIndicatorDynamicMaterial->SetScalarParameterValue(IndicatorRectAspectParameter, bRect ? PlaneLength / PlaneWidth : 1.f);

	// 전방위는 코사인 최솟값보다 작게 줘서 바로 뒤쪽에 틈이 생기지 않게 한다.
	const float CosHalfAngle = HalfAngle >= 180.f ? -2.f : FMath::Cos(FMath::DegreesToRadians(HalfAngle));
	AttackIndicatorDynamicMaterial->SetScalarParameterValue(IndicatorCosHalfAngleParameter, CosHalfAngle);
}

void AEnemyCharacter::Multicast_ShowAttackIndicator_Implementation(float Radius, float HalfAngle, float HalfWidth, float Duration)
{
	if (bDead || !AttackIndicatorDynamicMaterial)
	{
		return;
	}

	SetAttackIndicatorShape(Radius, HalfAngle, HalfWidth);
	AttackIndicatorDynamicMaterial->SetScalarParameterValue(IndicatorFillParameter, 0.f);

	IndicatorStartTime = GetWorld()->GetTimeSeconds();
	IndicatorDuration = Duration;

	AttackIndicatorMesh->SetVisibility(true);
	SetActorTickEnabled(true);
}

void AEnemyCharacter::Multicast_PlayAttackHitEffect_Implementation()
{
	// Unreliable이라 사망 뒤에 도착할 수 있다.
	if (bDead || !AttackHitEffect)
	{
		return;
	}

	const FTransform EffectTransform = AttackHitEffectTransform * GetActorTransform();
	UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, AttackHitEffect, EffectTransform.GetLocation(), EffectTransform.Rotator(), AttackHitEffectTransform.GetScale3D());
}

void AEnemyCharacter::Multicast_PlayAttackMontage_Implementation(UAnimMontage* Montage)
{
	// Unreliable이라 Reliable인 Multicast_Die보다 늦게 도착하면 죽음 몽타주를 덮는다.
	if (bDead)
	{
		return;
	}

	if (Montage)
	{
		PlayAnimMontage(Montage);
	}
}

void AEnemyCharacter::Multicast_StopAttackMontage_Implementation(UAnimMontage* Montage)
{
	if (Montage)
	{
		StopAnimMontage(Montage);
	}
}

void AEnemyCharacter::Multicast_SetTelegraph_Implementation(bool bActive, float WindupTime)
{
	bTelegraphVisible = bActive;

	// 히트 플래시 중이면 플래시가 끝날 때 RestoreOverlay가 맞춰 준다.
	if (!GetWorldTimerManager().IsTimerActive(HitFlashTimer))
	{
		RestoreOverlay();
	}

	if (bActive)
	{
		BP_OnTelegraphStarted(WindupTime);
	}
	else
	{
		HideAttackIndicator();
		StopWindupEffect();
		BP_OnTelegraphEnded();
	}
}

void AEnemyCharacter::Multicast_PlayDash_Implementation(EEnemyDashKind Kind, FVector_NetQuantizeNormal Direction)
{
	// Unreliable이라 Reliable인 Multicast_Die보다 늦게 도착하면 시체 위에서 재생된다.
	if (bDead)
	{
		return;
	}

	if (Kind == EEnemyDashKind::Backstep && BackstepMontage)
	{
		PlayAnimMontage(BackstepMontage);
	}

	BP_OnDash(Kind, Direction);
}

void AEnemyCharacter::Multicast_PlayHitReact_Implementation(bool bStaggered)
{
	// 순서가 보장되지 않는 Unreliable이라 사망 뒤에 도착할 수 있다.
	if (bDead)
	{
		return;
	}

	if (HitFlashMaterial)
	{
		GetMesh()->SetOverlayMaterial(HitFlashMaterial);
		GetWorldTimerManager().SetTimer(HitFlashTimer, this, &AEnemyCharacter::RestoreOverlay, FMath::Max(HitFlashTime, KINDA_SMALL_NUMBER), false);
	}

	if (bStaggered && HitReactMontage)
	{
		PlayAnimMontage(HitReactMontage);
	}

	BP_OnHitReact(bStaggered);
}

void AEnemyCharacter::Multicast_PlayHitEffect_Implementation(FVector_NetQuantizeNormal ToAttacker)
{
	if (!HitEffect)
	{
		return;
	}

	// 때린 쪽을 보는 몸통 겉면, 가슴 높이. 때린 사람의 카메라에서 몸에 가리지 않는다.
	const UCapsuleComponent* Capsule = GetCapsuleComponent();
	const FVector Location = GetActorLocation() + ToAttacker * Capsule->GetScaledCapsuleRadius() + FVector(0.f, 0.f, Capsule->GetScaledCapsuleHalfHeight() * 0.25f);
	UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, HitEffect, Location, FVector(ToAttacker).Rotation());
}

void AEnemyCharacter::Multicast_Die_Implementation()
{
	bDead = true;

	bTelegraphVisible = false;
	GetWorldTimerManager().ClearTimer(HitFlashTimer);
	GetMesh()->SetOverlayMaterial(nullptr);
	FootRingMesh->SetVisibility(false);
	HideAttackIndicator();
	StopWindupEffect();

	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	GetCharacterMovement()->DisableMovement();

	if (DeathMontage)
	{
		PlayAnimMontage(DeathMontage);
		return;
	}

	USkeletalMeshComponent* MeshComponent = GetMesh();
	MeshComponent->SetCollisionProfileName(TEXT("Ragdoll"));
	MeshComponent->SetSimulatePhysics(true);
}
