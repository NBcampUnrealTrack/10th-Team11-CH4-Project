#include "MonsterSpawn/TGSpawnHistory.h"

#include "Enemy/EnemyCharacter.h"
#include "MonsterSpawn/TGMonsterSpawnPool.h"

bool UTGSpawnHistory::Consume(const AActor& Pool, FName RowId)
{
	bool bAlreadyFired = false;
	FiredRows.FindOrAdd(FSoftObjectPath(&Pool)).Add(RowId, &bAlreadyFired);
	return !bAlreadyFired;
}

void UTGSpawnHistory::TrackEnemy(AEnemyCharacter& Enemy, FName ObjectiveId)
{
	TrackedEnemies.Add(&Enemy, ObjectiveId);
	Enemy.OnDied.AddUniqueDynamic(this, &UTGSpawnHistory::HandleEnemyDied);
	Enemy.OnDestroyed.AddUniqueDynamic(this, &UTGSpawnHistory::HandleEnemyDestroyed);
	if (Enemy.IsDead())
	{
		HandleEnemyDied(&Enemy);
	}
}

void UTGSpawnHistory::HandleEnemyDied(AEnemyCharacter* Enemy)
{
	FName ObjectiveId;
	if (TrackedEnemies.RemoveAndCopyValue(Enemy, ObjectiveId))
	{
		const int32 TotalKills = ++KillCounts.FindOrAdd(ObjectiveId);
		RefreshQuests();
		OnKillCountChanged.Broadcast(ObjectiveId, TotalKills);
	}
}

void UTGSpawnHistory::HandleEnemyDestroyed(AActor* Actor)
{
	TrackedEnemies.Remove(Actor);
}

int32 UTGSpawnHistory::GetKillCount(FName ObjectiveId) const
{
	return KillCounts.FindRef(ObjectiveId);
}

void UTGSpawnHistory::RegisterQuests(const UDataTable& Table)
{
	auto Register = [this](FName Id, const auto& Row, bool bPractice)
	{
		if (Row.RequiredKills <= 0 || Quests.Contains(Id))
		{
			return;
		}
		Quests.Add(Id, {Row.ObjectiveId.IsNone() ? Id : Row.ObjectiveId, Row.PrerequisiteQuest, bPractice});
		FTGHuntQuestProgress& Progress = QuestProgress.Add(Id);
		Progress.Title = Row.DisplayName;
		Progress.RequiredKills = Row.RequiredKills;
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
		// 이전 스폰 테이블만 사용하는 레벨도 기존 퀘스트를 읽을 수 있다.
		Table.ForeachRow<FTGMonsterSpawnRow>(TEXT("RegisterQuests"), [&](FName Id, const FTGMonsterSpawnRow& Row)
		{
			if (Row.bEnabled)
			{
				Register(Id, Row, false);
			}
		});
	}
	RefreshQuests();
}

bool UTGSpawnHistory::GetQuestProgress(FName QuestId, FTGHuntQuestProgress& Progress) const
{
	const FTGHuntQuestProgress* Found = QuestProgress.Find(QuestId);
	Progress = Found ? *Found : FTGHuntQuestProgress();
	return Found != nullptr;
}

void UTGSpawnHistory::RefreshQuests()
{
	// 먼저 잡은 몬스터도 선행 퀘스트가 끝나는 순간 반영한다.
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
