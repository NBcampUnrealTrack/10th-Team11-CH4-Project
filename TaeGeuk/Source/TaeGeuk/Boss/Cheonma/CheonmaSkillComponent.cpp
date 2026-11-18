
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

// =====================================================
// 생성자
// =====================================================

UCheonmaSkillComponent::UCheonmaSkillComponent()
{
	PrimaryComponentTick.bCanEverTick = false;

	// 몽타주 재생을 클라이언트에 뿌리려면 복제되어야 한다.
	SetIsReplicatedByDefault(true);

	// 2페이즈 전용 마검.
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SwordMeshFinder(
		TEXT("/Game/HeavenlyDemon/Ready/Character/DemonSword/SM_CheonmaDemonSword.SM_CheonmaDemonSword")
	);

	SwordMesh = SwordMeshFinder.Object;

	static ConstructorHelpers::FObjectFinder<UAnimMontage> DeathMontageFinder(
		TEXT("/Game/HeavenlyDemon/Ready/Montage/HD_09_Cheonma_Death_Montage.HD_09_Cheonma_Death_Montage")
	);

	DeathMontage = DeathMontageFinder.Object;
}

// =====================================================
// 스킬 사용 
// =====================================================

bool UCheonmaSkillComponent::TryUseSkill(
	ECheonmaSkill Skill,
	AActor* Target)
{
	if (!GetOwner() ||
		!GetOwner()->HasAuthority() ||
		!CanUseSkill(Skill))
	{
		return false;
	}

	CurrentSkill = FindSkill(Skill);

	SetBusyKey(true);

	Multicast_PlayMontage(CurrentSkill->GetMontage());

	CurrentSkill->Activate(Target);

	return true;
}

// =====================================================
// 스킬 사용 가능 여부
// =====================================================

bool UCheonmaSkillComponent::CanUseSkill(ECheonmaSkill Skill) const
{
	return FindSkill(Skill) && !IsBusy();
}

// =====================================================
// 현재 스킬 취소 
// =====================================================

void UCheonmaSkillComponent::CancelCurrentSkill()
{
	if (CurrentSkill)
	{
		CurrentSkill->Cancel();
	}
}

// =====================================================
// 패링 처리
// =====================================================

bool UCheonmaSkillComponent::ReceiveParry(AActor* Parrier)
{
	if (!GetOwner() ||
		!GetOwner()->HasAuthority() ||
		!CurrentSkill ||
		!CurrentSkill->CanBeParried())
	{
		return false;
	}

	CurrentSkill->Deflect(DeflectStunTime);

	Multicast_Parried(Parrier);

	return true;
}

// =====================================================
// 스킬 종료
// =====================================================

void UCheonmaSkillComponent::HandleSkillFinished(
	UCheonmaSkill* Skill,
	bool bInterrupted)
{
	if (!Skill || Skill != CurrentSkill)
	{
		return;
	}

	// 종료되는 스킬의 종류를 미리 저장한다.
	const ECheonmaSkill FinishedSkillType =
		Skill->GetSkillType();

	// =========================================
	// 1. 중단된 스킬의 몽타주 정리
	// =========================================

	// 원본 동작 유지:
	// 패링이나 취소 등으로 중단된 몽타주는 멈춘다.
	if (bInterrupted)
	{
		Multicast_StopMontage(Skill->GetMontage());
	}

	// =========================================
	// 2. 스킬 종료 이벤트를 먼저 실행
	// =========================================

	// 중요:
	// CurrentSkill과 IsBusy를 아직 해제하지 않는다.
	//
	// 천마신공의 종료 콜백에서
	// 이동 타이머 정리, Root Motion 설정 복원,
	// CharacterMovement 상태 복원이 수행된다.
	//
	// 이 작업이 끝난 다음 AI 행동을 다시 허용한다.
	OnSkillFinished.Broadcast(
		FinishedSkillType,
		bInterrupted
	);

	// =========================================
	// 3. 천마신공에 한해서 이동 잔여 상태 정리
	// =========================================

	// 다른 스킬의 기존 이동 처리는 변경하지 않는다.
	if (FinishedSkillType == ECheonmaSkill::Singong)
	{
		// 스킬 정상 종료 시에도 클라이언트에
		// 몽타주 정지를 전달한다.
		//
		// 서버에서는 천마신공 종료 콜백이
		// 몽타주를 정리하지만, 클라이언트에는
		// 그 사실이 자동으로 전달되지 않을 수 있다.
		if (!bInterrupted)
		{
			Multicast_StopMontage(Skill->GetMontage());
		}

		ACharacter* OwnerCharacter =
			Cast<ACharacter>(GetOwner());

		if (OwnerCharacter)
		{
			// 이전 AI PathFollowing 요청을 취소한다.
			if (AAIController* AIController =
				Cast<AAIController>(
					OwnerCharacter->GetController()))
			{
				AIController->StopMovement();
			}

			// 이전 이동 속도가 남지 않도록 제거한다.
			if (UCharacterMovementComponent* Movement =
				OwnerCharacter->GetCharacterMovement())
			{
				Movement->StopMovementImmediately();
			}

			// 위치 확인용 로그.
			// 시작 위치로 되돌리는 코드는 사용하지 않는다.
			UE_LOG(
				LogTemp,
				Warning,
				TEXT(
					"[CheonmaSkillComponent] "
					"Singong Cleanup Complete | "
					"CurrentLocation=%s"
				),
				*OwnerCharacter->GetActorLocation().ToString()
			);
		}
	}

	// =========================================
	// 4. 모든 종료 처리가 끝난 뒤 잠금 해제
	// =========================================

	// 이 시점부터 새로운 스킬 사용이 가능하다.
	CurrentSkill = nullptr;

	// 마지막으로 BT의 일반 행동을 다시 허용한다.
	SetBusyKey(false);
}

// =====================================================
// BeginPlay 
// =====================================================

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

	// 체력 컴포넌트에 페이즈 변경 이벤트가 없어서
	// 서버에서 주기적으로 확인한다.
	if (GetOwner()->HasAuthority() && SwordMesh)
	{
		GetWorld()->GetTimerManager().SetTimer(
			SwordPhaseTimerHandle,
			this,
			&UCheonmaSkillComponent::CheckPhaseForSword,
			0.25f,
			true
		);
	}

	if (GetOwner()->HasAuthority())
	{
		if (UCheonmaHealthComponent* Health =
			GetOwner()->FindComponentByClass<UCheonmaHealthComponent>())
		{
			Health->OnCheonmaDied.AddDynamic(
				this,
				&UCheonmaSkillComponent::HandleOwnerDied
			);
		}
	}
}

// =====================================================
// EndPlay
// =====================================================

void UCheonmaSkillComponent::EndPlay(
	const EEndPlayReason::Type EndPlayReason)
{
	CancelCurrentSkill();

	GetWorld()->GetTimerManager().ClearTimer(
		SwordPhaseTimerHandle
	);

	Super::EndPlay(EndPlayReason);
}

// =====================================================
// 복제 설정
// =====================================================

void UCheonmaSkillComponent::GetLifetimeReplicatedProps(
	TArray<FLifetimeProperty>& OutLifetimeProps
) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(
		UCheonmaSkillComponent,
		bSwordDrawn
	);
}

// =====================================================
// 2페이즈 검 확인 
// ====================================================

void UCheonmaSkillComponent::CheckPhaseForSword()
{
	const UCheonmaHealthComponent* Health =
		GetOwner()->FindComponentByClass<UCheonmaHealthComponent>();

	if (!Health)
	{
		// 페이즈를 알 수 없는 보스는 검을 들지 않는다.
		GetWorld()->GetTimerManager().ClearTimer(
			SwordPhaseTimerHandle
		);

		return;
	}

	if (Health->GetCurrentPhase() < 2)
	{
		return;
	}

	GetWorld()->GetTimerManager().ClearTimer(
		SwordPhaseTimerHandle
	);

	bSwordDrawn = true;

	// 리슨 서버 호스트에서는 OnRep이 저절로 불리지 않는다.
	OnRep_SwordDrawn();
}

// =====================================================
// 검 장착
// =====================================================

void UCheonmaSkillComponent::OnRep_SwordDrawn()
{
	ACharacter* OwnerCharacter =
		Cast<ACharacter>(GetOwner());

	if (!bSwordDrawn ||
		SwordComponent ||
		!OwnerCharacter ||
		!SwordMesh)
	{
		return;
	}

	SwordComponent = NewObject<UStaticMeshComponent>(
		OwnerCharacter,
		TEXT("CheonmaSword")
	);

	SwordComponent->SetStaticMesh(SwordMesh);

	SwordComponent->SetCollisionEnabled(
		ECollisionEnabled::NoCollision
	);

	SwordComponent->SetupAttachment(
		OwnerCharacter->GetMesh(),
		SwordSocketName
	);

	SwordComponent->RegisterComponent();
}

// =====================================================
// 스킬 검색
// =====================================================

UCheonmaSkill* UCheonmaSkillComponent::FindSkill(
	ECheonmaSkill Skill
) const
{
	for (UCheonmaSkill* Candidate : Skills)
	{
		if (Candidate &&
			Candidate->GetSkillType() == Skill)
		{
			return Candidate;
		}
	}

	return nullptr;
}

// =====================================================
// Blackboard Busy 설정
// =====================================================

void UCheonmaSkillComponent::SetBusyKey(bool bBusy) const
{
	// BB에 키가 없으면 아무것도 쓰지 않는다.
	const APawn* OwnerPawn =
		Cast<APawn>(GetOwner());

	AAIController* AIController =
		OwnerPawn
		? Cast<AAIController>(OwnerPawn->GetController())
		: nullptr;

	UBlackboardComponent* Blackboard =
		AIController
		? AIController->GetBlackboardComponent()
		: nullptr;

	if (Blackboard && !BusyKeyName.IsNone())
	{
		Blackboard->SetValueAsBool(
			BusyKeyName,
			bBusy
		);
	}
}

// =====================================================
// 몽타주 재생
// =====================================================

void UCheonmaSkillComponent::Multicast_PlayMontage_Implementation(
	UAnimMontage* Montage)
{
	ACharacter* OwnerCharacter =
		Cast<ACharacter>(GetOwner());

	if (OwnerCharacter && Montage)
	{
		OwnerCharacter->PlayAnimMontage(Montage);
	}
}

// =====================================================
// 몽타주 정지 
// =====================================================

void UCheonmaSkillComponent::Multicast_StopMontage_Implementation(
	UAnimMontage* Montage)
{
	ACharacter* OwnerCharacter =
		Cast<ACharacter>(GetOwner());

	if (OwnerCharacter && Montage)
	{
		OwnerCharacter->StopAnimMontage(Montage);
	}
}

// =====================================================
// 패링 멀티캐스트 
// =====================================================

void UCheonmaSkillComponent::Multicast_Parried_Implementation(
	AActor* Parrier)
{
	// 새 몽타주를 틀면 재생 중이던 공격 몽타주는 자동으로 끊긴다.
	ACharacter* OwnerCharacter =
		Cast<ACharacter>(GetOwner());

	if (OwnerCharacter && DeflectMontage)
	{
		OwnerCharacter->PlayAnimMontage(
			DeflectMontage
		);
	}

	OnParried.Broadcast(Parrier);
}

// =====================================================
// 보스 사망 
// =====================================================

void UCheonmaSkillComponent::HandleOwnerDied()
{
	// 남은 타격 타이머가 시체에서 터지지 않게
	// 스킬부터 끊는다.
	CancelCurrentSkill();

	Multicast_PlayDeath();
}

// =====================================================
// 사망 멀티캐스트 - 원본 유지
// =====================================================

void UCheonmaSkillComponent::Multicast_PlayDeath_Implementation()
{
	ACharacter* OwnerCharacter =
		Cast<ACharacter>(GetOwner());

	if (!OwnerCharacter)
	{
		return;
	}

	// 쓰러진 보스의 서 있던 캡슐에
	// 플레이어가 걸리지 않게 한다.
	OwnerCharacter->GetCapsuleComponent()->SetCollisionEnabled(
		ECollisionEnabled::NoCollision
	);

	// 사망 후 이동 중단
	OwnerCharacter->GetCharacterMovement()->DisableMovement();

	// 새 몽타주를 틀면 재생 중이던 스킬 몽타주는
	// 자동으로 끊긴다.
	if (DeathMontage)
	{
		OwnerCharacter->PlayAnimMontage(
			DeathMontage
		);
	}
}
