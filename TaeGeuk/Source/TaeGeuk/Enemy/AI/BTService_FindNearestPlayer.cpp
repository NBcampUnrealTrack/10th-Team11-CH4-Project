#include "Enemy/AI/BTService_FindNearestPlayer.h"

#include "AIController.h"
#include "BehaviorTree/BehaviorTreeComponent.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "BehaviorTree/BlackboardData.h"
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
	return FString::Printf(TEXT("%s\nTarget: %s, Detect %.0f / Lose %.0f"), *Super::GetStaticDescription(), *TargetKey.SelectedKeyName.ToString(), DetectRadius, LoseRadius);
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
	const APawn* Self = AIController ? AIController->GetPawn() : nullptr;
	UBlackboardComponent* Blackboard = OwnerComp.GetBlackboardComponent();
	const UWorld* World = OwnerComp.GetWorld();
	const AGameStateBase* GameState = World ? World->GetGameState() : nullptr;
	if (!Self || !Blackboard || !GameState)
	{
		return;
	}

	const FVector SelfLocation = Self->GetActorLocation();

	const APawn* CurrentTarget = Cast<APawn>(Blackboard->GetValueAsObject(TargetKey.SelectedKeyName));
	if (CurrentTarget && CurrentTarget->IsPlayerControlled() && FVector::Dist2D(SelfLocation, CurrentTarget->GetActorLocation()) <= LoseRadius)
	{
		return;
	}

	APawn* NearestPawn = nullptr;
	float NearestDistance = DetectRadius;
	for (const APlayerState* PlayerState : GameState->PlayerArray)
	{
		APawn* PlayerPawn = PlayerState ? PlayerState->GetPawn() : nullptr;
		if (!PlayerPawn)
		{
			continue;
		}

		const float Distance = FVector::Dist2D(SelfLocation, PlayerPawn->GetActorLocation());
		if (Distance <= NearestDistance)
		{
			NearestDistance = Distance;
			NearestPawn = PlayerPawn;
		}
	}

	if (NearestPawn)
	{
		Blackboard->SetValueAsObject(TargetKey.SelectedKeyName, NearestPawn);
	}
	else
	{
		Blackboard->ClearValue(TargetKey.SelectedKeyName);
	}
}
