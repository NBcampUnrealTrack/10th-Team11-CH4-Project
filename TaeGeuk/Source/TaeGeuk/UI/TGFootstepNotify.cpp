#include "UI/TGFootstepNotify.h"
#include "UI/TGSoundSubsystem.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"

void UTGFootstepNotify::Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference)
{
	Super::Notify(MeshComp, Animation, EventReference);

	// 게임에서만 (애니메이션 편집기 미리보기는 서브시스템이 없어 조용함)
	UWorld* World = MeshComp ? MeshComp->GetWorld() : nullptr;
	if (UTGSoundSubsystem* Sound = World ? World->GetSubsystem<UTGSoundSubsystem>() : nullptr)
	{
		Sound->PlayFootstep(MeshComp, FootBone, bRun);
	}
}

FString UTGFootstepNotify::GetNotifyName_Implementation() const
{
	return FString::Printf(TEXT("발소리 %s"), FootBone == FName(TEXT("foot_r")) ? TEXT("R") : TEXT("L"));
}
