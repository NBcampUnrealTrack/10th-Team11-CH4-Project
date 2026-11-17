#include "Enemy/Ranged/EnemyRangedCharacter.h"

#include "Enemy/Ranged/EnemyProjectile.h"
#include "Engine/World.h"
#include "TimerManager.h"

AEnemyRangedCharacter::AEnemyRangedCharacter()
{
	AttackRange = 1000.f;
	EngageMaxDistance = 1200.f;

	// 사거리 안쪽 링에서 기다려야 공격권을 잡았을 때 다가가지 않고 바로 던진다.
	Spacing.PreferredDistanceMin = 650.f;
	Spacing.PreferredDistanceMax = 780.f;

	// 던지는 적이라 타깃이 파고들면 거리를 다시 벌린다.
	RetreatDistance = 350.f;
	RetreatCooldown = 4.f;

	SetEnemyTypeTag(TEXT("Ranged"));
}

void AEnemyRangedCharacter::DoAttackHit()
{
	Multicast_SetTelegraph(false, 0.f);

	if (ProjectileClass)
	{
		// 시선 고정 뒤의 정면으로 쏘므로 그 뒤에 옆으로 피하면 빗나간다.
		const FRotator FireRotation(0.f, GetActorRotation().Yaw, 0.f);
		const FTransform SpawnTransform(FireRotation, GetActorLocation() + FireRotation.RotateVector(MuzzleOffset));

		// 코앞의 플레이어는 스폰 즉시 겹치므로 피해량을 먼저 넣고 스폰을 끝낸다.
		AEnemyProjectile* Projectile = GetWorld()->SpawnActorDeferred<AEnemyProjectile>(ProjectileClass, SpawnTransform, this, this, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		if (Projectile)
		{
			Projectile->SetDamage(AttackDamage, AttackDamageTypeClass);
			Projectile->FinishSpawning(SpawnTransform);
		}
	}

	GetWorldTimerManager().SetTimer(AttackEndTimer, FTimerDelegate::CreateUObject(this, &AEnemyRangedCharacter::FinishAttack, false), FMath::Max(AttackRecoveryTime, KINDA_SMALL_NUMBER), false);
}
