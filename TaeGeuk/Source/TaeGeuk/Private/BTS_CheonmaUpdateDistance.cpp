
#include "BTS_CheonmaUpdateDistance.h"

// AI Controller
#include "AIController.h"

// Behavior Tree
#include "BehaviorTree/BehaviorTreeComponent.h"
#include "BehaviorTree/BehaviorTreeTypes.h"
#include "BehaviorTree/BlackboardComponent.h"

// Actor
#include "GameFramework/Actor.h"
#include "GameFramework/Pawn.h"

// =====================================================
// 생성자
// =====================================================

UBTS_CheonmaUpdateDistance::UBTS_CheonmaUpdateDistance()
{
	NodeName = TEXT("Cheonma Update Distance");

	// 0.1초마다 목표 거리를 갱신한다.
	// 매 프레임 계산할 필요는 없으므로 비용 절약
	Interval = 0.1f;
	RandomDeviation = 0.0f;

	bNotifyTick = true;

	// 분기 검사 직전에도 최신 거리로 갱신
	bNotifyOnSearch = true;
}

// =====================================================
// BT 검색 시점 업데이트
// =====================================================

void UBTS_CheonmaUpdateDistance::OnSearchStart(
	FBehaviorTreeSearchData& SearchData)
{
	Super::OnSearchStart(SearchData);

	// 첫 번째 거리 검사 전에 값이 갱신되도록 처리
	UpdateDistance(SearchData.OwnerComp);
}

// =====================================================
// 주기적 업데이트
// =====================================================

void UBTS_CheonmaUpdateDistance::TickNode(
	UBehaviorTreeComponent& OwnerComp,
	uint8* NodeMemory,
	float DeltaSeconds)
{
	Super::TickNode(
		OwnerComp,
		NodeMemory,
		DeltaSeconds
	);

	UpdateDistance(OwnerComp);
}

// =====================================================
// 실제 거리 계산
// =====================================================

void UBTS_CheonmaUpdateDistance::UpdateDistance(
	UBehaviorTreeComponent& OwnerComp) const
{
	AAIController* AI = OwnerComp.GetAIOwner();

	UBlackboardComponent* BB =
		OwnerComp.GetBlackboardComponent();

	if (!AI || !BB)
	{
		return;
	}

	APawn* Boss = AI->GetPawn();

	if (!IsValid(Boss))
	{
		// 천마가 없으면 잘못된 거리 판정 방지
		BB->SetValueAsFloat(
			TEXT("DistanceToTarget"),
			BIG_NUMBER
		);
		return;
	}

	// AI 자신을 블랙보드에 저장
	BB->SetValueAsObject(
		TEXT("SelfActor"),
		Boss
	);

	// 현재 추적 중인 플레이어
	AActor* Target = Cast<AActor>(
		BB->GetValueAsObject(TEXT("TargetActor"))
	);

	if (!IsValid(Target))
	{
		// 목표가 없다면 매우 먼 거리로 처리
		// 실제 공격에는 TargetActor Is Set도 필요
		BB->SetValueAsFloat(
			TEXT("DistanceToTarget"),
			BIG_NUMBER
		);

		BB->ClearValue(TEXT("TargetLocation"));
		return;
	}

	// 플레이어의 현재 월드 위치
	const FVector TargetLocation =
		Target->GetActorLocation();

	// 천마의 현재 월드 위치
	const FVector BossLocation =
		Boss->GetActorLocation();

	// 탑다운 전투이므로 수평(XY) 거리 사용
	const float Distance =
		FVector::Dist2D(
			BossLocation,
			TargetLocation
		);

	// Blackboard에 목표 위치 저장
	BB->SetValueAsVector(
		TEXT("TargetLocation"),
		TargetLocation
	);

	// Blackboard에 실제 거리 저장
	BB->SetValueAsFloat(
		TEXT("DistanceToTarget"),
		Distance
	);
}
