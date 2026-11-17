#include "Enemy/AI/BTTask_EnemyAttack.h"

#include "AIController.h"
#include "BehaviorTree/BehaviorTreeComponent.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "BehaviorTree/BlackboardData.h"
#include "Enemy/EnemyCharacter.h"

UBTTask_EnemyAttack::UBTTask_EnemyAttack()
{
	NodeName = TEXT("Enemy Attack");

	// 완료 이벤트를 받으려면 적마다 따로 인스턴스가 필요하다.
	bCreateNodeInstance = true;

	TargetKey.AddObjectFilter(this, GET_MEMBER_NAME_CHECKED(UBTTask_EnemyAttack, TargetKey), UObject::StaticClass());
	TargetKey.SelectedKeyName = TEXT("TargetActor");
}

EBTNodeResult::Type UBTTask_EnemyAttack::ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	const AAIController* AIController = OwnerComp.GetAIOwner();
	AEnemyCharacter* Enemy = AIController ? Cast<AEnemyCharacter>(AIController->GetPawn()) : nullptr;
	const UBlackboardComponent* Blackboard = OwnerComp.GetBlackboardComponent();
	if (!Enemy || !Blackboard)
	{
		return EBTNodeResult::Failed;
	}

	AActor* Target = Cast<AActor>(Blackboard->GetValueAsObject(TargetKey.SelectedKeyName));

	CachedOwnerComp = &OwnerComp;
	CachedEnemy = Enemy;
	Enemy->OnAttackFinished.AddDynamic(this, &UBTTask_EnemyAttack::HandleAttackFinished);

	if (!(bSpecial ? Enemy->TrySpecialAttack(Target) : Enemy->TryAttack(Target)))
	{
		Unbind();
		return EBTNodeResult::Failed;
	}

	return EBTNodeResult::InProgress;
}

EBTNodeResult::Type UBTTask_EnemyAttack::AbortTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	// 먼저 연결을 끊어야 취소로 생기는 완료 이벤트를 다시 받지 않는다.
	AEnemyCharacter* Enemy = CachedEnemy.Get();
	Unbind();

	if (Enemy)
	{
		Enemy->CancelAttack();
	}

	return EBTNodeResult::Aborted;
}

void UBTTask_EnemyAttack::InitializeFromAsset(UBehaviorTree& Asset)
{
	Super::InitializeFromAsset(Asset);

	if (const UBlackboardData* BlackboardAsset = GetBlackboardAsset())
	{
		TargetKey.ResolveSelectedKey(*BlackboardAsset);
	}
}

FString UBTTask_EnemyAttack::GetStaticDescription() const
{
	return FString::Printf(TEXT("%sTarget: %s"), bSpecial ? TEXT("Special attack\n") : TEXT(""), *TargetKey.SelectedKeyName.ToString());
}

void UBTTask_EnemyAttack::HandleAttackFinished(bool bInterrupted)
{
	UBehaviorTreeComponent* OwnerComp = CachedOwnerComp.Get();
	Unbind();

	if (OwnerComp)
	{
		FinishLatentTask(*OwnerComp, bInterrupted ? EBTNodeResult::Failed : EBTNodeResult::Succeeded);
	}
}

void UBTTask_EnemyAttack::Unbind()
{
	if (AEnemyCharacter* Enemy = CachedEnemy.Get())
	{
		Enemy->OnAttackFinished.RemoveDynamic(this, &UBTTask_EnemyAttack::HandleAttackFinished);
	}

	CachedOwnerComp.Reset();
	CachedEnemy.Reset();
}
