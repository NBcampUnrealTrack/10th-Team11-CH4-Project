#include "Boss/Cheonma/CheonmaSkillComponent.h"

#include "Animation/AnimMontage.h"
#include "Boss/Cheonma/CheonmaSkill.h"
#include "GameFramework/Character.h"

UCheonmaSkillComponent::UCheonmaSkillComponent()
{
	PrimaryComponentTick.bCanEverTick = false;

	// 몽타주 재생을 클라이언트에 뿌리려면 복제되어야 한다.
	SetIsReplicatedByDefault(true);
}

bool UCheonmaSkillComponent::TryUseSkill(ECheonmaSkill Skill, AActor* Target)
{
	if (!GetOwner() || !GetOwner()->HasAuthority() || !CanUseSkill(Skill, Target))
	{
		return false;
	}

	CurrentSkill = FindSkill(Skill);
	Multicast_PlayMontage(CurrentSkill->GetMontage());
	CurrentSkill->Activate(Target);
	return true;
}

bool UCheonmaSkillComponent::CanUseSkill(ECheonmaSkill Skill, const AActor* Target) const
{
	const UCheonmaSkill* FoundSkill = FindSkill(Skill);
	return FoundSkill && !IsBusy() && FoundSkill->IsReady() && FoundSkill->IsInRange(Target);
}

void UCheonmaSkillComponent::CancelCurrentSkill()
{
	if (CurrentSkill)
	{
		CurrentSkill->Cancel();
	}
}

void UCheonmaSkillComponent::ResetCooldown(ECheonmaSkill Skill)
{
	if (UCheonmaSkill* FoundSkill = FindSkill(Skill))
	{
		FoundSkill->ResetCooldown();
	}
}

bool UCheonmaSkillComponent::ReceiveParry(AActor* Parrier)
{
	if (!GetOwner() || !GetOwner()->HasAuthority() || !CurrentSkill || !CurrentSkill->CanBeParried())
	{
		return false;
	}

	CurrentSkill->Deflect(DeflectStunTime);
	Multicast_Parried(Parrier);
	return true;
}

void UCheonmaSkillComponent::HandleSkillFinished(UCheonmaSkill* Skill, bool bInterrupted)
{
	if (!Skill || Skill != CurrentSkill)
	{
		return;
	}

	CurrentSkill = nullptr;
	if (bInterrupted)
	{
		Multicast_StopMontage(Skill->GetMontage());
	}

	OnSkillFinished.Broadcast(Skill->GetSkillType(), bInterrupted);
}

void UCheonmaSkillComponent::BeginPlay()
{
	Super::BeginPlay();

	for (UCheonmaSkill* Skill : Skills)
	{
		if (Skill)
		{
			Skill->InitializeSkill();
		}
	}
}

void UCheonmaSkillComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	CancelCurrentSkill();
	Super::EndPlay(EndPlayReason);
}

UCheonmaSkill* UCheonmaSkillComponent::FindSkill(ECheonmaSkill Skill) const
{
	for (UCheonmaSkill* Candidate : Skills)
	{
		if (Candidate && Candidate->GetSkillType() == Skill)
		{
			return Candidate;
		}
	}
	return nullptr;
}

void UCheonmaSkillComponent::Multicast_PlayMontage_Implementation(UAnimMontage* Montage)
{
	ACharacter* OwnerCharacter = Cast<ACharacter>(GetOwner());
	if (OwnerCharacter && Montage)
	{
		OwnerCharacter->PlayAnimMontage(Montage);
	}
}

void UCheonmaSkillComponent::Multicast_StopMontage_Implementation(UAnimMontage* Montage)
{
	ACharacter* OwnerCharacter = Cast<ACharacter>(GetOwner());
	if (OwnerCharacter && Montage)
	{
		OwnerCharacter->StopAnimMontage(Montage);
	}
}

void UCheonmaSkillComponent::Multicast_Parried_Implementation(AActor* Parrier)
{
	// 새 몽타주를 틀면 재생 중이던 공격 몽타주는 자동으로 끊긴다.
	ACharacter* OwnerCharacter = Cast<ACharacter>(GetOwner());
	if (OwnerCharacter && DeflectMontage)
	{
		OwnerCharacter->PlayAnimMontage(DeflectMontage);
	}

	OnParried.Broadcast(Parrier);
}
