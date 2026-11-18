// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimNotifies/AnimNotify.h"
#include "TGAnimNotify_MontageSound.generated.h"

/**
 * 
 */
UCLASS(const, hidecategories = Object, collapsecategories, meta = (DisplayName = "TG Montage Sound"))
class TAEGEUK_API UTGAnimNotify_MontageSound : public UAnimNotify
{
	GENERATED_BODY()
public:
	virtual void Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference) override;
	virtual FString GetNotifyName_Implementation() const override;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sound") TObjectPtr<USoundBase> Sound;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sound") float VolumeMultiplier = 1.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sound") float PitchMultiplier = 1.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sound") float RandomPitch = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sound") FName AttachName = NAME_None;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sound") bool bStopOnInterrupt = true;
};
