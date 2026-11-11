
#include "CombatStunComponent.h"

#include "GameFramework/Character.h"
#include "Components/SkeletalMeshComponent.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/World.h"
#include "TimerManager.h"

UCombatStunComponent::UCombatStunComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

// 경직 적용
void UCombatStunComponent::ApplyStun(float Duration)
{
	AActor* Owner = GetOwner();
	UWorld* World = GetWorld();

	if (!IsValid(Owner) || !World ||
		!Owner->HasAuthority() || Duration <= 0.0f)
		return;

	World->GetTimerManager().ClearTimer(StunTimer);

	// 이미 경직 중이면 시간만 갱신
	if (!bStunned)
	{
		bStunned = true;

		// 경직 몽타주 재생
		if (ACharacter* Character = Cast<ACharacter>(Owner))
		{
			if (USkeletalMeshComponent* Mesh = Character->GetMesh())
			{
				if (UAnimInstance* Anim = Mesh->GetAnimInstance())
				{
					if (StunMontage && Anim->Montage_Play(StunMontage) > 0.0f)
						PlayingAnimInstance = Anim;
				}
			}
		}

		// 경직 사운드 재생
		if (StunSound)
		{
			UGameplayStatics::PlaySoundAtLocation(
				Owner, StunSound, Owner->GetActorLocation());
		}

		OnStunStarted.Broadcast();
	}

	World->GetTimerManager().SetTimer(
		StunTimer,
		this,
		&UCombatStunComponent::EndStun,
		Duration,
		false
	);
}

// 경직 종료
void UCombatStunComponent::EndStun()
{
	AActor* Owner = GetOwner();

	if (!IsValid(Owner) || !Owner->HasAuthority() || !bStunned)
		return;

	if (UWorld* World = GetWorld())
		World->GetTimerManager().ClearTimer(StunTimer);

	bStunned = false;

	// 경직 몽타주만 중단
	if (UAnimInstance* Anim = PlayingAnimInstance.Get())
	{
		if (StunMontage && Anim->Montage_IsActive(StunMontage))
			Anim->Montage_Stop(0.2f, StunMontage);
	}

	PlayingAnimInstance.Reset();
	OnStunEnded.Broadcast();
}
