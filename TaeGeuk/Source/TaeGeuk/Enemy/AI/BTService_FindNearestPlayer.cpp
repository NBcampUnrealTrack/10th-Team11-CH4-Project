#include "Enemy/AI/BTService_FindNearestPlayer.h"

#include "AIController.h"
#include "BehaviorTree/BehaviorTreeComponent.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "BehaviorTree/BlackboardData.h"
#include "Enemy/EnemyCharacter.h"
#include "Enemy/EnemyCombatSubsystem.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerState.h"

UBTService_FindNearestPlayer::UBTService_FindNearestPlayer()
{
	NodeName = TEXT("Find Nearest Player");
	Interval = 0.5f;
	RandomDeviation = 0.1f;
	bNotifyBecomeRelevant = true;

	// 새로 만든 BB의 Object 키는 Base Class가 Object라서 Actor로 거르면 선택할 수 없다.
	TargetKey.AddObjectFilter(this, GET_MEMBER_NAME_CHECKED(UBTService_FindNearestPlayer, TargetKey), UObject::StaticClass());
	TargetKey.SelectedKeyName = TEXT("TargetActor");
}

void UBTService_FindNearestPlayer::InitializeFromAsset(UBehaviorTree& Asset)
{
	Super::InitializeFromAsset(Asset);

	if (const UBlackboardData* BlackboardAsset = GetBlackboardAsset())
	{
		TargetKey.ResolveSelectedKey(*BlackboardAsset);
	}
}

FString UBTService_FindNearestPlayer::GetStaticDescription() const
{
	return FString::Printf(TEXT("%s\nTarget: %s"), *Super::GetStaticDescription(), *TargetKey.SelectedKeyName.ToString());
}

void UBTService_FindNearestPlayer::OnBecomeRelevant(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	Super::OnBecomeRelevant(OwnerComp, NodeMemory);

	// 첫 Interval을 기다리지 않고 바로 찾는다.
	UpdateTarget(OwnerComp);
}

void UBTService_FindNearestPlayer::TickNode(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds)
{
	Super::TickNode(OwnerComp, NodeMemory, DeltaSeconds);

	UpdateTarget(OwnerComp);
}

void UBTService_FindNearestPlayer::UpdateTarget(UBehaviorTreeComponent& OwnerComp) const
{
	const AAIController* AIController = OwnerComp.GetAIOwner();
	const AEnemyCharacter* Self = AIController ? Cast<AEnemyCharacter>(AIController->GetPawn()) : nullptr;
	UBlackboardComponent* Blackboard = OwnerComp.GetBlackboardComponent();
	const UWorld* World = OwnerComp.GetWorld();
	const AGameStateBase* GameState = World ? World->GetGameState() : nullptr;
	const UEnemyCombatSubsystem* CombatSubsystem = UWorld::GetSubsystem<UEnemyCombatSubsystem>(World);
	if (!Self || !Blackboard || !GameState || !CombatSubsystem)
	{
		return;
	}

	const FVector SelfLocation = Self->GetActorLocation();

	const AActor* CurrentTarget = Cast<AActor>(Blackboard->GetValueAsObject(TargetKey.SelectedKeyName));
	if (CurrentTarget && CombatSubsystem->IsEnemyTarget(CurrentTarget) && FVector::Dist2D(SelfLocation, CurrentTarget->GetActorLocation()) <= Self->GetLoseRadius())
	{
		return;
	}

	AActor* NearestTarget = nullptr;
	float NearestDistance = Self->GetDetectRadius();
	auto ConsiderTarget = [&](AActor* Candidate)
	{
		if (!Candidate)
		{
			return;
		}

		const float Distance = FVector::Dist2D(SelfLocation, Candidate->GetActorLocation());
		if (Distance <= NearestDistance)
		{
			NearestDistance = Distance;
			NearestTarget = Candidate;
		}
	};

	for (const APlayerState* PlayerState : GameState->PlayerArray)
	{
		ConsiderTarget(PlayerState ? PlayerState->GetPawn() : nullptr);
	}

	// 테스트 더미처럼 플레이어가 아니어도 등록된 대상은 같이 노린다.
	for (const TWeakObjectPtr<AActor>& RegisteredTarget : CombatSubsystem->GetRegisteredTargets())
	{
		ConsiderTarget(RegisteredTarget.Get());
	}

	if (NearestTarget)
	{
		Blackboard->SetValueAsObject(TargetKey.SelectedKeyName, NearestTarget);
	}
	else
	{
		Blackboard->ClearValue(TargetKey.SelectedKeyName);
	}
}
