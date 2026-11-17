#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "MonsterSpawn/TGPracticeYard.h"
#include "MonsterSpawn/TGSpawnHistory.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "TGPlayerCharacter.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTGPracticeDefenseTest, "TaeGeuk.Practice.RotatingArm", EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
bool FTGPracticeDefenseTest::RunTest(const FString& Parameters)
{
	UWorld* World = nullptr;
	for (const FWorldContext& Context : GEngine->GetWorldContexts())
	{
		if (Context.WorldType == EWorldType::Game) { World = Context.World(); break; }
	}
	if (!World || UGameplayStatics::GetCurrentLevelName(World) != TEXT("L_VillageWorld"))
	{
		AddError(TEXT("Run standalone on L_VillageWorld; this test changes only session progress."));
		return false;
	}
	ATGPlayerCharacter* Player = Cast<ATGPlayerCharacter>(UGameplayStatics::GetPlayerPawn(World, 0));
	if (!TestNotNull(TEXT("Player"), Player)) { return false; }
	UTGSpawnHistory* History = World->GetGameInstance()->GetSubsystem<UTGSpawnHistory>();
	ATGPracticeYard* Coordinator = nullptr;
	TArray<ATGPracticeYard*> Targets;
	for (TActorIterator<ATGPracticeYard> It(World); It; ++It)
	{
		Targets.Add(*It);
		if (!It->ActorHasTag(TEXT("PracticeTargetOnly"))) { Coordinator = *It; }
	}
	if (!TestNotNull(TEXT("Coordinator"), Coordinator)) { return false; }
	TestEqual(TEXT("Three targets"), Targets.Num(), 3);
	const UDataTable* Table = Coordinator->QuestTable.LoadSynchronous();
	if (!TestNotNull(TEXT("Quest table"), Table)) { return false; }
	for (ATGPracticeYard* Target : Targets)
	{
		Coordinator->ResetDefenseAttack();
		History->ResetProgress();
		History->RegisterQuests(*Table);
		History->RecordPracticeAction(TEXT("PracticeTalk"));
		History->RecordPracticeAction(TEXT("PracticeCombo"));
		const FVector Position = Target->GetActorLocation() + FVector(160.f, 0.f, 0.f);
		Player->SetActorLocation(Position, false, nullptr, ETeleportType::TeleportPhysics);
		const float Health = Player->CurrentHealth;
		Player->ParryRemainingTime = 0.f;
		Player->DodgeInvincibleRemainingTime = 0.f;
		Coordinator->TrainDefense(*Player, TEXT("PracticeParry"), Target->AttackInterval + 0.1f);
		TestTrue(TEXT("Closest dummy owns the attack"), Coordinator->DefenseTarget.Get() == Target);
		TestFalse(TEXT("Rotating arm is visible"), Target->TrainingArm->bHiddenInGame);
		Coordinator->TrainDefense(*Player, TEXT("PracticeParry"), Target->WindupDuration + Target->SwingDuration + 0.1f);
		FTGHuntQuestProgress Progress;
		History->GetQuestProgress(TEXT("PracticeParry"), Progress);
		TestEqual(TEXT("Failed defense does not count"), Progress.CurrentKills, 0);
		TestEqual(TEXT("Failed defense causes no damage"), Player->CurrentHealth, Health);
		TestTrue(TEXT("Arm is hidden between attacks"), Target->TrainingArm->bHiddenInGame);

		for (const FName Id : { FName(TEXT("PracticeParry")), FName(TEXT("PracticeDodge")) })
		{
			for (int32 Count = 1; Count <= 2; ++Count)
			{
				Player->SetActorLocation(Position, false, nullptr, ETeleportType::TeleportPhysics);
				Player->ParryRemainingTime = Id == TEXT("PracticeParry") ? 1.f : 0.f;
				Player->DodgeInvincibleRemainingTime = Id == TEXT("PracticeDodge") ? 1.f : 0.f;
				Player->bParrySuccessHandled = false;
				Player->bJustDodgeHandled = false;
				Coordinator->TrainDefense(*Player, Id, Target->AttackInterval + 0.1f);
				History->GetQuestProgress(Id, Progress);
				TestEqual(TEXT("Defense state alone does not count before contact"), Progress.CurrentKills, Count - 1);
				Coordinator->TrainDefense(*Player, Id, Target->WindupDuration + Target->SwingDuration * 0.5f);
				History->GetQuestProgress(Id, Progress);
				TestEqual(TEXT("Contact during defense counts exactly once"), Progress.CurrentKills, Count);
				TestEqual(TEXT("Successful defense causes no damage"), Player->CurrentHealth, Health);
				Coordinator->TrainDefense(*Player, Id, 0.01f);
				History->GetQuestProgress(Id, Progress);
				TestEqual(TEXT("No repeated credit"), Progress.CurrentKills, Count);
				Coordinator->ResetDefenseAttack();
			}
		}
		History->GetQuestProgress(TEXT("PracticeGourd"), Progress);
		TestTrue(TEXT("Defense lessons advance to gourd"), Progress.State == ETGHuntQuestState::Active);
		AddInfo(FString::Printf(TEXT("%s: harmless miss, parry 2/2, dodge 2/2"), *Target->GetName()));
	}
	return true;
}
#endif
