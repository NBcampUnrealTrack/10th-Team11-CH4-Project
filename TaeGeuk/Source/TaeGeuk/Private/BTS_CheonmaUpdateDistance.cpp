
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

	// 0.1초 간격으로 거리 및 시선 갱신
	Interval = 0.1f;
	RandomDeviation = 0.0f;

	bNotifyTick = true;
	bNotifyOnSearch = true;
}

// =====================================================
// BT 검색 시점 업데이트
// =====================================================

void UBTS_CheonmaUpdateDistance::OnSearchStart(
	FBehaviorTreeSearchData& SearchData)
{
	Super::OnSearchStart(SearchData);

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
// 거리 계산 및 플레이어 시선 갱신
// =====================================================

void UBTS_CheonmaUpdateDistance::UpdateDistance(
	UBehaviorTreeComponent& OwnerComp) const
{
	AAIController* AI = OwnerComp.GetAIOwner();

	UBlackboardComponent* BB =
		OwnerComp.GetBlackboardComponent();

	if (!IsValid(AI) || !IsValid(BB))
	{
		return;
	}

	// 현재 데스빔을 발사하고 있는지 확인
	// true라면 플레이어 방향으로 Focus를 재설정하지 않음
	const bool bDeathBeamFiring =
		BB->GetValueAsBool(
			TEXT("IsDeathBeamFiring")
		);

	APawn* Boss = AI->GetPawn();

	if (!IsValid(Boss))
	{
		// 보스가 없으면 거리값을 최대치로 설정
		BB->SetValueAsFloat(
			TEXT("DistanceToTarget"),
			BIG_NUMBER
		);

		if (!bDeathBeamFiring)
		{
			AI->ClearFocus(
				EAIFocusPriority::Gameplay
			);
		}

		return;
	}

	// =========================================
	// 천마 자신의 정보 저장
	// =========================================

	BB->SetValueAsObject(
		TEXT("SelfActor"),
		Boss
	);

	// =========================================
	// 추적 중인 플레이어 확인
	// =========================================

	AActor* Target = Cast<AActor>(
		BB->GetValueAsObject(
			TEXT("TargetActor")
		)
	);

	if (!IsValid(Target))
	{
		// 플레이어가 사라지면 거리와 위치 초기화
		BB->SetValueAsFloat(
			TEXT("DistanceToTarget"),
			BIG_NUMBER
		);

		BB->ClearValue(
			TEXT("TargetLocation")
		);

		// 데스빔 발사 중이 아닐 때만 시선 해제
		if (!bDeathBeamFiring)
		{
			AI->ClearFocus(
				EAIFocusPriority::Gameplay
			);
		}

		return;
	}

	// =========================================
	// 플레이어와 천마의 위치
	// =========================================

	const FVector TargetLocation =
		Target->GetActorLocation();

	const FVector BossLocation =
		Boss->GetActorLocation();

	// 탑다운 기준 수평 거리 계산
	const float Distance =
		FVector::Dist2D(
			BossLocation,
			TargetLocation
		);

	// =========================================
	// Blackboard 갱신
	// =========================================

	BB->SetValueAsVector(
		TEXT("TargetLocation"),
		TargetLocation
	);

	BB->SetValueAsFloat(
		TEXT("DistanceToTarget"),
		Distance
	);

	// =========================================
	// 일반 상태에서 플레이어를 바라보도록 설정
	// =========================================

	// 일반 이동, 추격, Reposition, 차징 중에는
	// 플레이어를 바라보도록 Gameplay Focus 설정
	//
	// 데스빔 발사 중에는 이미 고정된 시선을 유지하므로
	// SetFocus를 호출하지 않는다.
	if (!bDeathBeamFiring)
	{
		AI->SetFocus(
			Target,
			EAIFocusPriority::Gameplay
		);
	}
}
