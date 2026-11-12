#include "Boss/Cheonma/Skills/CheonmaSkill_Singong.h"

#include "Boss/Cheonma/CheonmaSkillComponent.h"

UCheonmaSkill_Singong::UCheonmaSkill_Singong()
{
	SkillType = ECheonmaSkill::Singong;
	bParryable = true;
	HitIntervals = { 0.8f, 1.6f, 0.8f };
	FinalHitDamageType = UCheonmaDamageType_Knockdown::StaticClass();
}

UAnimMontage* UCheonmaSkill_Singong::GetMontage() const
{
	const UCheonmaSkillComponent* SkillComponent =
		GetOwnerComponent();

	// 실제 검 장착 상태 확인
	const bool bSwordEquipped =
		IsValid(SkillComponent) &&
		SkillComponent->IsSwordDrawn();

	// 검을 장착했다면 2페이즈 몽타주 사용
	if (bSwordEquipped && SwordMontage)
	{
		return SwordMontage.Get();
	}

	// 검을 장착하지 않았다면 1페이즈 몽타주 사용
	return Montage.Get();
}

void UCheonmaSkill_Singong::InitializeSkill()
{
	if (UCheonmaSkillComponent* SkillComponent = GetOwnerComponent())
	{
		SkillComponent->OnSkillFinished.AddUniqueDynamic(this, &UCheonmaSkill_Singong::HandleSkillFinished);
	}
}

void UCheonmaSkill_Singong::HandleSkillFinished(ECheonmaSkill FinishedSkill, bool bInterrupted)
{
	if (FinishedSkill == ECheonmaSkill::Ganggi)
	{
		bUseSword = true;
	}
}

void UCheonmaSkill_Singong::OnActivated()
{
	if (HitIntervals.IsEmpty())
	{
		ScheduleTimer(0.f, [this]() { Finish(false); });
		return;
	}

	ScheduleTimer(HitIntervals[0], [this]() { DoHit(0); });
}

void UCheonmaSkill_Singong::DoHit(int32 HitIndex)
{
	const bool bIsFinalHit = HitIndex == HitIntervals.Num() - 1;
	const TArray<AActor*> HitActors = ApplyHitInCone(HitRadius, HitHalfAngle, DamagePerHit, bIsFinalHit ? FinalHitDamageType : nullptr);

	// 이번 타격이 패링당했으면 남은 연타는 나가지 않는다.
	if (IsDeflected())
	{
		return;
	}

	for (AActor* HitActor : HitActors)
	{
		Knockback(HitActor, bIsFinalHit ? FinalKnockbackStrength : KnockbackStrength);
	}

	if (bIsFinalHit)
	{
		ScheduleTimer(RecoveryTime, [this]() { Finish(false); });
		return;
	}

	const int32 NextIndex = HitIndex + 1;
	ScheduleTimer(HitIntervals[NextIndex], [this, NextIndex]() { DoHit(NextIndex); });
}
