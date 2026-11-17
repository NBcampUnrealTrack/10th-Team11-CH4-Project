#include "MonsterSpawn/TGFieldExitSubsystem.h"

#include "Components/BrushComponent.h"
#include "Engine/BlockingVolume.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "MonsterSpawn/TGSpawnHistory.h"
#include "TimerManager.h"
#include "UI/TGTravelSubsystem.h"

void UTGFieldExitSubsystem::OnWorldBeginPlay(UWorld& World)
{
	Super::OnWorldBeginPlay(World);
	if (World.GetNetMode() != NM_Client && UGameplayStatics::GetCurrentLevelName(&World) == TEXT("L_VillageWorldone"))
	{
		World.GetTimerManager().SetTimer(CheckTimer, this, &UTGFieldExitSubsystem::UpdateExit, 0.25f, true);
	}
}

void UTGFieldExitSubsystem::UpdateExit()
{
	if (OpenExit.IsValid() || bTravelling)
	{
		return;
	}
	UWorld* World = GetWorld();
	UTGSpawnHistory* History = World->GetGameInstance()->GetSubsystem<UTGSpawnHistory>();
	FTGHuntQuestProgress Progress;
	if (!History || !History->GetQuestProgress(TEXT("NewRow"), Progress) || Progress.State != ETGHuntQuestState::Completed)
	{
		return;
	}
	for (TActorIterator<ABlockingVolume> It(World); It; ++It)
	{
		if (!It->ActorHasTag(TEXT("Quest.FieldExit")))
		{
			continue;
		}
		OpenExit = *It;
		It->OnActorBeginOverlap.AddUniqueDynamic(this, &UTGFieldExitSubsystem::Entered);
		UBrushComponent* Brush = It->GetBrushComponent();
		Brush->SetCollisionProfileName(TEXT("Trigger"));
		Brush->SetGenerateOverlapEvents(true);
		Brush->UpdateOverlaps();
		APawn* Pawn = UGameplayStatics::GetPlayerPawn(World, 0);
		if (Pawn && It->IsOverlappingActor(Pawn))
		{
			Entered(*It, Pawn);
		}
		break;
	}
}

void UTGFieldExitSubsystem::Entered(AActor* Exit, AActor* Other)
{
	if (!bTravelling && Other && Other == UGameplayStatics::GetPlayerPawn(this, 0))
	{
		bTravelling = true;
		UTGTravelSubsystem::Travel(this, TEXT("/Game/GeunjeongjeonComplex/Map/Demo_Geunjeongjeon"));
	}
}

void UTGFieldExitSubsystem::Deinitialize()
{
	GetWorld()->GetTimerManager().ClearTimer(CheckTimer);
	Super::Deinitialize();
}
