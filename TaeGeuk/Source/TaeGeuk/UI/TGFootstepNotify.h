#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimNotifies/AnimNotify.h"
#include "TGFootstepNotify.generated.h"

/**
 * 발 닿는 시점
 * 울리면 발밑 표면과 걸음에 맞는 발소리를 그 발 위치에서 냄
 */
UCLASS(meta = (DisplayName = "TG 발소리"))
class TAEGEUK_API UTGFootstepNotify : public UAnimNotify
{
	GENERATED_BODY()

public:
	virtual void Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference) override;
	virtual FString GetNotifyName_Implementation() const override;

	/** 닿는 발 뼈 (foot_l · foot_r) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Footstep")
	FName FootBone = FName(TEXT("foot_l"));

	/** 달리기 걸음 여부 (눈에서는 걷기 · 달리기 소리가 다름) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Footstep")
	bool bRun = true;
};
