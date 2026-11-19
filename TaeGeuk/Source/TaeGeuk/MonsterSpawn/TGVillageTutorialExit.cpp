#include "MonsterSpawn/TGVillageTutorialExit.h"

#include "Engine/GameInstance.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "UI/TGHUD.h"
#include "UI/TGTravelSubsystem.h"

ATGVillageTutorialExit::ATGVillageTutorialExit()
{
	Destination = TSoftObjectPtr<UWorld>(FSoftObjectPath(TEXT("/Game/Taegeuk/Maps/L_BossWorld.L_BossWorld")));
	// 연습 건너뛰기 안내를 막 앞에서 띄우려고 틱함(막이 걷히면 끔)
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = true;
}

void ATGVillageTutorialExit::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	ATGHUD* HUD = PC ? Cast<ATGHUD>(PC->GetHUD()) : nullptr;
	UTGSpawnHistory* History = GetGameInstance() ? GetGameInstance()->GetSubsystem<UTGSpawnHistory>() : nullptr;
	if (!HUD || !History)
	{
		return;
	}
	AActor* Target = IsValid(RoadBarrier) ? RoadBarrier.Get() : this;
	if (bOpen || bTravelling)
	{
		HUD->HideInteractPromptFor(Target);
		SetActorTickEnabled(false);
		return;
	}

	// 촌장 이야기를 들은 뒤에만 안내함(대화 전에는 막이 그대로 막고, 안내 표시는 촌장을 가리킴)
	FTGHuntQuestProgress Talk;
	const bool bTalked = History->GetQuestProgress(TEXT("PracticeTalk"), Talk) && Talk.State == ETGHuntQuestState::Completed;
	const APawn* Player = PC->GetPawn();
	bool bNear = false;
	if (bTalked && Player)
	{
		FVector Origin;
		FVector Extent;
		Target->GetActorBounds(true, Origin, Extent);
		bNear = FBox(Origin - Extent, Origin + Extent).ComputeSquaredDistanceToPoint(Player->GetActorLocation()) <= FMath::Square(SkipPromptDistance);
	}
	if (!bNear)
	{
		HUD->HideInteractPromptFor(Target);
		return;
	}
	HUD->ShowInteractPrompt(Target, NSLOCTEXT("TGVillageTutorialExit", "ExitName", "마을 어귀"),
		NSLOCTEXT("TGVillageTutorialExit", "ExitSkip", "연습 건너뛰고 떠나기"));
	// F는 HUD가 한곳에서 받아 넘김. 건너뛰면 연습 퀘스트가 '건너뜀'으로 바뀌고 QuestChanged에서 막이 걷힘
	if (HUD->ConsumeInteractPress(Target))
	{
		HUD->HideInteractPromptFor(Target);
		History->SkipPractice();
	}
}

void ATGVillageTutorialExit::BeginPlay()
{
	Super::BeginPlay();
	if (!HasAuthority() || !GetGameInstance())
	{
		SetActorTickEnabled(false);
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
