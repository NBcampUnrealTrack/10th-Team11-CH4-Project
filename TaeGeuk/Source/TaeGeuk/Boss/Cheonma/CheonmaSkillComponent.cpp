#include "Boss/Cheonma/CheonmaSkillComponent.h"

#include "AIController.h"
#include "Animation/AnimMontage.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "Boss/Cheonma/CheonmaSkill.h"
#include "CheonmaHealthComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

UCheonmaSkillComponent::UCheonmaSkillComponent()
{
	PrimaryComponentTick.bCanEverTick = false;

	// 몽타주 재생을 클라이언트에 뿌리려면 복제되어야 한다.
	SetIsReplicatedByDefault(true);

	// 2페이즈 전용 마검. 쥐는 위치는 SwordSocket의 회전과 위치로 맞춰져 있다.
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SwordMeshFinder(
		TEXT("/Game/HeavenlyDemon/Ready/Character/DemonSword/SM_CheonmaDemonSword.SM_CheonmaDemonSword"));
	SwordMesh = SwordMeshFinder.Object;

	static ConstructorHelpers::FObjectFinder<UAnimMontage> DeathMontageFinder(
		TEXT("/Game/HeavenlyDemon/Ready/Montage/HD_09_Cheonma_Death_Montage.HD_09_Cheonma_Death_Montage"));
	DeathMontage = DeathMontageFinder.Object;
}

bool UCheonmaSkillComponent::TryUseSkill(ECheonmaSkill Skill, AActor* Target)
{
	if (!GetOwner() || !GetOwner()->HasAuthority() || !CanUseSkill(Skill))
	{
		return false;
	}

	CurrentSkill = FindSkill(Skill);
	SetBusyKey(true);
	Multicast_PlayMontage(CurrentSkill->GetMontage());
	CurrentSkill->Activate(Target);
	return true;
}

bool UCheonmaSkillComponent::CanUseSkill(ECheonmaSkill Skill) const
{
	return FindSkill(Skill) && !IsBusy();
}

void UCheonmaSkillComponent::CancelCurrentSkill()
{
	if (CurrentSkill)
	{
		CurrentSkill->Cancel();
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
	SetBusyKey(false);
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

	// 체력 컴포넌트에 페이즈 변경 이벤트가 없어서 서버에서 주기적으로 확인한다.
	if (GetOwner()->HasAuthority() && SwordMesh)
	{
		GetWorld()->GetTimerManager().SetTimer(
			SwordPhaseTimerHandle, this, &UCheonmaSkillComponent::CheckPhaseForSword, 0.25f, true);
	}

	if (GetOwner()->HasAuthority())
	{
		if (UCheonmaHealthComponent* Health = GetOwner()->FindComponentByClass<UCheonmaHealthComponent>())
		{
			Health->OnCheonmaDied.AddDynamic(this, &UCheonmaSkillComponent::HandleOwnerDied);
		}
	}
}

void UCheonmaSkillComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	CancelCurrentSkill();
	GetWorld()->GetTimerManager().ClearTimer(SwordPhaseTimerHandle);
	Super::EndPlay(EndPlayReason);
}

void UCheonmaSkillComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(UCheonmaSkillComponent, bSwordDrawn);
}

void UCheonmaSkillComponent::CheckPhaseForSword()
{
	const UCheonmaHealthComponent* Health = GetOwner()->FindComponentByClass<UCheonmaHealthComponent>();
	if (!Health)
	{
		// 페이즈를 알 수 없는 보스(테스트용 BP 등)는 검을 들지 않는다.
		GetWorld()->GetTimerManager().ClearTimer(SwordPhaseTimerHandle);
		return;
	}

	if (Health->GetCurrentPhase() < 2)
	{
		return;
	}

	GetWorld()->GetTimerManager().ClearTimer(SwordPhaseTimerHandle);
	bSwordDrawn = true;

	// 리슨 서버 호스트에서는 OnRep이 저절로 불리지 않는다.
	OnRep_SwordDrawn();
}

void UCheonmaSkillComponent::OnRep_SwordDrawn()
{
	ACharacter* OwnerCharacter = Cast<ACharacter>(GetOwner());
	if (!bSwordDrawn || SwordComponent || !OwnerCharacter || !SwordMesh)
	{
		return;
	}

	SwordComponent = NewObject<UStaticMeshComponent>(OwnerCharacter, TEXT("CheonmaSword"));
	SwordComponent->SetStaticMesh(SwordMesh);
	SwordComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SwordComponent->SetupAttachment(OwnerCharacter->GetMesh(), SwordSocketName);
	SwordComponent->RegisterComponent();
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

void UCheonmaSkillComponent::SetBusyKey(bool bBusy) const
{
	// BB에 키가 없으면 아무것도 쓰지 않는다.
	const APawn* OwnerPawn = Cast<APawn>(GetOwner());
	AAIController* AIController = OwnerPawn ? Cast<AAIController>(OwnerPawn->GetController()) : nullptr;
	UBlackboardComponent* Blackboard = AIController ? AIController->GetBlackboardComponent() : nullptr;
	if (Blackboard && !BusyKeyName.IsNone())
	{
		Blackboard->SetValueAsBool(BusyKeyName, bBusy);
	}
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

void UCheonmaSkillComponent::HandleOwnerDied()
{
	// 남은 타격 타이머가 시체에서 터지지 않게 스킬부터 끊는다.
	CancelCurrentSkill();
	Multicast_PlayDeath();
}

void UCheonmaSkillComponent::Multicast_PlayDeath_Implementation()
{
	ACharacter* OwnerCharacter = Cast<ACharacter>(GetOwner());
	if (!OwnerCharacter)
	{
		return;
	}

	// 쓰러진 보스의 서 있던 캡슐에 플레이어가 걸리지 않게 한다. 충돌을 끄면 바닥으로 떨어지므로 이동도 멈춘다.
	OwnerCharacter->GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	OwnerCharacter->GetCharacterMovement()->DisableMovement();

	// 새 몽타주를 틀면 재생 중이던 스킬 몽타주는 자동으로 끊긴다.
	if (DeathMontage)
	{
		OwnerCharacter->PlayAnimMontage(DeathMontage);
	}
}
