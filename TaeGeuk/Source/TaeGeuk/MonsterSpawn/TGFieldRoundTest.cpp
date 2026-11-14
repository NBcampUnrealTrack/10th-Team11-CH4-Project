#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "MonsterSpawn/TGMonsterSpawnPool.h"
#include "Engine/Engine.h"
#include "Components/WidgetComponent.h"
#include "Engine/BlockingVolume.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "UI/TGHUD.h"
#include "Kismet/GameplayStatics.h"
#include "Enemy/EnemyCharacter.h"
#include "Enemy/Ranged/EnemyRangedCharacter.h"
#include "Enemy/MidBoss/MidBossCharacter.h"
#include "MonsterSpawn/TGSpawnHistory.h"
#include "MonsterSpawn/TGMonsterLevelComponent.h"

namespace
{
class FFieldRoundCheck : public IAutomationLatentCommand
{
public:
	explicit FFieldRoundCheck(FAutomationTestBase& InTest) : Test(InTest) {}
	virtual bool Update() override
	{
		if (FPlatformTime::Seconds() - Start > 75)
		{
			Test.AddError(FString::Printf(TEXT("Timeout at stage %d"), Stage));
			return true;
		}
		UWorld* World = nullptr;
		for (const FWorldContext& C : GEngine->GetWorldContexts())
		{
			if (C.WorldType == EWorldType::Game) { World = C.World(); break; }
		}
		if (!World || !World->GetGameInstance()) { return false; }
		const FString Map = UGameplayStatics::GetCurrentLevelName(World);
		if (Map == TEXT("L_BossWorld")) { return Test.TestEqual(TEXT("Travel after clear"), Stage, 3); }
		if (Map == TEXT("Entry")) { return false; }
		if (Map != TEXT("L_VillageWorldone")) { Test.AddError(TEXT("Requires standalone field map")); return true; }
		APawn* Player = UGameplayStatics::GetPlayerPawn(World, 0);
		if (!Player) { return false; }
		if (APlayerController* PC = Cast<APlayerController>(Player->GetController()))
		{
			if (ATGHUD* HUD = Cast<ATGHUD>(PC->GetHUD()))
			{
				HUD->KeepReward();
			}
		}
		UTGSpawnHistory* History = World->GetGameInstance()->GetSubsystem<UTGSpawnHistory>();
		if (Stage == 3)
		{
			for (TActorIterator<AEnemyCharacter> It(World); It; ++It)
			{
				if (!It->IsDead())
				{
					Test.AddError(TEXT("Unexpected respawn after final wave"));
					return true;
				}
			}
			if (World->GetTimeSeconds() - CompletedAt < 6.0) { return false; }
		}
		if (Stage == 3)
		{
			for (TActorIterator<ABlockingVolume> It(World); It; ++It)
			{
				if (It->ActorHasTag(TEXT("Quest.FieldExit")))
				{
					FVector Origin, Extent;
					It->GetActorBounds(false, Origin, Extent);
					Player->SetActorLocation(Origin, false, nullptr, ETeleportType::TeleportPhysics);
					break;
				}
			}
			return false;
		}
		const FName Rows[] = {TEXT("VillageStart"), TEXT("VillageQuest02"), TEXT("NewRow")};
		FTGHuntQuestProgress Progress;
		if (!History->GetQuestProgress(Rows[Stage], Progress)) { return false; }
		TArray<AEnemyCharacter*> Enemies;
		for (TActorIterator<AEnemyCharacter> It(World); It; ++It)
		{
			if (!It->IsDead()) { Enemies.Add(*It); }
		}
		if (Enemies.IsEmpty()) { return false; }
		const UDataTable* SpawnTable = LoadObject<UDataTable>(nullptr, TEXT("/Game/Taegeuk/AI/MonsterSpawn/DT_MonsterSpawnOffsets"));
		const FTGMonsterSpawnRow* SpawnRow = SpawnTable ? SpawnTable->FindRow<FTGMonsterSpawnRow>(Rows[Stage], TEXT("WaveCount")) : nullptr;
		if (!Test.TestNotNull(TEXT("Wave definition"), SpawnRow)) { return true; }
		if (!Test.TestEqual(TEXT("Total alive equals remaining Spawn Count"), Enemies.Num(), SpawnRow->SpawnCount - Progress.CurrentKills)) { return true; }
		if (Stage > 0 && !Test.TestTrue(TEXT("Next wave waits five seconds"), World->GetTimeSeconds() - CompletedAt >= 4.95)) { return true; }
		if (World->GetTimeSeconds() < ResumeAt) { return false; }
		Enemies.Sort([this](const AEnemyCharacter& A, const AEnemyCharacter& B)
		{
			return Stage == 0 ? A.IsA<AEnemyRangedCharacter>() > B.IsA<AEnemyRangedCharacter>() : A.IsA<AEnemyRangedCharacter>() < B.IsA<AEnemyRangedCharacter>();
		});
		if (Stage == 2 && !Enemies[0]->FindComponentByClass<UWidgetComponent>()) { return false; }
		if (Stage == 2)
		{
			for (UClass* Class : { AEnemyCharacter::StaticClass(), AEnemyRangedCharacter::StaticClass() })
			{
				FActorSpawnParameters Params;
				Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
				AEnemyCharacter* Other = World->SpawnActor<AEnemyCharacter>(Class, Enemies[0]->GetActorTransform(), Params);
				if (!Test.TestNotNull(TEXT("Non-boss target"), Other)) { return true; }
				UGameplayStatics::ApplyDamage(Other, 1000000.f, Player->GetController(), Player, nullptr);
				History->GetQuestProgress(Rows[Stage], Progress);
				if (!Test.TestTrue(TEXT("Non-boss died without clearing quest 3"),
					Other->IsDead() && Progress.CurrentKills == 0 && Progress.State == ETGHuntQuestState::Active)) { return true; }
			}
		}
		if (Stage == 0 && Enemies.Num() >= 2 && !bUsedOutsidePool)
		{
			// Replace the ranged target with a second melee enemy outside the spawn pool.
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			AEnemyCharacter* Extra = World->SpawnActor<AEnemyCharacter>(Enemies.Last()->GetClass(), Enemies[0]->GetActorTransform(), Params);
			if (!Test.TestNotNull(TEXT("Non-pool kill target"), Extra)) { return true; }
			Enemies[0]->Destroy();
			Enemies[0] = Extra;
			bUsedOutsidePool = true;
		}
		for (AEnemyCharacter* Enemy : Enemies)
		{
			const int32 Before = Progress.CurrentKills;
			UGameplayStatics::ApplyDamage(Enemy, 1000000.f, Player->GetController(), Player, nullptr);
			History->GetQuestProgress(Rows[Stage], Progress);
			if (!Test.TestEqual(Enemy->GetClass()->GetName(), Progress.CurrentKills, Before + 1)) { return true; }
			Test.AddInfo(FString::Printf(TEXT("Round %d: %s %d/%d"),Stage+1,*Enemy->GetClass()->GetName(),Progress.CurrentKills,Progress.RequiredKills));
			if (Stage == 0 && Progress.CurrentKills == 1 && Progress.RequiredKills > 1)
			{
				ResumeAt = World->GetTimeSeconds() + 6.0;
				return false;
			}
		}
		if (Progress.State == ETGHuntQuestState::Completed)
		{
			CompletedAt = World->GetTimeSeconds();
			++Stage;
		}
		return false;
	}
private:
	FAutomationTestBase& Test;
	int32 Stage = 0;
	bool bUsedOutsidePool = false;
	double CompletedAt = 0.0;
	double ResumeAt = 0.0;
	double Start = FPlatformTime::Seconds();
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTGFieldRoundTest, "TaeGeuk.Field.RoundsAndExit", EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
bool FTGFieldRoundTest::RunTest(const FString& Parameters)
{
	ADD_LATENT_AUTOMATION_COMMAND(FFieldRoundCheck(*this));
	return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTGChangedCountTest, "TaeGeuk.Field.ModifiedSpawnCount", EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
bool FTGChangedCountTest::RunTest(const FString& Parameters)
{
	for (const FWorldContext& Context : GEngine->GetWorldContexts())
	{
		UWorld* World = Context.World();
		if (!World || Context.WorldType != EWorldType::Game)
		{
			continue;
		}
		if (UGameplayStatics::GetCurrentLevelName(World) != TEXT("Entry"))
		{
			AddError(TEXT("Start this standalone test on /Engine/Maps/Entry"));
			return false;
		}
		UDataTable* Table = LoadObject<UDataTable>(nullptr, TEXT("/Game/Taegeuk/AI/MonsterSpawn/DT_MonsterSpawnOffsets"));
		FTGMonsterSpawnRow* Row = Table ? Table->FindRow<FTGMonsterSpawnRow>(TEXT("VillageStart"), TEXT("ModifiedSpawnCount")) : nullptr;
		if (!Row) { return false; }
		// This standalone test process exits after the run. Never save the fixture.
		Table->AddToRoot();
		Row->SpawnCount = 3;
		UGameplayStatics::OpenLevel(World, TEXT("/Game/Taegeuk/Maps/L_VillageWorldone"));
		ADD_LATENT_AUTOMATION_COMMAND(FFieldRoundCheck(*this));
		return true;
	}
	return false;
}
#endif
