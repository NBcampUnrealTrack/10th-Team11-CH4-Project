// Fill out your copyright notice in the Description page of Project Settings.


#include "Notifies/TGAnimNotify_AttackHit.h"
#include "Animation/AnimInstance.h"
#include "Components/SkeletalMeshComponent.h"

UTGAnimNotify_AttackHit::UTGAnimNotify_AttackHit()
{
	bIsNativeBranchingPoint = true;
}
void UTGAnimNotify_AttackHit::BranchingPointNotify(FBranchingPointNotifyPayload& BranchingPointPayload)
{
	USkeletalMeshComponent* MeshComp = BranchingPointPayload.SkelMeshComponent;
	UAnimInstance* AnimInstance = MeshComp ? MeshComp->GetAnimInstance() : nullptr;
	if (!AnimInstance)
	{
		return;
	}
	AnimInstance->OnPlayMontageNotifyBegin.Broadcast(NotifyName, BranchingPointPayload);
}

FString UTGAnimNotify_AttackHit::GetNotifyName_Implementation() const
{
	return NotifyName.ToString();
}
