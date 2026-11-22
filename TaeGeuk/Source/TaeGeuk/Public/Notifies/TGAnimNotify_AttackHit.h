// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimNotifies/AnimNotify.h"
#include "TGAnimNotify_AttackHit.generated.h"

/**
 * 
 */
UCLASS(const, hidecategories = Object, collapsecategories, meta = (DisplayName = "TG Attack Hit"))
class TAEGEUK_API UTGAnimNotify_AttackHit : public UAnimNotify
{
	GENERATED_BODY()
public:
	UTGAnimNotify_AttackHit();
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Attack") float DamagePercent = 100.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Attack") FName NotifyName = TEXT("Hit");

	// 소켓에 붙은 칼 판정 상자가 이번 자세를 따라간 뒤에 판정할지 여부
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Attack")
	bool bResolveAfterPoseUpdate = false;

	virtual void BranchingPointNotify(FBranchingPointNotifyPayload& BranchingPointPayload) override;
	virtual FString GetNotifyName_Implementation() const override;
};
