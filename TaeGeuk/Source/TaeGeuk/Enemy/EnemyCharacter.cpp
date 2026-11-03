#include "Enemy/EnemyCharacter.h"

#include "AIController.h"
#include "BrainComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "DrawDebugHelpers.h"
#include "Enemy/EnemyAIController.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"

AEnemyCharacter::AEnemyCharacter()
{
	PrimaryActorTick.bCanEverTick = false;

	AIControllerClass = AEnemyAIController::StaticClass();
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;

	// 이동 방향을 바라보게 한다. 공격할 때는 TryAttack에서 타깃 쪽으로 돌린다.
	bUseControllerRotationYaw = false;
	GetCharacterMovement()->bOrientRotationToMovement = true;
	GetCharacterMovement()->RotationRate = FRotator(0.f, 540.f, 0.f);
	GetCharacterMovement()->MaxWalkSpeed = 400.f;
}

void AEnemyCharacter::BeginPlay()
{
	Super::BeginPlay();

	Health = MaxHealth;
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
	SetActorRotation(FRotator(0.f, ToTarget.Rotation().Yaw, 0.f));

	Multicast_PlayAttackMontage();
	GetWorldTimerManager().SetTimer(AttackHitTimer, this, &AEnemyCharacter::DoAttackHit, FMath::Max(AttackHitDelay, KINDA_SMALL_NUMBER), false);
	return true;
}

void AEnemyCharacter::CancelAttack()
{
	if (!bAttacking)
	{
		return;
	}

	Multicast_StopAttackMontage();
	FinishAttack(true);
}

void AEnemyCharacter::DoAttackHit()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	const FVector Origin = GetActorLocation();
	const FVector Forward = GetActorForwardVector().GetSafeNormal2D();
	const float MinDot = FMath::Cos(FMath::DegreesToRadians(AttackHitHalfAngle));

	TArray<FOverlapResult> Overlaps;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(EnemyAttack), false, this);
	World->OverlapMultiByObjectType(Overlaps, Origin, FQuat::Identity, FCollisionObjectQueryParams(ECC_Pawn), FCollisionShape::MakeSphere(AttackHitRadius), Params);

	TArray<AActor*> HitActors;
	for (const FOverlapResult& Overlap : Overlaps)
	{
		// 플레이어만 맞는다. 주변의 다른 적은 휘말리지 않는다.
		APawn* Victim = Cast<APawn>(Overlap.GetActor());
		if (!Victim || !Victim->IsPlayerControlled() || HitActors.Contains(Victim))
		{
			continue;
		}

		if (AttackHitHalfAngle < 180.f)
		{
			const FVector ToVictim = (Victim->GetActorLocation() - Origin).GetSafeNormal2D();
			if (FVector::DotProduct(Forward, ToVictim) < MinDot)
			{
				continue;
			}
		}

		UGameplayStatics::ApplyDamage(Victim, AttackDamage, GetController(), this, AttackDamageTypeClass);
		HitActors.Add(Victim);
	}

	if (bDrawDebug)
	{
		const FColor Color = HitActors.Num() > 0 ? FColor::Red : FColor::Yellow;
		DrawDebugCone(World, Origin, Forward, AttackHitRadius, FMath::DegreesToRadians(AttackHitHalfAngle), FMath::DegreesToRadians(5.f), 16, Color, false, 1.f, 0, 2.f);
	}

	GetWorldTimerManager().SetTimer(AttackEndTimer, FTimerDelegate::CreateUObject(this, &AEnemyCharacter::FinishAttack, false), FMath::Max(AttackRecoveryTime, KINDA_SMALL_NUMBER), false);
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
	OnAttackFinished.Broadcast(bInterrupted);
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

	Health = FMath::Max(Health - ActualDamage, 0.f);
	if (Health <= 0.f)
	{
		Die();
	}

	return ActualDamage;
}

void AEnemyCharacter::Die()
{
	// 공격 취소가 BT 태스크를 끝내므로 BT를 멈추기 전에 먼저 정리한다.
	CancelAttack();
	bDead = true;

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

void AEnemyCharacter::Multicast_PlayAttackMontage_Implementation()
{
	if (AttackMontage)
	{
		PlayAnimMontage(AttackMontage);
	}
}

void AEnemyCharacter::Multicast_StopAttackMontage_Implementation()
{
	if (AttackMontage)
	{
		StopAnimMontage(AttackMontage);
	}
}

void AEnemyCharacter::Multicast_Die_Implementation()
{
	bDead = true;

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
