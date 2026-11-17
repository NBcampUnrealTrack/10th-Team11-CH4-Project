#include "MonsterSpawn/TGVillageTutorialExit.h"

#include "Engine/GameInstance.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "UI/TGTravelSubsystem.h"

ATGVillageTutorialExit::ATGVillageTutorialExit()
{
	Destination = TSoftObjectPtr<UWorld>(FSoftObjectPath(TEXT("/Game/Taegeuk/Maps/L_BossWorld.L_BossWorld")));
}

void ATGVillageTutorialExit::BeginPlay()
{
	Super::BeginPlay();
	if (!HasAuthority() || !GetGameInstance())
	{
		return;
	}
	OnActorBeginOverlap.AddUniqueDynamic(this, &ATGVillageTutorialExit::PlayerEntered);
	UTGSpawnHistory* History = GetGameInstance()->GetSubsystem<UTGSpawnHistory>();
	History->OnQuestChanged.AddUniqueDynamic(this, &ATGVillageTutorialExit::QuestChanged);
	FTGHuntQuestProgress Progress;
	if (History->GetQuestProgress(TEXT("PracticeGourd"), Progress))
	{
		ApplyProgress(Progress.State);
	}
}

void ATGVillageTutorialExit::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UGameInstance* Instance = GetGameInstance())
	{
		if (UTGSpawnHistory* History = Instance->GetSubsystem<UTGSpawnHistory>())
		{
			History->OnQuestChanged.RemoveDynamic(this, &ATGVillageTutorialExit::QuestChanged);
		}
	}
	Super::EndPlay(EndPlayReason);
}

void ATGVillageTutorialExit::QuestChanged(FName Id, FTGHuntQuestProgress Progress)
{
	if (Id == TEXT("PracticeGourd"))
	{
		ApplyProgress(Progress.State);
	}
}

void ATGVillageTutorialExit::ApplyProgress(ETGHuntQuestState State)
{
	if (bOpen || (State != ETGHuntQuestState::Completed && State != ETGHuntQuestState::Skipped))
	{
		return;
	}
	bOpen = true;
	if (IsValid(RoadBarrier))
	{
		RoadBarrier->SetActorHiddenInGame(true);
		RoadBarrier->SetActorEnableCollision(false);
	}
	APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	if (Player && IsOverlappingActor(Player))
	{
		PlayerEntered(this, Player);
	}
}

void ATGVillageTutorialExit::PlayerEntered(AActor* Trigger, AActor* Other)
{
	if (bOpen && !bTravelling && Other && Other == UGameplayStatics::GetPlayerPawn(this, 0))
	{
		bTravelling = true;
		UTGTravelSubsystem::TravelToWorld(this, Destination);
	}
}
