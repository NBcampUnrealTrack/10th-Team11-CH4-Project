#include "Boss/Cheonma/Skills/CheonmaSkill_Strike.h"

#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"

void UCheonmaSkill_Strike::OnActivated()
{
	ScheduleTimer(WindupTime, [this]() { DoStrike(); });
}

void UCheonmaSkill_Strike::DoStrike()
{
	const TArray<AActor*> HitActors = ApplyHitInCone(HitRadius, HitHalfAngle, Damage, DamageTypeClass);
	if (IsDeflected())
	{
		return;
	}

	for (AActor* HitActor : HitActors)
	{
		Knockback(HitActor, KnockbackStrength);
	}

	ScheduleTimer(RecoveryTime, [this]() { Finish(false); });
}

UCheonmaSkill_Gunrimbo::UCheonmaSkill_Gunrimbo()
{
	SkillType = ECheonmaSkill::Gunrimbo;
	// 몽타주에서 발이 땅에 닿는 때(2.77초) 직후.
	WindupTime = 2.85f;
	HitRadius = 900.f;
	HitHalfAngle = 180.f;
	Damage = 10.f;
	KnockbackStrength = 0.f;
}

void UCheonmaSkill_Gunrimbo::OnActivated()
{
	ScheduleTimer(WindupTime, [this]() { DoWave(0); });
}

void UCheonmaSkill_Gunrimbo::DoWave(int32 WaveIndex)
{
	const float Width = HitRadius / WaveCount;
	const TArray<AActor*> HitActors = ApplyHitInCone(Width * (WaveIndex + 1), HitHalfAngle, Damage, DamageTypeClass, Width * WaveIndex);

	if (bPushToNextWave)
	{
		// 고리 폭보다 조금 덜 밀어야 바깥 경계에 있던 플레이어도 다음 고리 안에 남는다.
		for (AActor* HitActor : HitActors)
		{
			PushOutward(HitActor, Width * 0.9f);
		}
	}

	if (WaveIndex + 1 < WaveCount)
	{
		ScheduleTimer(WaveInterval, [this, WaveIndex]() { DoWave(WaveIndex + 1); });
	}
	else
	{
		ScheduleTimer(RecoveryTime, [this]() { Finish(false); });
	}
}

void UCheonmaSkill_Gunrimbo::PushOutward(AActor* Victim, float Distance) const
{
	ACharacter* VictimCharacter = Cast<ACharacter>(Victim);
	const AActor* Owner = GetOwnerActor();
	if (!VictimCharacter || !Owner)
	{
		return;
	}

	// 다음 고리가 터지기 직전에 착지하도록 체공 시간을 간격에 맞춘다.
	// 먼저 착지하면 그 사이에 걸어서 빠져나갈 수 있다.
	const float AirTime = WaveInterval * 0.8f;
	const float Gravity = -VictimCharacter->GetCharacterMovement()->GetGravityZ();
	const FVector Direction = (Victim->GetActorLocation() - Owner->GetActorLocation()).GetSafeNormal2D();
	VictimCharacter->LaunchCharacter(Direction * (Distance / AirTime) + FVector(0.f, 0.f, Gravity * AirTime * 0.5f), true, true);
}

UCheonmaSkill_Jang::UCheonmaSkill_Jang()
{
	SkillType = ECheonmaSkill::Jang;
	WindupTime = 1.f;
	HitRadius = 600.f;
	HitHalfAngle = 35.f;
	Damage = 30.f;
	KnockbackStrength = 900.f;
}
