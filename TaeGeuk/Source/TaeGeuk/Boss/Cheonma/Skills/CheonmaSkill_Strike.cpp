#include "Boss/Cheonma/Skills/CheonmaSkill_Strike.h"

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
	Cooldown = 20.f;
	MaxRange = 400.f;
	WindupTime = 3.f;
	HitRadius = 500.f;
	HitHalfAngle = 180.f;
	Damage = 30.f;
	KnockbackStrength = 1200.f;
}

UCheonmaSkill_Jang::UCheonmaSkill_Jang()
{
	SkillType = ECheonmaSkill::Jang;
	Cooldown = 12.f;
	MaxRange = 500.f;
	WindupTime = 1.f;
	HitRadius = 600.f;
	HitHalfAngle = 35.f;
	Damage = 30.f;
}

UCheonmaSkill_Geom::UCheonmaSkill_Geom()
{
	SkillType = ECheonmaSkill::Geom;
	Cooldown = 12.f;
	MaxRange = 1500.f;
	WindupTime = 1.f;
	HitRadius = 1500.f;
	HitHalfAngle = 90.f;
	Damage = 30.f;
}
