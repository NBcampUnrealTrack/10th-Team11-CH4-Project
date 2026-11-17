#include "Enemy/Caster/EnemyCasterCharacter.h"

#include "Enemy/Caster/EnemyGroundBlast.h"
#include "Engine/World.h"
#include "TimerManager.h"

AEnemyCasterCharacter::AEnemyCasterCharacter()
{
	AttackRange = 1200.f;
	EngageMaxDistance = 1400.f;

	// 사거리 안쪽 링에서 기다려야 공격권을 잡았을 때 다가가지 않고 바로 시전한다.
	Spacing.PreferredDistanceMin = 800.f;
	Spacing.PreferredDistanceMax = 950.f;

	// 약해서 붙으면 죽으므로 파고든 타깃에게서 달아난다.
	RetreatDistance = 450.f;
	RetreatCooldown = 3.f;

	SetEnemyTypeTag(TEXT("Caster"));
}

bool AEnemyCasterCharacter::TryAttack(AActor* Target)
{
	if (!Super::TryAttack(Target))
	{
		return false;
	}

	CastTarget = Target;
	return true;
}

void AEnemyCasterCharacter::DoAttackHit()
{
	Multicast_SetTelegraph(false, 0.f);

	const AActor* Target = CastTarget.Get();
	if (BlastClass && Target)
	{
		FVector Location = Target->GetActorLocation();

		// 가끔은 달리는 방향 앞에 깔아서 같은 방향으로 계속 뛰는 것만으로는 피할 수 없게 한다.
		if (FMath::FRand() < LeadChance)
		{
			const FVector Velocity = Target->GetVelocity();
			Location += FVector(Velocity.X, Velocity.Y, 0.f) * LeadTime;
		}

		// 타깃이 뛰어올라 있어도 장판은 바닥에 깔리게 그 자리의 지형을 찾는다.
		FHitResult Floor;
		if (GetWorld()->LineTraceSingleByObjectType(Floor, Location, Location - FVector(0.f, 0.f, 1000.f), FCollisionObjectQueryParams(ECC_WorldStatic)))
		{
			Location = Floor.ImpactPoint;
		}

		const FTransform SpawnTransform(Location);
		AEnemyGroundBlast* Blast = GetWorld()->SpawnActorDeferred<AEnemyGroundBlast>(BlastClass, SpawnTransform, this, this, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		if (Blast)
		{
			Blast->SetDamage(AttackDamage, AttackDamageTypeClass);
			Blast->FinishSpawning(SpawnTransform);
		}
	}

	GetWorldTimerManager().SetTimer(AttackEndTimer, FTimerDelegate::CreateUObject(this, &AEnemyCasterCharacter::FinishAttack, false), FMath::Max(AttackRecoveryTime, KINDA_SMALL_NUMBER), false);
}
