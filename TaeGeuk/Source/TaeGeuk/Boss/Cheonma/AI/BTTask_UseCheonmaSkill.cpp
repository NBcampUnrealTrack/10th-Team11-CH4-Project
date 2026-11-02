#include "Boss/Cheonma/AI/BTTask_UseCheonmaSkill.h"

#include "AIController.h"
#include "BehaviorTree/BehaviorTreeComponent.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "BehaviorTree/BlackboardData.h"
#include "Boss/Cheonma/CheonmaSkillComponent.h"

UBTTask_UseCheonmaSkill::UBTTask_UseCheonmaSkill()
{
	NodeName = TEXT("Use Cheonma Skill");

	// 완료 이벤트를 받으려면 보스마다 따로 인스턴스가 필요하다.
	bCreateNodeInstance = true;

	// BB_Cheonma의 TargetActor 키는 Base Class가 Object라서 Actor로 거르면 선택할 수 없다.
	TargetKey.AddObjectFilter(this, GET_MEMBER_NAME_CHECKED(UBTTask_UseCheonmaSkill, TargetKey), UObject::StaticClass());
	TargetKey.SelectedKeyName = TEXT("TargetActor");
}

EBTNodeResult::Type UBTTask_UseCheonmaSkill::ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	const AAIController* AIController = OwnerComp.GetAIOwner();
	const APawn* Pawn = AIController ? AIController->GetPawn() : nullptr;
	UCheonmaSkillComponent* SkillComponent = Pawn ? Pawn->FindComponentByClass<UCheonmaSkillComponent>() : nullptr;
	const UBlackboardComponent* Blackboard = OwnerComp.GetBlackboardComponent();
	if (!SkillComponent || !Blackboard)
	{
		return EBTNodeResult::Failed;
	}

	AActor* Target = Cast<AActor>(Blackboard->GetValueAsObject(TargetKey.SelectedKeyName));

	CachedOwnerComp = &OwnerComp;
	CachedSkillComponent = SkillComponent;
	SkillComponent->OnSkillFinished.AddDynamic(this, &UBTTask_UseCheonmaSkill::HandleSkillFinished);

	if (!SkillComponent->TryUseSkill(Skill, Target))
	{
		Unbind();
		return EBTNodeResult::Failed;
	}

	return EBTNodeResult::InProgress;
}

EBTNodeResult::Type UBTTask_UseCheonmaSkill::AbortTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	// 먼저 연결을 끊어야 취소로 생기는 완료 이벤트를 다시 받지 않는다.
	UCheonmaSkillComponent* SkillComponent = CachedSkillComponent.Get();
	Unbind();

	if (SkillComponent)
	{
		SkillComponent->CancelCurrentSkill();
	}

	return EBTNodeResult::Aborted;
}

void UBTTask_UseCheonmaSkill::InitializeFromAsset(UBehaviorTree& Asset)
{
	Super::InitializeFromAsset(Asset);

	if (const UBlackboardData* BlackboardAsset = GetBlackboardAsset())
	{
		TargetKey.ResolveSelectedKey(*BlackboardAsset);
	}
}

FString UBTTask_UseCheonmaSkill::GetStaticDescription() const
{
	return FString::Printf(TEXT("%s\nTarget: %s"), *UEnum::GetDisplayValueAsText(Skill).ToString(), *TargetKey.SelectedKeyName.ToString());
}

void UBTTask_UseCheonmaSkill::HandleSkillFinished(ECheonmaSkill FinishedSkill, bool bInterrupted)
{
	if (FinishedSkill != Skill)
	{
		return;
	}

	UBehaviorTreeComponent* OwnerComp = CachedOwnerComp.Get();
	Unbind();

	if (OwnerComp)
	{
		FinishLatentTask(*OwnerComp, bInterrupted ? EBTNodeResult::Failed : EBTNodeResult::Succeeded);
	}
}

void UBTTask_UseCheonmaSkill::Unbind()
{
	if (UCheonmaSkillComponent* SkillComponent = CachedSkillComponent.Get())
	{
		SkillComponent->OnSkillFinished.RemoveDynamic(this, &UBTTask_UseCheonmaSkill::HandleSkillFinished);
	}

	CachedOwnerComp.Reset();
	CachedSkillComponent.Reset();
}
