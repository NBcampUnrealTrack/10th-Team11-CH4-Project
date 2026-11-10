#include "Civilian/CivilianAIController.h"

#include "Civilian/CivilianCharacter.h"
#include "Navigation/PathFollowingComponent.h"
#include "NavigationSystem.h"
#include "TimerManager.h"

void ACivilianAIController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);

	HomeLocation = InPawn->GetActorLocation();

	// 첫 출발을 흩어 두어 여러 명이 같은 프레임에 몰려 경로를 찾지 않게 한다.
	ScheduleNextRun(FMath::FRandRange(0.1f, 1.f));
}

void ACivilianAIController::OnMoveCompleted(FAIRequestID RequestID, const FPathFollowingResult& Result)
{
	Super::OnMoveCompleted(RequestID, Result);

	const ACivilianCharacter* Civilian = GetPawn<ACivilianCharacter>();
	ScheduleNextRun(Civilian ? Civilian->PickPauseTime() : 1.f);
}

void ACivilianAIController::RunToNextPoint()
{
	// 너무 가까운 지점이 뽑히면 제자리에서 종종거리므로 몇 번 다시 뽑는다.
	constexpr int32 MaxTries = 4;
	constexpr float MinRunDistance = 300.f;
	constexpr float AcceptanceRadius = 40.f;
	constexpr float RetryDelay = 1.f;

	const ACivilianCharacter* Civilian = GetPawn<ACivilianCharacter>();
	UNavigationSystemV1* NavSys = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	if (!Civilian || !NavSys)
	{
		return;
	}

	const FVector SelfLocation = Civilian->GetActorLocation();
	FNavLocation Destination;
	bool bFound = false;
	for (int32 Try = 0; Try < MaxTries; ++Try)
	{
		if (!NavSys->GetRandomReachablePointInRadius(HomeLocation, Civilian->GetRunRadius(), Destination))
		{
			break;
		}

		bFound = true;
		if (FVector::Dist2D(SelfLocation, Destination.Location) >= MinRunDistance)
		{
			break;
		}
	}

	if (!bFound)
	{
		// 놓인 자리가 내비메시 밖이거나 내비메시가 아직 안 만들어졌다.
		ScheduleNextRun(RetryDelay);
		return;
	}

	// 실패해도 OnMoveCompleted가 불려서 다음 달리기가 예약된다.
	MoveToLocation(Destination.Location, AcceptanceRadius);
}

void ACivilianAIController::ScheduleNextRun(float Delay)
{
	GetWorldTimerManager().SetTimer(NextRunTimer, this, &ACivilianAIController::RunToNextPoint, FMath::Max(Delay, KINDA_SMALL_NUMBER), false);
}
