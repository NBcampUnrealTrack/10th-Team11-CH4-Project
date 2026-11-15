#include "MonsterSpawn/TGSpawnHistory.h"

#include "Enemy/MidBoss/MidBossCharacter.h"

#include "Kismet/GameplayStatics.h"
#include "MonsterSpawn/TGMonsterSpawnPool.h"

bool UTGSpawnHistory::Consume(const AActor& Pool, const UDataTable& Table, FName RowId)
{
	bool bAlreadyFired = false;
	const FString PoolKey = UGameplayStatics::GetCurrentLevelName(&Pool) + TEXT(":") + Table.GetPathName();
	FiredRows.FindOrAdd(PoolKey).Add(RowId, &bAlreadyFired);
	return !bAlreadyFired;
}

namespace
{
	const FName MidBossObjective(TEXT("VillageQuest03"));
}

void UTGSpawnHistory::RecordHuntKill(const AEnemyCharacter& Enemy)
{
	for (const auto& Entry : Quests)
	{
		if (Entry.Value.bPractice || QuestProgress.FindChecked(Entry.Key).State != ETGHuntQuestState::Active)
		{
			continue;
		}

		const FName ObjectiveId = Entry.Value.Objective;
		if (ObjectiveId == MidBossObjective && !Enemy.IsA<AMidBossCharacter>())
		{
			continue;
		}
		const int32 TotalKills = ++KillCounts.FindOrAdd(ObjectiveId);
		RefreshQuests();
		OnKillCountChanged.Broadcast(ObjectiveId, TotalKills);
		return;
	}
}

int32 UTGSpawnHistory::GetKillCount(FName ObjectiveId) const
{
	return KillCounts.FindRef(ObjectiveId);
}

void UTGSpawnHistory::RegisterQuests(const UDataTable& Table, const UDataTable* SpawnDefinitions)
{
	TMap<FName, int32> Counts;
	if (SpawnDefinitions && SpawnDefinitions->GetRowStruct() == FTGMonsterSpawnRow::StaticStruct())
	{
		SpawnDefinitions->ForeachRow<FTGMonsterSpawnRow>(TEXT("SpawnCounts"), [&](FName Id, const FTGMonsterSpawnRow& Spawn)
		{
			if (Spawn.bEnabled && !Spawn.PoolId.IsNone() && !Spawn.MonsterClasses.IsEmpty() && Spawn.SpawnCount > 0)
			{
				Counts.FindOrAdd(Spawn.ObjectiveId.IsNone() ? Id : Spawn.ObjectiveId) += Spawn.SpawnCount;
			}
		});
	}
	TArray<FName> UpdatedTargets;
	auto Register = [&](FName Id, const auto& Row, bool bPractice)
	{
		const FName Objective = Row.ObjectiveId.IsNone() ? Id : Row.ObjectiveId;
		const int32* PoolCount = bPractice ? nullptr : Counts.Find(Objective);
		const int32 Target = Objective == MidBossObjective ? 1 : (PoolCount ? *PoolCount : Row.RequiredKills);
		if (Target <= 0)
		{
			return;
		}
		if (FTGHuntQuestProgress* Existing = QuestProgress.Find(Id))
		{
			if (PoolCount && Existing->State != ETGHuntQuestState::Completed && Existing->RequiredKills != Target)
			{
				Existing->RequiredKills = Target;
				UpdatedTargets.Add(Id);
			}
			return;
		}
		Quests.Add(Id, {Objective, Row.PrerequisiteQuest, bPractice});
		FTGHuntQuestProgress& Progress = QuestProgress.Add(Id);
		Progress.Title = Row.DisplayName;
		Progress.RequiredKills = Target;
	};
	if (Table.GetRowStruct() == FTGHuntQuestRow::StaticStruct())
	{
		Table.ForeachRow<FTGHuntQuestRow>(TEXT("RegisterQuests"), [&](FName Id, const FTGHuntQuestRow& Row)
		{
			Register(Id, Row, Row.bPracticeAction);
		});
	}
	else if (Table.GetRowStruct() == FTGMonsterSpawnRow::StaticStruct())
	{
		Table.ForeachRow<FTGMonsterSpawnRow>(TEXT("RegisterQuests"), [&](FName Id, const FTGMonsterSpawnRow& Row)
		{
			if (Row.bEnabled)
			{
				Register(Id, Row, false);
			}
		});
	}
	RefreshQuests();
	for (const FName Id : UpdatedTargets)
	{
		OnQuestChanged.Broadcast(Id, QuestProgress.FindChecked(Id));
	}
}

bool UTGSpawnHistory::GetQuestProgress(FName QuestId, FTGHuntQuestProgress& Progress) const
{
	const FTGHuntQuestProgress* Found = QuestProgress.Find(QuestId);
	Progress = Found ? *Found : FTGHuntQuestProgress();
	return Found != nullptr;
}

void UTGSpawnHistory::RefreshQuests()
{
	TSet<FName> Changed;
	bool bCompleted;
	do
	{
		bCompleted = false;
		for (const auto& Entry : Quests)
		{
			FTGHuntQuestProgress& Progress = QuestProgress.FindChecked(Entry.Key);
			if (Entry.Value.bPractice && bPracticeSkipped && Progress.State != ETGHuntQuestState::Completed)
			{
				if (Progress.State != ETGHuntQuestState::Skipped)
				{
					Progress.State = ETGHuntQuestState::Skipped;
					Changed.Add(Entry.Key);
				}
				continue;
			}
			const FTGHuntQuestProgress* Previous = QuestProgress.Find(Entry.Value.Prerequisite);
			if (Progress.State == ETGHuntQuestState::Completed || (!Entry.Value.Prerequisite.IsNone()
				&& (!Previous || Previous->State != ETGHuntQuestState::Completed)))
			{
				continue;
			}

			const int32 Kills = FMath::Min(Entry.Value.bPractice ? PracticeCounts.FindRef(Entry.Key) : GetKillCount(Entry.Value.Objective), Progress.RequiredKills);
			const ETGHuntQuestState State = Kills == Progress.RequiredKills ? ETGHuntQuestState::Completed : ETGHuntQuestState::Active;
			if (Progress.State != State || Progress.CurrentKills != Kills)
			{
				Progress.State = State;
				Progress.CurrentKills = Kills;
				Changed.Add(Entry.Key);
				bCompleted |= State == ETGHuntQuestState::Completed;
			}
		}
	} while (bCompleted);

	for (const FName Id : Changed)
	{
		OnQuestChanged.Broadcast(Id, QuestProgress.FindChecked(Id));
	}
}
bool UTGSpawnHistory::RecordPracticeAction(FName QuestId)
{
	const FQuestDefinition* Def = Quests.Find(QuestId);
	const FTGHuntQuestProgress* Progress = QuestProgress.Find(QuestId);
	if (!Def || !Def->bPractice || !Progress || Progress->State != ETGHuntQuestState::Active)
	{
		return false;
	}
	++PracticeCounts.FindOrAdd(QuestId);
	RefreshQuests();
	return true;
}

void UTGSpawnHistory::SkipPractice()
{
	bPracticeSkipped = true;
	RefreshQuests();
}

void UTGSpawnHistory::ResetProgress()
{
	FiredRows.Empty();
	KillCounts.Empty();
	PracticeCounts.Empty();
	bPracticeSkipped = false;
	Quests.Empty();
	QuestProgress.Empty();
}
