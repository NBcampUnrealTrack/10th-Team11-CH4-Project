#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "MonsterSpawn/TGPortalVisual.h"
#include "Components/SceneComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Kismet/GameplayStatics.h"
#include "NiagaraComponent.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTGPortalVisualTest, "TaeGeuk.Portal.VisualExtension", EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
bool FTGPortalVisualTest::RunTest(const FString& Parameters)
{
	UWorld* World = nullptr;
	for (const FWorldContext& Context : GEngine->GetWorldContexts())
	{
		if (Context.WorldType == EWorldType::Game) { World = Context.World(); break; }
	}
	if (!World || UGameplayStatics::GetCurrentLevelName(World) != TEXT("Entry"))
	{
		AddError(TEXT("Run on /Engine/Maps/Entry in a standalone test process."));
		return false;
	}
	UTGSpawnHistory* History = World->GetGameInstance()->GetSubsystem<UTGSpawnHistory>();
	UDataTable* Table = NewObject<UDataTable>();
	Table->RowStruct = FTGHuntQuestRow::StaticStruct();
	FTGHuntQuestRow Row;
	Row.bPracticeAction = true;
	Row.RequiredKills = 1;
	Table->AddRow(TEXT("PortalVisualComplete"), Row);
	Table->AddRow(TEXT("PortalVisualSkip"), Row);
	History->RegisterQuests(*Table);

	auto Spawn = [&](FName Quest, bool bAllowSkip)
	{
		ATGPortalVisual* Visual = World->SpawnActorDeferred<ATGPortalVisual>(ATGPortalVisual::StaticClass(), FTransform::Identity);
		Visual->RequiredQuest = Quest;
		Visual->bAllowSkippedQuest = bAllowSkip;
		Visual->FinishSpawning(FTransform::Identity);
		return Visual;
	};
	ATGPortalVisual* Manual = Spawn(NAME_None, false);
	TestFalse(TEXT("No automatic visuals"), Manual->IsPortalAvailable());
	TestNull(TEXT("No default firefly effect"), Manual->Effect->GetAsset());
	Manual->SetPortalAvailable(true);
	TestTrue(TEXT("Manual visual can open"), Manual->VisualRoot->IsVisible());
	Manual->SetPortalAvailable(false);
	TestFalse(TEXT("Manual visual can close"), Manual->VisualRoot->IsVisible());

	ATGPortalVisual* Completion = Spawn(TEXT("PortalVisualComplete"), false);
	TestFalse(TEXT("Incomplete quest stays hidden"), Completion->IsPortalAvailable());
	History->RecordPracticeAction(TEXT("PortalVisualComplete"));
	TestTrue(TEXT("Completion opens visual"), Completion->IsPortalAvailable());
	ATGPortalVisual* Late = Spawn(TEXT("PortalVisualComplete"), false);
	TestTrue(TEXT("Late spawn reads existing progress"), Late->IsPortalAvailable());
	ATGPortalVisual* Skip = Spawn(TEXT("PortalVisualSkip"), true);
	ATGPortalVisual* Strict = Spawn(TEXT("PortalVisualSkip"), false);
	History->SkipPractice();
	TestTrue(TEXT("Allowed skip opens visual"), Skip->IsPortalAvailable());
	TestFalse(TEXT("Strict quest does not open on skip"), Strict->IsPortalAvailable());
	for (ATGPortalVisual* Visual : { Manual, Completion, Late, Skip, Strict })
	{
		TestFalse(TEXT("Visual never changes collision or travel"), Visual->GetActorEnableCollision());
		Visual->Destroy();
	}
	return true;
}
#endif
