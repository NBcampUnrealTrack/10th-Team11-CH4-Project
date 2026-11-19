// Fill out your copyright notice in the Description page of Project Settings.


#include "Notifies/TGAnimNotify_MontageSound.h"
#include "Kismet/GameplayStatics.h"
#include "Components/AudioComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Sound/SoundBase.h"
#include "TGPlayerCharacter.h"

void UTGAnimNotify_MontageSound::Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference)
{
	Super::Notify(MeshComp, Animation, EventReference);
	if (!Sound || !MeshComp) return;

	UAnimMontage* Montage = Cast<UAnimMontage>(Animation);
	UAnimInstance* AnimInstance = MeshComp->GetAnimInstance();

	if (Montage && AnimInstance && AnimInstance->Montage_GetIsStopped(Montage)) return;

	UAudioComponent* Audio = UGameplayStatics::SpawnSoundAttached(Sound, MeshComp, AttachName, FVector::ZeroVector,	EAttachLocation::SnapToTarget, true, VolumeMultiplier, PitchMultiplier);

	if (!Audio || !bStopOnInterrupt || !Montage) return;

	if (ATGPlayerCharacter* Player = Cast<ATGPlayerCharacter>(MeshComp->GetOwner()))
	{
		Player->RegisterMontageSound(Montage, Audio);
	}
}
FString UTGAnimNotify_MontageSound::GetNotifyName_Implementation() const
{
	return Sound ? Sound->GetName() : TEXT("NULL");
}
